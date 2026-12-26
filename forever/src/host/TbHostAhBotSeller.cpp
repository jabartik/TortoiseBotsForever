// The offline seller's account and characters (TBF #304, ported from TB runtime/AhBotSellerAccount.cpp, itself
// ported from mod-ah-bot-plus AuctionHouseBot.cpp@f6858329). World thread only.
#include "host/TbCoreGlue.h"
#include "ai/playerbot/policy/world/ForeverRacePairs.h"
#include "host/TbHostAhBotSeller.h"


#include "TbBotMgr.h"
#include "host/TbHostAhBotPure.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "runtime/BotNameService.h"
#include "runtime/policy/ah/AhBotSellerAccountPolicy.h"
#include "runtime/policy/infra/CharacterCreationPolicy.h"

#include "AccountMgr.h"
#include "CharacterCache.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "QueryResult.h"
#include "SharedDefines.h"
#include "StringFormat.h"
#include "host/TbCharStore.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <utility>

// The prelude's sLog is its printf proxy, which TC_LOG_*'s `Log* logInstance = sLog;` cannot take; put the core's
// logger back for this file's own lines.
#undef sLog
#define sLog Log::instance()

namespace tbhost
{
namespace ahbot
{
namespace
{

constexpr std::uint32_t kRetryMs = 10000;
constexpr std::uint32_t kCreateGraceMs = 1000;
constexpr std::uint32_t kPendingCreateTimeoutMs = 60000;

char const* const kCreateTableSql =
    "CREATE TABLE IF NOT EXISTS `tortoise_bots_ahbot_seller` ("
    "`guid` bigint unsigned NOT NULL,"
    "`account_id` int unsigned NOT NULL,"
    "`faction` enum('alliance','horde') NOT NULL,"
    "`created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,"
    "PRIMARY KEY (`guid`),"
    "KEY `idx_tortoise_bots_ahbot_seller_account` (`account_id`),"
    "KEY `idx_tortoise_bots_ahbot_seller_faction` (`faction`)"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4";

std::string RandomPassword()
{
    static char const charset[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    constexpr std::size_t kLen = 12;
    std::string password;
    password.reserve(kLen);
    for (std::size_t i = 0; i < kLen; ++i)
        password.push_back(charset[urand(0, std::uint32_t(sizeof(charset) - 2))]);
    return password;
}

// Sixteen uppercase hex digits, written as the account's e-mail so a later run can recognise the account it
// made (the same trick the pool uses; CreateAccount uppercases it).
std::string RandomStamp()
{
    static char const digits[] = "0123456789ABCDEF";
    std::string stamp;
    stamp.reserve(16);
    for (int i = 0; i < 16; i += 4)
    {
        std::uint32_t const value = urand(0, 0xffff);
        for (int shift = 12; shift >= 0; shift -= 4)
            stamp.push_back(digits[(value >> shift) & 0xf]);
    }
    return stamp;
}

std::vector<std::uint8_t> ClassesForRace(std::uint8_t race)
{
    static std::uint8_t const kClasses[] = {
        CLASS_WARRIOR, CLASS_PALADIN, CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST,
        CLASS_SHAMAN, CLASS_MAGE, CLASS_WARLOCK, CLASS_DRUID
    };
    std::vector<std::uint8_t> classes;
    for (std::uint8_t cls : kClasses)
        if (sObjectMgr->GetPlayerInfo(race, cls) && TortoiseBots::world::IsForeverPair(race, cls))
            classes.push_back(cls);
    return classes;
}

} // namespace

Seller& Seller::Instance()
{
    static Seller instance;
    return instance;
}

void Seller::LogOnce(std::string const& key, std::string const& line)
{
    if (!m_loggedOnce.insert(key).second)
        return;
    TC_LOG_ERROR("tortoisebots", "TortoiseBots: {}", line);
}

void Seller::EnsureAccount()
{
    std::string const name = ai::NormalizeAccountNameUpper(sPlayerbotAIConfig.ahBotAccountName);
    std::uint32_t id = AccountMgr::GetId(name);
    if (!id)
    {
        std::string password = RandomPassword();
        std::string const stamp = RandomStamp();
        AccountOpResult const result = sAccountMgr->CreateAccount(name, password, stamp);
        std::fill(password.begin(), password.end(), '\0');
        id = AccountMgr::GetId(name);
        if (!id)
        {
            LogOnce("account-create", Trinity::StringFormat(
                "the seller account '{}' could not be created (CreateAccount result {})", name, std::uint32_t(result)));
            m_retryMs = kRetryMs;
            return;
        }
        TC_LOG_INFO("tortoisebots", "TortoiseBots: AhBot created the seller account '{}' (#{})", name, id);
    }
    m_accountId = id;
    m_accountName = name;
}

void Seller::EnsureRegistry()
{
    if (m_registryChecked)
        return;
    m_registryChecked = true;
    TbCharStore::Execute(kCreateTableSql);
    m_registry = TbCharStore::HasColumns("tortoise_bots_ahbot_seller", { "guid", "account_id", "faction" });
    if (!m_registry)
        TC_LOG_WARN("tortoisebots",
            "TortoiseBots: the seller registry table tortoise_bots_ahbot_seller is missing or not readable; "
            "seller characters are tracked by account only (apply forever/sql/characters/2026_11_26_00_tb_ahbot_seller.sql)");
}

void Seller::MarkStale()
{
    m_alliance.clear();
    m_horde.clear();
    m_guids.clear();
    m_creatingAlliance.clear();
    m_creatingHorde.clear();
    m_refreshRead.reset();
    m_characterRows.reset();
    m_forceRefresh = true;
    m_refreshMs = 0;
}

bool Seller::CreateCharacter(bool alliance, std::string& name)
{
    ai::SellerFaction const faction = alliance ? ai::SellerFaction::Alliance : ai::SellerFaction::Horde;
    std::uint8_t race = 0;
    std::vector<std::uint8_t> classes;
    for (std::uint32_t attempt = 0; attempt < 5 && race == 0; ++attempt)
    {
        std::uint8_t const candidate = ai::PickSellerRace(faction, urand(0, 3));
        if (!ai::RaceMatchesFaction(candidate, faction) || !sChrRacesStore.LookupEntry(candidate))
            continue;
        classes = ClassesForRace(candidate);
        if (!classes.empty())
            race = candidate;
    }
    if (race == 0 || classes.empty())
    {
        LogOnce("no-race", Trinity::StringFormat(
            "the seller cannot find a playable race and class for its {} characters",
            alliance ? "alliance" : "horde"));
        return false;
    }

    std::uint8_t const cls = classes[urand(0, std::uint32_t(classes.size() - 1))];
    std::uint8_t const gender = urand(0, 1) ? GENDER_FEMALE : GENDER_MALE;
    name = TortoiseBots::PickBotCharacterName(race, cls, gender);
    if (name.empty())
    {
        LogOnce("no-name", "the seller found no free character name; it retries");
        return false;
    }

    std::string const error = TortoiseBots::BotMgr::Instance().CreateCharacter(m_accountId, name, race, cls, gender);
    if (error == TortoiseBots::creation::kStopping)
        return false;
    if (!error.empty())
    {
        LogOnce("create-failed", Trinity::StringFormat(
            "the seller character '{}' could not be created: {}", name, error));
        m_retryMs = kRetryMs;
        return false;
    }

    TC_LOG_INFO("tortoisebots", "TortoiseBots: AhBot is creating {} seller '{}' (race {}, class {}) on account #{}",
        ai::SellerFactionName(faction), name, unsigned(race), unsigned(cls), m_accountId);
    return true;
}

std::optional<bool> Seller::RefreshCharacters()
{
    if (!m_refreshRead)
    {
        std::string const account = std::to_string(m_accountId);
        std::string sql = "SELECT 0 AS `recorded`, c.`guid`, c.`race`, c.`name` FROM (SELECT 1) AS `ready` "
            "LEFT JOIN `characters` c ON c.`account` = " + account + " AND c.`deleteDate` IS NULL";
        if (m_registry)
            sql += " UNION ALL SELECT 1, `guid`, 0, '' FROM `tortoise_bots_ahbot_seller` "
                "WHERE `account_id` = " + account;
        sql += " ORDER BY `recorded`, `guid`";
        m_refreshRead.emplace(TbCharStore::QueryAsync(sql));
        m_refreshRead->WithCallback([this](QueryResult rows) { m_characterRows = std::move(rows); });
        return std::nullopt;
    }
    if (!m_refreshRead->InvokeIfReady())
        return std::nullopt;

    m_refreshRead.reset();
    QueryResult const rows = std::move(m_characterRows);
    if (!rows)
    {
        LogOnce("char-read", "the characters database did not answer for the seller account; the seller retries");
        return false;
    }

    std::vector<std::uint32_t> liveAlliance;
    std::vector<std::uint32_t> liveHorde;
    std::unordered_map<std::string, std::uint32_t> liveByName;
    std::vector<std::uint32_t> recorded;
    do
    {
        Field* fields = rows->Fetch();
        if (fields[1].IsNull())
            continue;
        std::uint32_t const guid = fields[1].GetUInt32();
        if (fields[0].GetUInt8())
        {
            recorded.push_back(guid);
            continue;
        }
        ai::SellerFaction faction{};
        if (!guid || !ai::FactionForSellerRace(fields[2].GetUInt8(), faction))
            continue;
        (faction == ai::SellerFaction::Alliance ? liveAlliance : liveHorde).push_back(guid);
        liveByName[fields[3].GetString()] = guid;
    } while (rows->NextRow());

    // A creation whose row has landed is no longer pending.
    {
        std::uint64_t const nowMs = m_nowMs;
        auto settle = [&](std::vector<PendingCreate>& pending)
        {
            for (auto it = pending.begin(); it != pending.end();)
            {
                if (liveByName.count(it->name))
                    it = pending.erase(it);
                else if (it->atMs + kPendingCreateTimeoutMs <= nowMs)
                {
                    LogOnce("pending-timeout", Trinity::StringFormat(
                        "the seller character '{}' never appeared in the characters table; it is forgotten", it->name));
                    it = pending.erase(it);
                }
                else
                    ++it;
            }
        };
        settle(m_creatingAlliance);
        settle(m_creatingHorde);
    }

    if (m_registry)
    {
        std::unordered_set<std::uint32_t> liveSet(liveAlliance.begin(), liveAlliance.end());
        liveSet.insert(liveHorde.begin(), liveHorde.end());
        for (std::uint32_t guid : recorded)
            if (liveSet.count(guid) == 0)
                m_retired.insert(guid);

        if (!liveSet.empty())
        {
            std::string sql = "INSERT INTO `tortoise_bots_ahbot_seller` (`guid`, `account_id`, `faction`) VALUES ";
            auto append = [&](std::vector<std::uint32_t> const& guids, char const* faction)
            {
                for (std::uint32_t guid : guids)
                    sql += "(" + std::to_string(guid) + ", " + std::to_string(m_accountId) + ", '" + faction + "'),";
            };
            append(liveAlliance, "alliance");
            append(liveHorde, "horde");
            sql.pop_back();
            sql += " ON DUPLICATE KEY UPDATE `account_id` = VALUES(`account_id`), `faction` = VALUES(`faction`)";
            TbCharStore::ExecuteAsync(sql);
        }
    }

    bool const changed = liveAlliance != m_alliance || liveHorde != m_horde;
    m_alliance = std::move(liveAlliance);
    m_horde = std::move(liveHorde);
    m_guids.clear();
    m_guids.insert(m_alliance.begin(), m_alliance.end());
    m_guids.insert(m_horde.begin(), m_horde.end());

    if (changed)
        TC_LOG_INFO("tortoisebots", "TortoiseBots: AhBot seller characters: alliance {}, horde {}",
            m_alliance.size(), m_horde.size());
    return true;
}

void Seller::Prepare()
{
    EnsureRegistry();
    if (m_accountId == 0 &&
        ai::IsValidSellerAccountName(sPlayerbotAIConfig.ahBotAccountName, sPlayerbotAIConfig.randomBotAccountPrefix))
    {
        EnsureAccount();
        m_forceRefresh = true;
    }
}

void Seller::Update(std::uint32_t diff)
{
    if (TortoiseBots::BotMgr::Instance().CharacterCreationRefusal())
        return;

    m_nowMs += diff;
    if (m_retryMs > 0)
    {
        if (m_retryMs > diff)
        {
            m_retryMs -= diff;
            return;
        }
        m_retryMs = 0;
    }

    if (!ai::IsValidSellerAccountName(sPlayerbotAIConfig.ahBotAccountName, sPlayerbotAIConfig.randomBotAccountPrefix))
    {
        if (!m_invalidNameLogged)
        {
            m_invalidNameLogged = true;
            TC_LOG_ERROR("tortoisebots",
                "TortoiseBots: AiPlayerbot.AhBot.AccountName '{}' is invalid or starts with RandomBotAccountPrefix '{}'; the auction-house seller is off",
                sPlayerbotAIConfig.ahBotAccountName, sPlayerbotAIConfig.randomBotAccountPrefix);
        }
        return;
    }
    m_invalidNameLogged = false;

    if (m_accountId == 0)
    {
        EnsureAccount();
        if (m_accountId == 0)
            return;
    }

    std::uint32_t const target = std::max<std::uint32_t>(1, sPlayerbotAIConfig.ahBotSellersPerFaction);
    auto const needAlliance = [&] { return m_alliance.size() + m_creatingAlliance.size() < target; };
    auto const needHorde = [&] { return m_horde.size() + m_creatingHorde.size() < target; };

    if (!m_forceRefresh && !m_refreshRead && (needAlliance() || needHorde()) && m_refreshMs == 0)
    {
        bool const alliance = needAlliance();
        std::string name;
        if (CreateCharacter(alliance, name))
            (alliance ? m_creatingAlliance : m_creatingHorde).push_back(PendingCreate{ name, m_nowMs });
        m_refreshMs = kCreateGraceMs;
        return;
    }

    if (!m_forceRefresh && m_refreshMs > diff)
    {
        m_refreshMs -= diff;
        return;
    }
    m_refreshMs = 0;

    auto const refreshed = RefreshCharacters();
    if (!refreshed)
        return;
    m_forceRefresh = false;
    if (!*refreshed)
    {
        m_refreshMs = kRetryMs;
        return;
    }

    bool const waiting = !m_creatingAlliance.empty() || !m_creatingHorde.empty();
    if (waiting)
        m_refreshMs = kCreateGraceMs;              // read the characters table back, never issue the same creation twice
    else if (needAlliance() || needHorde())
        m_refreshMs = 0;                           // a row landed and the faction is still short: create on the next tick
    else
        m_refreshMs = std::max<std::uint32_t>(10, sPlayerbotAIConfig.ahBotSellerRepairIntervalSeconds) * 1000;
}

bool Seller::Ready() const
{
    return ai::IsReadyForSellers(m_accountId != 0, m_alliance.size(), m_horde.size());
}

bool Seller::IsSeller(ObjectGuid const& guid) const
{
    return !guid.IsEmpty() && m_guids.count(std::uint32_t(guid.GetCounter())) != 0;
}

std::vector<std::uint32_t> Seller::Guids() const
{
    std::vector<std::uint32_t> out;
    out.reserve(m_alliance.size() + m_horde.size());
    out.insert(out.end(), m_alliance.begin(), m_alliance.end());
    out.insert(out.end(), m_horde.begin(), m_horde.end());
    return out;
}

ObjectGuid Seller::PickGuid(std::uint32_t houseId) const
{
    std::vector<std::uint32_t> const* pool = nullptr;
    switch (FactionOfHouse(houseId))
    {
        case HouseFaction::Alliance: pool = &m_alliance; break;
        case HouseFaction::Horde:    pool = &m_horde; break;
        default:
        {
            std::uint32_t const total = std::uint32_t(m_alliance.size() + m_horde.size());
            if (total == 0)
                return ObjectGuid::Empty;
            std::uint32_t const pick = urand(0, total - 1);
            std::uint32_t const low = pick < m_alliance.size() ? m_alliance[pick] : m_horde[pick - std::uint32_t(m_alliance.size())];
            return ObjectGuid::Create<HighGuid::Player>(low);
        }
    }
    if (!pool || pool->empty())
        return ObjectGuid::Empty;
    return ObjectGuid::Create<HighGuid::Player>((*pool)[urand(0, std::uint32_t(pool->size() - 1))]);
}

std::unordered_set<std::uint32_t> Seller::TakeRetired()
{
    std::unordered_set<std::uint32_t> out;
    out.swap(m_retired);
    return out;
}

std::string Seller::Status() const
{
    if (!ai::IsValidSellerAccountName(sPlayerbotAIConfig.ahBotAccountName, sPlayerbotAIConfig.randomBotAccountPrefix))
        return Trinity::StringFormat("account '{}' invalid (empty, over 16 characters, or matches RandomBotAccountPrefix)",
            sPlayerbotAIConfig.ahBotAccountName);

    std::string text = Trinity::StringFormat("account '{}' (#{}) {}",
        m_accountName.empty() ? ai::NormalizeAccountNameUpper(sPlayerbotAIConfig.ahBotAccountName) : m_accountName,
        m_accountId, Ready() ? "ready" : "not ready");
    text += Trinity::StringFormat(", alliance={} horde={}", m_alliance.size(), m_horde.size());
    if (!m_creatingAlliance.empty() || !m_creatingHorde.empty())
        text += Trinity::StringFormat(", creating={}+{}", m_creatingAlliance.size(), m_creatingHorde.size());
    if (!m_registry)
        text += ", registry=missing";
    return text;
}

} // namespace ahbot
} // namespace tbhost

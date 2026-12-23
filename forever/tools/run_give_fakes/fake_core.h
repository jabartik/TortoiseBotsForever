// The world the run's give ledger runs in, in memory: bags, a character database that only changes when something is
// written to it, and a crash that keeps the database and drops the memory. The test compiles the real host files
// (TbRunGiveItems.cpp, TbRunPotions.cpp) against it: every core, host and engine header they include is a stub that
// includes this file (run_give_world.py writes the stubs).
#pragma once

#include "ai/playerbot/DungeonPlanPolicy.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <future>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using int32 = std::int32_t;

enum class HighGuid { Player, Item };

struct ObjectGuid
{
    uint32 low = 0;
    int high = 0;
    static ObjectGuid const Empty;
    template <HighGuid H> static ObjectGuid Create(uint32 counter) { ObjectGuid g; g.low = counter; g.high = int(H) + 1; return g; }
    uint32 GetCounter() const { return low; }
    bool IsEmpty() const { return !low; }
    bool operator==(ObjectGuid const& o) const { return low == o.low && high == o.high; }
    bool operator!=(ObjectGuid const& o) const { return !(*this == o); }
    bool operator<(ObjectGuid const& o) const { return std::pair(high, low) < std::pair(o.high, o.low); }
};
inline ObjectGuid const ObjectGuid::Empty{};

enum : uint8 { INVENTORY_SLOT_BAG_START = 19, INVENTORY_SLOT_BAG_END = 23, INVENTORY_SLOT_ITEM_START = 23, INVENTORY_SLOT_BAG_0 = 255 };
enum : uint8 { NULL_BAG = 0, NULL_SLOT = 255 };
enum InventoryResult { EQUIP_ERR_OK = 0, EQUIP_ERR_BAG_FULL = 1 };
enum class ItemContext { NONE };
enum Powers { POWER_MANA = 0 };
enum { SKILL_LOCKPICKING = 633 };
enum GOState { GO_STATE_ACTIVE = 0, GO_STATE_READY = 1 };
using GuidSet = std::set<ObjectGuid>;

// ---------------------------------------------------------------------------------------------------- the database
struct DbItem
{
    uint32 owner = 0;
    uint32 entry = 0;
    uint32 count = 1;
    uint8 bag = INVENTORY_SLOT_BAG_0;
    uint8 slot = 0;
    bool inBags = true;                  // has a character_inventory row
    bool inMail = false;                 // has a mail_items row
};

struct LedgerRow
{
    uint32 bot = 0;
    uint32 item = 0;
    uint32 count = 0;
    uint64 stamp = 0;                    // 0 = an earlier start's
};

struct FakeDb
{
    std::map<uint32, DbItem> items;      // item_instance with its inventory and mail rows, by item guid
    std::map<uint32, LedgerRow> ledger;  // ai_run_given_item, by item guid
    std::map<std::string, std::set<std::string>> columns{
        { "ai_run_given_item", { "item_guid", "guid", "item", "count", "left_count", "stamp" } },
        { "tortoise_bots_ahbot_buyout", { "auction_id", "house_id", "kind", "seller_guid", "buyer_guid", "bidder_guid",
            "refund", "total", "buyout_price", "deposit", "item_entry", "item_count", "pet_species", "item_context",
            "bonus_ids", "item_guids", "stamp", "paid" } },
    };
    std::map<uint32, uint32> auctions;                    // auctionhouse: id -> owner
    std::set<std::pair<uint32, uint32>> auctionItems;     // auction_items: (auction id, item guid)
    std::set<std::string> mail;                           // the payout mails, by subject
    std::map<uint64, std::map<std::string, std::string>> journal;   // tortoise_bots_ahbot_buyout, column -> text
};
inline FakeDb gDb;

inline std::string gFail;               // a statement holding this text is not answered
inline int gFailTimes = -1;             // how many times (-1: always)
inline int gCommitsLeft = -1;           // after this many commits the server is dead: nothing more is written
inline int gQueries = 0;                // row reads (schema probes not counted)
inline bool gAlterRefused = false;      // the database user may not alter tables

struct Field
{
    uint64 value = 0;
    std::string text;
    uint32 GetUInt32() const { return uint32(value); }
    uint64 GetUInt64() const { return value; }
    uint8 GetUInt8() const { return uint8(value); }
    std::string GetString() const { return text; }
};

struct ResultSet
{
    std::vector<std::vector<Field>> rows;
    std::size_t at = 0;
    Field* Fetch() { return rows[at].data(); }
    bool NextRow() { return ++at < rows.size(); }
};
using QueryResult = std::shared_ptr<ResultSet>;

inline QueryResult OneRow(std::vector<uint64> const& values)
{
    auto result = std::make_shared<ResultSet>();
    result->rows.emplace_back();
    for (uint64 value : values)
        result->rows[0].push_back(Field{ value });
    return result;
}

inline std::vector<std::string> SqlList(std::string const& text)
{
    std::vector<std::string> out;
    std::string word;
    for (char c : text + ",")
        if (c == ',')
        {
            out.push_back(word);
            word.clear();
        }
        else if (c != ' ' && c != '`')
            word += c;
    return out;
}

inline uint64 LedgerColumn(uint32 guid, LedgerRow const& row, std::string const& name)
{
    if (name == "item_guid") return guid;
    if (name == "guid") return row.bot;
    if (name == "item") return row.item;
    if (name == "count" || name == "left_count") return row.count;
    if (name == "stamp") return row.stamp;
    std::fprintf(stderr, "unknown ledger column: %s\n", name.c_str());
    std::exit(3);
}

// `col` = N and `col` <> N joined with AND.
inline bool LedgerMatches(uint32 guid, LedgerRow const& row, std::string const& where)
{
    std::regex const part(R"(`(\w+)` (=|<>) (\d+))");
    for (std::sregex_iterator it(where.begin(), where.end(), part), end; it != end; ++it)
        if ((LedgerColumn(guid, row, (*it)[1]) == std::stoull((*it)[3])) != ((*it)[2] == "="))
            return false;
    return true;
}

inline bool gStatementFailed = false;   // a statement the database refused: its transaction is rolled back

// A VALUES list: commas separate, quotes hold text.
inline std::vector<std::string> SqlValues(std::string const& text)
{
    std::vector<std::string> out(1);
    bool quoted = false;
    for (char c : text)
        if (c == '\'')
            quoted = !quoted;
        else if (c == ',' && !quoted)
            out.emplace_back();
        else if (c != ' ' || quoted)
            out.back() += c;
    return out;
}

using JournalRow = std::map<std::string, std::string>;

inline bool JournalMatches(JournalRow const& row, std::string const& where)
{
    std::regex const part(R"(`(\w+)` (=|<>) (\d+))");
    for (std::sregex_iterator it(where.begin(), where.end(), part), end; it != end; ++it)
    {
        auto const column = row.find((*it)[1]);
        uint64 const value = column == row.end() ? 0 : std::stoull(column->second);
        if ((value == std::stoull((*it)[3])) != ((*it)[2] == "="))
            return false;
    }
    return true;
}

// The statements the real TbCharStore.h sends, or an empty optional for any other.
inline std::optional<QueryResult> RunStoreSql(std::string const& sql)
{
    std::smatch m;
    if (std::regex_match(sql, m, std::regex(R"(SELECT COUNT\(\*\) FROM information_schema\.COLUMNS WHERE TABLE_SCHEMA = DATABASE\(\) AND TABLE_NAME = '(\w+)'( AND COLUMN_NAME IN \((.*)\))?)")))
    {
        std::set<std::string> const& there = gDb.columns[m[1]];
        if (!m[2].matched)
            return QueryResult(OneRow({ there.size() }));
        uint64 found = 0;
        for (std::string const& name : SqlValues(m[3]))
            found += there.count(name);
        return QueryResult(OneRow({ found }));
    }
    if (std::regex_match(sql, m, std::regex(R"(ALTER TABLE `(\w+)` ADD COLUMN `(\w+)` .*)")))
    {
        if (!gAlterRefused)
            gDb.columns[m[1]].insert(m[2]);
        return QueryResult();
    }
    if (std::regex_match(sql, m, std::regex(R"(INSERT INTO `tortoise_bots_ahbot_buyout` \(([^)]*)\) VALUES \((.*)\) ON DUPLICATE KEY UPDATE `auction_id` = `auction_id`)")))
    {
        std::vector<std::string> const names = SqlList(m[1]), values = SqlValues(m[2]);
        JournalRow row;
        for (std::size_t i = 0; i < names.size(); ++i)
            row[names[i]] = values[i];
        gDb.journal.try_emplace(std::stoull(row["auction_id"]), row);
        return QueryResult();
    }
    if (std::regex_match(sql, m, std::regex(R"(SELECT (.*) FROM `tortoise_bots_ahbot_buyout`( WHERE (.*?))?( ORDER BY `auction_id`)?)")))
    {
        std::string const columns = m[1], where = m[3];
        auto result = std::make_shared<ResultSet>();
        std::vector<JournalRow const*> rows;
        for (auto const& [id, row] : gDb.journal)
            if (JournalMatches(row, where))
                rows.push_back(&row);
        if (columns == "COUNT(*)")
            return QueryResult(OneRow({ rows.size() }));
        if (columns == "COUNT(*), COALESCE(MAX(`seller_guid`), 0)")
            return QueryResult(OneRow({ rows.size(), rows.empty() ? 0 : std::stoull(rows[0]->at("seller_guid")) }));
        for (JournalRow const* row : rows)
        {
            result->rows.emplace_back();
            for (std::string const& name : SqlList(columns))
            {
                auto const value = row->find(name);
                Field field;
                field.text = value == row->end() ? "" : value->second;
                if (name != "bonus_ids" && name != "item_guids")
                    field.value = field.text.empty() ? 0 : std::stoull(field.text);
                result->rows.back().push_back(field);
            }
        }
        return QueryResult(result->rows.empty() ? nullptr : result);
    }
    if (std::regex_match(sql, m, std::regex(R"(DELETE FROM `tortoise_bots_ahbot_buyout` WHERE (.*))")))
    {
        std::erase_if(gDb.journal, [&](auto const& entry) { return JournalMatches(entry.second, m[1]); });
        return QueryResult();
    }
    if (std::regex_match(sql, m, std::regex(R"(UPDATE `tortoise_bots_ahbot_buyout` SET `paid` = `paid` \| (\d+) WHERE `auction_id` = (\d+))")))
    {
        auto const row = gDb.journal.find(std::stoull(m[2]));
        if (row != gDb.journal.end())
            row->second["paid"] = std::to_string((row->second["paid"].empty() ? 0 : std::stoull(row->second["paid"])) | std::stoull(m[1]));
        return QueryResult();
    }
    if (std::regex_match(sql, m, std::regex(R"(SELECT COUNT\(\*\) FROM `tortoise_bots_ahbot_buyout` WHERE `auction_id` = (\d+) AND \(`paid` & (\d+)\) = \d+)")))
    {
        auto const row = gDb.journal.find(std::stoull(m[1]));
        uint64 const bits = std::stoull(m[2]);
        bool const there = row != gDb.journal.end() && !row->second["paid"].empty() && (std::stoull(row->second["paid"]) & bits) == bits;
        return QueryResult(OneRow({ there ? 1u : 0u }));
    }
    if (std::regex_match(sql, m, std::regex(R"(UPDATE `tortoise_bots_ahbot_buyout` SET `stamp` = (\d+) WHERE (.*))")))
    {
        for (auto& [id, row] : gDb.journal)
            if (JournalMatches(row, m[2]))
                row["stamp"] = m[1];
        return QueryResult();
    }
    if (std::regex_match(sql, m, std::regex(R"(DELETE FROM `auctionhouse` WHERE `id` = (\d+))")))
    {
        gDb.auctions.erase(uint32(std::stoul(m[1])));
        return QueryResult();
    }
    return std::nullopt;
}

// Whether the database leaves this one unanswered.
inline bool Unanswered(std::string const& text)
{
    if (gFail.empty() || text.find(gFail) == std::string::npos || !gFailTimes)
        return false;
    if (gFailTimes > 0)
        --gFailTimes;
    return true;
}

inline QueryResult RunSql(std::string const& sql)
{
    std::smatch m;
    if (Unanswered(sql))
        return nullptr;
    if (std::optional<QueryResult> const store = RunStoreSql(sql))
        return *store;
    // The core aborts the server on a statement naming a column its table lacks.
    if (sql.find("`ai_run_given_item`") != std::string::npos)
        for (char const* column : { "stamp", "left_count" })
            if (sql.find(std::string("`") + column + "`") != std::string::npos && !gDb.columns["ai_run_given_item"].count(column))
            {
                std::printf("FAIL the server aborts: no column %s in: %s\n", column, sql.c_str());
                std::exit(3);
            }
    if (std::regex_match(sql, m, std::regex(R"((INSERT|REPLACE) INTO `ai_run_given_item` \(([^)]*)\) VALUES \(([^)]*)\))")))
    {
        std::vector<std::string> const names = SqlList(m[2]), values = SqlList(m[3]);
        std::map<std::string, uint64> row;
        for (std::size_t i = 0; i < names.size(); ++i)
            row[names[i]] = std::stoull(values[i]);
        uint32 const guid = uint32(row["item_guid"]);
        if (m[1] == "INSERT" && gDb.ledger.count(guid))
        {
            gStatementFailed = true;    // the primary key is taken
            return nullptr;
        }
        gDb.ledger[guid] = LedgerRow{ uint32(row["guid"]), uint32(row["item"]),
            uint32(row.count("left_count") ? row["left_count"] : row["count"]), row["stamp"] };
        return nullptr;
    }
    if (std::regex_match(sql, m, std::regex(R"(DELETE FROM `ai_run_given_item` WHERE (.*))")))
    {
        std::erase_if(gDb.ledger, [&](auto const& entry) { return LedgerMatches(entry.first, entry.second, m[1]); });
        return nullptr;
    }
    if (std::regex_match(sql, m, std::regex(R"(UPDATE `ai_run_given_item` SET `(\w+)` = (\d+) WHERE (.*))")))
    {
        for (auto& [guid, row] : gDb.ledger)
            if (LedgerMatches(guid, row, m[3]))
                row.count = uint32(std::stoul(m[2]));
        return nullptr;
    }
    if (std::regex_match(sql, m, std::regex(R"(SELECT (.*) FROM `ai_run_given_item`( WHERE (.*))?)")))
    {
        std::string const columns = m[1], where = m[3];
        auto result = std::make_shared<ResultSet>();
        uint64 matching = 0;
        for (auto const& [guid, row] : gDb.ledger)
            if (LedgerMatches(guid, row, where))
            {
                ++matching;
                if (columns == "COUNT(*)")
                    continue;
                result->rows.emplace_back();
                for (std::string const& name : SqlList(columns))
                    result->rows.back().push_back(Field{ LedgerColumn(guid, row, name) });
            }
        if (columns == "COUNT(*)")
            return OneRow({ matching });
        return result->rows.empty() ? nullptr : result;
    }
    if (std::regex_match(sql, m, std::regex(R"(SELECT COUNT\(\*\), COALESCE\(MAX\(`itemEntry`\), 0\), COALESCE\(MAX\(`owner_guid`\), 0\)(, COALESCE\(MAX\(`count`\), 0\))? FROM `item_instance` WHERE `guid` = (\d+))")))
    {
        auto const it = gDb.items.find(uint32(std::stoul(m[2])));
        if (it == gDb.items.end())
            return OneRow({ 0, 0, 0, 0 });
        return OneRow({ 1, it->second.entry, it->second.owner, it->second.count });
    }
    if (std::regex_match(sql, m, std::regex(R"(UPDATE `item_instance` SET `count` = `count` - (\d+) WHERE `guid` = (\d+))")))
    {
        auto const it = gDb.items.find(uint32(std::stoul(m[2])));
        if (it != gDb.items.end())
            it->second.count -= uint32(std::stoul(m[1]));
        return nullptr;
    }
    if (std::regex_match(sql, m, std::regex(
            R"(SELECT 1 FROM `item_instance` WHERE `guid` = (\d+) AND `itemEntry` = (\d+) AND `owner_guid` = (\d+))")))
    {
        auto const it = gDb.items.find(uint32(std::stoul(m[1])));
        if (it == gDb.items.end() || it->second.entry != std::stoul(m[2]) || it->second.owner != std::stoul(m[3]))
            return nullptr;
        return OneRow({ 1 });
    }
    // A sale's item that nothing holds; only the clauses the statement carries are judged.
    if (std::regex_search(sql, m, std::regex(
            R"(^SELECT COUNT\(\*\) FROM `item_instance` i WHERE i\.`guid` = (\d+) AND i\.`itemEntry` = (\d+) AND i\.`owner_guid` = (\d+))")))
    {
        uint32 const guid = uint32(std::stoul(m[1]));
        auto const it = gDb.items.find(guid);
        bool orphan = it != gDb.items.end() && it->second.entry == std::stoul(m[2]) && it->second.owner == std::stoul(m[3]);
        if (orphan && sql.find("`auction_items`") != std::string::npos)
            for (auto const& [auction, item] : gDb.auctionItems)
                orphan = orphan && !(item == guid && gDb.auctions.count(auction));
        if (orphan && sql.find("`mail_items`") != std::string::npos)
            orphan = !it->second.inMail;
        if (orphan && sql.find("`character_inventory`") != std::string::npos)
            orphan = !it->second.inBags;
        return OneRow({ orphan ? 1u : 0u });
    }
    // Whether an auction is a sale's own: (rows of the seller's under the id, its items, those of the sale).
    if (std::regex_match(sql, m, std::regex(
            R"(SELECT \(SELECT COUNT\(\*\) FROM `auctionhouse` WHERE `id` = (\d+) AND `owner` = (\d+)\), \(SELECT COUNT\(\*\) FROM `auction_items` WHERE `auctionId` = \d+\), \((.*)\))")))
    {
        uint32 const id = uint32(std::stoul(m[1]));
        std::string const theirs = m[3];
        std::smatch t;
        std::set<uint32> named;
        uint32 entry = 0;
        if (std::regex_search(theirs, t, std::regex(R"(`itemGuid` IN \(([0-9,]+)\))")))
            for (std::string const& guid : SqlList(t[1]))
                named.insert(uint32(std::stoul(guid)));
        else if (std::regex_search(theirs, t, std::regex(R"(i\.`itemEntry` = (\d+))")))
            entry = uint32(std::stoul(t[1]));
        uint64 held = 0, matching = 0;
        for (auto const& [auction, item] : gDb.auctionItems)
            if (auction == id)
            {
                ++held;
                matching += entry ? gDb.items.count(item) && gDb.items[item].entry == entry : named.count(item);
            }
        return OneRow({ gDb.auctions.count(id) && gDb.auctions[id] == std::stoul(m[2]) ? 1u : 0u, held, matching });
    }
    std::fprintf(stderr, "unknown statement: %s\n", sql.c_str());
    std::exit(3);
}

struct Transaction
{
    std::vector<std::function<void()>> ops;
    void Append(char const* sql) { ops.push_back([text = std::string(sql)] { RunSql(text); }); }
};
using CharacterDatabaseTransaction = std::shared_ptr<Transaction>;

struct TransactionCallback
{
    std::future<bool> m_future;
};

struct FakeCharacterDatabase
{
    CharacterDatabaseTransaction BeginTransaction() { return std::make_shared<Transaction>(); }
    void CommitTransaction(CharacterDatabaseTransaction const& trans)
    {
        if (!gCommitsLeft)
            return;
        if (gCommitsLeft > 0)
            --gCommitsLeft;
        FakeDb const before = gDb;
        gStatementFailed = false;
        for (auto const& op : trans->ops)
            op();
        if (gStatementFailed)
            gDb = before;
    }
    void DirectCommitTransaction(CharacterDatabaseTransaction const& trans) { CommitTransaction(trans); }
    TransactionCallback AsyncCommitTransaction(CharacterDatabaseTransaction const& trans)
    {
        CommitTransaction(trans);
        std::promise<bool> done;
        done.set_value(true);
        return TransactionCallback{ done.get_future() };
    }
    QueryResult Query(char const* sql)
    {
        if (std::string(sql).find("information_schema") == std::string::npos)
            ++gQueries;
        return RunSql(sql);
    }
    void DirectExecute(char const* sql) { if (gCommitsLeft) RunSql(sql); }
    void Execute(char const* sql) { DirectExecute(sql); }
};
inline FakeCharacterDatabase CharacterDatabase;

#include "host/TbCharStore.h"      // the real one: its statements run against the fake database above

// ---------------------------------------------------------------------------------------------------- items and players
class Player;

enum { ITEM_SPELLTRIGGER_ON_USE = 0 };
inline constexpr uint32 kUseSpell = 1;

struct ItemEffectEntry
{
    int32 TriggerType = ITEM_SPELLTRIGGER_ON_USE;
    int32 Charges = -1;
    int32 SpellID = int32(kUseSpell);
};
inline constexpr uint32 kKeyEntry = 5397;       // used without being used up

class Item
{
public:
    ObjectGuid guid;
    uint32 entry = 0;
    uint32 count = 1;
    bool bound = false;
    uint8 bag = INVENTORY_SLOT_BAG_0;
    uint8 slot = 0;

    ObjectGuid GetGUID() const { return guid; }
    uint32 GetEntry() const { return entry; }
    uint32 GetCount() const { return count; }
    void SetBinding(bool value) { bound = value; }
    std::vector<ItemEffectEntry const*> GetEffects() const
    {
        static ItemEffectEntry const spent{};
        static ItemEffectEntry const kept{ ITEM_SPELLTRIGGER_ON_USE, 0, int32(kUseSpell) };
        return { entry == kKeyEntry ? &kept : &spent };
    }
    int32 GetSpellCharges(ItemEffectEntry const* effect) const { return effect->Charges; }
    void FSetState(int) {}
    void SaveToDB(CharacterDatabaseTransaction const& trans)    // only ever called for a removed item here
    {
        DeleteFromDB(trans, guid.GetCounter());
    }
    uint8 GetBagSlot() const { return bag; }
    uint8 GetSlot() const { return slot; }

    static uint32& NextGuid() { static uint32 next = 1000; return next; }
    static Item* CreateItem(uint32 entry, uint32 count, ItemContext, Player*)
    {
        Item* item = new Item;      // the test process is short lived: nothing is freed
        item->guid = ObjectGuid::Create<HighGuid::Item>(NextGuid()++);
        item->entry = entry;
        item->count = count;
        return item;
    }
    static void DeleteFromDB(CharacterDatabaseTransaction const& trans, uint32 guidLow)
    {
        trans->ops.push_back([guidLow] { gDb.items.erase(guidLow); });
    }
    static void DeleteFromInventoryDB(CharacterDatabaseTransaction const&, uint32) {}
};

struct ItemTemplate
{
    uint32 maxStack = 20;
    uint32 GetMaxStackSize() const { return maxStack; }
};

struct FakeObjectMgr
{
    ItemTemplate potion;
    ItemTemplate const* GetItemTemplate(uint32 id) { return id ? &potion : nullptr; }
};
inline FakeObjectMgr gObjectMgr;
inline FakeObjectMgr* const sObjectMgr = &gObjectMgr;

struct ItemPosCount
{
    uint16 pos = 0;
    uint32 count = 0;
};
using ItemPosCountVec = std::vector<ItemPosCount>;

struct Bag
{
    uint32 GetBagSize() const { return 0; }
    Item* GetItemByPos(uint8) const { return nullptr; }
};

struct GameObject
{
    bool IsInWorld() const { return true; }
    GOState GetGoState() const { return GO_STATE_READY; }
    float GetPositionX() const { return 0.0f; }
    float GetPositionY() const { return 0.0f; }
    float GetPositionZ() const { return 0.0f; }
};

class Group
{
public:
    struct MemberSlot
    {
        ObjectGuid guid;
        std::string name;
    };
    std::vector<MemberSlot> slots;
    std::vector<MemberSlot> const& GetMemberSlots() const { return slots; }
    bool IsMember(ObjectGuid guid) const
    {
        for (MemberSlot const& s : slots)
            if (s.guid == guid)
                return true;
        return false;
    }
};

class Player
{
public:
    ObjectGuid guid;
    std::string name;
    bool connected = true;
    bool inWorld = true;
    bool teleporting = false;
    uint8 level = 60;
    uint32 mana = 1000;
    bool tank = false;
    uint8 backpack = 16;
    Group* group = nullptr;
    std::map<uint8, Item*> slots;        // the backpack
    std::set<uint32> removed;            // destroyed since the last save

    ObjectGuid GetGUID() const { return guid; }
    std::string const& GetName() const { return name; }
    bool IsInWorld() const { return connected && inWorld; }
    bool IsBeingTeleported() const { return teleporting; }
    bool FindMap() const { return IsInWorld(); }
    Group* GetGroup() const { return group; }
    uint8 GetLevel() const { return level; }
    uint32 GetMaxPower(Powers) const { return mana; }
    uint32 GetSkillValue(int) const { return 0; }
    uint8 GetInventorySlotCount() const { return backpack; }
    float GetDistance(GameObject*) const { return 0.0f; }
    void GetGameObjectListWithEntryInGrid(std::list<GameObject*>&, uint32, float) const {}
    Bag* GetBagByPos(uint8) const { return nullptr; }

    Item* GetItemByPos(uint8 bag, uint8 slot) const
    {
        if (bag != INVENTORY_SLOT_BAG_0)
            return nullptr;
        auto const it = slots.find(slot);
        return it == slots.end() ? nullptr : it->second;
    }
    Item* GetItemByGuid(ObjectGuid id) const
    {
        for (auto const& [slot, item] : slots)
            if (item->guid == id)
                return item;
        return nullptr;
    }
    uint32 GetItemCount(uint32 entry, bool /*bank*/ = false) const
    {
        uint32 n = 0;
        for (auto const& [slot, item] : slots)
            if (item->entry == entry)
                n += item->count;
        return n;
    }
    bool HasItemCount(uint32 entry, uint32 count, bool bank) const { return GetItemCount(entry, bank) >= count; }
    uint32 FreeSlots() const { return uint32(backpack) - uint32(slots.size()); }

    InventoryResult CanStoreNewItem(uint8 bag, uint8 slot, ItemPosCountVec& dest, uint32 entry, uint32 count) const
    {
        uint32 const stack = gObjectMgr.potion.maxStack;
        if (bag == NULL_BAG && slot == NULL_SLOT)
        {
            for (auto const& [at, item] : slots)
                if (item->entry == entry && item->count + count <= stack)
                {
                    dest.push_back({ uint16((INVENTORY_SLOT_BAG_0 << 8) | at), count });
                    return EQUIP_ERR_OK;
                }
            for (uint8 at = INVENTORY_SLOT_ITEM_START; at < INVENTORY_SLOT_ITEM_START + backpack; ++at)
                if (!slots.count(at))
                {
                    dest.push_back({ uint16((INVENTORY_SLOT_BAG_0 << 8) | at), count });
                    return EQUIP_ERR_OK;
                }
            return EQUIP_ERR_BAG_FULL;
        }
        Item* there = GetItemByPos(bag, slot);
        if (bag != INVENTORY_SLOT_BAG_0 || (there && (there->entry != entry || there->count + count > stack)))
            return EQUIP_ERR_BAG_FULL;
        dest.push_back({ uint16((bag << 8) | slot), count });
        return EQUIP_ERR_OK;
    }
    Item* StoreItem(ItemPosCountVec const& dest, Item* item, bool)
    {
        uint8 const at = uint8(dest.front().pos & 0xFF);
        if (Item* there = GetItemByPos(INVENTORY_SLOT_BAG_0, at))
        {
            there->count += item->count;
            return there;
        }
        item->bag = INVENTORY_SLOT_BAG_0;
        item->slot = at;
        slots[at] = item;
        return item;
    }
    void DestroyItem(uint8, uint8 slot, bool)
    {
        if (Item* item = GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
        {
            removed.insert(item->guid.GetCounter());
            slots.erase(slot);
        }
    }
    void DestroyItemCount(Item* item, uint32& count, bool update)
    {
        if (item->count <= count)
        {
            count -= item->count;
            DestroyItem(item->bag, item->slot, update);
            return;
        }
        item->count -= count;
        count = 0;
    }
    // What the core writes for the inventory as it stands now, applied when the transaction is committed.
    void SaveInventoryAndGoldToDB(CharacterDatabaseTransaction const& trans)
    {
        std::map<uint32, DbItem> now;
        for (auto const& [at, item] : slots)
            now[item->guid.GetCounter()] = DbItem{ guid.GetCounter(), item->entry, item->count, item->bag, item->slot };
        trans->ops.push_back([now, gone = removed] {
            for (uint32 id : gone)
                gDb.items.erase(id);
            for (auto const& [id, row] : now)
                gDb.items[id] = row;
        });
        removed.clear();
    }

    // The bot's own periodic save, and the reload after a crash or a login.
    void Save()
    {
        CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
        SaveInventoryAndGoldToDB(trans);
        CharacterDatabase.CommitTransaction(trans);
    }
    void Load()
    {
        slots.clear();
        removed.clear();
        for (auto const& [id, row] : gDb.items)
            if (row.owner == guid.GetCounter())
            {
                Item* item = new Item;
                item->guid = ObjectGuid::Create<HighGuid::Item>(id);
                item->entry = row.entry;
                item->count = row.count;
                item->bag = row.bag;
                item->slot = row.slot;
                slots[row.slot] = item;
            }
    }

    // What the game does to the bags: a potion drunk from one stack, loot that joins a stack of its kind.
    void Drink(uint32 itemGuid, uint32 n = 1)
    {
        if (Item* item = GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(itemGuid)))
            DestroyItemCount(item, n, true);
    }
    void Loot(uint32 entry, uint32 n)
    {
        ItemPosCountVec dest;
        if (CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, entry, n) == EQUIP_ERR_OK)
            StoreItem(dest, Item::CreateItem(entry, n, ItemContext::NONE, this), true);
    }
};

inline std::map<uint32, Player*>& Players()
{
    static std::map<uint32, Player*> players;
    return players;
}

namespace ObjectAccessor
{
inline Player* FindConnectedPlayer(ObjectGuid guid)
{
    auto const it = Players().find(guid.GetCounter());
    return it != Players().end() && it->second->connected ? it->second : nullptr;
}
inline Player* FindPlayer(ObjectGuid guid)
{
    Player* player = FindConnectedPlayer(guid);
    return player && player->inWorld ? player : nullptr;
}
}

struct FakeLog
{
    template <typename... A> void outString(char const* format, A const&...) { std::printf("  log: %s\n", format); }
};
inline FakeLog sLog;

// ---------------------------------------------------------------------------------------------------- module side
struct FakeConfig
{
    bool dungeonRunGiveItems = true;
    bool dungeonRunBotKeysForPlayers = false;
};
inline FakeConfig sPlayerbotAIConfig;

struct PlayerbotAI
{
    static bool IsTank(Player* player, bool /*inGroup*/ = true) { return player->tank; }
};

namespace ai
{
inline uint32 FreePlainBagSlots(Player* bot) { return bot->FreeSlots(); }
}

namespace TortoiseBots
{
inline uint8 BackpackSlotEnd(Player const* player) { return uint8(INVENTORY_SLOT_ITEM_START + player->GetInventorySlotCount()); }

class BotMgr
{
public:
    std::set<uint32> bots, owned;
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    bool IsBot(ObjectGuid guid) const { return bots.count(guid.GetCounter()) != 0; }
    bool IsOwnedBot(ObjectGuid guid) const { return owned.count(guid.GetCounter()) != 0; }
};

class HireLifecycle
{
public:
    std::set<uint32> hired;
    static HireLifecycle& Instance() { static HireLifecycle life; return life; }
    bool IsHired(ObjectGuid guid) const { return hired.count(guid.GetCounter()) != 0; }
};

namespace DungeonRun
{
enum class State { Running, Paused, Done };
struct Run
{
    State state = State::Running;
    ai::DungeonPlan const* plan = nullptr;
    std::size_t step = 0;
    std::string note;
};
struct Facts
{
    bool botKeysForPlayers = false;
    bool doorNeedRead = false;
    int doorNeedState = 0;
    float doorNeedX = 0.0f, doorNeedY = 0.0f, doorNeedZ = 0.0f;
};
inline constexpr float kDoorNearYd = 30.0f;
inline ai::PlanLegNeed const* LegDoorNeed(Run const&) { return nullptr; }
}

namespace run
{
struct RunRec
{
    struct Binding
    {
        ObjectGuid master;
        bool commanded = true;
    };
    struct GivenItem
    {
        uint32 item = 0;
        uint32 itemGuid = 0;
        uint32 left = 0;
        uint32 held = 0;
    };
    ObjectGuid leader;
    std::string leaderName = "lead";
    std::map<ObjectGuid, Binding> bound;
    DungeonRun::Run run;
    uint32 endedMs = 0;
    bool stopped = false;
    bool releasePending = false;
    bool giveRun = false;
    std::map<ObjectGuid, std::vector<GivenItem>> given;
    std::set<ObjectGuid> bagsFullLogged;
    std::map<ObjectGuid, std::vector<GivenItem>> potions;
    std::set<ObjectGuid> potionsRefusedLogged;
};

inline std::vector<RunRec*>& Records()
{
    static std::vector<RunRec*> records;
    return records;
}
inline std::vector<RunRec*> All() { return Records(); }
inline bool Ended(RunRec const& rec) { return rec.endedMs != 0; }
}
}

#include "runtime/RunItemNeedPolicy.h"

namespace TortoiseBots
{
namespace RunItemNeed
{
inline std::vector<uint32> LegNeedItems(DungeonRun::Run const&) { return {}; }
inline void FillLegNeedFacts(DungeonRun::Run const&, std::vector<Member> const&, DungeonRun::Facts&) {}
}
}

// ---------------------------------------------------------------------------------------------------- the checks
inline int gFailed = 0;
#define EXPECT(cond, what) do { \
    if (!(cond)) { \
        ++gFailed; \
        std::printf("FAIL %s: %s (%s)\n", __func__, what, #cond); \
    } \
} while (0)

// A character in the world: id is its guid counter.
inline Player* AddPlayer(uint32 id, bool bot = true)
{
    Player* player = new Player;
    player->guid = ObjectGuid::Create<HighGuid::Player>(id);
    player->name = "p" + std::to_string(id);
    Players()[id] = player;
    if (bot)
        TortoiseBots::BotMgr::Instance().bots.insert(id);
    return player;
}

inline void ResetWorld()
{
    gDb = FakeDb();
    gFail.clear();
    gCommitsLeft = -1;
    gQueries = 0;
    TbCharStore::ProcessStamp() = 1000;     // this server start
    TbCharStore::ForgetColumnCounts();
    gAlterRefused = false;
    gFailTimes = -1;
    Players().clear();
    TortoiseBots::BotMgr::Instance().bots.clear();
    TortoiseBots::BotMgr::Instance().owned.clear();
    TortoiseBots::HireLifecycle::Instance().hired.clear();
    TortoiseBots::run::Records().clear();
}

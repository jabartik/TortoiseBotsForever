// The core's side of settling an older version's unfinished purchases (TbHostAhBotOld.h, TBF #1385). World thread, once,
// from WorldScript::OnStartup: the auction houses and the character cache are loaded and nobody can log in yet.
#include "host/TbCoreGlue.h"
#include "host/TbHostAhBot.h"

#include "host/TbCharStore.h"
#include "host/TbHostAhBotOld.h"

#include "AuctionHouseMgr.h"
#include "CharacterCache.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "Mail.h"
#include "ObjectGuid.h"
#include "QueryResult.h"
#include "World.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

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

struct OldRow : old::Row
{
    std::string table;
};

struct CoreOld
{
    using Trans = CharacterDatabaseTransaction;

    std::optional<old::Facts> Look(OldRow const& row)
    {
        QueryResult const result = TbCharStore::Query(old::EvidenceSql(row));
        if (!result)
            return std::nullopt;
        Field* fields = result->Fetch();
        old::Facts facts;
        facts.listed = fields[0].GetUInt64() != 0;
        facts.listedBidder = fields[1].IsNull() ? 0 : fields[1].GetUInt64();
        facts.seller.mailed = fields[2].GetUInt64() != 0;
        facts.seller.maybeMailed = fields[3].GetUInt64() != 0;
        facts.bidder.mailed = fields[4].GetUInt64() != 0;
        facts.bidder.maybeMailed = fields[5].GetUInt64() != 0;
        facts.seller.exists = !fields[6].IsNull() && Known(row.seller);
        facts.seller.lastSeen = fields[6].IsNull() ? 0 : fields[6].GetInt64();
        facts.bidder.exists = !fields[7].IsNull() && Known(row.bidder);
        facts.bidder.lastSeen = fields[7].IsNull() ? 0 : fields[7].GetInt64();
        return facts;
    }

    static bool Known(std::uint64_t guid)
    {
        return guid != 0 && sCharacterCache->HasCharacterCacheEntry(ObjectGuid::Create<HighGuid::Player>(guid));
    }

    static std::uint64_t Proceeds(old::Row const& row, std::uint64_t& cut)
    {
        cut = sAuctionMgr->GetAuctionsById(row.houseId)->CalculateAuctionHouseCut(row.total);
        return row.total + row.deposit - cut;
    }

    static std::string Subject(old::Row const& row, AuctionMailType type)
    {
        return AuctionHouseMgr::BuildAuctionMailSubject(row.itemEntry, type, row.auctionId, row.itemCount,
            row.petSpecies, static_cast<ItemContext>(row.context), row.bonusIds);
    }

    Trans Begin() { return CharacterDatabase.BeginTransaction(); }

    // The mail the purchase itself would have written, with the core's own subject and body.
    void MailSeller(Trans& trans, OldRow const& row)
    {
        std::uint64_t cut = 0;
        std::uint64_t const money = Proceeds(row, cut);
        MailDraft(Subject(row, AuctionMailType::Sold), AuctionHouseMgr::BuildAuctionSoldMailBody(
                ObjectGuid::Create<HighGuid::Player>(row.buyer), row.total, row.buyoutPrice, row.deposit, cut))
            .AddMoney(money)
            .SendMailTo(trans, MailReceiver(nullptr, row.seller),
                MailSender(sAuctionMgr->GetAuctionsById(row.houseId)), MAIL_CHECK_MASK_COPIED | MAIL_CHECK_MASK_AUCTION,
                sWorld->getIntConfig(CONFIG_MAIL_DELIVERY_DELAY));
    }

    void MailRefund(Trans& trans, OldRow const& row)
    {
        MailDraft(Subject(row, AuctionMailType::Outbid), "")
            .AddMoney(row.refund)
            .SendMailTo(trans, MailReceiver(nullptr, row.bidder),
                MailSender(sAuctionMgr->GetAuctionsById(row.houseId)), MAIL_CHECK_MASK_COPIED | MAIL_CHECK_MASK_AUCTION,
                sWorld->getIntConfig(CONFIG_MAIL_DELIVERY_DELAY));
    }

    void AppendMark(Trans& trans, OldRow const& row, old::Mark mark)
    {
        trans->Append(old::MarkSql(row.table, row.auctionId, mark).c_str());
    }

    // Waited for: this is startup, and the next row is judged by what this one wrote.
    bool Commit(Trans& trans)
    {
        TransactionCallback commit = CharacterDatabase.AsyncCommitTransaction(trans);
        return commit.m_future.get();
    }

    void Report(OldRow const& row, old::Verdict const& verdict, bool committed)
    {
        std::uint64_t cut = 0;
        std::uint64_t const proceeds = row.bid ? 0 : Proceeds(row, cut);
        auto const say = [](old::Debt debt)
        {
            switch (debt)
            {
                case old::Debt::Pay: return "mailed";
                case old::Debt::NoCharacter: return "no such character";
                case old::Debt::Unproven: return "NOT mailed, he may have had it already";
                default: return "nothing owed";
            }
        };
        std::string const line = Trinity::StringFormat(
            "TortoiseBots: unfinished AhBot purchase of an older version, auction {}: seller {} ({} copper): {}; "
            "outbid bidder {} ({} copper): {}{}",
            row.auctionId, row.seller, proceeds, say(verdict.seller), row.bidder, row.refund, say(verdict.refund),
            verdict.odd ? "; the listing is still there although a mail of this purchase was sent" : "");
        if (!committed)
            TC_LOG_ERROR("tortoisebots", "{} - the database did not confirm it, asked again at the next start", line);
        else if (verdict.mark() == old::Mark::GameMaster)
            TC_LOG_ERROR("tortoisebots", "{} - left for a game master: table {}, auction_id {}, tb_settled = 3. One side "
                "may already have been paid: check both characters' mail before settling by hand", line, row.table,
                row.auctionId);
        else
            TC_LOG_INFO("tortoisebots", "{} - settled", line);
    }
};

// The table is the journal of an older version and has the two columns this needs: `kind` (a journal from before bids
// has none) and the mark.
bool Ready(std::string const& table)
{
    bool answered = false;
    if (!TbCharStore::HasColumns(table, {}, &answered))
    {
        if (!answered)
            TC_LOG_ERROR("tortoisebots", "TortoiseBots: the database did not say whether {} exists; its unfinished "
                "purchases are looked at again at the next start", table);
        return false;
    }
    if (TbCharStore::HasColumns(table, { "auction_id", "house_id", "seller_guid", "buyer_guid", "bidder_guid", "refund",
            "total", "buyout_price", "deposit", "item_entry", "item_count", "pet_species", "item_context", "bonus_ids",
            "created_at" }))
    {
        if (!TbCharStore::HasColumns(table, { "kind" }))
            TbCharStore::Execute("ALTER TABLE `" + table + "` ADD COLUMN `kind` tinyint unsigned NOT NULL DEFAULT 0");
        if (!TbCharStore::HasColumns(table, { "tb_settled" }))
            TbCharStore::Execute("ALTER TABLE `" + table +
                "` ADD COLUMN `tb_settled` tinyint unsigned NOT NULL DEFAULT 0");
        if (TbCharStore::HasColumns(table, { "kind", "tb_settled" }))
            return true;
    }
    TC_LOG_ERROR("tortoisebots", "TortoiseBots: the unfinished purchases in {} cannot be settled: its columns are not "
        "the journal's and could not be added (ALTER TABLE)", table);
    return false;
}

std::vector<OldRow> Load(std::string const& table)
{
    std::vector<OldRow> rows;
    // No row and no answer look alike here; either way the next start asks again.
    QueryResult const result = TbCharStore::Query(old::LoadSql(table));
    if (!result)
        return rows;
    do
    {
        Field* fields = result->Fetch();
        OldRow row;
        row.table = table;
        row.auctionId = static_cast<std::uint32_t>(fields[0].GetUInt64());
        row.houseId = fields[1].GetUInt32();
        row.bid = fields[2].GetUInt8() == 1;
        row.seller = fields[3].GetUInt64();
        row.buyer = fields[4].GetUInt64();
        row.bidder = fields[5].GetUInt64();
        row.refund = fields[6].GetUInt64();
        row.total = fields[7].GetUInt64();
        row.buyoutPrice = fields[8].GetUInt64();
        row.deposit = fields[9].GetUInt64();
        row.itemEntry = fields[10].GetUInt32();
        row.itemCount = fields[11].GetUInt32();
        row.petSpecies = fields[12].GetUInt32();
        row.context = fields[13].GetUInt8();
        row.bonusIds = old::BonusIds(fields[14].GetString());
        row.writtenAt = fields[15].GetInt64();
        row.now = fields[16].GetInt64();
        row.mailDelay = sWorld->getIntConfig(CONFIG_MAIL_DELIVERY_DELAY);
        rows.push_back(std::move(row));
    } while (result->NextRow());
    return rows;
}

} // namespace

void SettleOldPurchases()
{
#if !defined(TB_CORE_WHOLE_TRANSACTIONS)
    // A core that can split a transaction could keep the mark and drop the mail; the rows wait for a newer one.
    return;
#endif
    CoreOld core;
    old::Tally tally;
    for (char const* table : old::kTables)
        if (Ready(table))
            old::Settle(core, Load(table), tally);
    if (tally.paid + tally.nothing + tally.gameMaster + tally.failed != 0)
        TC_LOG_INFO("tortoisebots", "TortoiseBots: unfinished AhBot purchases of an older version: {} paid by mail, {} "
            "owed nothing, {} left for a game master, {} not settled yet",
            tally.paid, tally.nothing, tally.gameMaster, tally.failed);
}

} // namespace ahbot
} // namespace tbhost

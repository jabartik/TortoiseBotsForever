#pragma once

// Purchases an older version had not finished (TBF #1385). Releases up to 0.4.1 journaled every purchase of the offline
// buyer in `tortoise_bots_ahbot_buyout` and repaired it from the database; this version keeps no journal, so a row an
// update leaves behind is settled ONCE, at server start, before anyone can log in.
//
// A row can owe the seller the sale's gold or an outbid bidder his money. In doubt nothing is mailed:
// - a missing mail counts only while the row is younger than MailDeliveryDelay (nobody can have taken the purchase's
//   own mail yet) and its receiver has not been online since the row was written; otherwise the row is left for a game
//   master;
// - the mails and the row's mark are ONE transaction, and the pinned core runs a transaction whole or not at all. A stop
//   in the middle leaves the row open and nothing mailed; a marked row is never read again.
// The rows stay; `tb_settled` says what became of each.
//
// No core includes: forever/tools/test_ahbot_old_buyouts.cpp runs this code against a fake database, and its statements
// against MySQL.

#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace tbhost
{
namespace ahbot
{
namespace old
{

// The journal under the name the 2026_12_23_21 migration gives it, and under its own on a server that did not run it.
inline constexpr char const* kTables[] = { "tortoise_bots_ahbot_buyout_old", "tortoise_bots_ahbot_buyout" };

// `tb_settled`.
enum class Mark : std::uint8_t { Open = 0, Paid = 1, NothingOwed = 2, GameMaster = 3 };

// One journal row. `bid`: the purchase was a bid, which owes the seller nothing (the core pays him when it ends).
struct Row
{
    std::uint32_t auctionId = 0;
    std::uint32_t houseId = 0;
    bool bid = false;
    std::uint64_t seller = 0;
    std::uint64_t buyer = 0;
    std::uint64_t bidder = 0;       // the outbid bidder
    std::uint64_t refund = 0;
    std::uint64_t total = 0;
    std::uint64_t buyoutPrice = 0;
    std::uint64_t deposit = 0;
    std::uint32_t itemEntry = 0;
    std::uint32_t itemCount = 0;
    std::uint32_t petSpecies = 0;
    std::uint8_t context = 0;
    std::vector<std::int32_t> bonusIds;
    std::int64_t writtenAt = 0;     // Unix seconds
    std::int64_t now = 0;
    std::int64_t mailDelay = 0;     // MailDeliveryDelay, seconds: what the purchase's own mails waited
};

// What the database says about someone a row may owe.
struct Party
{
    bool exists = false;            // a character that is older than the row
    bool mailed = false;            // an auction mail of this sale is in his box
    bool maybeMailed = false;       // a mail that may be it: a commodity mail of the item, or an emptied outbid mail
    std::int64_t lastSeen = 0;      // characters.logout_time
};

struct Facts
{
    bool listed = false;            // the seller's listing is still there
    std::uint64_t listedBidder = 0;
    Party seller;
    Party bidder;
};

enum class Debt : std::uint8_t { None, Pay, NoCharacter, Unproven };

struct Verdict
{
    Debt seller = Debt::None;       // total + deposit - cut
    Debt refund = Debt::None;
    bool odd = false;               // the listing is still there although a mail of its purchase is, too

    bool Pays() const { return seller == Debt::Pay || refund == Debt::Pay; }

    Mark mark() const
    {
        if (odd || seller == Debt::Unproven || refund == Debt::Unproven)
            return Mark::GameMaster;
        return Pays() ? Mark::Paid : Mark::NothingOwed;
    }
};

inline Debt Owed(Row const& row, Party const& party)
{
    if (party.mailed)
        return Debt::None;
    if (!party.exists)
        return Debt::NoCharacter;
    // A clock set back leaves the row's age unknown.
    if (party.maybeMailed || party.lastSeen >= row.writtenAt || row.now < row.writtenAt ||
        row.now - row.writtenAt >= row.mailDelay)
        return Debt::Unproven;
    return Debt::Pay;
}

inline Verdict Judge(Row const& row, Facts const& facts)
{
    Verdict verdict;
    if (!row.bid)
    {
        // A listing that is still there was not sold: the seller is owed nothing.
        if (facts.listed)
            verdict.odd = facts.seller.mailed;
        else
            verdict.seller = Owed(row, facts.seller);
    }
    if (row.bidder == 0 || row.refund == 0)
        return verdict;
    if (facts.listed && facts.listedBidder == row.bidder)
    {
        // He still holds the listing, so nothing is owed; with a refund of it in his box somebody has to look.
        verdict.odd = verdict.odd || facts.bidder.mailed || facts.bidder.maybeMailed;
        return verdict;
    }
    verdict.refund = Owed(row, facts.bidder);
    // A third bidder on it: the core's own outbid mail does not wait, so a missing one proves nothing.
    if (verdict.refund == Debt::Pay && facts.listed && facts.listedBidder != row.buyer)
        verdict.refund = Debt::Unproven;
    return verdict;
}

// Comma-separated numbers, without throwing: a row edited by hand must not take the server down.
inline std::vector<std::int32_t> BonusIds(std::string const& text)
{
    std::vector<std::int32_t> ids;
    char const* at = text.c_str();
    while (*at)
    {
        char* end = nullptr;
        long const id = std::strtol(at, &end, 10);
        if (end == at)
            break;
        ids.push_back(static_cast<std::int32_t>(id));
        at = *end == ',' ? end + 1 : end;
    }
    return ids;
}

// The open rows. `table` is one of kTables, with the `kind` and `tb_settled` columns there.
inline std::string LoadSql(std::string const& table)
{
    return "SELECT `auction_id`, `house_id`, `kind`, `seller_guid`, `buyer_guid`, `bidder_guid`, `refund`, `total`, "
        "`buyout_price`, `deposit`, `item_entry`, `item_count`, `pet_species`, `item_context`, `bonus_ids`, "
        "CAST(UNIX_TIMESTAMP(`created_at`) AS SIGNED), CAST(UNIX_TIMESTAMP() AS SIGNED) FROM `" + table +
        "` WHERE `tb_settled` = 0 ORDER BY `auction_id`";
}

// One row of: listed, listed bidder (NULL), seller's mails of this sale, seller's commodity mails of this item, bidder's
// mails of this sale, bidder's emptied outbid mails of it, seller's logout_time (NULL: no such character), bidder's.
// Core tables. An auction mail's subject is "item:0:type:auction:...", with auction 0 for a commodity.
inline std::string EvidenceSql(Row const& row)
{
    std::string const listing = " FROM `auctionhouse` WHERE `id` = " + std::to_string(row.auctionId) +
        " AND `owner` = " + std::to_string(row.seller) + ")";
    auto const mails = [&row](std::uint64_t receiver, std::uint32_t auctionId)
    {
        return "(SELECT COUNT(*) FROM `mail` WHERE `receiver` = " + std::to_string(receiver) +
            " AND `messageType` = 2 AND SUBSTRING_INDEX(`subject`, ':', 1) = '" + std::to_string(row.itemEntry) +
            "' AND SUBSTRING_INDEX(SUBSTRING_INDEX(`subject`, ':', 4), ':', -1) = '" + std::to_string(auctionId) + "'";
    };
    auto const seen = [&row](std::uint64_t guid)
    {
        return "(SELECT `logout_time` FROM `characters` WHERE `guid` = " + std::to_string(guid) +
            " AND `createTime` <= " + std::to_string(row.writtenAt) + ")";
    };
    // An outbid mail (type 0) of an earlier round of the same auction has another amount and is not this refund; one
    // with no money left may be.
    std::string const type = "SUBSTRING_INDEX(SUBSTRING_INDEX(`subject`, ':', 3), ':', -1)";
    return "SELECT (SELECT COUNT(*)" + listing + ", (SELECT `bidder`" + listing + ", " +
        mails(row.seller, row.auctionId) + "), " + mails(row.seller, 0) + "), " +
        mails(row.bidder, row.auctionId) + " AND (" + type + " <> '0' OR `money` = " + std::to_string(row.refund) +
        ")), " + mails(row.bidder, row.auctionId) + " AND " + type + " = '0' AND `money` = 0), " + seen(row.seller) +
        ", " + seen(row.bidder);
}

inline std::string MarkSql(std::string const& table, std::uint32_t auctionId, Mark mark)
{
    return "UPDATE `" + table + "` SET `tb_settled` = " + std::to_string(static_cast<unsigned>(mark)) +
        " WHERE `auction_id` = " + std::to_string(auctionId) + " AND `tb_settled` = 0";
}

struct Tally
{
    std::uint32_t paid = 0;
    std::uint32_t nothing = 0;
    std::uint32_t gameMaster = 0;
    std::uint32_t failed = 0;       // left open: asked again at the next start
};

// Env: the type Trans; Look(row) -> optional<Facts> (nothing: the database did not answer), Begin(),
// MailSeller(trans, row), MailRefund(trans, row), AppendMark(trans, row, mark), Commit(trans) -> bool,
// Report(row, verdict, committed).
template <class Env, class RowType>
void Settle(Env& env, std::vector<RowType> const& rows, Tally& tally)
{
    for (RowType const& row : rows)
    {
        std::optional<Facts> const facts = env.Look(row);
        if (!facts)
        {
            ++tally.failed;
            continue;
        }
        Verdict const verdict = Judge(row, *facts);
        typename Env::Trans trans = env.Begin();
        if (verdict.seller == Debt::Pay)
            env.MailSeller(trans, row);
        if (verdict.refund == Debt::Pay)
            env.MailRefund(trans, row);
        env.AppendMark(trans, row, verdict.mark());
        bool const committed = env.Commit(trans);
        env.Report(row, verdict, committed);
        if (!committed)
            ++tally.failed;
        else if (verdict.mark() == Mark::GameMaster)
            ++tally.gameMaster;
        else if (verdict.mark() == Mark::Paid)
            ++tally.paid;
        else
            ++tally.nothing;
    }
}

} // namespace old
} // namespace ahbot
} // namespace tbhost

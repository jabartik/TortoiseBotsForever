// The characters-database side of the module's schema guard: the commander binding store
// (host/cmd/TbCmdBindingStore.cpp), the pool tables (host/pool/), the guild-order and hire stores, the VALUES-only
// ai_playerbot_db_store persistence (slice/SliceDbStore.cpp) and the auction-house buyer's buyout journal.
// TbSqlNames.h is the world-database side; ForeverCore aborts the world on a statement naming a missing table or
// column on ANY pool (MySQLConnection.cpp: ER_NO_SUCH_TABLE / ER_BAD_FIELD_ERROR), so these stores check their
// statements here.
//
// The probe answers two ways: the yes/no of a store whose columns are all there, or how many of a set are (a store created by
// an older migration must be told apart from one never created).
#pragma once

#include "DatabaseEnv.h"

#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace TbCharStore
{
// What a journal row settles. A buyout removes the listing and owes the seller's sold mail plus the outbid
// bidder's refund; a bid leaves the listing and owes only the outbid bidder's refund (the seller is paid by the
// core when the auction ends). The kind is what a recovery pass branches on.
enum class JournalKind : std::uint8_t
{
    Buyout = 0,
    Bid = 1
};

// One settled listing, written to the journal before its settlement transaction: every field a payout mail needs,
// so a mail a split or a restart lost can be rebuilt exactly. For a bid, `total` is the new bid, and
// `bidderGuid`/`refund` are the outbid bidder and their money. `RefundDue` is false when there is no outbid bidder
// (or its money is zero), and the settlement must not wait for a refund mail.
struct BuyoutRecord
{
    std::uint32_t auctionId = 0;
    std::uint32_t houseId = 0;
    JournalKind kind = JournalKind::Buyout;
    std::uint64_t sellerGuid = 0;
    std::uint64_t buyerGuid = 0;
    std::uint64_t bidderGuid = 0;
    std::uint64_t refund = 0;
    std::uint64_t total = 0;
    std::uint64_t buyoutPrice = 0;
    std::uint64_t deposit = 0;
    std::uint32_t itemEntry = 0;
    std::uint32_t itemCount = 0;
    std::uint32_t petSpecies = 0;
    std::uint8_t context = 0;
    std::vector<std::int32_t> bonusIds;
    std::vector<std::uint64_t> itemGuids;
    std::uint64_t stamp = 0;    // as loaded: the start that wrote the row, or kOpenRow / kHeldRow
    std::uint8_t paid = 0;      // the payouts proven so far (kPaidSeller, kPaidBidder)

    bool RefundDue() const { return bidderGuid != 0 && refund > 0; }
};

// One read of a settlement's evidence: whether the auction row is still there and whether each payout's mail row
// is. The mails are the proof a payout is durable - the transaction's answer and the delete are not, because a
// split can commit the delete alone.
struct BuyoutEvidence
{
    bool auctionListed = false;
    bool soldMail = false;
    bool refundMail = false;
};

// What one bid's evidence read says about the auctionhouse row and the refund mail.
struct BidEvidence
{
    bool auctionListed = false;
    std::uint64_t rowBidder = 0;
    std::uint64_t rowAmount = 0;
    bool refundMail = false;
};

// Complete answers of ColumnCount, by table and column set: every column asked for is there (or, for an empty set, the
// table is). The module only ever creates tables and adds columns, never drops or renames them, so such an answer stays
// true for the run. Anything short of complete is asked again each time, so a table or column a migration adds later
// is seen at once. Before this cache every pool query paid one uncached information_schema probe (#1208).
struct ColumnCountCache
{
    std::mutex lock;
    std::unordered_map<std::string, uint64> complete;
};

inline ColumnCountCache& ColumnCounts()
{
    static ColumnCountCache cache;
    return cache;
}

// The complete answers belong to the one database the module runs against: they never change while it runs. The fake
// databases in the check programs replace the database and change a table's shape between scenarios, so they clear
// this cache with the database. Never called by the module.
inline void ForgetColumnCounts()
{
    std::lock_guard<std::mutex> guard(ColumnCounts().lock);
    ColumnCounts().complete.clear();
}

inline uint64 ColumnCount(std::string const& table, std::set<std::string> const& columns, bool* answered = nullptr)
{
    if (answered)
        *answered = false;
    std::string key = table;
    for (std::string const& column : columns)
        key += '\0' + column;
    {
        std::lock_guard<std::mutex> guard(ColumnCounts().lock);
        auto const hit = ColumnCounts().complete.find(key);
        if (hit != ColumnCounts().complete.end())
        {
            if (answered)
                *answered = true;
            return hit->second;
        }
    }
    std::string sql = "SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = '" + table + "'";
    if (!columns.empty())
    {
        sql += " AND COLUMN_NAME IN (";
        bool first = true;
        for (std::string const& column : columns)
        {
            sql += (first ? "'" : ", '") + column + "'";
            first = false;
        }
        sql += ")";
    }
    QueryResult count = CharacterDatabase.Query(sql.c_str());
    if (!count)
        return 0;
    if (answered)
        *answered = true;
    uint64 const found = count->Fetch()[0].GetUInt64();
    if (columns.empty() ? found > 0 : found == columns.size())
    {
        std::lock_guard<std::mutex> guard(ColumnCounts().lock);
        ColumnCounts().complete.emplace(std::move(key), found);
    }
    return found;
}

// How many of the columns the table really has (0: no such table here). A store that must tell "never created" from
// "created by an older migration, one column short" asks this instead of the yes/no below: the second shape is a store
// every statement would abort on, and the operator has to know the migration has not run.
// `answered` tells a "no columns" the database reported apart from a probe that never got an answer: a write that cannot
// ask information_schema must not be read as "the table is gone".
inline bool HasColumns(std::string const& table, std::set<std::string> const& columns, bool* answered = nullptr)
{
    uint64 const found = ColumnCount(table, columns, answered);
    return columns.empty() ? found > 0 : found == columns.size();
}

// The store has already parsed the SQL (single table, this store's own literal) and checked the columns: this is the statement itself.
inline QueryResult Query(std::string const& sql)
{
    return CharacterDatabase.Query(sql.c_str());
}

// One synchronous statement: a queued one could land after another, and the store reads its effect back at once.
inline void Execute(std::string const& sql)
{
    CharacterDatabase.DirectExecute(sql.c_str());
}

inline void ExecuteAsync(std::string const& sql)
{
    CharacterDatabase.Execute(sql.c_str());
}

// A read through the async queue: queued after every statement queued before it (with one database worker, in order).
inline QueryCallback QueryAsync(std::string const& sql)
{
    return CharacterDatabase.AsyncQuery(sql.c_str());
}

// The settlement journal (TBF #358): one row per listing the buyer settled, written before any money moves. A
// committed transaction can lose its head at a lost connection (the core retries a statement on a new autocommit
// connection), and a restart loses the in-memory settlement; with the row, the deletion, the seller's sold mail,
// the bid update and the outbid bidder's refund are checked from the database and the missing payout is sent
// again. `auction_id` is the primary key, so a repeat of the insert is a no-op. The module creates the table itself
// (like the seller registry).
inline constexpr char const* kBuyoutTable = "tortoise_bots_ahbot_buyout";

// This server start's stamp, written into the rows of the journal and of the run's give ledger (set once at world
// startup, before anything writes one). The running code works this start's rows only.
inline std::uint64_t& ProcessStamp()
{
    static std::uint64_t stamp = 0;
    return stamp;
}

// Journal rows an earlier startup could not finish. Open: its payout may still be sent, nothing is deleted for it.
// Held: it could not be read, and it is never paid automatically.
inline constexpr std::uint64_t kOpenRow = 1;
inline constexpr std::uint64_t kHeldRow = 2;
// The payouts a row records as proven, so no later read or start makes them again.
inline constexpr std::uint8_t kPaidSeller = 1;
inline constexpr std::uint8_t kPaidBidder = 2;

inline bool HasBuyoutJournal(bool* answered = nullptr)
{
    return HasColumns(kBuyoutTable, { "auction_id", "house_id", "kind", "seller_guid", "buyer_guid", "bidder_guid",
        "refund", "total", "buyout_price", "deposit", "item_entry", "item_count", "pet_species", "item_context",
        "bonus_ids", "item_guids", "stamp", "paid" }, answered);
}

// A journal table from before bids: rows are buyouts, and the column the bid settlement reads is added in place.
inline bool HasBuyoutJournalKind()
{
    return HasColumns(kBuyoutTable, { "kind" });
}

inline void AddBuyoutJournalKind()
{
    Execute("ALTER TABLE `tortoise_bots_ahbot_buyout` ADD COLUMN `kind` tinyint unsigned NOT NULL DEFAULT 0 AFTER `auction_id`");
}

// A journal table from before the stamp: its rows are all an earlier start's, which 0 says.
inline bool HasBuyoutJournalStamp()
{
    return HasColumns(kBuyoutTable, { "stamp" });
}

inline void AddBuyoutJournalStamp()
{
    Execute("ALTER TABLE `tortoise_bots_ahbot_buyout` ADD COLUMN `stamp` bigint unsigned NOT NULL DEFAULT 0");
}

inline bool HasBuyoutJournalPaid()
{
    return HasColumns(kBuyoutTable, { "paid" });
}

inline void AddBuyoutJournalPaid()
{
    Execute("ALTER TABLE `tortoise_bots_ahbot_buyout` ADD COLUMN `paid` tinyint unsigned NOT NULL DEFAULT 0");
}

inline void CreateBuyoutJournal()
{
    Execute("CREATE TABLE IF NOT EXISTS `tortoise_bots_ahbot_buyout` ("
        "`auction_id` bigint unsigned NOT NULL,"
        "`house_id` int unsigned NOT NULL,"
        "`kind` tinyint unsigned NOT NULL DEFAULT 0,"
        "`seller_guid` bigint unsigned NOT NULL,"
        "`buyer_guid` bigint unsigned NOT NULL,"
        "`bidder_guid` bigint unsigned NOT NULL DEFAULT 0,"
        "`refund` bigint unsigned NOT NULL DEFAULT 0,"
        "`total` bigint unsigned NOT NULL,"
        "`buyout_price` bigint unsigned NOT NULL,"
        "`deposit` bigint unsigned NOT NULL,"
        "`item_entry` int unsigned NOT NULL,"
        "`item_count` int unsigned NOT NULL,"
        "`pet_species` int unsigned NOT NULL DEFAULT 0,"
        "`item_context` tinyint unsigned NOT NULL DEFAULT 0,"
        "`bonus_ids` varchar(255) NOT NULL DEFAULT '',"
        "`item_guids` text NOT NULL,"
        "`created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "`stamp` bigint unsigned NOT NULL DEFAULT 0,"
        "`paid` tinyint unsigned NOT NULL DEFAULT 0,"
        "PRIMARY KEY (`auction_id`)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");
}

inline std::string Joiner(std::vector<std::string> const& values)
{
    std::string out;
    for (std::string const& value : values)
    {
        if (!out.empty())
            out += ',';
        out += value;
    }
    return out;
}

// Comma-separated numbers, parsed without throwing: a row edited by hand must not take the world thread down.
inline std::vector<std::uint64_t> SplitGuids(std::string const& text)
{
    std::vector<std::uint64_t> out;
    std::string token;
    auto flush = [&out, &token]()
    {
        if (!token.empty())
            out.push_back(std::strtoull(token.c_str(), nullptr, 10));
        token.clear();
    };
    for (char c : text)
    {
        if (c == ',')
            flush();
        else
            token += c;
    }
    flush();
    return out;
}

inline std::vector<std::int32_t> SplitBonusIds(std::string const& text)
{
    std::vector<std::int32_t> out;
    std::string token;
    auto flush = [&out, &token]()
    {
        if (!token.empty())
            out.push_back(std::int32_t(std::strtol(token.c_str(), nullptr, 10)));
        token.clear();
    };
    for (char c : text)
    {
        if (c == ',')
            flush();
        else
            token += c;
    }
    flush();
    return out;
}

inline std::string GuidListSql(std::vector<std::uint64_t> const& guids)
{
    std::vector<std::string> values;
    values.reserve(guids.size());
    for (std::uint64_t guid : guids)
        values.push_back(std::to_string(guid));
    return Joiner(values);
}

inline std::string BonusListSql(std::vector<std::int32_t> const& ids)
{
    std::vector<std::string> values;
    values.reserve(ids.size());
    for (std::int32_t id : ids)
        values.push_back(std::to_string(id));
    return Joiner(values);
}

// The auctionhouse row and bidder-history row a committed bid leaves, appended to the caller's transaction. The
// core's own place-bid handler writes the same columns (CHAR_UPD_AUCTION_BID, auction_bidders), so a restart
// rebuilds the posting's bidder; INSERT IGNORE makes a repeated attempt harmless (a split can commit the pair while
// the update rolls back). Raw statements keep this header usable from the store tests' fakes, which carry no
// prepared-statement surface.
inline void AppendBidRow(CharacterDatabaseTransaction trans, BuyoutRecord const& record, std::uint8_t serverFlags)
{
    trans->Append(("UPDATE `auctionhouse` SET `bidder` = " + std::to_string(record.buyerGuid) +
        ", `bidAmount` = " + std::to_string(record.total) +
        ", `serverFlags` = " + std::to_string(static_cast<std::uint32_t>(serverFlags)) +
        " WHERE `id` = " + std::to_string(record.auctionId)).c_str());
    trans->Append(("INSERT IGNORE INTO `auction_bidders` (`auctionId`, `playerGuid`) VALUES (" +
        std::to_string(record.auctionId) + ", " + std::to_string(record.buyerGuid) + ")").c_str());
}

// Another start's rows under this auction number (auction numbers are used again); nothing when unanswered.
inline std::optional<std::uint64_t> OlderBuyouts(std::uint32_t auctionId)
{
    QueryResult result = Query("SELECT COUNT(*) FROM `tortoise_bots_ahbot_buyout` WHERE `auction_id` = " +
        std::to_string(auctionId) + " AND `stamp` <> " + std::to_string(ProcessStamp()));
    if (!result)
        return std::nullopt;
    return result->Fetch()[0].GetUInt64();
}

// Is this start's journal row there? The journal write is the settlement's durable memory, so the buyer checks it landed
// before it moves any money; a lost connection can answer a statement it did in fact commit, and a repeat is a
// no-op, so a read-back is the honest answer.
inline std::optional<bool> BuyoutJournaled(std::uint32_t auctionId)
{
    QueryResult result = Query("SELECT COUNT(*) FROM `tortoise_bots_ahbot_buyout` WHERE `auction_id` = " +
        std::to_string(auctionId) + " AND `stamp` = " + std::to_string(ProcessStamp()));
    if (!result)
        return std::nullopt;
    return result->Fetch()[0].GetUInt64() != 0;
}

// The journal write that must land before the settlement transaction: the row is the settlement's durable memory.
// True only when the database answered and the row is there.
inline bool RecordBuyout(BuyoutRecord const& record)
{
    Execute("INSERT INTO `tortoise_bots_ahbot_buyout` (`auction_id`, `house_id`, `kind`, `seller_guid`, `buyer_guid`, "
        "`bidder_guid`, `refund`, `total`, `buyout_price`, `deposit`, `item_entry`, `item_count`, `pet_species`, "
        "`item_context`, `bonus_ids`, `item_guids`, `stamp`) VALUES (" +
        std::to_string(record.auctionId) + ", " + std::to_string(record.houseId) + ", " +
        std::to_string(static_cast<std::uint32_t>(record.kind)) + ", " +
        std::to_string(record.sellerGuid) + ", " + std::to_string(record.buyerGuid) + ", " +
        std::to_string(record.bidderGuid) + ", " + std::to_string(record.refund) + ", " +
        std::to_string(record.total) + ", " + std::to_string(record.buyoutPrice) + ", " +
        std::to_string(record.deposit) + ", " + std::to_string(record.itemEntry) + ", " +
        std::to_string(record.itemCount) + ", " + std::to_string(record.petSpecies) + ", " +
        std::to_string(static_cast<std::uint32_t>(record.context)) + ", '" + BonusListSql(record.bonusIds) + "', '" +
        GuidListSql(record.itemGuids) + "', " + std::to_string(ProcessStamp()) + ") ON DUPLICATE KEY UPDATE `auction_id` = `auction_id`");
    return BuyoutJournaled(record.auctionId).value_or(false);
}

// The journal row goes once the settlement is finished (or put back as if it never happened). This start's row only.
inline bool DropBuyout(std::uint32_t auctionId)
{
    Execute("DELETE FROM `tortoise_bots_ahbot_buyout` WHERE `auction_id` = " + std::to_string(auctionId) +
        " AND `stamp` = " + std::to_string(ProcessStamp()));
    return true;
}

// Records payouts the database showed and reads the record back; false while it has not confirmed them.
inline bool RecordPaid(std::uint32_t auctionId, std::uint8_t paid)
{
    std::string const id = std::to_string(auctionId), bits = std::to_string(static_cast<std::uint32_t>(paid));
    Execute("UPDATE `tortoise_bots_ahbot_buyout` SET `paid` = `paid` | " + bits + " WHERE `auction_id` = " + id);
    QueryResult result = Query("SELECT COUNT(*) FROM `tortoise_bots_ahbot_buyout` WHERE `auction_id` = " + id +
        " AND (`paid` & " + bits + ") = " + bits);
    return result && result->Fetch()[0].GetUInt64() != 0;
}

// The startup's two writes on an earlier start's row: it is finished, or it is marked (kOpenRow, kHeldRow).
inline void DropLeftoverBuyout(std::uint32_t auctionId)
{
    Execute("DELETE FROM `tortoise_bots_ahbot_buyout` WHERE `auction_id` = " + std::to_string(auctionId));
}

inline void MarkBuyout(std::uint32_t auctionId, std::uint64_t mark)
{
    Execute("UPDATE `tortoise_bots_ahbot_buyout` SET `stamp` = " + std::to_string(mark) + " WHERE `auction_id` = " +
        std::to_string(auctionId));
}

// Earlier starts' rows not yet held: that of one auction number, or all of them (0).
inline std::string UnheldOlderRows(std::uint32_t auctionId)
{
    return "`stamp` <> " + std::to_string(ProcessStamp()) + " AND `stamp` <> " + std::to_string(kHeldRow) +
        (auctionId ? " AND `auction_id` = " + std::to_string(auctionId) : std::string());
}

inline void HoldBuyouts(std::uint32_t auctionId)
{
    Execute("UPDATE `tortoise_bots_ahbot_buyout` SET `stamp` = " + std::to_string(kHeldRow) + " WHERE " + UnheldOlderRows(auctionId));
}

// How many of them are not held yet; nothing when unanswered.
inline std::optional<std::uint64_t> UnheldBuyouts(std::uint32_t auctionId)
{
    QueryResult result = Query("SELECT COUNT(*) FROM `tortoise_bots_ahbot_buyout` WHERE " + UnheldOlderRows(auctionId));
    if (!result)
        return std::nullopt;
    return result->Fetch()[0].GetUInt64();
}

// The auction row of a sale that already paid something: a split committed a payout while the delete rolled back.
// Undoing that sale would pay twice, so the row is deleted and the sale finished. Safe to repeat; `auctionhouse`
// is a core table, so no column probe is owed.
inline void DeleteAuctionRow(std::uint32_t auctionId)
{
    Execute("DELETE FROM `auctionhouse` WHERE `id` = " + std::to_string(auctionId));
}

// `nullopt` means the read did not answer; an empty vector means the journal holds no row. The count comes first
// because this pool answers a zero-row SELECT with no result at all, which would otherwise be read as a failure.
// The rows are ordered so the recovery pass can resume where the previous one stopped instead of always reading
// the same first rows.
inline std::optional<std::vector<BuyoutRecord>> LoadBuyouts()
{
    QueryResult const count = Query("SELECT COUNT(*) FROM `tortoise_bots_ahbot_buyout`");
    if (!count)
        return std::nullopt;
    if (count->Fetch()[0].GetUInt64() == 0)
        return std::vector<BuyoutRecord>{};

    QueryResult result = Query("SELECT `auction_id`, `house_id`, `kind`, `seller_guid`, `buyer_guid`, `bidder_guid`, "
        "`refund`, `total`, `buyout_price`, `deposit`, `item_entry`, `item_count`, `pet_species`, `item_context`, "
        "`bonus_ids`, `item_guids`, `stamp`, `paid` FROM `tortoise_bots_ahbot_buyout` ORDER BY `auction_id`");
    if (!result)
        return std::nullopt;
    std::vector<BuyoutRecord> rows;
    do
    {
        Field* fields = result->Fetch();
        BuyoutRecord record;
        record.auctionId = fields[0].GetUInt32();
        record.houseId = fields[1].GetUInt32();
        record.kind = fields[2].GetUInt8() == static_cast<std::uint8_t>(JournalKind::Bid) ? JournalKind::Bid
                                                                                            : JournalKind::Buyout;
        record.sellerGuid = fields[3].GetUInt64();
        record.buyerGuid = fields[4].GetUInt64();
        record.bidderGuid = fields[5].GetUInt64();
        record.refund = fields[6].GetUInt64();
        record.total = fields[7].GetUInt64();
        record.buyoutPrice = fields[8].GetUInt64();
        record.deposit = fields[9].GetUInt64();
        record.itemEntry = fields[10].GetUInt32();
        record.itemCount = fields[11].GetUInt32();
        record.petSpecies = fields[12].GetUInt32();
        record.context = std::uint8_t(fields[13].GetUInt8());
        record.bonusIds = SplitBonusIds(fields[14].GetString());
        record.itemGuids = SplitGuids(fields[15].GetString());
        record.stamp = fields[16].GetUInt64();
        record.paid = fields[17].GetUInt8();
        rows.push_back(std::move(record));
    } while (result->NextRow());
    return rows;
}

// One read for the whole settlement: the auction row and the two payout mails. The subjects are the core's own
// auction-mail subjects (digits and colons only, the auction id inside them), so a match cannot belong to another
// sale. `mail` and `auctionhouse` are core tables, so no column probe is owed.
inline std::optional<BuyoutEvidence> BuyoutEvidenceFor(std::uint32_t auctionId, std::uint64_t sellerGuid,
    std::string const& soldSubject, std::uint64_t bidderGuid, std::string const& refundSubject)
{
    QueryResult result = Query("SELECT "
        "(SELECT COUNT(*) FROM `auctionhouse` WHERE `id` = " + std::to_string(auctionId) + "), "
        "(SELECT COUNT(*) FROM `mail` WHERE `receiver` = " + std::to_string(sellerGuid) + " AND `subject` = '" + soldSubject + "'), "
        "(SELECT COUNT(*) FROM `mail` WHERE `receiver` = " + std::to_string(bidderGuid) + " AND `subject` = '" + refundSubject + "')");
    if (!result)
        return std::nullopt;
    Field* fields = result->Fetch();
    return BuyoutEvidence{ fields[0].GetUInt64() != 0, fields[1].GetUInt64() != 0, fields[2].GetUInt64() != 0 };
}

// One read for a bid settlement: whether the auction row is still there, which bidder and amount it names, and
// whether the outbid bidder's refund mail for THIS round is. The amount is what tells a committed bid from a
// rolled-back one; the mail's gold is part of the match because the same bidder may already hold an outbid mail
// from an earlier round of the same auction, and its subject would look the same. The mail is the proof the
// refund is durable, because a split can commit it while the row update rolls back.
inline std::optional<BidEvidence> BidEvidenceFor(std::uint32_t auctionId, std::uint64_t bidderGuid,
    std::uint64_t refund, std::string const& refundSubject)
{
    QueryResult result = Query("SELECT "
        "(SELECT COUNT(*) FROM `auctionhouse` WHERE `id` = " + std::to_string(auctionId) + "), "
        "COALESCE((SELECT `bidder` FROM `auctionhouse` WHERE `id` = " + std::to_string(auctionId) + "), 0), "
        "COALESCE((SELECT `bidAmount` FROM `auctionhouse` WHERE `id` = " + std::to_string(auctionId) + "), 0), "
        "(SELECT COUNT(*) FROM `mail` WHERE `receiver` = " + std::to_string(bidderGuid) + " AND `money` = " +
        std::to_string(refund) + " AND `subject` = '" + refundSubject + "')");
    if (!result)
        return std::nullopt;
    Field* fields = result->Fetch();
    return BidEvidence{ fields[0].GetUInt64() != 0, fields[1].GetUInt64(), fields[2].GetUInt64(),
        fields[3].GetUInt64() != 0 };
}

// The characters database's size in bytes (data plus indexes), for the pool health panel: one information_schema read over
// every table, no module table named. False = the database did not answer; the caller keeps its last value.
inline bool DatabaseBytes(uint64& bytes)
{
    QueryResult result = CharacterDatabase.Query(
        "SELECT COALESCE(SUM(`data_length` + `index_length`), 0) FROM `information_schema`.`TABLES` WHERE `table_schema` = DATABASE()");
    if (!result)
        return false;
    bytes = result->Fetch()[0].GetUInt64();
    return true;
}

// One synchronous transaction of statements (the ai_playerbot_db_store save: DELETE then INSERTs, which must land together).
// The caller probed the schema first with HasColumns and built every statement from its own literals plus escaped values;
// like the statement above, none is queued, so a read right after sees the write.
inline void Transaction(std::vector<std::string> const& statements)
{
    if (statements.empty())
        return;
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    for (std::string const& sql : statements)
        trans->Append(sql.c_str());
    CharacterDatabase.DirectCommitTransaction(trans);
}
} // namespace TbCharStore

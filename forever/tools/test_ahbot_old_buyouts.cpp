// Standalone test of settling an older version's unfinished purchases (forever/src/host/TbHostAhBotOld.h, TBF #1385):
// the same code the server runs, against a fake characters database that commits a transaction all or nothing.
// Build and run:
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ahbot_old_buyouts.cpp -o /tmp/test_ahbot_old_buyouts && /tmp/test_ahbot_old_buyouts

#include "../src/host/TbHostAhBotOld.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace
{
int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

using namespace tbhost::ahbot::old;

constexpr std::uint64_t kSeller = 10;
constexpr std::uint64_t kBidder = 20;
constexpr std::int64_t kWritten = 1000000;
constexpr std::int64_t kDelay = 3600;       // MailDeliveryDelay
constexpr std::int64_t kNow = kWritten + 600;
constexpr std::uint64_t kCut = 10;

struct Mail
{
    std::uint64_t receiver = 0;
    std::uint64_t money = 0;
};

struct Db
{
    std::map<std::uint32_t, Mark> marks;        // the journal's tb_settled, by auction
    std::vector<Mail> mail;
    std::uint64_t MoneyTo(std::uint64_t receiver) const
    {
        std::uint64_t sum = 0;
        for (Mail const& m : mail)
            if (m.receiver == receiver)
                sum += m.money;
        return sum;
    }
};

struct Env
{
    using Trans = std::vector<std::function<void(Db&)>>;

    Db db;
    std::vector<Row> journal;
    std::map<std::uint32_t, Facts> facts;       // by auction: everything but what the mails below add
    int stopAfter = -1;                         // the process stops after this many statements of a transaction
    bool answerLost = false;                    // committed, and the answer says no
    int reports = 0;

    std::vector<Row> Open() const
    {
        std::vector<Row> rows;
        for (Row const& row : journal)
            if (db.marks.at(row.auctionId) == Mark::Open)
                rows.push_back(row);
        return rows;
    }

    std::optional<Facts> Look(Row const& row) { return facts.at(row.auctionId); }
    Trans Begin() { return {}; }

    void MailSeller(Trans& trans, Row const& row)
    {
        Mail const mail{ row.seller, row.total + row.deposit - kCut };
        trans.push_back([mail](Db& next) { next.mail.push_back(mail); });
    }

    void MailRefund(Trans& trans, Row const& row)
    {
        Mail const mail{ row.bidder, row.refund };
        trans.push_back([mail](Db& next) { next.mail.push_back(mail); });
    }

    void AppendMark(Trans& trans, Row const& row, Mark mark)
    {
        trans.push_back([id = row.auctionId, mark](Db& next) { next.marks[id] = mark; });
    }

    bool Commit(Trans& trans)
    {
        Db next = db;
        int ran = 0;
        for (auto const& statement : trans)
        {
            if (ran++ == stopAfter)
                return false;                   // all or nothing: `next` is dropped
            statement(next);
        }
        db = next;
        return !answerLost;
    }

    void Report(Row const&, Verdict const&, bool) { ++reports; }

    // One server start.
    Tally Start()
    {
        Tally tally;
        Settle(*this, Open(), tally);
        return tally;
    }
};

Row MakeRow(std::uint32_t auctionId = 7)
{
    Row row;
    row.auctionId = auctionId;
    row.houseId = 2;
    row.seller = kSeller;
    row.buyer = 900;
    row.total = 200;
    row.buyoutPrice = 200;
    row.deposit = 5;
    row.itemEntry = 2589;
    row.writtenAt = kWritten;
    row.now = kNow;
    row.mailDelay = kDelay;
    return row;
}

// Sold and gone: the seller never got his mail and has not been online since.
Facts Gone()
{
    Facts facts;
    facts.seller.exists = true;
    facts.seller.lastSeen = kWritten - 100;
    facts.bidder.exists = true;
    facts.bidder.lastSeen = kWritten - 100;
    return facts;
}

Env One(Row const& row, Facts const& facts)
{
    Env env;
    env.journal.push_back(row);
    env.facts[row.auctionId] = facts;
    env.db.marks[row.auctionId] = Mark::Open;
    return env;
}

void OneRow()
{
    Env env = One(MakeRow(), Gone());
    Tally const tally = env.Start();
    CHECK(tally.paid == 1 && tally.failed == 0);
    CHECK(env.db.mail.size() == 1);
    CHECK(env.db.MoneyTo(kSeller) == 195);
    CHECK(env.db.marks[7] == Mark::Paid);
    CHECK(env.reports == 1);
}

void SecondStart()
{
    Env env = One(MakeRow(), Gone());
    env.Start();
    Tally const again = env.Start();
    CHECK(again.paid == 0 && env.db.mail.size() == 1 && env.db.MoneyTo(kSeller) == 195);
}

void CrashBetweenMailAndMark()
{
    Env env = One(MakeRow(), Gone());
    env.stopAfter = 1;                          // the mail statement ran, the mark did not
    Tally const stopped = env.Start();
    CHECK(stopped.failed == 1 && stopped.paid == 0);
    CHECK(env.db.mail.empty() && env.db.marks[7] == Mark::Open);
    env.stopAfter = -1;
    CHECK(env.Start().paid == 1);
    env.Start();
    CHECK(env.db.mail.size() == 1 && env.db.MoneyTo(kSeller) == 195);
}

void CommittedButNotAnswered()
{
    Env env = One(MakeRow(), Gone());
    env.answerLost = true;
    CHECK(env.Start().failed == 1);
    env.answerLost = false;
    env.Start();
    CHECK(env.db.mail.size() == 1 && env.db.marks[7] == Mark::Paid);
}

void UnknownCharacter()
{
    Row row = MakeRow();
    row.bidder = kBidder;
    row.refund = 70;
    Facts facts = Gone();
    facts.seller = Party{};                     // deleted
    Env env = One(row, facts);
    env.Start();
    CHECK(env.db.MoneyTo(kSeller) == 0);
    CHECK(env.db.MoneyTo(kBidder) == 70 && env.db.marks[7] == Mark::Paid);

    facts.bidder = Party{};
    Env both = One(row, facts);
    CHECK(both.Start().nothing == 1);
    CHECK(both.db.mail.empty() && both.db.marks[7] == Mark::NothingOwed);
}

void NeverWithoutProof()
{
    Row const row = MakeRow();
    Facts facts = Gone();

    facts.seller.mailed = true;                 // the purchase's own mail, or the item sent back
    Env paid = One(row, facts);
    CHECK(paid.Start().nothing == 1 && paid.db.mail.empty());

    facts = Gone();
    facts.seller.lastSeen = kWritten;           // online since: he may have taken and deleted it
    Env seen = One(row, facts);
    CHECK(seen.Start().gameMaster == 1 && seen.db.mail.empty() && seen.db.marks[7] == Mark::GameMaster);
    seen.facts[7] = Gone();
    seen.Start();
    CHECK(seen.db.mail.empty());

    facts = Gone();
    facts.seller.maybeMailed = true;            // a commodity mail of the item names no auction
    Env commodity = One(row, facts);
    CHECK(commodity.Start().gameMaster == 1 && commodity.db.mail.empty());

    Row oldRow = row;
    oldRow.now = kWritten + kDelay;             // as old as the mail delay
    Env stale = One(oldRow, Gone());
    CHECK(stale.Start().gameMaster == 1 && stale.db.mail.empty());

    Row setBack = row;
    setBack.now = kWritten - 1;                 // the clock was set back: the row's age is unknown
    Env earlier = One(setBack, Gone());
    CHECK(earlier.Start().gameMaster == 1 && earlier.db.mail.empty());

    Row noDelay = row;
    noDelay.mailDelay = 0;                      // no delay: no row is young enough
    Env instant = One(noDelay, Gone());
    CHECK(instant.Start().gameMaster == 1 && instant.db.mail.empty());
}

// A refund the bidder may have had already is not mailed again.
void RefundInDoubt()
{
    Row row = MakeRow();
    row.bid = true;
    row.bidder = kBidder;
    row.refund = 70;
    row.now = kWritten + kDelay + 120;
    Facts facts = Gone();
    facts.listed = true;
    facts.listedBidder = row.buyer;
    Env env = One(row, facts);
    CHECK(env.Start().gameMaster == 1);
    CHECK(env.db.mail.empty() && env.db.marks[7] == Mark::GameMaster);

    row.now = kNow;
    facts.bidder.maybeMailed = true;            // an emptied outbid mail
    Env early = One(row, facts);
    CHECK(early.Start().gameMaster == 1 && early.db.mail.empty());
}

// The same for the sale's gold.
void SaleInDoubt()
{
    Row row = MakeRow();
    row.now = kWritten + kDelay + 120;
    Env env = One(row, Gone());                 // no mail of the sale, not online since
    CHECK(env.Start().gameMaster == 1);
    CHECK(env.db.mail.empty() && env.db.marks[7] == Mark::GameMaster);
}

// The listing still names him and a refund of it is there.
void RefundedAndStillBidding()
{
    Row row = MakeRow();
    row.bidder = kBidder;
    row.refund = 70;
    Facts facts = Gone();
    facts.listed = true;
    facts.listedBidder = kBidder;
    facts.bidder.mailed = true;
    Env env = One(row, facts);
    CHECK(env.Start().gameMaster == 1 && env.db.mail.empty() && env.db.marks[7] == Mark::GameMaster);

    facts.bidder.mailed = false;
    facts.bidder.maybeMailed = true;            // emptied
    Env taken = One(row, facts);
    CHECK(taken.Start().gameMaster == 1 && taken.db.mail.empty());
}

// A third bidder holds the listing: nothing is mailed.
void OutbidByAnother()
{
    Row row = MakeRow();
    row.bidder = kBidder;
    row.refund = 70;
    Facts facts = Gone();
    facts.listed = true;
    facts.listedBidder = 31;
    Env env = One(row, facts);
    CHECK(env.Start().gameMaster == 1 && env.db.mail.empty());
}

void StillListed()
{
    Row row = MakeRow();
    row.bidder = kBidder;
    row.refund = 70;
    Facts facts = Gone();
    facts.listed = true;                        // nothing of the purchase was written
    facts.listedBidder = kBidder;
    Env env = One(row, facts);
    CHECK(env.Start().nothing == 1 && env.db.mail.empty());

    facts.seller.mailed = true;
    Env odd = One(row, facts);
    CHECK(odd.Start().gameMaster == 1 && odd.db.mail.empty());
}

void Bids()
{
    Row row = MakeRow();
    row.bid = true;
    row.bidder = kBidder;
    row.refund = 70;
    Facts facts = Gone();
    facts.listed = true;
    facts.listedBidder = row.buyer;             // the bid took effect, the refund never came
    Env env = One(row, facts);
    CHECK(env.Start().paid == 1);
    CHECK(env.db.mail.size() == 1 && env.db.MoneyTo(kBidder) == 70);

    facts.listedBidder = kBidder;               // the bid never took effect: he still holds it
    Env untouched = One(row, facts);
    CHECK(untouched.Start().nothing == 1 && untouched.db.mail.empty());

    Env ended = One(row, Gone());               // the listing is gone: the refund, never the sale
    CHECK(ended.Start().paid == 1);
    CHECK(ended.db.MoneyTo(kBidder) == 70 && ended.db.MoneyTo(kSeller) == 0);
}

void RowsAreIndependent()
{
    Env env = One(MakeRow(7), Gone());
    env.journal.push_back(MakeRow(8));
    env.facts[8] = Gone();
    env.db.marks[8] = Mark::Open;
    env.stopAfter = 1;
    CHECK(env.Start().failed == 2);
    env.stopAfter = -1;
    CHECK(env.Start().paid == 2 && env.db.MoneyTo(kSeller) == 390);
}

void Texts()
{
    CHECK(BonusIds("").empty());
    CHECK((BonusIds("1,-2,30") == std::vector<std::int32_t>{ 1, -2, 30 }));
    CHECK((BonusIds("4,x") == std::vector<std::int32_t>{ 4 }));
}
} // namespace

int main()
{
    OneRow();
    SecondStart();
    CrashBetweenMailAndMark();
    CommittedButNotAnswered();
    UnknownCharacter();
    NeverWithoutProof();
    StillListed();
    Bids();
    RefundInDoubt();
    SaleInDoubt();
    RefundedAndStillBidding();
    OutbidByAnother();
    RowsAreIndependent();
    Texts();
    std::printf("PASS: %d checks\n", checks);
    return 0;
}

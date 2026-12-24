# AHBOT #304 Notes: the offline auction-house seller

Branch `feat/304-ahbot`. Ports TB's offline auction-house seller (`runtime/AhBotService.*`, `AhBotItemPool`,
`AhBotPricing`, `AhBotSellerAccount`, `runtime/policy/ah/AhBot*Policy.h`) to ForeverCore, keeping the organic bot
market (`TbHostAhMarket.cpp`) running beside it.

Owner change on top of the issue: **the seller is on by default** (`AiPlayerbot.AhBot.Enabled = 1` in the Forever
config; the Turtle build keeps TB's `0`). The switch still turns it off. The organic market's own gate
(`TortoiseBots.World.Auction`) ships on as well, so a fresh server fills its houses from both sides.

## What it does

- A dedicated seller account (`AiPlayerbot.AhBot.AccountName`, default `TBAHBOT`) is created on the first tick
  with a random password that is never stored or logged; `AiPlayerbot.AhBot.SellersPerFaction` characters per
  faction are created on it through `BotMgr::CreateCharacter` and never log in. They own the listings (so the
  client shows a seller and the core has a mailbox) and are repaired about every
  `AiPlayerbot.AhBot.SellerRepairIntervalSeconds`.
- Every `AiPlayerbot.AhBot.MinutesBetweenSellCycle` each house is topped up to
  `AiPlayerbot.AhBot.<Alliance|Horde|Neutral>.MinItems` (max `.MaxItems`), at most `.ItemsPerCycle` and
  `.MaxListingsPerTick`/`.TickBudgetUs` per world tick. The ForeverCore default is **300 per house** (a few hundred
  listings is what an average client browses smoothly; the Turtle build keeps TB's 3000), shipped through the
  Forever config generator. Item choice is TB's weighted pool (`ListProportions`, `ListMultipliedItemIDs`, the
  listing filters); prices are TB's (`PriceMultiplier.*`, `PriceMinimumCenterBase.*`, stack rules).
- Listings are real `AuctionPosting`s in the core's house objects (`AddAuction`) with the item saved like a player
  posting, so the client, the organic bots' market scans and the buyout path all see them. Commodity listings
  store a unit price (`BuyoutOrUnitPrice`), item listings a total plus a minimum bid.
- Unsold seller listings are removed about 60 s before they would expire, as TB does (`ShouldRemoveOwn…`), so the
  seller mailbox only receives sale notices; `PurgeMail` deletes those with their attachments. A listing with a
  bid runs to the core's own expiry and becomes a sale.
- `.tb ahbot status|reload|empty|update`, and the player-facing `.bot ah ...` (alias `.bot ahbot`) with TB's
  GameMaster gate (ForeverCore's command permission instead of TB's security level).
- The observability daemon's AH-bot section reads the same registry table. Its mail-rate query is fixed for
  ForeverCore: the sold/won classes are matched at both subject endings (`:0:2` on 1.12, `:0:2:…` here) and the
  1.12-only `isDeleted` filter is gone (the seller never reads or deletes its mail); a missing registry table
  says so instead of "AH bot is not available".

## Houses

ForeverCore's `AuctionHouseMgr` ids are 1 neutral, 2 alliance, 6 horde, 7 goblin (not TB's 1.12 ids). The seller
fills 1, 2 and 6, the same houses the core's own AHBot fills; with `AllowTwoSide.Interaction.Auction = 1` only the
neutral house is stocked. House 7 (goblin) is left to nobody, as before.

## Coexistence with the organic market (`TbHostAhBotPure.h`)

- At most 3 seller listings of one item per house, and at most 1 beside a player's/bot's listing of that item.
- The unit price is capped at 5× the cheapest foreign unit price of the item and never below the item's vendor
  sell price (the TB price applies under the cap). A TB price already below the bots' price is kept.
- A cycle whose random picks keep failing the rule stops instead of re-picking to the tick budget.

## Core AuctionHouseBot guard

While `AuctionHouseBot.Seller.Enabled` or `AuctionHouseBot.Buyer.Enabled` is set, the module seller logs one error
and does nothing, so the two never stock the same houses. `TortoiseBots` does not touch that config.

## The offline buyer (TBF #358)

`AiPlayerbot.AhBot.Buyer.Enabled` (default `0`) makes the seller's own characters buy players' listings out at
TB's fair price, or bid on them when `Buyer.BidAgainstPlayers` is on (both off by default; the
`PlayerbotAIConfig` keys and `AiPlayerbot.AhBot.MinutesBetweenBuyCycle` were already read).

- Candidates (`TbHostAhBotBuyerPure.h`): a player's listing with a buyout (or, with `Buyer.BidAgainstPlayers` on,
  only a minimum bid), older than `Buyer.MinListingAgeSeconds`, still running, not owned by a seller character or
  the seller account, and not bid on by one. The current bidder must be offline: a buyout writes the sale's mail
  inside its transaction, and `MailDraft::SendMailTo` hands mail to a connected receiver's mailbox at once, before
  the commit, so a connected party could claim gold from a sale that rolled back. A buyout also waits for the poster
  (his sold mail is written the same way); a bid writes the poster nothing, so an online poster is a bid candidate
  and gets the core's owner-bid notification at once. Ownership is a tri-state (`OwnerKind`, the poster classified
  whether or not he is online so an online pool bot stays pool): `guild::ClassifyPoolOwnership` says Player only
  when the character cache and the login account lookup both name the account; a failed lookup stays Unknown (and is
  not cached), and Unknown is never bought. Pool bots' listings are skipped unless `Buyer.IncludeBotListings = 1`
  (TB parity; the default keeps conjured buyer gold from turning back into pool gold).
- The scan (`EnqueueBuyCycle`) is a bounded step of the tick slice: a house's listing ids are read into an index
  once per sweep, the tick budget is checked before every unit of work (an index chunk, one listing), and a
  step that runs out of budget resumes on the next tick: the cursor at the same id, and a partial index build at
  the map node it stopped on (a chunk per tick, never a walk from the beginning). Each cycle examines at most
  `kBuyerScanCap` entries per house and stops on the first listing it did not examine once its candidate queue is
  full, so a later affordable listing is reached by the next cycle instead of being skipped for a whole sweep.
  A sweep starts at a rotated position and wraps once, so every id is examined and the ids after the start are
  reached first. Owner verdicts are memoised per account for the cycle (`kOwnerLookupsPerTick` new lookups a
  tick, `kOwnerLookupRetryMs` backoff after a failed one), so a degraded login database sees a few lookups a tick
  instead of one per listing. There is no ordered seek into the core's house map, so a resumed rebuild keeps
  the iterator of the node it stopped on and reads it only after that node is found in the house again (an
  erased node invalidates it, so that build starts over); each tick copies one `kBuyerIndexChunk` of ids, and
  the whole rebuild is one linear walk per sweep, no database work.
- Price: `Pricing::BuyerFairValuePerUnit` = TB's `CalculateBuyerFairValuePerUnit` with
  `Buyer.AcceptablePriceModifier`; a commodity's whole price is unit price x items. The vendor overpay guard
  reads the pool's existing `npc_vendor` set (`ItemPool::IsVendorItem`, no second query) and never pays above
  what a vendor pays for the whole stack (`VendorStackValue`: the per-item sell price times the item count);
  trade goods are exempt.
- **Bids.** `EvaluateAhBotBuyerCandidate` answering `Bid` is acted on when
  `Buyer.BidAgainstPlayers` is on (default off): the outbid bidder is mailed his money back, the seller character
  becomes the bidder at the rule's amount (the minimum bid or next increment, or the whole fair value with
  `Buyer.AlwaysBidMaxCalculatedPrice`), and an online poster gets the core's owner-bid notification at once. The buyer bids where a player may bid (`ListingTakesBids`: a minimum bid and not a commodity; else
  `SkippedBid=`, a buyout is not affected). A listing with only a minimum bid is a candidate under the same
  switch and is counted `SkippedBid=` only while it is off; a bid verdict on a buyout listing that the price
  refuses is counted `SkippedPrice=`, so `SkippedBid=` counts only listings excluded from bidding. The core has no
  public offline `PlaceBid`, so the module writes the auctionhouse row and the bidder-history row itself (the
  columns the core's own `CHAR_UPD_AUCTION_BID` writes, plus `INSERT IGNORE` into `auction_bidders`). A listing a seller
  character already bids on is never bid on again (`bidderIsSeller`).
- **The buyer compares a listing with the database before it buys** (`TbHostAhBotPurchase.h`, TBF #1385), one
  purchase at a time. The listing leaves the live house, and one asynchronous read on the one database worker (so
  behind every transaction queued before it) takes its row, item links and item rows: auction house, owner,
  bidder, bid amount, minimum bid, buyout or unit price, deposit, end time, server flags, and each item's guid,
  entry, count and owner. All equal: the transaction is written. Both parties are asked about before the listing
  is held and again before the write (a mailed party is offline and has a character), and a listing that ends
  within 180 s is left alone (the core expires it). Nothing is written before the commit, so a crash in the check
  phase changes nothing.
- **The transaction proves it too** (`GuardSql`). Its first statement reads the listing under a lock and selects
  two rows into a variable unless the row (owner, bidder, bid amount, minimum bid, price, deposit, end time) is
  still as checked, it ends at least 120 s after the database's clock (`UNIX_TIMESTAMP()`, the statement's start, hence
  more than the lock waits inside it; the core's end times are the same Unix seconds), it links as many items as checked and each of them is there with the same guid, entry,
  owner and count. That is MySQL error 1242: the core
  neither aborts nor retries on it, it rolls the whole transaction back and reports it as not committed. It cannot
  be told from a commit of unknown outcome, so the buyer stops.
- **Back into the house only when proven:** the check passed and nothing was written (a party or the end time in
  the way), or the bid was committed; and no `.reload auctions` touched the listing meanwhile. In every other case
  (a difference, no row, a failed read, a reload, an unconfirmed commit) the listing stays out until the next
  server start, which loads what the database has; one log line names the listing and the reason. The buyer goes
  on, except after an unconfirmed commit.
- **`.reload auctions`.** The core's loader adds every listing through `AddAuction`, which tells the module's
  `AuctionHouseScript`: a listing that is held, or held out, is taken out again at once, before anything else
  runs, and that copy's items are freed. A reload whose item query fails while its auction query succeeds makes
  the core queue the deletion of every auction, the buyer's concern or not (`AuctionHouseMgr.cpp:598-605`,
  committed at `:631`), and tells no script. The buyer does not repair that; the guard above only keeps it from
  writing a purchase over such a deletion.
- **One purchase, one transaction,** the way the core's own `AuctionBotBuyer` writes its own. A buyout: the outbid bidder's refund (`SendAuctionOutbid`), the
  removal (`RemoveAuction`: auction, item-link and bidder rows), the seller's sold mail (`SendAuctionSold`) and the
  item rows (`FSetState(ITEM_REMOVED)`/`SaveToDB`, which destroys the objects). `SendAuctionWon` is not called: it
  would mail the items to a seller character. A buyout's removal is the transaction the listing was taken out
  with, not committed before the check has passed. A bid: that transaction is never committed; the refund,
  `CHAR_UPD_AUCTION_BID` and the bidder row are, and only a yes puts the listing back (`AddAuction` without a
  transaction) and tells a connected owner.
- **The answer is all the buyer learns.** `AsyncCommitTransaction` gives a `future<bool>` that the world tick asks
  for. A yes counts the purchase (`Bought=`, `Spent=`, `Bids=`). A no is a transaction that did not apply, or a
  connection lost during `COMMIT`, where it may have; nothing is restored, retried or read back (a read could run
  before the `COMMIT` has finished). The listing stays out of the live house, one `ERROR` line names auction,
  house, seller, buyer, bidder and amounts, and the buyer is stopped until the next server start, which loads
  what the database has. Nothing is journaled and nothing is rebuilt after a crash.
- **What it needs from the core** (checked at the pin a7675fb9b7): a connection lost inside a transaction runs the
  whole transaction again (`MySQLConnection::_LostOpenTransaction`, ForeverCore 0.1.41), a failed or lost `COMMIT`
  is reported, and the mail ids are fixed when the statements are built, so a rerun after a deadlock cannot pay
  twice. `CMakeLists.txt` looks for `_LostOpenTransaction`; without it, or with
  `CharacterDatabase.WorkerThreads` above 1 (a player's own bid and a purchase could then commit out of order),
  the buyer does not start and says why (`buyer-stopped=` in `.tb ahbot status`).
- **While a listing is out** (the check and one commit; until restart when it is held out) its seller does not see it and
  cannot cancel it (the core answers a database error and logs a cheat line), a bid on it is "item not found", its
  bidders do not see it, and it does not expire.
- **The old journal.** `tortoise_bots_ahbot_buyout` is renamed to `tortoise_bots_ahbot_buyout_old`
  (`2026_12_23_21_tb_ahbot_buyout_old.sql`), and the buyer never reads it.
- **Unfinished purchases of an older version** (`TbHostAhBotOld.h/.cpp`): each row left (under either table name)
  is settled once at server start, before anyone can log in: a missing sold mail or outbid refund is mailed, in one
  transaction
  with the row's mark `tb_settled` (1 paid, 2 nothing owed, 3 for a game master; the column is added where it is,
  as is `kind` on a journal from before bids). In doubt nothing is mailed: a missing mail counts only while the row
  is younger than `MailDeliveryDelay` and its receiver has not been online since it was written; otherwise, and for a
  commodity mail of the item (it names no auction) or an emptied outbid mail, the row is marked 3 and one `ERROR`
  line names the row, the parties and the amounts. One side of such a row may already have been paid: check both
  characters' mail before settling it by hand. So a server updated later than that delay mails nothing on a
  missing mail and leaves those rows to a game master. A character that no longer exists is not paid. Needs `_LostOpenTransaction` like the buyer.
- The scan gives each house at most one pass per buy cycle (`NextBuyScanAction`): a house whose sweep
  completed is finished and the scan moves to the next house before the index is read again; the next cycle
  (the next configured interval) re-reads it from a new rotation.

## Not ported

- TB's legacy owner-0 listing cleanup (no such listings exist on ForeverCore).
- TB's per-faction password rotation (the account password is random, used once, never stored).

## Files

| File | What |
| :--- | :--- |
| `forever/src/host/TbHostAhBot.h/.cpp` | the service: sell/expiry cycles, house ids and targets, core-AHBot guard, `.tb ahbot` |
| `forever/src/host/TbHostAhBotPure.h` | pure houses/coexistence/commodity/guard rules; test `tools/test_ahbot_seller_policy.cpp` |
| `forever/src/host/TbHostAhBotBuyerPure.h` | pure buyer candidate/price/verdict rules; test `forever/tools/test_ahbot_buyer_policy.cpp` |
| `forever/src/host/TbHostAhBotPurchase.h` | one purchase: check, guard, one transaction; tests `forever/tools/test_ahbot_buyer_purchase.cpp`, `test_ahbot_buyer_guard.py` |
| `forever/src/host/TbHostAhBotOld.h/.cpp` | an older version's unfinished purchases, settled once at server start; test `forever/tools/test_ahbot_old_buyouts.py` |
| `forever/src/host/TbHostAhBotPool.h/.cpp` | TB item pool fed from ForeverCore `ItemTemplate` + loot/vendor/quest/craft data |
| `forever/src/host/TbHostAhBotPricing.h/.cpp` | TB pricing config from the `AiPlayerbot.AhBot.*` price keys |
| `forever/src/host/TbHostAhBotSeller.h/.cpp` | seller account, characters, registry, mail purge |
| `forever/src/TbScripts.cpp` | the world tick (slice build) and `.tb ahbot` |
| `forever/src/host/player/TbPlayerCmd.cpp` | the player-facing `.bot ah` / `.bot ahbot`, GameMaster-gated |
| `ai/playerbot/PlayerbotAIConfig.cpp` | Forever-guarded defaults: `kAhBotEnabledDefault = true`, `kAhBotHouseMin/MaxItemsDefault = 300` |
| `forever/tools/gen_aiplayerbot_conf.py` | `FOREVER_DEFAULTS`: seller on, house targets 300; regenerated conf + config-keys.md |
| `forever/sql/characters/2026_11_26_00_tb_ahbot_seller.sql` | `tortoise_bots_ahbot_seller` (the module also creates it) |
| `forever/sql/characters/2026_12_23_21_tb_ahbot_buyout_old.sql` | the old buyer journal renamed out of the way; only the settlement at server start reads it |
| `tools/observability/internal/armory/auctions.go` | the daemon's AH-bot mail-rate query and the missing-registry note |
| `forever/tools/test_ahbot_seller_wiring.py` | wiring/guard/default/alias test (`--mutate` must fail) |
| `forever/tools/test_ahbot_buyer_wiring.py` | buyer one-transaction/core-pin/budget/default test (`--mutate` must fail) |

## Verification

- `g++ -std=c++17 -Wall -Wextra -I. tools/test_ahbot_seller_policy.cpp` → PASS, 43 checks.
- `g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ahbot_buyer_policy.cpp` → PASS.
- `g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ahbot_buyer_purchase.cpp` → PASS.
- `python3 -m unittest forever/tools/test_ahbot_seller_wiring.py` → OK; `--mutate` exits 1.
- `python3 -m unittest forever/tools/test_ahbot_buyer_wiring.py` → OK; `--mutate` exits 1.
- `python3 -m unittest forever/tools/test_ahbot_buyer_purchase.py` (builds and runs the purchase test) → OK.
- `TB_SCRATCH_MYSQL="..." python3 -m unittest forever/tools/test_ahbot_buyer_guard.py` (the guard statement on MySQL 8.0) → OK; skipped without a scratch database.
- `python3 forever/tools/gen_aiplayerbot_conf.py --check` → matches (707 keys, 528 wired; house targets 300).
- `python3 tools/verify_config_defaults.py` and `tools/verify_command_docs.py` → OK (`.bot ah`/`ahbot` documented).
- `cd tools/observability && go test ./internal/armory/` → ok.
- `python3 forever/tools/test_sql_delivery.py` (run in the batch).
- **Not run here:** the module/core build and any live server (the lead builds and live-tests).

## Live test plan

1. With `AiPlayerbot.AhBot.Enabled = 1` (default), on a world with no seller account: the log shows the account and
   then `seller characters: alliance 4, horde 4`; `.tb ahbot status` shows `ready` and growing house counts
   (target 300 per house).
2. Browse the alliance (or neutral) house as a player: the seller's listings appear at TB prices; commodities show
   as commodities. A GM's `.bot ah status` prints the same line as `.tb ahbot status`; a non-GM gets
   `refused not-admin`.
3. `.tb ahbot empty` (or `.bot ah empty`) removes them; after a cycle they come back.
4. Wait past `AiPlayerbot.AhBot.ListingExpireTimeInSecondsMin` (15 min default) without buying: the seller's
   listings disappear (`expired` counter), the seller mailbox stays small.
5. `AiPlayerbot.AhBot.Enabled = 0` + `.tb ahbot reload`: no new listings; existing ones stay and expire.
6. Enable `AuctionHouseBot.Seller.Enabled = 1` + restart: one error line and no seller listings.
7. With `TortoiseBots.World.Auction = 1` and bots online: both list; no item has more than 3 seller copies (or more
   than 1 beside a bot copy).
8. The daemon's `GET /api/v1/auctions` `ahbot` section lists the sellers (registry present); with the table absent
   it says the registry is missing instead of claiming the AH bot does not exist, and the page still answers.

## Live test plan, buyer (`AiPlayerbot.AhBot.Buyer.Enabled = 1`)

1. A player posts an item at ~0.8x fair price with a buyout: within a few cycles it sells, the poster gets the
   sold mail with gold minus the cut, `.tb ahbot status` shows `Bought=` +1 and `Spent=` up.
2. The same item at 5x fair price: never bought.
3. A bid-only listing (no buyout) with `BidAgainstPlayers = 0`: untouched, `SkippedBid=` grows. With it `= 1`,
   the listing gets a bid from a seller character, `.tb ahbot status` shows `Bids=` +1, a previous bidder receives
   a refund mail, and an online owner gets the owner-bid message (a logged-off owner sees the bid on the listing).
4. With `BidAgainstPlayers = 1` and `AlwaysBidMaxCalculatedPrice = 1`, the bid equals the fair value rather than
   the listing's minimum bid.
5. A commodity stack (e.g. Linen Cloth): the whole posting is bought, `Spent=` equals unit x count; a player
   holding a quote on it gets the core's normal refusal on confirm.
6. A pool bot's listing is untouched with the default; `Buyer.IncludeBotListings = 1` buys it.
7. The seller mailbox stays small (`PurgeMail` runs each seller cycle); `Buyer.Enabled = 0` + `.tb ahbot reload`
   buys nothing.
8. `.tb ahbot status` `max-slice-us` stays under `AiPlayerbot.AhBot.TickBudgetUs`.
9. A listing changed by hand in the database: not bought, out of the house until the restart, nobody paid.
10. `kill -9` the world server during buyouts and bids, and restart MySQL during them: after the next start every
   listing is either unsold with no mail, or sold with exactly one sold mail (and one refund) and no item rows left.

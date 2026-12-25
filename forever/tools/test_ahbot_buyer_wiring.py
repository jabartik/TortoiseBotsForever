#!/usr/bin/env python3
"""Wiring test for the offline auction-house buyer (TBF #358, #1385): the check against the database before a purchase,
one transaction per purchase finished by its answer alone (no journal), the reload guard, the stop after an
unconfirmed commit, the start refusals, the core facts all
this rests on at the pinned commit, the offline-parties rule, the bounded in-place-resumable scan with its rotated
sweep, the owner-lookup coalescing, the shared tick budget, the shipped defaults and the docs.

Run:
  python3 -m unittest forever/tools/test_ahbot_buyer_wiring.py
  python3 forever/tools/test_ahbot_buyer_wiring.py --mutate   # must FAIL (exit non-zero)
"""
import os
import re
import subprocess
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def function_body(text, signature):
    """The text of the function starting with `signature`, up to its closing brace in column 0."""
    start = text.find(signature)
    if start < 0:
        return ""
    end = text.find("\n}\n", start)
    if end < 0:
        return ""
    return text[start:end + 3]


def require(body, what, *needles):
    for needle in needles:
        if needle not in body:
            raise AssertionError(f"{what} must use {needle}")


def code(text):
    """The text without its // comments: a comment naming a call is not the call."""
    return "\n".join(line.split("//")[0] for line in text.splitlines())


def check_buyer_wiring(service, guild, pure, purchase, cmake, migration, sources, scripts, pricing_h, pricing_cpp, pool_h,
                       pool_cpp, config_cpp, conf, economy, notes, admin_commands):
    if MUTATE:
        # A purchase in flight is only finished while the service is on: a bid's listing would never come back.
        service = service.replace("    FinishPurchase(state);\n\n    if (!Enabled())\n        return;",
                                  "    if (!Enabled())\n        return;\n    FinishPurchase(state);")

    # --- #1385: no code reads or writes anything about an earlier purchase. ---
    for rel, text in sources.items():
        if rel.startswith("forever/src/host/TbHostAhBotOld."):
            continue  # settles an older version's journal once; test_ahbot_old_buyouts.py
        for forbidden in ("ahbot_buyout", "BuyoutRecord", "BuyoutJournal", "RecoverBuyouts", "ProcessSettlements"):
            if forbidden in code(text):
                raise AssertionError(f"{rel} must keep nothing about a purchase: it still has {forbidden}")

    enqueue = function_body(service, "void EnqueueBuyCycle(")
    step = function_body(service, "bool StepBuyOne(")
    finish = function_body(service, "void FinishPurchase(")
    refusal = function_body(service, "char const* BuyerRefusal(")
    forget = function_body(service, "void ForgetScanPosition(")
    core = function_body(service, "struct CoreBuy").split("\n};\n")[0]
    facts = function_body(service, "BuyCandidateFacts CandidateFactsFor(")
    owner = function_body(service, "tbhost::ahbot::OwnerKind OwnerKindFor(")
    kind = function_body(service, "tbhost::ahbot::OwnerKind CandidateKind(")
    if not all((enqueue, step, finish, refusal, forget, core, facts, owner, kind)):
        raise AssertionError("TbHostAhBot.cpp must have EnqueueBuyCycle, StepBuyOne, FinishPurchase, BuyerRefusal, "
                             "ForgetScanPosition, CoreBuy, CandidateFactsFor, OwnerKindFor and CandidateKind")

    # One purchase at a time, through the one-transaction code, and none on a server that may not buy.
    require(step, "StepBuyOne", "if (!state.purchase.MayStart() || BuyerRefusal(state))",
            "state.purchase.Bid(state.core, houseId, *house, *posting, buyer, eval.amount)",
            "state.purchase.Buyout(state.core, houseId, *house, *posting, buyer, total)",
            "BidStateBiddable(")
    for forbidden in ("BeginTransaction(", "CommitTransaction(", "RemoveAuction(", "SendAuction"):
        if forbidden in code(step):
            raise AssertionError(f"StepBuyOne must leave the writing to the purchase: it uses {forbidden}")
    # The buyer bids where a player may bid: the pure rule is asked in the bid branch only, and a listing it
    # excludes is a configuration skip.
    gate = step.find("if (!tbhost::ahbot::ListingTakesBids(posting->IsCommodity(), posting->MinBid))")
    bid_branch = step.find("if (act == tbhost::ahbot::BuyerAct::Bid)\n    {")
    if not (0 <= bid_branch < gate < step.find("state.purchase.Bid(")):
        raise AssertionError("StepBuyOne must ask ListingTakesBids before it bids")
    if "++state.skippedBid;" not in step[gate:step.find("return true;", gate)]:
        raise AssertionError("a listing that takes no bid is counted in SkippedBid")
    if step.count("ListingTakesBids(") != 1:
        raise AssertionError("a buyout must not depend on whether the listing takes bids")
    if step.count("ForgetScanPosition(state, auctionId);") != 2:
        raise AssertionError("a listing taken out must drop the scan's resume point, for a bid and for a buyout")
    require(forget, "ForgetScanPosition", "scan.indexNextKey == auctionId", "scan.indexResume = false")

    # The core's side of it: one transaction, the async commit's answer, the core's own statements.
    require(core, "CoreBuy", "CharacterDatabase.BeginTransaction()", "CharacterDatabase.AsyncCommitTransaction(trans)",
            "commit.m_future", "item->FSetState(ITEM_REMOVED)", "item->SaveToDB(trans)", "UPDATE `auctionhouse` SET `bidder` = ",
            "`bidAmount` = ", "`serverFlags` = ",
            "INSERT IGNORE INTO `auction_bidders`", "SendAuctionOwnerBidNotification(&posting)",
            "TbCharStore::QueryAsync(", "read.query.InvokeIfReady()", "FROM (SELECT 1) AS `answered`",
            "LEFT JOIN `auction_items`", "LEFT JOIN `item_instance`", "a.`owner`", "a.`bidder`", "a.`bidAmount`",
            "a.`minBid`", "a.`buyoutOrUnitPrice`", "a.`deposit`", "a.`endTime`", "a.`serverFlags`",
            "a.`auctionHouseId`", "ii.`itemEntry`", "ii.`count`", "ii.`owner_guid`",
            "trans->Append(GuardSql(auctionId, checked).c_str());", "GameTime::GetSystemTime()")
    # Both parties can be paid and mailed, for a buyout as for a bid.
    ready = core[core.find("bool PartiesReady("):core.find("bool Registered(")]
    require(ready, "PartiesReady", "HasCharacterCacheEntry(posting.Bidder)", "HasCharacterCacheEntry(posting.Owner)",
            "FindConnectedPlayer(posting.Bidder)", "(bid || !ObjectAccessor::FindConnectedPlayer(posting.Owner))")
    for forbidden in ("Query(", "Execute(", "DirectCommitTransaction(", "CommitTransaction(trans)"):
        if forbidden in code(core).replace("AsyncCommitTransaction(trans)", ""):
            raise AssertionError(f"a purchase must not use {forbidden}")
        if forbidden in code(purchase) or forbidden in code(step) or forbidden in code(finish):
            raise AssertionError(f"the buyer must not use {forbidden}")

    # The purchase itself: the listing of a bid leaves on a transaction that is never committed, and only the answer
    # brings it back. A stop is never lifted.
    start = purchase[purchase.find("bool Start("):purchase.find("PurchaseAnswer Check(")]
    check = purchase[purchase.find("PurchaseAnswer Check("):purchase.find("void Write(")]
    write = purchase[purchase.find("void Write("):purchase.find("Flight Take(")]
    for body, what, needles in (
            (start, "a purchase's start", ("HeldOut(posting.Id)", "env.PartiesReady(posting, bid)", "EndsTooSoon(",
                                           "env.AppendGuard(removal,", "house.RemoveAuction(", "env.StartRead(")),
            (check, "the check", ("env.TakeRead(", "kReloaded", "FirstDifference(", "HoldOut(", "EndsTooSoon(",
                                  "env.PartiesReady(", "PutBack(", "Write(env,")),
            (write, "the write", ("env.AppendGuard(trans,", "house.SendAuctionOutbid(", "house.SendAuctionSold(",
                                  "env.DeleteItem(", "env.Commit(trans)"))):
        order = [body.find(n) for n in needles]
        if -1 in order or order != sorted(order):
            raise AssertionError(f"{what} must go {' then '.join(needles)}")
    if "env.Commit(" in code(start) or "env.Commit(" in code(check):
        raise AssertionError("nothing is written before the check has passed")
    # Back into a house only from the two proven places; everything else stays out until the next start.
    if code(purchase).count("AddAuction(") != 1:
        raise AssertionError("only PutBack may add a listing to a house")
    if code(purchase).count("PutBack(env, terms, flight.node)") != 2:
        raise AssertionError("a listing goes back after a passed check with nothing written, or a committed bid")
    if "_heldOut.erase" in purchase or "_heldOut.clear" in purchase:
        raise AssertionError("a held-out listing stays out until the next start")
    if "SendAuctionWon(" in code(purchase) or "SendAuctionWon(" in code(service):
        raise AssertionError("bought items are deleted with the sale, not mailed to a seller character")
    if code(purchase).count("env.Commit(") != 1:
        raise AssertionError("one commit per purchase")
    if purchase.count("_stopped = true;") != 1 or purchase.count("_stopped = false") != 1:
        raise AssertionError("an unconfirmed commit stops the buyer until the next start: nothing clears it")

    # An unconfirmed commit is said once, with what a game master needs.
    require(finish, "FinishPurchase", "state.purchase.Poll(state.core, terms, why)", "PurchaseAnswer::Failed",
            "TC_LOG_ERROR", "terms.auctionId", "terms.houseId", "terms.seller.GetCounter()",
            "terms.buyer.GetCounter()", "terms.previousBidder.GetCounter()", "terms.previousAmount", "terms.amount",
            "state.pendingBuy.clear()", "++state.bids", "++state.bought", "state.copperSpent += terms.amount",
            "else if (why)", "TC_LOG_WARN")
    if finish.count("back after the next") != 2:
        raise AssertionError("the admin is told when a held-out listing is back")
    if code(finish).count("TC_LOG_ERROR") != 1 or code(finish).count("TC_LOG_WARN") != 1:
        raise AssertionError("one line for a listing that stays out")

    update_body = function_body(service, "void Update(")
    require(update_body, "Update", "FinishPurchase(state);", "BuyerRefusal(state);")
    if not (0 <= update_body.find("FinishPurchase(state);") < update_body.find("if (!Enabled())")):
        raise AssertionError("a purchase in flight must be finished whatever the service switch")
    for name in ("std::string Reload()", "std::uint32_t Empty()"):
        if "state.purchase" in function_body(service, name):
            raise AssertionError(f"{name} must not touch the purchase in flight or lift a stop")

    # `.reload auctions` loads listings through AddAuction: the module's script hook takes a held one out again.
    require(service, "TbHostAhBot.cpp", "class BuyerAuctionScript : public AuctionHouseScript",
            "state.purchase.Reloaded(state.core, *house, *auction);", "new BuyerAuctionScript();")
    require(function_body(scripts, "void AddSC_tortoisebots()"), "AddSC_tortoisebots", "tbhost::ahbot::RegisterScripts();")

    # The buyer starts only on a core that keeps a transaction whole, with one characters database worker.
    require(refusal, "BuyerRefusal", "#if defined(TB_CORE_WHOLE_TRANSACTIONS)", "BuyerStartRefusal(",
            'GetIntDefault("CharacterDatabase.WorkerThreads", 1', "state.refusalRead", "TC_LOG_ERROR")
    require(cmake, "CMakeLists.txt", 'file(STRINGS "${TB_CORE_MYSQL_CONNECTION}"', '"_LostOpenTransaction"',
            "target_compile_definitions(tortoisebots PRIVATE TB_CORE_WHOLE_TRANSACTIONS=1)")
    require(enqueue, "EnqueueBuyCycle", "!sPlayerbotAIConfig.ahBotBuyerEnabled || !BuyerMayRun(state)")

    # The old journal is set aside, never emptied.
    statements = "\n".join(line for line in migration.splitlines() if not line.startswith("--"))
    require(statements, "the rename migration",
            "RENAME TABLE `tortoise_bots_ahbot_buyout` TO `tortoise_bots_ahbot_buyout_old`",
            "TABLE_NAME = 'tortoise_bots_ahbot_buyout_old'")
    for forbidden in ("DROP TABLE", "DELETE FROM", "INSERT INTO", "TRUNCATE", "UPDATE `"):
        if forbidden in statements:
            raise AssertionError(f"the rename migration must not use {forbidden}")

    if "journal" in economy or "buyer-stopped=" not in economy:
        raise AssertionError("economy.md must describe the one-transaction buyer and its stop")
    if "BidAgainstPlayers" not in economy or "AlwaysBidMaxCalculatedPrice" not in economy:
        raise AssertionError("economy.md must name both bid keys")
    if "BidAgainstPlayers" not in notes:
        raise AssertionError("the AHBOT notes must describe the bid switch")
    if "Bids=" not in admin_commands or "buyer-stopped=" not in admin_commands:
        raise AssertionError("docs/server/admin-commands.md must list the Bids= counter and buyer-stopped=")

    require(function_body(pure, "inline char const* MarketListingRefusal("), "IsMarketListing",
            "facts.ownerConnected && !ownerOnlineOk", "facts.bidderConnected")
    require(facts, "CandidateFactsFor", "ObjectAccessor::FindConnectedPlayer(", "OwnerKindFor(",
            "bidAgainstPlayers || !facts.ownerConnected")
    scan = function_body(service, "void EnqueueBuyCycle(")
    lookup_gate = scan.find("if (state.ownerLookups >= kOwnerLookupsPerTick)")
    if not (0 <= lookup_gate < scan.find("scan.cursor.Step();")):
        raise AssertionError("the buy scan must stop for the tick once no owner lookup is left, before it steps past a listing")

    # --- Finding 2b: unknown ownership is not a player. ---
    require(kind, "CandidateKind", "ClassifyPoolOwnership(", "OwnerKind::Unknown")
    require(guild, "ClassifyPoolOwnership",
            "PoolOwnership ClassifyPoolOwnership(ObjectGuid const& guid)",
            "return PoolOwnership::Unknown;  // a failed lookup is not a verdict")
    if "Store(accountId, verdict)" in guild.replace("PoolVerdicts().Store(accountId, pool)", ""):
        raise AssertionError("a failed account lookup must not be cached as a verdict")

    # --- Finding 3: the scan checks its budget before work and resumes; owner lookups are coalesced. ---
    require(enqueue, "EnqueueBuyCycle", "SliceSpent(started, budgetUs)", "state.buyCycleActive",
            "buyHouseIndex", "cursor.Begin(", "cursor.Step()", "kBuyerScanCap", "urand(", "IsBuyerCandidate(",
            "sPlayerbotAIConfig.ahBotBuyerBidAgainstPlayers", "IsBidOnlyListing(", "GetAuction(")
    if enqueue.count("GetAuctionsBegin()") != 1:
        raise AssertionError("EnqueueBuyCycle must walk the house once (the index rebuild), never wrap-scan it")
    budget_at = enqueue.find("SliceSpent(started, budgetUs)")
    house_at = enqueue.find("house->GetAuction(")
    if budget_at < 0 or house_at < 0 or budget_at > house_at:
        raise AssertionError("the budget must be checked before a listing is examined, not after it")
    require(owner, "OwnerKindFor", "state.scanKind", "state.ownerRetryMs", "kOwnerLookupsPerTick",
            "kOwnerLookupRetryMs", "CandidateKind(owner)")
    if "AccountMgr::GetName(" in enqueue or "ClassifyPoolOwnership(" in enqueue:
        raise AssertionError("the scan must not look an account up per listing: OwnerKindFor coalesces it")
    slice_body = function_body(service, "void RunBudgetedSlice(")
    require(slice_body, "RunBudgetedSlice", "EnqueueBuyCycle(state, started)", "state.ownerLookups = 0",
            "StepBuyOne(state)", "maxOps", "budgetUs")
    loop_at = slice_body.find("while (ops < maxOps)")
    check_at = slice_body.find("SliceSpent(started, budgetUs)", loop_at)
    work_at = slice_body.find("StepExpireRemoval(", loop_at)
    if loop_at < 0 or check_at < 0 or work_at < 0 or not (loop_at < check_at < work_at):
        raise AssertionError("the slice must check its budget before the next op, not after the last one")
    if "dirty = true;\n\n        auto const elapsed" in slice_body:
        raise AssertionError("the budget must not be measured after the op it was meant to bound")
    if "buyCyclePending = true" not in update_body:
        raise AssertionError("Update must schedule the buy scan for the budgeted slice")
    if "state.buyCycleActive" not in update_body:
        raise AssertionError("Update must wake the slice while a buy cycle is still being walked")

    # --- Review s, finding 3: a completed sweep is finished before the index is read again. ---
    # One pass per house per cycle: the Finish branch comes before the Index branch, so a house whose sweep just
    # completed moves the scan to the next house instead of starting a second pass.
    require(enqueue, "EnqueueBuyCycle", "NextBuyScanAction(scan.indexed, scan.doneThisCycle, scan.ids.size())",
            "action == BuyScanAction::Finish", "action == BuyScanAction::Index")
    finish_at = enqueue.find("action == BuyScanAction::Finish")
    index_at = enqueue.find("action == BuyScanAction::Index")
    advance_at = enqueue.find("++state.buyHouseIndex;", finish_at)
    if not (0 <= finish_at < advance_at < index_at):
        raise AssertionError("a finished house must move the scan to the next house before any index read")
    if "if (!scan.indexed)" in enqueue or "if (scan.doneThisCycle)" in enqueue:
        raise AssertionError("the scan's next step must come from NextBuyScanAction")
    next_rule = function_body(pure, "inline BuyScanAction NextBuyScanAction(")
    if next_rule.find("if (doneThisCycle)") < 0 or next_rule.find("if (doneThisCycle)") > next_rule.find("if (!indexed"):
        raise AssertionError("NextBuyScanAction must finish a done house before reading its index again")
    if "idCount == 0" not in next_rule:
        raise AssertionError("NextBuyScanAction must never examine an index that holds no id")

    # --- Review 392 finding 1: an empty house leaves no index to examine. ---
    # Reading an empty house's index marks the house done but not indexed, and the Examine step is guarded, so the
    # next cycle cannot reach scan.ids[...] on an empty vector.
    require(enqueue, "EnqueueBuyCycle", "AfterIndexRead(scan.cursor)", "if (scan.ids.empty())",
            "scan.doneThisCycle = true;")
    require(pure, "TbHostAhBotBuyerPure.h", "struct BuyIndexRead", "inline BuyIndexRead AfterIndexRead(")
    empty_index_at = enqueue.find("if (scan.ids.empty())")
    read_at = enqueue.find("scan.ids[scan.cursor.Index()]")
    if empty_index_at < 0 or read_at < 0 or empty_index_at > read_at:
        raise AssertionError("the scan must refuse to index an empty ids vector")

    # --- Review 392 finding 2 and round 2 finding 2: the index rebuild is bounded and resumes in place. ---
    # The house's ids are copied a chunk per tick and resumed at the stored position: the next chunk starts at the
    # node it stopped on, never at the beginning of the house. A node that was removed invalidates the stored
    # iterator, so the build starts over (an erased key is found before the iterator is read again).
    require(enqueue, "EnqueueBuyCycle", "kBuyerIndexChunk", "scan.indexing", "scan.indexResume", "scan.indexIt",
            "scan.indexNextKey", "house->GetAuction(scan.indexNextKey)", "it = scan.indexIt")
    if "it->first <= scan.indexAfter" in enqueue:
        raise AssertionError("a resumed index build must not walk the prefix it already copied")
    if re.search(r"for \(auto it = house->GetAuctionsBegin\(\); it != house->GetAuctionsEnd\(\); \+\+it\)\s*\n\s*scan\.ids\.push_back", enqueue):
        raise AssertionError("the index rebuild must not copy every id in one loop")
    chunk_at = enqueue.find("kBuyerIndexChunk")
    chunk_loop = enqueue[chunk_at:enqueue.find("std::uint32_t const auctionId = scan.ids[", chunk_at)]
    if "continue;" not in chunk_loop:
        raise AssertionError("a partial index build must yield the tick and resume")
    require(pure, "TbHostAhBotBuyerPure.h", "inline constexpr std::uint32_t kBuyerIndexChunk")

    # --- Finding 4: a full candidate queue leaves the cursor on the first unexamined listing. ---
    full_at = enqueue.find("scan.candidates.size() >= state.buyTarget")
    if full_at < 0:
        raise AssertionError("the scan must stop when its candidate queue is full")
    full_branch = enqueue[full_at:enqueue.find("continue;", full_at) + len("continue;")]
    if "doneThisCycle = true" not in full_branch:
        raise AssertionError("a full candidate queue must end this house's cycle")
    if "cursor.Step()" in full_branch:
        raise AssertionError("a full candidate queue must not move the cursor past unexamined listings")
    if "windowEnd" in enqueue:
        raise AssertionError("the scan must not skip the rest of a window: it stops on the unexamined id")
    require(pure, "TbHostAhBotBuyerPure.h", "struct BuyScanCursor", "rotation", "wrapped")

    # Every candidate rule is checked again on the live posting before money moves, and the TB rule decides. A Bid
    # the configuration refuses is a configuration skip, not a price skip; a Bid it allows starts a settlement.
    require(step, "StepBuyOne", "GetAuction(", "BuyCandidateFacts const facts = CandidateFactsFor(",
            "IsBuyerCandidate(facts,", "EvaluateAhBotBuyerCandidate(",
            "BuyoutTotal(", "BuyerAmountFits(", "ClampBuyerCopper(", "BuyerActFor(", "BidRefusedByConfig(",
            "++state.skippedBid", "act == tbhost::ahbot::BuyerAct::Buyout && facts.ownerConnected")
    if step.find("BidRefusedByConfig(") > step.find("++state.skippedBid"):
        raise AssertionError("a config-refused bid must be counted in SkippedBid, not as a price skip")
    if step.find("BuyerActFor(") > step.find("state.purchase.Bid("):
        raise AssertionError("the bid branch must come from the buyer's verdict, not from a second rule")
    if step.find("facts.ownerConnected") > step.find("state.purchase.Bid("):
        raise AssertionError("a connected poster must refuse only the buyout branch, before the bid is started")
    # Review 392 finding 3: the vendor cap compares the whole posting with the whole stack's vendor value.
    require(step, "StepBuyOne", "VendorStackValue(proto->GetSellPrice(), count)")
    require(pure, "TbHostAhBotBuyerPure.h", "inline std::uint32_t VendorStackValue(")

    # Buy steps run after sell steps under the same per-tick cap and budget.
    sell_at = slice_body.find("StepSellOne(")
    buy_at = slice_body.find("StepBuyOne(")
    if sell_at < 0 or buy_at < 0 or buy_at < sell_at:
        raise AssertionError("buy steps must run after sell steps")
    if "!state.pendingBuy.empty()" not in slice_body:
        raise AssertionError("RunBudgetedSlice must wake on pending buy work")

    # The cycle interval and reload/empty clear the buy queue and the scan; status reports the buyer.
    if "ahBotMinutesBetweenBuyCycle" not in update_body:
        raise AssertionError("Update must roll the buy interval from AiPlayerbot.AhBot.MinutesBetweenBuyCycle")
    for name in ("std::string Reload()", "std::uint32_t Empty()"):
        body = function_body(service, name)
        if "pendingBuy.clear()" not in body:
            raise AssertionError(f"{name} must clear the pending buy queue")
        if "buyCycleActive = false" not in body:
            raise AssertionError(f"{name} must stop walking a buy cycle")
    status_body = function_body(service, "std::string Status()")
    for required in ("Buyer=", "Bought=", "Bids=", "SkippedBid=", "SkippedPrice=", "Spent="):
        if required not in status_body:
            raise AssertionError(f"Status must print {required}")

    # The pure half is core-free and carries the rules the buyer re-checks.
    if "#include" in pure and "runtime/policy/ah/AhBotServicePolicy.h" not in pure:
        raise AssertionError("TbHostAhBotBuyerPure.h may only include the core-free TB policy")
    if "PlayerbotAIConfig.h" in pure or '"Item.h"' in pure or '"AuctionHouseMgr.h"' in pure:
        raise AssertionError("TbHostAhBotBuyerPure.h must stay core-free")
    for required in ("IsBuyCandidate", "IsBuyerCandidate", "IsBidCandidate", "BuyoutTotal", "BuyerAmountFits",
                     "BuyerActFor", "BidRefusedByConfig", "PickCount", "kBuyerScanCap", "OwnerKind",
                     "OwnerKind::Unknown", "ClampBuyerCopper", "BuyScanCursor", "ownerConnected", "bidderConnected",
                     "BuyerStartRefusal"):
        if required not in pure:
            raise AssertionError(f"TbHostAhBotBuyerPure.h is missing {required}")

    # Fair value per unit and the vendor set are exposed by the existing services (no second query).
    if "BuyerFairValuePerUnit" not in pricing_h or "BuyerFairValuePerUnit" not in pricing_cpp:
        raise AssertionError("Pricing must expose BuyerFairValuePerUnit")
    if "CalculateBuyerFairValuePerUnit" not in pricing_cpp:
        raise AssertionError("Pricing::BuyerFairValuePerUnit must use the TB rule")
    if "IsVendorItem" not in pool_h:
        raise AssertionError("ItemPool must expose IsVendorItem")
    if "m_vendorItems = std::move(vendorItems)" not in pool_cpp:
        raise AssertionError("ItemPool::Load must keep the npc_vendor set for IsVendorItem")

    # The two new keys, and the Forever default of the buyer stays off.
    if 'GetBoolDefault("AiPlayerbot.AhBot.Buyer.IncludeBotListings", false)' not in config_cpp:
        raise AssertionError("PlayerbotAIConfig.cpp must read Buyer.IncludeBotListings, default false")
    if 'GetIntDefault("AiPlayerbot.AhBot.Buyer.MinListingAgeSeconds", 300)' not in config_cpp:
        raise AssertionError("PlayerbotAIConfig.cpp must read Buyer.MinListingAgeSeconds, default 300")
    if 'GetBoolDefault("AiPlayerbot.AhBot.Buyer.Enabled", false)' not in config_cpp:
        raise AssertionError("the Forever default of Buyer.Enabled must stay false")
    if not re.search(r"^AiPlayerbot\.AhBot\.Buyer\.Enabled = 0$", conf, re.MULTILINE):
        raise AssertionError("the shipped config must set AiPlayerbot.AhBot.Buyer.Enabled = 0")

    # The generated files agree with the code.
    generated = subprocess.run([sys.executable, os.path.join(ROOT, "forever", "tools", "gen_aiplayerbot_conf.py"), "--check"],
                               cwd=ROOT, capture_output=True, text=True)
    if generated.returncode != 0:
        raise AssertionError("gen_aiplayerbot_conf.py --check failed:\n" + generated.stdout + generated.stderr)


def host_sources():
    found = {}
    for folder, _, names in os.walk(os.path.join(ROOT, "forever", "src")):
        for name in names:
            if name.endswith((".cpp", ".h")):
                rel = os.path.relpath(os.path.join(folder, name), ROOT)
                found[rel] = read(rel)
    return found


def core_text(relative):
    """The core's file at the pin, from FOREVER_CORE or a checkout in the home directory; None when there is none."""
    pin = read("forever/PINNED_CORE").strip()
    home = os.path.expanduser("~")
    for core in (os.environ.get("FOREVER_CORE"), os.path.join(home, "ForeverCore"),
                 os.path.join(home, f"ForeverCore-{pin[:9]}")):
        if not core or not os.path.isdir(core):
            continue
        run = subprocess.run(["git", "-C", core, "show", f"{pin}:{relative}"], capture_output=True, text=True)
        if run.returncode == 0:
            return run.stdout
    return None


def run_check():
    check_buyer_wiring(
        read("forever/src/host/TbHostAhBot.cpp"),
        read("forever/src/host/TbHostGuild.cpp"),
        read("forever/src/host/TbHostAhBotBuyerPure.h"),
        read("forever/src/host/TbHostAhBotPurchase.h"),
        read("CMakeLists.txt"),
        read("forever/sql/characters/2026_12_23_21_tb_ahbot_buyout_old.sql"),
        host_sources(),
        read("forever/src/TbScripts.cpp"),
        read("forever/src/host/TbHostAhBotPricing.h"),
        read("forever/src/host/TbHostAhBotPricing.cpp"),
        read("forever/src/host/TbHostAhBotPool.h"),
        read("forever/src/host/TbHostAhBotPool.cpp"),
        read("ai/playerbot/PlayerbotAIConfig.cpp"),
        read("forever/conf/aiplayerbot.conf.dist"),
        read("docs/server/settings/economy.md"),
        read("forever/docs/AHBOT-304-NOTES.md"),
        read("docs/server/admin-commands.md"),
    )


class TestAhBotBuyerWiring(unittest.TestCase):
    def test_files_exist(self):
        for rel in (
            "forever/src/host/TbHostAhBotBuyerPure.h",
            "forever/src/host/TbHostAhBotPurchase.h",
            "forever/tools/test_ahbot_buyer_policy.cpp",
            "forever/tools/test_ahbot_buyer_purchase.cpp",
        ):
            self.assertTrue(os.path.exists(os.path.join(ROOT, rel)), rel)

    def test_wiring(self):
        run_check()


class TestCoreAtThePin(unittest.TestCase):
    """What the one-transaction buyer rests on. A core update that changes one of these must fail here."""

    def file(self, relative):
        text = core_text(relative)
        if text is None:
            self.skipTest("no core checkout with the pinned commit (set FOREVER_CORE)")
        return text

    def body(self, relative, signature):
        body = function_body(self.file(relative), signature)
        self.assertTrue(body, f"{signature} is gone from {relative}")
        return body

    def test_a_lost_connection_never_splits_a_transaction(self):
        connection = "src/server/database/Database/MySQLConnection.cpp"
        self.assertIn("m_lostInTransaction = true", self.body(connection, "bool MySQLConnection::_LostOpenTransaction()"))
        for signature in ("bool MySQLConnection::Execute(char const* sql)",
                          "bool MySQLConnection::Execute(PreparedStatementBase* stmt)"):
            self.assertIn("_LostOpenTransaction()", self.body(connection, signature))
        self.assertIn("running all {} queries again", self.body(connection, "int MySQLConnection::ExecuteTransaction("))

    def test_the_commit_is_reported_and_a_lost_one_is_not_rerun(self):
        attempt = self.body("src/server/database/Database/MySQLConnection.cpp",
                            "int MySQLConnection::TryExecuteTransaction(")
        lost = attempt[attempt.find("if (!CommitTransaction())"):]
        self.assertIn("return CR_SERVER_LOST;", lost)
        self.assertIn("may or may not have been applied", lost)

    def test_the_async_commit_answers_a_future(self):
        pool = self.body("src/server/database/Database/DatabaseWorkerPool.cpp",
                         "TransactionCallback DatabaseWorkerPool<T>::AsyncCommitTransaction(")
        self.assertIn("std::future<bool> result", pool)
        self.assertIn("return TransactionTask::Execute(conn, transaction);", pool)

    def test_remove_auction_frees_no_item_and_add_without_a_transaction_writes_nothing(self):
        auctions = "src/server/game/AuctionHouse/AuctionHouseMgr.cpp"
        remove = function_body(self.file(auctions),
                               "std::map<uint32, AuctionPosting>::node_type AuctionHouseObject::RemoveAuction(")
        self.assertIn("CHAR_DEL_AUCTION", remove)
        self.assertIn("sAuctionMgr->RemoveAItem(item->GetGUID());", remove)  # untracked, not deleted
        self.assertNotIn("delete ", remove)
        self.assertIn("_itemsByAuctionId.extract(", remove)
        add = self.body(auctions, "void AuctionHouseObject::AddAuction(")
        inserts = add.find("CHAR_INS_AUCTION);")
        self.assertGreater(inserts, add.rfind("if (trans)", 0, inserts))
        self.assertGreater(add.rfind("if (trans)", 0, inserts), 0)

    def test_a_removed_item_is_destroyed_by_its_save(self):
        save = self.body("src/server/game/Entities/Item/Item.cpp", "void Item::SaveToDB(")
        removed = save[save.find("case ITEM_REMOVED:"):save.find("case ITEM_UNCHANGED:")]
        self.assertIn("delete this;", removed)

    def test_a_read_runs_behind_the_transactions_queued_before_it(self):
        # One worker thread runs one io_context that every async transaction and query is posted to, in order.
        pool = "src/server/database/Database/DatabaseWorkerPool.cpp"
        post = "boost::asio::post(_ioContext->get_executor()"
        for signature in ("QueryCallback DatabaseWorkerPool<T>::AsyncQuery(char const* sql)",
                          "TransactionCallback DatabaseWorkerPool<T>::AsyncCommitTransaction(",
                          "void DatabaseWorkerPool<T>::CommitTransaction("):
            self.assertIn(post, self.body(pool, signature))
        connection = self.body("src/server/database/Database/MySQLConnection.cpp",
                               "void MySQLConnection::StartWorkerThread(")
        self.assertIn("std::thread([context] { context->run(); })", connection)
        handlers = self.file("src/server/game/Handlers/AuctionHouseHandler.cpp")
        self.assertNotIn("DirectCommitTransaction", handlers)
        self.assertNotIn("DirectExecute", handlers)

    def test_a_reload_adds_through_add_auction_which_tells_the_scripts(self):
        auctions = "src/server/game/AuctionHouse/AuctionHouseMgr.cpp"
        self.assertIn("auctionHouse->AddAuction(nullptr, std::move(auction));",
                      self.body(auctions, "void AuctionHouseMgr::LoadAuctions()"))
        add = self.body(auctions, "void AuctionHouseObject::AddAuction(")
        self.assertTrue(add.rstrip().endswith("sScriptMgr->OnAuctionAdd(this, addedAuction);\n}"))
        self.assertIn("ASSERT_WITH_SIDE_EFFECTS(_itemsByGuid.emplace(item->GetGUID(), item).second);",
                      self.body(auctions, "void AuctionHouseMgr::AddAItem("))
        self.assertIn("sAuctionMgr->LoadAuctions();", self.file("src/server/scripts/Commands/cs_reload.cpp"))

    def test_the_guard_error_only_fails_the_transaction(self):
        # MySQL 1242 (a subquery returning two rows) is not among the errors the core aborts or reconnects on: the
        # statement fails, the transaction is rolled back and reported as not committed.
        connection = "src/server/database/Database/MySQLConnection.cpp"
        handler = self.body(connection, "bool MySQLConnection::_HandleMySQLErrno(")
        self.assertNotIn("ER_SUBQUERY_NO_1_ROW", handler)
        self.assertIn("return false;", handler[handler.find("default:"):])
        attempt = self.body(connection, "int MySQLConnection::TryExecuteTransaction(")
        self.assertIn("RollbackTransaction();\n            return errorCode;", attempt)
        task = self.body("src/server/database/Database/Transaction.cpp", "bool TransactionTask::Execute(")
        self.assertIn("if (errorCode == ER_LOCK_DEADLOCK)", task)

    def test_a_reload_without_item_rows_deletes_without_telling(self):
        # Why the transaction proves the listing itself: the core's loader deletes a listing whose items it did not
        # get, and no script is told.
        load = self.body("src/server/game/AuctionHouse/AuctionHouseMgr.cpp", "void AuctionHouseMgr::LoadAuctions()")
        gone = load[load.find("has no items"):]
        self.assertLess(gone.find("CHAR_DEL_AUCTION"), gone.find("continue;"))

    def test_the_bid_row_is_the_core_s_own(self):
        statements = self.file("src/server/database/Database/Implementation/CharacterDatabase.cpp")
        self.assertIn('CHAR_UPD_AUCTION_BID, "UPDATE auctionhouse SET bidder = ?, bidAmount = ?, serverFlags = ? '
                      'WHERE id = ?"', statements)

    def test_a_rerun_cannot_mail_twice(self):
        mail = self.body("src/server/game/Mails/Mail.cpp", "void MailDraft::SendMailTo(")
        self.assertIn("uint64 mailId = sObjectMgr->GenerateMailID();", mail)
        sql = self.file("sql/base/characters_database.sql")
        table = sql[sql.find("CREATE TABLE `mail` ("):]
        self.assertIn("PRIMARY KEY (`id`)", table[:table.find(";")])


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        try:
            run_check()
        except AssertionError as error:
            print(f"MUTATION CAUGHT: {error}")
            raise SystemExit(1)
        print("MUTATION NOT CAUGHT")
        raise SystemExit(0)
    unittest.main()

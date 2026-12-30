#!/usr/bin/env python3
"""Wiring pins for the `trade` addon verb (TbAddonTrade.{h,cpp}, TbAddonTradePure.h, TbScripts.cpp)."""

from __future__ import annotations

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host"
PURE = HOST / "TbAddonTradePure.h"
HDR = HOST / "TbAddonTrade.h"
CPP = HOST / "TbAddonTrade.cpp"
SCRIPTS = ROOT / "forever/src/TbScripts.cpp"


def check(mutate: bool = False) -> None:
    pure = PURE.read_text()
    hdr = HDR.read_text()
    cpp = CPP.read_text()
    scripts = SCRIPTS.read_text()

    if mutate:
        cpp = cpp.replace('addon::RegisterVerb("trade"', 'addon::RegisterVerb("disabled"')

    for token in ("ParseTradeArgs", "FindFreeTradeSlot", "DecideTradeTick"):
        assert token in pure, f"TbAddonTradePure.h missing {token}"

    for token in ("RegisterAddonVerbsTrade", "HandleItemTrade", "PlaceItemInOpenTrade"):
        assert token in hdr, f"TbAddonTrade.h missing {token}"

    for token in (
        'addon::RegisterVerb("trade"',
        "HandleInitiateTradeOpcode",
        "HandleBeginTradeOpcode",
        "HandleSetTradeItemOpcode",
        "HandleAcceptTradeOpcode",
        "HandleCancelTradeOpcode",
    ):
        assert token in cpp, f"TbAddonTrade.cpp missing {token}"

    tick = cpp.split("switch (decision.action)", 1)[1].split("for (auto it = g_tradeStates", 1)[0]
    post_accept = tick.split("HandleAcceptTradeOpcode(accept);", 1)[1]
    assert "myTrade = bot->GetTradeData();" in post_accept, (
        "trade services must refresh the window after core handlers")
    do_service = post_accept.split("myTrade = bot->GetTradeData();", 1)[1]
    assert do_service.index("if (myTrade && myTrade->GetSerial() == in.serial") < do_service.index("AutoShareConjured("), (
        "trade services must use the same still-open window")
    disabled = cpp.split("if (!BotMgr::Instance().Enabled())", 1)[1].split("return;", 1)[0]
    assert "g_warlockTrade.clear();" in disabled, "disabling bots must clear the conjured trade state"

    # A hire: the player who hired it may trade, nobody once it is leaving, and the bot's side is asked again at the settle.
    for token in (
        "hiretrade::TradingHirer(",
        "player::DecideOwnerOrHirer(caller, facts)",
        "in.traderAllowed = trader && !hireClosed &&",
        "hiretrade::HireTradesNobody(",
        "ended && hire::IsHireAccount(",
        "life.GetMaster(guid).GetCounter(), life.StartMoney(guid));",
        "value.botGives, value.playerGives) && BotSideMayLeave(bot, myTrade);",
        "poolbags::HireMoneyMayLeave(bot, copper)",
        "item->IsInTrade() || !poolbags::HireItemMayLeave(bot, item)",
    ):
        assert token in cpp, f"TbAddonTrade.cpp missing {token}"
    provision = (HOST / "hire/TbHireProvision.cpp").read_text()
    assert provision.index("BindHireInventory(bot)") < provision.index("SetStartMoney(bot->GetGUID(), bot->GetMoney())"), (
        "the hire's start money is recorded after it is provisioned")
    assert "poolbags::NoteHireMoneyChange(player, amount);" in scripts, "a hire's service charges must be seen"

    # Every way a hire spends money at an order asks the one question; every server charge is marked as a service.
    actions = ROOT / "ai/playerbot/strategy/actions"
    for path, token, count in (
        (HOST / "TbHostTown.cpp", "poolbags::HireMoneyMayLeave(bot,", 3),        # vendor buy, buyback, cash on delivery
        (HOST / "TbHostTown.cpp", "auto const held = TortoiseBots::poolbags::HeldStacks(bot, entry);", 1),   # before it
        (HOST / "TbHostTown.cpp", "poolbags::NoteHireBoughtBack(bot, itemGuid, entry, held)", 1),
        (HOST / "TbHostTaxi.cpp", "poolbags::HireServiceCharge const service(bot);", 1),     # ordered flight
        (HOST / "TbPoolBags.cpp", "hiretrade::SpendOf(t_serviceCharge == bot, bot->IsInFlight(), spent, LegFare(bot))", 1),   # later legs
        (actions / "TradeAction.cpp", "poolbags::HireMoneyMayLeave(bot, copper)", 1),        # gold into the window
        (HOST / "TbHostTown.cpp", "bool const fromPlayer = mail && !mail->COD &&", 1),
        (HOST / "TbHostTown.cpp", "poolbags::HireServiceCharge const service(bot);", 2),   # repair, training
        (actions / "TaxiAction.cpp", "poolbags::HireServiceCharge const service(bot);", 2),  # flight
        (HOST / "TbHostAuction.cpp", "poolbags::HireMoneyMayLeave(bot,", 4),     # two deposits, buyout, commodity
        (HOST / "TbHostMail.cpp", "poolbags::HireMoneyMayLeave(bot,", 2),        # whispered mail, its send
        (HOST / "TbHostGuild.cpp", "poolbags::HireMoneyMayLeave(sender, copper + postage)", 1),
        (HOST / "TbHostGuild.cpp", "poolbags::HireMoneyMayLeave(bot, copper)", 1),          # guild bank
        (HOST / "TbHostGuild.cpp", "poolbags::HireMoneyMayLeave(bot, sWorld->getIntConfig(CONFIG_CHARTER_COST_GUILD))", 1),
        (actions / "BuyAction.cpp", "poolbags::HireMoneyMayLeave(bot, price)", 1),
        (actions / "TalkToQuestGiverAction.cpp", "poolbags::HireMoneyMayLeave(bot, uint64(-money))", 1),
        (HOST / "TbQuestHelpers.h", "poolbags::HireMoneyMayLeave(bot, std::uint64_t(-money))", 1),   # every hand-in
    ):
        found = path.read_text().count(token)
        assert found == count, f"{path.name}: {token} found {found}x, want {count}"

    assert '#include "host/TbAddonTrade.h"' in scripts, "TbScripts.cpp missing TbAddonTrade.h include"
    assert "TortoiseBots::trade::RegisterAddonVerbsTrade();" in scripts, "TbScripts.cpp missing RegisterAddonVerbsTrade()"
    print("OK test_addon_trade_wiring")


if __name__ == "__main__":
    mutate_mode = "--mutate" in sys.argv[1:]
    if mutate_mode:
        try:
            check(mutate=True)
        except AssertionError:
            print("OK mutation failed as expected")
            sys.exit(0)
        print("FAIL mutation did not fail", file=sys.stderr)
        sys.exit(1)
    check(mutate=False)

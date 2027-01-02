// The player commander's run surface (TBF #300 round R3): `.bot run <start|stop|pause|resume|status|events>`. The binding
// names the lead bot, so the caller never types the GameMaster surface's `<leader>` word; the run is started, paused and stopped
// through the same engine entry points `.tb run` uses (PreflightStart/StartRun/StartPlayerLedRun, PreflightRunControl and
// StopRun/PauseRun/ResumeRun). The preflight checks the lead bot's ownership for ordinary runs and the tank for a guide.
#include "host/TbLiveKeys.h"
#include "host/player/TbLogoutHireReplyPure.h"
#include "host/player/TbPlayerCommander.h"
#include "host/player/TbPlayerGmContext.h"
#include "host/player/TbPlayerCmd.h"
#include "host/player/TbPlayerCommanderPure.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "Chat.h"
#include "Config.h"
#include "GameTime.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"

#include "ai/playerbot/DungeonPlanMgr.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "TbBotMgr.h"
#include "host/TbH3.h"
#include "host/cmd/TbCmdBinding.h"
#include "host/run/TbPlanUnits.h"
#include "host/run/TbRun.h"
#include "host/run/TbRunFacts.h"
#include "host/run/TbRunFactsPure.h"
#include "host/run/TbRunMidBind.h"
#include "host/TbEngineMapPure.h"
#include "host/run/TbRunOrders.h"
#include "runtime/DungeonRunPolicy.h"
#include "runtime/PlayerLedPolicy.h"
#include "slice/SliceHybridPolicy.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace player
{
namespace cmdr
{
namespace
{
std::string UsageText()
{
    return ".bot run start [<plan>] [from step <N> | from leg <leg>] [until boss|step <N>|leg <leg>] [lead=player] [tank <Bot>] | "
           "stop [reason] | pause | resume | skip | status | events [since=<seq>] | list | mode | here - the verbs: " +
           PlayerRunVerbList();
}

std::string JoinWords(std::vector<std::string> const& words, std::size_t from = 0)
{
    std::string joined;
    for (std::size_t i = from; i < words.size(); ++i)
        joined += (joined.empty() ? "" : " ") + words[i];
    return joined;
}

// The engine's refusals are written for the GameMaster surface in a few places (a start's `.tb run stop` hint). A player reads the
// same sentence with the surface they can type.
std::string PlayerWords(std::string text)
{
    std::string const from = ".tb run";
    std::string const to = ".bot run";
    for (std::size_t pos = text.find(from); pos != std::string::npos; pos = text.find(from, pos + to.size()))
        text.replace(pos, from.size(), to);
    return TortoiseBots::playercmd::PlayerUngroupWords(std::move(text));
}

void RefuseRun(Player* player, std::string const& intent, std::string code, std::string text)
{
    Emit(player, Refused(intent, std::move(code), PlayerWords(std::move(text))));
}

std::string StepText(run::RunRec const& rec)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    std::size_t const steps = plan ? plan->steps.size() : 0;
    std::string out = "step " + std::to_string(steps && rec.run.step < steps ? rec.run.step + 1 : std::min(rec.run.step, steps)) +
        "/" + std::to_string(steps);
    if (plan && rec.run.step < steps && !rec.pl.guide)     // the guide shows no row kind or leg name
    {
        ai::PlanStep const& step = plan->steps[rec.run.step];
        out += " (" + std::string(ai::PlanStepKindName(step.kind));
        std::string const& leg = plan->LegName(step.leg);
        if (!leg.empty())
            out += " " + leg;
        out += ")";
    }
    return out;
}

std::string RunText(run::RunRec const& rec)
{
    std::string const state = run::StateName(rec);
    std::string line = "TortoiseBots: run " + rec.leaderName + ": " + rec.planName + " " + state;
    if (run::IsPlayerLed(rec))
        line += " (player-led)";
    line += ", " + StepText(rec);
    std::string const until = DungeonRun::UntilLabel(rec.run);
    if (!until.empty())
        line += "; " + until;
    std::string const skips = DungeonRun::SkipCount(rec.run);
    if (!skips.empty())
        line += "; " + skips;
    std::string const why = RunStatusWhy(state, run::IsPlayerLed(rec), rec.stopReason, rec.run.note);
    if (!why.empty())
        line += " - " + PlayerRunReason(DungeonRun::PlayerPackPauseNote(why));
    line = PlayerWords(std::move(line));
    if (rec.guideRaid)
        return run::guide::ChatLine(std::move(line));
    return line;
}

std::string EventText(run::RunRec const& rec, run::RunEvent const& event)
{
    std::string line = "TortoiseBots: run " + rec.leaderName + " #" + std::to_string(event.seq) + " +" +
        std::to_string(event.tMs / 1000u) + "s " + event.kind;
    if (event.step >= 0)
        line += " step=" + std::to_string(event.step + 1);
    if (event.leg >= 0)
        line += " leg=" + std::to_string(event.leg);
    if (event.unit >= 0)
        line += " unit=" + std::to_string(event.unit);
    if (!event.why.empty())
        line += " " + PlayerRunReason(DungeonRun::PlayerPackPauseNote(event.why), event.kind != "leave-later");
    if (rec.guideRaid)
        return run::guide::ChatLine(std::move(line));
    return line;
}

// The run the caller may read or drive: the binding lead's bot-led run, else the caller's own player-led run. A run another
// commander started on the same lead bot is reached through that commander, never here.
run::RunRec* FindRun(Player* player, ObjectGuid lead)
{
    // The caller's own player-led run first: it is keyed by the tank, which need not be the binding's lead.
    run::RunRec* ended = nullptr;
    for (run::RunRec* rec : run::All())
        if (rec->commander == player->GetGUID())
        {
            if (!run::Ended(*rec))
                return rec;
            ended = ended ? ended : rec;
        }
    if (run::RunRec* rec = run::Find(lead))
        if (rec->commander.IsEmpty())
            return rec;
    return ended;
}

// The plan the start names, or the one plan of the map when it names none.
bool ResolvePlan(ai::DungeonPlanTable& table, std::string const& typed, std::uint32_t map,
    ai::DungeonPlan const*& plan, std::string& code, std::string& detail)
{
    if (!table.Sealed())
    {
        code = "not-loaded";
        detail = "the dungeon plans are not loaded";
        return false;
    }
    if (!typed.empty())
    {
        plan = run::FindPlan(table, typed);
        if (!plan)
        {
            code = "no-plan";
            detail = typed + " is not a loaded dungeon plan";
            return false;
        }
        return true;
    }
    std::vector<std::string> const names = table.PlansOnMap(map);
    if (names.empty())
    {
        code = "no-plan";
        detail = "no dungeon plan is loaded for this map";
        return false;
    }
    if (names.size() > 1)
    {
        code = "no-plan";
        detail = "several plans fit this map: name one (" + JoinWords(names) + ")";
        return false;
    }
    plan = table.Find(names.front());
    if (!plan)
    {
        code = "no-plan";
        detail = "the dungeon plan table changed: try again";
        return false;
    }
    return true;
}

struct StartWords
{
    bool ok = true;
    std::string code;
    std::string text;
    std::string plan;
    std::vector<std::string> fromWords;
    bool playerLed = false;
    std::string tankName;
    DungeonRun::UntilArgs until;
};

// `start [<plan>] [from ...] [lead=player [tank <Bot>]]`: the two modifiers are taken out wherever they stand, the plan is the
// first word that is not `from`, and the placed-start words are what remains.
StartWords ReadStartWords(std::vector<std::string> const& words, bool autoBound = false)
{
    StartWords out;
    bool haveLead = false;
    for (std::size_t i = 1; i < words.size(); ++i)
    {
        std::string const lower = LowerWord(words[i]);
        if (lower.compare(0, 5, "lead=") == 0 || lower == "player")
        {
            if (haveLead || (lower != "lead=player" && lower != "lead=bot" && lower != "player"))
            {
                out.ok = false;
                out.code = "usage";
                out.text = "lead= takes player or bot once: .bot run start [<plan>] [lead=player [tank <Bot>]]";
                return out;
            }
            haveLead = true;
            out.playerLed = lower != "lead=bot";
            continue;
        }
        if (lower == "tank")
        {
            if (i + 1 >= words.size() || !out.tankName.empty())
            {
                out.ok = false;
                out.code = "usage";
                out.text = "tank names one bot of your party: .bot run start [<plan>] lead=player [tank <Bot>]";
                return out;
            }
            out.tankName = words[++i];
            continue;
        }
        out.fromWords.push_back(words[i]);
    }
    // A start that bound the party itself took `tank <Bot>` as the binding's lead, so the bot-led run is led by it.
    if (!out.playerLed && !out.tankName.empty() && !autoBound)
    {
        out.ok = false;
        out.code = "usage";
        out.text = "tank is for a player-led run: add lead=player, or leave the tank out";
        return out;
    }
    // `until boss|step N|leg L` is taken out of the words wherever it stands; the rest is the plan and the placed start.
    {
        std::string joined;
        for (std::string const& word : out.fromWords)
            joined += (joined.empty() ? "" : " ") + LowerWord(word);
        out.until = DungeonRun::TakeUntil(joined);
        if (!out.until.ok)
        {
            out.ok = false;
            out.code = "usage";
            out.text = "until takes boss, step <N> or leg <name|N>: .bot run start [<plan>] until boss";
            return out;
        }
        if (out.playerLed && out.until.given)
        {
            out.ok = false;
            out.code = "unsupported";
            out.text = "until is for bot-led runs: a player-led run follows you";
            return out;
        }
        out.fromWords.clear();
        std::string const& rest = out.until.rest;
        std::size_t at = 0;
        while (at < rest.size())
        {
            std::size_t end = rest.find(' ', at);
            if (end == std::string::npos)
                end = rest.size();
            if (end > at)
                out.fromWords.push_back(rest.substr(at, end - at));
            at = end + 1;
        }
    }
    if (!out.fromWords.empty() && LowerWord(out.fromWords.front()) != "from")
    {
        out.plan = out.fromWords.front();
        out.fromWords.erase(out.fromWords.begin());
    }
    if (out.playerLed && !out.fromWords.empty())
    {
        out.ok = false;
        out.code = "unsupported";
        out.text = "a player-led run follows you: from is not part of it";
        return out;
    }
    return out;
}

// The placed-start words (`from step <N>` / `from leg <leg>`) read against `plan`; none is a start from the beginning.
bool ReadFromWords(ai::DungeonPlan const& plan, std::vector<std::string> const& fromWords, DungeonRun::StartFrom& from, std::string& fromValue)
{
    if (fromWords.empty())
        return true;
    std::string joined = plan.name;
    for (std::string const& word : fromWords)
        joined += " " + LowerWord(word);
    DungeonRun::StartArgs const parsed = DungeonRun::ParseStartArgs(joined);
    if (!parsed.ok || parsed.from == DungeonRun::StartFrom::Beginning || LowerWord(parsed.plan) != LowerWord(plan.name))
        return false;
    from = parsed.from;
    fromValue = parsed.value;
    return true;
}

// The player-tank guide for this start (run::guide::Wanted): he leads his party and is its tank.
bool WantsGuide(Player* player, std::vector<std::string> const& words, bool ownBinding = false,
    ObjectGuid lead = ObjectGuid::Empty)
{
    bool namesOther = false;
    for (std::size_t i = 1; i + 1 < words.size(); ++i)
        if (LowerWord(words[i]) == "tank" && LowerWord(words[i + 1]) != LowerWord(player->GetName()))
            namesOther = true;
    bool botCanTank = false;
    Group* const group = player->GetGroup();
    bool const leads = group && group->GetLeaderGUID() == player->GetGUID();
    if (group)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* const member = ObjectAccessor::FindPlayer(slot.guid); member && BotMgr::Instance().IsBot(slot.guid))
                botCanTank = botCanTank || (slice::hybrid::CanLeadRun(unsigned(member->GetClass())) && run::IsTankMember(member));
    // His last run on this lead was his guide: a plain start is that run again (the guide's end line says to type it).
    run::RunRec const* const last = lead.IsEmpty() ? nullptr : run::Find(lead);
    bool const again = last && last->pl.guide && last->commander == player->GetGUID();
    return run::guide::Wanted(run::PlayerTankGuideOn(), leads, ownBinding, NamesSelfAsTank(words, player->GetName()) || again,
        namesOther, botCanTank, slice::hybrid::CanLeadRun(unsigned(player->GetClass())), PlayerbotAI::IsTank(player));
}

bool RaidGuideAvailable(Player* player, Group const* group)
{
    Map const* const map = player->FindMap();
    return run::guide::CheckStart(run::PlayerTankGuideOn(), run::PlayerTankGuideRaidOn(), true,
        group && group->isRaidGroup(), map && map->IsRaid()) == run::guide::StartGate::Raid;
}

// With the guide on, someone whose class can tank is not told that a player cannot: he is told how to.
std::string NeedsTankText(Player* player)
{
    Group* const group = player->GetGroup();
    bool const raid = group && group->isRaidGroup();
    if (!run::PlayerTankGuideOn() || (raid && !RaidGuideAvailable(player, group)) ||
        !slice::hybrid::CanLeadRun(unsigned(player->GetClass())))
        return kRunNeedsBotTank;
    if (raid)
        return "This run has no tank yet. To tank it yourself, lead the raid and type .bot run start [<plan>] tank " +
            std::string(player->GetName()) + ".";
    return "This run has no tank yet. To tank it yourself, lead the party and type .bot run start [<plan>] tank " +
        std::string(player->GetName()) + ". Or make a warrior, druid or paladin bot of your party the tank: "
        ".bot run start [<plan>] tank <Bot>.";
}

// The bot a guide run is filed under: any bot of the party, a healer last.
std::string GuideKeyBot(Player* player)
{
    std::string name;
    if (Group* const group = player->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* const member = ObjectAccessor::FindPlayer(slot.guid); member && BotMgr::Instance().IsBot(slot.guid))
            {
                if (!PlayerbotAI::IsHeal(member))
                    return member->GetName();
                name = member->GetName();
            }
    return name;
}

bool StartGuide(Player* player, Player* keyBot, ai::DungeonPlan const* plan, StartWords const& start)
{
    if (!start.fromWords.empty() || start.until.given)
    {
        RefuseRun(player, "run start", "unsupported", "the player-tank guide starts at the first open step: leave out from and until");
        return false;
    }
    run::StartOutcome const started = run::StartGuideRun(player, keyBot, plan, GameTime::GetGameTimeMS());
    if (!started.code.empty())
    {
        RefuseRun(player, "run start", started.code, started.detail);
        return false;
    }
    Outcome outcome;
    outcome.intent = "run start";
    outcome.scope = "party";
    outcome.count = static_cast<std::uint32_t>(started.rec->bound.size() + 1);
    outcome.detail = started.rec->planName;
    outcome.lines.push_back(RunText(*started.rec));
    Emit(player, outcome);
    return true;
}

// `tank <own name>`: the starter is no bot, and a run's tank is one (NeedsTankText), except in the guide.
bool RefuseSelfAsTank(Player* player, std::vector<std::string> const& words)
{
    if (!NamesSelfAsTank(words, player->GetName()) || WantsGuide(player, words))
        return false;
    RefuseRun(player, "run start", "tank-not-bot", NeedsTankText(player));
    return true;
}

// What a start's words alone can refuse, checked before a start binds the caller's party: the modifiers, a named plan, the placed-start
// words against it. A plan left to the map is resolved by StartRun on the lead's map, which only the binding names.
bool CheckStartWords(Player* player, std::vector<std::string> const& words)
{
    if (RefuseSelfAsTank(player, words))
        return false;
    StartWords const start = ReadStartWords(words, true);
    if (!start.ok)
    {
        RefuseRun(player, "run start", start.code, start.text);
        return false;
    }
    if (start.plan.empty())
        return true;
    ai::DungeonPlanTable& table = ai::GetDungeonPlans();
    ai::DungeonPlan const* plan = nullptr;
    std::string code, detail;
    if (!ResolvePlan(table, start.plan, player->GetMapId(), plan, code, detail))
    {
        RefuseRun(player, "run start", code, detail);
        return false;
    }
    DungeonRun::StartFrom from = DungeonRun::StartFrom::Beginning;
    std::string fromValue;
    if (!ReadFromWords(*plan, start.fromWords, from, fromValue))
    {
        RefuseRun(player, "run start", "unexpected-argument", start.fromWords.front());
        return false;
    }
    return true;
}

// The one start: the same plan lookup, placed-start parse and preflight `.tb run start` makes, with the binding's lead (or the
// named tank) as the leader.
bool StartRun(Player* player, ObjectGuid leadGuid, std::vector<std::string> const& words, bool autoBound)
{
    if (RefuseSelfAsTank(player, words))
        return false;
    bool const guided = WantsGuide(player, words, !autoBound, leadGuid);
    StartWords const start = ReadStartWords(words, autoBound || guided);
    if (!start.ok)
    {
        RefuseRun(player, "run start", start.code, start.text);
        return false;
    }

    Player* lead = ObjectAccessor::FindPlayer(leadGuid);
    if (!lead || !lead->IsInWorld())
    {
        RefuseRun(player, "run start", "lead-unavailable", "the lead bot of your binding is not in the world");
        return false;
    }

    Player* tank = lead;
    if (start.playerLed && !start.tankName.empty())
    {
        tank = h3::FindOnline(start.tankName);
        if (!tank)
        {
            RefuseRun(player, "run start", "no-bot", start.tankName + " is not an online bot");
            return false;
        }
    }

    ai::DungeonPlanTable& table = ai::GetDungeonPlans();
    ai::DungeonPlan const* plan = nullptr;
    std::string code, detail;
    std::uint32_t const planMap = start.playerLed ? player->GetMapId() : lead->GetMapId();
    if (!ResolvePlan(table, start.plan, planMap, plan, code, detail))
    {
        RefuseRun(player, "run start", code, detail);
        return false;
    }

    DungeonRun::StartFrom from = DungeonRun::StartFrom::Beginning;
    std::string fromValue;
    if (!ReadFromWords(*plan, start.fromWords, from, fromValue))
    {
        RefuseRun(player, "run start", "unexpected-argument", start.fromWords.front());
        return false;
    }
    if (guided)
        return StartGuide(player, lead, plan, start);

    ChatHandler handler(player->GetSession());
    std::string const leaderName = tank->GetName();
    run::StartPreflight const check = run::PreflightStart(&handler, tank, leaderName, plan->name, from, fromValue, start.until, nullptr, true);
    if (!check.code.empty())
    {
        RefuseRun(player, "run start", check.code, check.detail);
        return false;
    }

    std::size_t startFrom = check.fromStep;
    std::size_t walkFrom = static_cast<std::size_t>(-1);
    std::string midBindLine;
    bool const midBindOn = tbhost::livekeys::Get().midBindResume;
    if (midBindOn && from == DungeonRun::StartFrom::Beginning && !start.until.given)
    {
        Player* const spot = start.playerLed ? player : lead;
        Map* const map = spot ? spot->GetMap() : nullptr;
        Group* const group = spot ? spot->GetGroup() : nullptr;
        bool const onPlanMap = spot && spot->IsInWorld() && map && spot->GetMapId() == check.plan->map;
        std::vector<run::midbind::StepObs> const obs = run::ReadMidBindSteps(map, *check.plan, spot, group);
        run::midbind::StartPick const pick = run::midbind::ChooseStart(obs, onPlanMap,
            spot ? spot->GetPositionX() : 0.0f, spot ? spot->GetPositionY() : 0.0f, spot ? spot->GetPositionZ() : 0.0f,
            sPlayerbotAIConfig.reactDistance);
        if (pick.use)
        {
            std::size_t resolved = startFrom;
            if (run::facts::ResolvePlacedStart(*check.plan, DungeonRun::StartFrom::Step, std::to_string(pick.start), resolved) ==
                DungeonRun::FromResult::Ok)
            {
                startFrom = resolved;
                walkFrom = pick.walkFrom;
                midBindLine = run::midbind::StartLine(startFrom, check.plan->steps.size(),
                    run::MidBindStepName(check.plan->steps[startFrom]));
            }
            else
                midBindLine = "starting at step 1";
        }
        else if (pick.why == "every step reads cleared")
        {
            RefuseRun(player, "run start", "all-cleared",
                "every step of " + check.plan->name + " is already cleared; nothing to run");
            return false;
        }
        else
            midBindLine = pick.why;
    }

    std::uint32_t const nowMs = GameTime::GetGameTimeMS();
    run::StartOutcome const started = start.playerLed
        ? run::StartPlayerLedRun(player, tank, check.plan, nowMs, startFrom)
        : run::StartRun(lead, check.plan, nowMs, startFrom, check.untilStep, check.untilText, walkFrom, false, nullptr, true);
    if (!started.code.empty())
    {
        RefuseRun(player, "run start", started.code, started.detail);
        return false;
    }

    Outcome outcome;
    outcome.intent = "run start";
    outcome.scope = "party";
    outcome.count = started.rec ? static_cast<std::uint32_t>(started.rec->bound.size() + 1) : 0;
    outcome.detail = started.rec ? started.rec->planName : check.plan->name;
    if (started.rec)
        outcome.lines.push_back(RunText(*started.rec));
    if (!midBindLine.empty())
        outcome.lines.push_back(PlayerWords("TortoiseBots: run start: " + midBindLine));
    if (!started.warn.empty())
        outcome.lines.push_back(PlayerWords("TortoiseBots: run start: " + started.warn));
    // Members far off are said once: the run would otherwise start in silence and wait for them.
    if (Player* const spot = start.playerLed ? player : lead; spot && spot->GetGroup())
    {
        std::vector<std::string> farOff;
        for (Group::MemberSlot const& slot : spot->GetGroup()->GetMemberSlots())
            if (Player* const member = ObjectAccessor::FindPlayer(slot.guid); member && member != spot &&
                (member->GetMap() != spot->GetMap() || member->GetExactDist(spot) > TortoiseBots::kEntrySummonYd))
                farOff.push_back(member->GetName());
        if (std::string const line = TortoiseBots::FarMembersLine(farOff); !line.empty())
            outcome.lines.push_back(PlayerWords("TortoiseBots: run start: " + line));
    }
    Emit(player, outcome);
    return true;
}

void ControlRun(Player* player, ObjectGuid leadGuid, std::string const& verb, std::vector<std::string> const& words)
{
    std::string const intent = "run " + verb;
    run::RunRec* rec = FindRun(player, leadGuid);
    if (!rec)
    {
        // `.bot run mode` answers no run too (TB's line), rather than a refusal.
        if (verb == "mode")
        {
            Outcome outcome;
            outcome.intent = intent;
            outcome.scope = "party";
            outcome.lines.push_back("TortoiseBots: run mode: " + PlayerLed::ModeText(PlayerLed::State(), false));
            Emit(player, outcome);
            return;
        }
        RefuseRun(player, intent, "no-run", "no run is going; start one with .bot run start [<plan>]");
        return;
    }

    ChatHandler handler(player->GetSession());
    std::string code, detail;
    if (!run::PreflightRunControl(&handler, rec, rec->leaderName, code, detail))
    {
        RefuseRun(player, intent, code, detail);
        return;
    }

    std::uint32_t const nowMs = GameTime::GetGameTimeMS();
    Outcome outcome;
    outcome.intent = intent;
    outcome.scope = "party";
    if (verb == "stop")
    {
        std::string reason = JoinWords(words, 1);
        run::StopOutcome const stopped = run::StopRun(*rec, nowMs, reason.empty() ? std::string("by .bot run stop") : reason);
        if (!stopped.code.empty())
        {
            RefuseRun(player, intent, stopped.code, stopped.detail);
            return;
        }
        outcome.lines.push_back(stopped.pending
            ? "TortoiseBots: run stop: the run is stopped; the party is in a fight, so it is released when the fight ends"
            : RunText(*rec));
    }
    else if (verb == "pause")
    {
        run::StateOutcome const paused = run::PauseRun(*rec, nowMs);
        if (!paused.code.empty())
        {
            RefuseRun(player, intent, paused.code, paused.detail);
            return;
        }
        outcome.lines.push_back(RunText(*rec));
    }
    else if (verb == "resume")
    {
        run::StateOutcome const resumed = run::ResumeRun(*rec, nowMs);
        if (!resumed.code.empty())
        {
            RefuseRun(player, intent, resumed.code, resumed.detail);
            return;
        }
        outcome.lines.push_back(RunText(*rec));
    }
    else if (verb == "skip")
    {
        run::SkipOutcome const skipped = run::SkipRun(*rec, nowMs, player);
        if (!skipped.code.empty())
        {
            RefuseRun(player, intent, skipped.code, skipped.detail);
            return;
        }
        if (!rec->pl.guide)
            outcome.lines.push_back(RunText(*rec));
    }
    else if (verb == "mode")
    {
        outcome.lines.push_back("TortoiseBots: run mode: " + PlayerLed::ModeText(rec->pl, true));
    }
    else if (verb == "status")
    {
        outcome.lines.push_back(RunText(*rec));
    }
    else if (verb == "events")
    {
        std::uint32_t since = 0;
        for (std::size_t i = 1; i < words.size(); ++i)
        {
            std::string const word = LowerWord(words[i]);
            if (word.compare(0, 6, "since=") != 0)
            {
                RefuseRun(player, intent, "unexpected-argument", words[i]);
                return;
            }
            std::string const value = word.substr(6);
            bool digits = !value.empty() && value.size() <= 9;
            for (char c : value)
                if (!std::isdigit(static_cast<unsigned char>(c)))
                    digits = false;
            if (!digits)
            {
                RefuseRun(player, intent, "bad-argument", "since= takes the number of an event");
                return;
            }
            since = static_cast<std::uint32_t>(std::strtoul(value.c_str(), nullptr, 10));
        }
        for (run::RunEvent const& event : rec->events)
        {
            if (event.seq <= since)
                continue;
            outcome.lines.push_back(EventText(*rec, event));
            ++outcome.count;
        }
        if (outcome.lines.empty())
            outcome.lines.push_back("TortoiseBots: run " + rec->leaderName + ": no events" + (since ? " after that number" : " yet"));
    }
    Emit(player, outcome);
}
// `.bot run list` and `.bot run here`: the loaded plans (with a run's legs), and the plan whose route passes nearest the player
// (TB's `.bot run list` / `.bot run here`; the addon's RUN_HERE answers the same shape).
void ShowInfo(Player* player, std::string const& verb)
{
    Outcome outcome;
    outcome.intent = "run " + verb;
    outcome.scope = "plans";
    ai::DungeonPlanTable& table = ai::GetDungeonPlans();
    if (!table.Sealed())
    {
        RefuseRun(player, outcome.intent, "not-loaded", "the dungeon plans are not loaded");
        return;
    }
    if (verb == "list")
    {
        std::vector<ai::DungeonPlan const*> plans = table.All();
        std::sort(plans.begin(), plans.end(), [](ai::DungeonPlan const* a, ai::DungeonPlan const* b) { return a->name < b->name; });
        std::string line = "TortoiseBots: dungeon plans: ";
        if (plans.empty())
            line += "none loaded";
        for (ai::DungeonPlan const* plan : plans)
        {
            if (plan != plans.front())
                line += "; ";
            line += plan->name + " (map " + std::to_string(plan->map) + ", " + std::to_string(run::LegsOf(*plan).size()) + " legs, " +
                std::to_string(plan->steps.size()) + " steps)";
        }
        outcome.lines.push_back(line);
        outcome.count = static_cast<std::uint32_t>(plans.size());
        Emit(player, outcome);
        return;
    }
    // here: the plan whose route passes nearest the player on his map (a dungeon with wings has one per wing).
    ai::DungeonPlan const* best = nullptr;
    float bestYd = 0.0f;
    for (ai::DungeonPlan const* plan : table.All())
    {
        if (plan->map != player->GetMapId())
            continue;
        for (ai::PlanStep const& step : plan->steps)
        {
            if (step.x == 0.0f && step.y == 0.0f && step.z == 0.0f)
                continue;
            float const yd = player->GetDistance(step.x, step.y, step.z);
            if (!best || yd < bestYd)
            {
                best = plan;
                bestYd = yd;
            }
        }
    }
    if (!best)
        outcome.lines.push_back("TortoiseBots: run plan here: none for this map");
    else
        outcome.lines.push_back("TortoiseBots: run plan here: " + best->name + " (" + std::to_string(std::uint32_t(bestYd)) +
            " yd from its route)");
    Emit(player, outcome);
}
} // namespace

bool HandleRunCommand(Player* player, std::string_view tail)
{
    if (!player)
        return false;

    h3::Words const args = h3::Split(tail);
    bool const hasToken = OrderHasToken(args.w) || args.badToken || !args.token.empty();
    if (hasToken)
    {
        Emit(player, Refused("run", "usage", ::TortoiseBots::player::BotOrGmText(
            ::TortoiseBots::player::CallerIsGameMaster(player), "tokens are for .tb", "tokens are not part of .bot run")));
        return true;
    }
    if (args.w.empty())
    {
        Emit(player, Refused("run", "usage", UsageText()));
        return true;
    }

    std::string const verb = LowerWord(args.w[0]);
    if (!IsPlayerRunVerb(verb))
    {
        Emit(player, IsNonPlayerRunWord(verb)
            ? Refused("run " + verb, "unsupported", verb + " is not part of .bot run; .bot help lists the run verbs")
            : Refused("run " + verb, "unknown-verb", verb + " is not a .bot run verb; try .bot help"));
        return true;
    }

    // `.bot run list` and `.bot run here` read the plans and where the player stands: no binding is needed (TB's rule).
    if (verb == "list" || verb == "here")
    {
        if (args.w.size() > 1)
        {
            Emit(player, Refused("run " + verb, "unexpected-argument", args.w[1]));
            return true;
        }
        ShowInfo(player, verb);
        return true;
    }

    RunFacts facts;
    facts.gates = Gates();
    facts.verb = verb;
    ObjectGuid lead;
    std::vector<ObjectGuid> members;
    if (cmd::ResolveBinding(player->GetGUID(), lead, members))
    {
        RC::BindingKind kind = RC::BindingKind::Remote;
        if (cmd::BindingKindOf(player->GetGUID(), kind))
        {
            facts.bound = true;
            facts.kind = kind;
        }
    }

    // A start runs DriveStart (TbPlayerCommanderPure.h): with no binding it checks the start's words, then binds the caller's own party (`.bot commander bind party`,
    // its lead the `tank <Bot>` named on the start, else the one bot that can tank), only when that start could run at all, and releases
    // that binding again, with no order to any bot, when the start is then refused. Only the bind's human line is said: the start answers
    // the one ACK/ERR.
    if (verb == "start")
    {
        struct HostOps
        {
            Player* player;
            std::vector<std::string> const& words;
            ObjectGuid& lead;
            std::vector<ObjectGuid>& members;

            bool CheckWords() { return CheckStartWords(player, words); }
            bool BindParty()
            {
                std::string tankName;
                for (std::size_t i = 1; i + 1 < words.size(); ++i)
                    if (LowerWord(words[i]) == "tank")
                        tankName = words[i + 1];
                bool const guide = WantsGuide(player, words);
                if (guide)
                {
                    if (std::string const detail = run::GuideCommanderRefusal(player, true); !detail.empty())
                    {
                        RefuseRun(player, "run start", "not-commanded", detail);
                        return false;
                    }
                    tankName = GuideKeyBot(player);     // the binding needs a bot; he stays the tank
                }
                Outcome const bound = guide && RaidGuideAvailable(player, player->GetGroup()) ?
                    BindOwnParty(player, tankName, true) : BindOwnParty(player, tankName);
                if (!bound.ok)
                {
                    if (bound.code == "party-no-tank")
                    {
                        RefuseRun(player, "run start", bound.code, NeedsTankText(player));
                        return false;
                    }
                    std::string text = bound.message;
                    std::size_t const hint = text.find(kPartyBindHint);
                    if (hint != std::string::npos)
                        text.replace(hint, std::string(kPartyBindHint).size(), "Name the tank: .bot run start [<plan>] tank <Bot>");
                    RefuseRun(player, "run start", bound.code, "your party could not be bound: " + text);
                    return false;
                }
                for (std::string const& line : bound.lines)
                    Say(player, line);
                return true;
            }
            bool ReadBinding(RunFacts& facts)
            {
                facts.bound = cmd::ResolveBinding(player->GetGUID(), lead, members) && cmd::BindingKindOf(player->GetGUID(), facts.kind);
                return facts.bound;
            }
            void Refuse(RunDecision const& decision) { RefuseRun(player, "run start", decision.code, decision.text); }
            void RefuseUnread() { RefuseRun(player, "run start", "not-bound", "your party was bound, but the binding could not be read back"); }
            bool Start(bool autoBound) { return StartRun(player, lead, words, autoBound); }
            void Release()
            {
                std::string const line = ReleaseAutoBind(player);
                if (!line.empty())
                    Say(player, line);
            }
        } ops{ player, args.w, lead, members };
        Group* const own = facts.bound ? player->GetGroup() : nullptr;
        run::RunRec const* const held = own ? run::Find(lead) : nullptr;
        bool const theseBots = own && own->IsMember(lead) &&
            std::all_of(members.begin(), members.end(), [own](ObjectGuid const& guid) { return own->IsMember(guid); });
        // A run of his own keyed by another tank holds the binding too.
        std::vector<run::RunRec*> const runs = run::All();
        bool const liveRun = (held && !run::Ended(*held)) || std::any_of(runs.begin(), runs.end(),
            [player](run::RunRec const* rec) { return rec->commander == player->GetGUID() && !run::Ended(*rec); });
        if (own && StaleStartBinding(own->IsLeader(player->GetGUID()), theseBots, run::LeadsRunParty(own, lead), liveRun,
                AutoBindsParty(verb, false, true, facts.gates)))
        {
            if (!CheckStartWords(player, args.w))
                return true;                                     // a typo keeps his binding
            if (!ReleaseAutoBind(player).empty())
            {
                Say(player, "TortoiseBots: commander: your old binding no longer matched your party and is dropped");
                facts.bound = false;
            }
        }
        DriveStart(facts, player->GetGroup() != nullptr, ops);
        return true;
    }

    RunDecision const decision = JudgeRun(facts);
    if (decision.refusal != RunRefusal::None)
    {
        RefuseRun(player, "run " + verb, decision.code, decision.text);
        return true;
    }
    ControlRun(player, lead, verb, args.w);
    return true;
}
}
}
}

#else   // no engine: `.bot` stays the core's, and the run surface answers nothing

namespace TortoiseBots
{
namespace player
{
namespace cmdr
{
bool HandleRunCommand(Player*, std::string_view) { return false; }
}
}
}

#endif

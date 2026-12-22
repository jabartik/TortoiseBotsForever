#include "host/TbHostCamp.h"
// Before the engine headers: their sLog would replace the core logger this header logs with.
#include "host/TbWorldWrite.h"

#include "playerbot/playerbot.h"
#include "playerbot/CampMgr.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/policy/rpg/CampPolicy.h"
#include "playerbot/policy/rpg/CampSpotLoaderPolicy.h"
#include "playerbot/strategy/actions/RpgCampAction.h"
#include "PlayerbotAIStorage.h"
#include "TbBotMgr.h"
#include "host/TbAddonInfoPure.h"
#include "host/TbUnitHelpers.h"
#include "host/TbWorldQueryHelpers.h"

#include "CharacterCache.h"
#include "Chat.h"
#include "DB2Stores.h"
#include "DatabaseEnv.h"
#include "GameObject.h"
#include "Group.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Timer.h"

#include <algorithm>
#include <list>
#include <optional>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace tbhost
{
namespace camp
{
namespace
{
constexpr float kShowRangeYd = 60.0f;
constexpr float kNowSpotRangeYd = 300.0f;

std::vector<std::string> Words(std::string const& text)
{
    std::vector<std::string> words;
    std::istringstream in(text);
    std::string word;
    while (in >> word)
        words.push_back(word);
    return words;
}

std::string Lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return text;
}

void Say(ChatHandler* handler, std::string const& text)
{
    handler->PSendSysMessage("TortoiseBots: camp: %s", text.c_str());
}

bool Fail(ChatHandler* handler, std::string const& text)
{
    Say(handler, text);
    handler->SetSentErrorMessage(true);
    return false;
}

std::string ZoneLabel(uint32 zoneId)
{
    std::string name = AreaNameOrEmptyCompat(sAreaTableStore.LookupEntry(zoneId));
    return name.empty() ? ("zone " + std::to_string(zoneId)) : name;
}

std::string SpotLine(TortoiseBots::CampSpot const& spot)
{
    std::ostringstream out;
    out << "#" << spot.id << " '" << spot.name << "' " << ZoneLabel(spot.zoneId) << " (map " << spot.map << " "
        << int(spot.x) << " " << int(spot.y) << " " << int(spot.z) << ")";
    if (sCampMgr.IsSpotDisabled(spot.id))
        out << " [set aside]";
    return out.str();
}

Player* FindBotByName(std::string name)
{
    if (!normalizePlayerName(name))
        return nullptr;
    ObjectGuid const guid = sCharacterCache->GetCharacterGuidByName(name);
    return guid.IsEmpty() ? nullptr : TortoiseBots::BotMgr::Instance().FindBot(guid);
}

char const* PhaseName(PlayerbotAI::CampPhase phase)
{
    switch (phase)
    {
        case PlayerbotAI::CampPhase::Idle: return "idle";
        case PlayerbotAI::CampPhase::MovingToSpot: return "walking to the spot";
        case PlayerbotAI::CampPhase::SettingUp: return "setting up";
        case PlayerbotAI::CampPhase::WaitingFireCast: return "lighting the fire";
        case PlayerbotAI::CampPhase::MovingToSeat: return "walking to a seat";
        case PlayerbotAI::CampPhase::Camping: return "sitting at the fire";
    }
    return "?";
}

bool HandleAdd(ChatHandler* handler, std::vector<std::string> const& words)
{
    Player* player = handler->GetPlayer();
    if (!player || !player->IsInWorld() || player->IsBeingTeleported())
        return Fail(handler, "stand in the world to add a camp spot.");

    uint32 const mapId = player->GetMapId();
    float const x = player->GetPositionX();
    float const y = player->GetPositionY();
    float const z = player->GetPositionZ();
    float const o = player->GetOrientation();
    TortoiseBots::CampSpotCheck const check = sCampMgr.CheckSpot(mapId, x, y, z);
    if (!check.ok)
        return Fail(handler, std::string("refused: ") + check.reason + ".");

    std::string name;
    for (size_t i = 1; i < words.size(); ++i)
        name += (name.empty() ? "" : " ") + words[i];
    if (name.empty())
        name = TortoiseBots::FormatDefaultCampSpotName(ZoneLabel(check.zoneId));
    if (name.size() > TortoiseBots::CAMP_SPOT_NAME_MAX_LEN)
        name.resize(TortoiseBots::CAMP_SPOT_NAME_MAX_LEN);

    std::string safeName = name;
    WorldDatabase.EscapeString(safeName);
    std::ostringstream insert;
    insert << "INSERT INTO `ai_playerbot_camp_spot` (`map`, `x`, `y`, `z`, `orientation`, `zone_id`, `name`, `note`, `source`) "
           << "VALUES (" << mapId << ", " << x << ", " << y << ", " << check.floorZ << ", " << o << ", " << check.zoneId
           << ", '" << safeName << "', 'Added by GM', 1)";
    if (!TbSqlNames::DirectExecuteIfSchema("ai_playerbot_camp_spot",
            { "map", "x", "y", "z", "orientation", "zone_id", "name", "note", "source" }, insert.str()))
        return Fail(handler, "the ai_playerbot_camp_spot table is not installed (apply the world migration).");

    uint32 newId = 0;
    std::string const idQuery = "SELECT `id` FROM `ai_playerbot_camp_spot` WHERE `map` = " + std::to_string(mapId) +
        " AND `name` = '" + safeName + "' AND `source` = 1 ORDER BY `id` DESC LIMIT 1";
    if (QueryResult result = WorldQueryCompat(idQuery.c_str()))
        newId = result->Fetch()[0].GetUInt32();
    if (!newId)
        return Fail(handler, "the row was not written (is the ai_playerbot_camp_spot table installed?).");

    TortoiseBots::CampSpot spot;
    spot.id = newId;
    spot.map = mapId;
    spot.x = x;
    spot.y = y;
    spot.z = check.floorZ;
    spot.orientation = o;
    spot.zoneId = check.zoneId;
    spot.name = name;
    spot.note = "Added by GM";
    spot.source = 1;
    sCampMgr.AddSpot(spot);
    Say(handler, "added " + SpotLine(spot) + ".");
    return true;
}

bool HandleShow(ChatHandler* handler, std::vector<std::string> const& words)
{
    std::vector<TortoiseBots::CampSpot> spots = sCampMgr.GetSpots();
    bool const all = words.size() >= 2 && Lower(words[1]) == "all";
    Player* player = handler->GetPlayer();
    if (!all && !player)
        return Fail(handler, "from the console use `.tb camp show all`.");
    float const range = (!all && words.size() >= 2) ? std::max(1.0f, float(std::atof(words[1].c_str()))) : kShowRangeYd;

    std::sort(spots.begin(), spots.end(), [](TortoiseBots::CampSpot const& a, TortoiseBots::CampSpot const& b)
        { return a.map != b.map ? a.map < b.map : a.id < b.id; });
    uint32 shown = 0;
    for (TortoiseBots::CampSpot const& spot : spots)
    {
        if (!all && (spot.map != player->GetMapId() || player->GetDistance(spot.x, spot.y, spot.z) > range))
            continue;
        std::string line = SpotLine(spot);
        if (!all)
            line += ", " + std::to_string(int(player->GetDistance(spot.x, spot.y, spot.z))) + " yd";
        Say(handler, line);
        ++shown;
    }
    Say(handler, std::to_string(shown) + " of " + std::to_string(spots.size()) + " loaded spots shown.");
    return true;
}

bool HandleRemove(ChatHandler* handler, std::vector<std::string> const& words)
{
    if (words.size() < 2)
        return Fail(handler, "usage: .tb camp remove <id>");
    uint32 const id = uint32(std::strtoul(words[1].c_str(), nullptr, 10));
    if (!id || !sCampMgr.RemoveSpotById(id))
        return Fail(handler, "no loaded spot #" + words[1] + ".");
    TbSqlNames::DirectExecuteIfSchema("ai_playerbot_camp_spot", { "id" },
        "DELETE FROM `ai_playerbot_camp_spot` WHERE `id` = " + std::to_string(id));
    Say(handler, "removed #" + std::to_string(id) + ".");
    return true;
}

bool HandleCheck(ChatHandler* handler)
{
    uint32 ok = 0;
    uint32 bad = 0;
    for (TortoiseBots::CampSpot const& spot : sCampMgr.GetSpots())
    {
        Map* map = sMapMgr->FindMap(spot.map, 0);
        if (map && !map->IsGridLoaded(spot.x, spot.y))
            map->LoadGrid(spot.x, spot.y);
        TortoiseBots::CampSpotCheck const check = sCampMgr.CheckSpot(spot.map, spot.x, spot.y, spot.z, spot.id);
        if (check.ok)
        {
            ++ok;
            continue;
        }
        ++bad;
        Say(handler, SpotLine(spot) + ": " + check.reason);
        if (!check.mapUnavailable)
            sCampMgr.DisableSpot(spot.id, check.reason);
    }
    Say(handler, std::to_string(ok) + " spots ok, " + std::to_string(bad) + " refused.");
    return true;
}

bool HandleNow(ChatHandler* handler, std::vector<std::string> const& words)
{
    if (words.size() < 2)
        return Fail(handler, "usage: .tb camp now <bot> [spotId|join]");
    Player* bot = FindBotByName(words[1]);
    PlayerbotAI* ai = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!bot || !ai)
        return Fail(handler, "bot '" + words[1] + "' is not online with an engine.");
    if (!ai->IsAutonomousCampEligible())
        return Fail(handler, bot->GetName() + " may not camp now (camps off, not a free bot, a player's party, below the "
            "minimum level, or in an instance).");
    if (bot->IsInFlight())
        return Fail(handler, bot->GetName() + " is on a flight; try again when it lands.");
    ai->AbandonCamp("replaced by .tb camp now");

    std::string const mode = words.size() >= 3 ? Lower(words[2]) : "";
    if (mode == "join")
    {
        GameObject* fire = ai::camp::FindCampfireNear(bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            TortoiseBots::CAMP_JOIN_SCAN_RANGE_YD, bot->GetGUID());
        if (!fire)
            return Fail(handler, "no campfire within 30 yd of " + bot->GetName() + ".");
        ai::camp::StartJoin(ai, bot, fire, true);
        Say(handler, bot->GetName() + " joins the fire " + fire->GetGOInfo()->name + ".");
        return true;
    }

    std::optional<TortoiseBots::CampSpot> spot;
    if (!mode.empty())
    {
        uint32 const id = uint32(std::strtoul(mode.c_str(), nullptr, 10));
        for (TortoiseBots::CampSpot const& candidate : sCampMgr.GetSpots())
            if (candidate.id == id)
                spot = candidate;
        if (!spot)
            return Fail(handler, "no loaded spot #" + mode + ".");
        if (bot->GetMapId() != spot->map || bot->GetDistance(spot->x, spot->y, spot->z) > TortoiseBots::CAMP_SPOT_DETECT_RANGE_YD)
            bot->TeleportTo(spot->map, spot->x + 6.0f, spot->y, spot->z + 0.5f, bot->GetOrientation());
    }
    else
        spot = sCampMgr.FindNearestSpot(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            kNowSpotRangeYd);

    if (spot)
        if (GameObject* fire = ai::camp::FindCampfireNear(bot, spot->x, spot->y, spot->z, TortoiseBots::CAMP_SPOT_OCCUPIED_RANGE_YD))
        {
            ai::camp::StartJoin(ai, bot, fire, true);
            Say(handler, bot->GetName() + " joins the fire already at #" + std::to_string(spot->id) + ".");
            return true;
        }

    int const kit = ai::camp::PickFireKitFor(bot);
    if (kit < 0)
        return Fail(handler, bot->GetName() + " cannot light a fire (Cooking " +
            std::to_string(sCampMgr.HasFireKits() ? bot->GetSkillValue(sCampMgr.GetFireKits().front().skillId) : 0) +
            ", " + std::to_string(sCampMgr.GetFireKits().size()) + " fire kinds known).");

    if (spot)
        ai::camp::StartLight(ai, bot, kit, spot->id, spot->map, spot->zoneId, spot->x, spot->y, spot->z, spot->orientation,
            spot->name, true);
    else
        ai::camp::StartLight(ai, bot, kit, 0, bot->GetMapId(), bot->GetZoneId(), bot->GetPositionX(), bot->GetPositionY(),
            bot->GetPositionZ(), bot->GetOrientation(), "roadside", true);
    Say(handler, bot->GetName() + " goes to light fire spell " +
        std::to_string(sCampMgr.GetFireKits()[size_t(kit)].placementSpell) + (spot ? " at " + SpotLine(*spot) : " where it stands") + ".");
    return true;
}

bool HandleStatus(ChatHandler* handler, std::vector<std::string> const& words)
{
    if (words.size() >= 2)
    {
        Player* bot = FindBotByName(words[1]);
        PlayerbotAI* ai = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
        if (!bot || !ai)
            return Fail(handler, "bot '" + words[1] + "' is not online with an engine.");
        PlayerbotAI::CampSessionState const& state = ai->GetCampState();
        uint32 const now = WorldTimer::getMSTime();
        std::ostringstream out;
        out << bot->GetName() << ": " << PhaseName(state.phase) << (state.isJoiner ? " (joiner)" : "")
            << ", spot " << state.spotId << " '" << state.spotName << "'";
        if (GameObject* fire = state.fireGuid.IsEmpty() ? nullptr : ai->GetGameObject(state.fireGuid))
        {
            uint32 leftSec = 0;
            bool const unlimited = ai::camp::CampfireUnlimited(fire, leftSec);
            out << ", fire " << fire->GetEntry() << " " << (unlimited ? std::string("(world)") : std::to_string(leftSec) + " s left")
                << ", " << int(bot->GetDistance(fire)) << " yd";
        }
        if (state.phase == PlayerbotAI::CampPhase::MovingToSpot || state.phase == PlayerbotAI::CampPhase::MovingToSeat)
            out << ", " << int(bot->GetDistance2d(state.x, state.y)) << " yd to go, moving " << (now - state.moveStartedMs) / 1000 << " s"
                << (bot->IsBeingTeleported() ? ", teleporting" : "");
        if (Engine* engine = ai->GetCurrentEngine())
            out << ", last action " << engine->GetLastOutcomeName() << "/" << engine->GetLastOutcomeResult();
        if (state.phase == PlayerbotAI::CampPhase::Camping)
            out << ", sat " << (now - state.startedMs) / 1000 << " of " << state.stayCapMs / 1000 << " s";
        out << ", stand " << uint32(bot->GetStandState()) << ", rest " << (bot->HasAura(TortoiseBots::CAMP_SPELL_REST) ? "on" : "off")
            << ", camp benefits " << (bot->HasAura(TortoiseBots::CAMP_SPELL_BENEFITS) ? "on" : "off")
            << ", cooking " << (sCampMgr.HasFireKits() ? bot->GetSkillValue(sCampMgr.GetFireKits().front().skillId) : 0)
            << ", eligible " << (ai->IsAutonomousCampEligible() ? "yes" : "no");
        if (std::optional<TortoiseBots::CampPlaceJob> job = sCampMgr.GetPlaceJob(bot->GetGUID().GetCounter()))
            out << ", placing " << (job->isFire ? "fire" : "feature") << " kit " << job->kit << " ("
                << (job->phase == TortoiseBots::CampPlaceJob::Phase::Moving ? "walking" : "casting") << ", "
                << (now - job->startedMs) / 1000 << " s" << (job->byOrder ? ", party order" : "") << ")";
        std::string objectsLine;
        GameObject* atFire = state.fireGuid.IsEmpty() ? nullptr : ai->GetGameObject(state.fireGuid);
        if (!atFire)
            atFire = ai::camp::FindCampfireNear(bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                TortoiseBots::CAMP_ORDER_FIRE_RANGE_YD);
        if (atFire)
        {
            TortoiseBots::CampFeatureFacts const facts = ai::camp::ReadFireFeatures(atFire);
            TortoiseBots::CampFeaturePick const pick = ai::camp::PickFeatureFor(bot, atFire);
            static char const* const kVerdicts[] = { "place", "no camp skill", "nothing new", "no free slot" };
            out << ", features " << facts.placed << "/" << (facts.limit ? std::to_string(facts.limit) : std::string("no limit"))
                << ", next feature: " << kVerdicts[uint32(pick.verdict) & 3];
            if (pick.index >= 0)
                out << " " << sCampMgr.GetFeatureKits()[size_t(pick.index)].placementSpell << (pick.replaces ? " (replaces)" : "")
                    << ", feature cooldown " << ai::camp::FeatureCooldownMs(bot, pick.index) / 1000 << " s";
            std::list<GameObject*> objects;
            atFire->GetGameObjectListWithEntryInGrid(objects, 0, TortoiseBots::CAMP_FEATURE_RANGE_YD);
            std::string seen;
            for (GameObject* go : objects)
                if (go && go != atFire && go->GetSpellId())
                    seen += " " + std::to_string(go->GetEntry()) + "/" + std::to_string(go->GetSpellId()) +
                        (go->isSpawned() ? "" : "/unspawned") + (sCampMgr.IsFeatureEntry(go->GetEntry(), false) ? "" : "/unknown");
            objectsLine = bot->GetName() + " objects at the fire:" + (seen.empty() ? std::string(" none") : seen);
        }
        out
            << (*sCampMgr.GetLastEndReason(bot->GetGUID().GetCounter())
                    ? std::string(", last end: ") + sCampMgr.GetLastEndReason(bot->GetGUID().GetCounter()) : std::string());
        Say(handler, out.str());
        if (!objectsLine.empty())
            Say(handler, objectsLine);
        return true;
    }

    for (TortoiseBots::CampFireKit const& kit : sCampMgr.GetFireKits())
        Say(handler, "fire spell " + std::to_string(kit.placementSpell) + ": item " + std::to_string(kit.itemId) + ", skill " +
            std::to_string(kit.skillId) + " rank " + std::to_string(kit.requiredRank) + ", recipe " + std::to_string(kit.recipeSpell));
    std::vector<TortoiseBots::ActiveCampInfo> const camps = sCampMgr.GetActiveCamps();
    for (TortoiseBots::ActiveCampInfo const& camp : camps)
    {
        CharacterCacheEntry const* entry = sCharacterCache->GetCharacterCacheByGuid(ObjectGuid::Create<HighGuid::Player>(camp.botGuid));
        Say(handler, "active: " + (entry ? entry->Name : std::to_string(camp.botGuid)) + " at '" + camp.spotName + "' " +
            ZoneLabel(camp.zoneId) + " (map " + std::to_string(camp.mapId) + " " + std::to_string(int(camp.x)) + " " +
            std::to_string(int(camp.y)) + ")");
    }
    Say(handler, std::to_string(sCampMgr.GetFeatureKits().size()) + " camp features bots can place.");
    Say(handler, std::to_string(sCampMgr.GetSpotCount()) + " spots, " + std::to_string(camps.size()) + " active bot camps, camps " +
        (sPlayerbotAIConfig.campEnabled ? "on" : "off") + ".");
    return true;
}
// The party `campfire` order for a player and its group's bots, as the addon button sends it (tests).
bool HandleParty(ChatHandler* handler, std::vector<std::string> const& words)
{
    if (words.size() < 2)
        return Fail(handler, "usage: .tb camp party <player>");
    Player* master = ObjectAccessor::FindPlayerByName(words[1]);
    if (!master)
        return Fail(handler, "player '" + words[1] + "' is not online.");
    std::vector<Player*> bots;
    if (Group* group = master->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* member = ObjectAccessor::FindPlayer(slot.guid))
                if (member != master && GET_PLAYERBOT_AI(member))
                    bots.push_back(member);
    std::string code, detail;
    if (!ai::camp::StartPartyOrder(master, bots, {}, code, detail))
        return Fail(handler, "campfire refused (" + code + "): " + detail);
    Say(handler, "campfire: " + detail + " (" + std::to_string(bots.size()) + " party bots).");
    return true;
}
}  // namespace

bool StartPartyOrder(Player* master, std::vector<Player*> const& bots, std::vector<std::string> const& wanted, std::string& code, std::string& detail)
{
    return ai::camp::StartPartyOrder(master, bots, wanted, code, detail);
}

void TickPartyOrders()
{
    ai::camp::TickPartyOrders();
}

bool Enabled()
{
    return sPlayerbotAIConfig.campEnabled;
}

std::string FeatureLine()
{
    return TortoiseBots::addoninfo::FeatureLine("campfire", sPlayerbotAIConfig.campEnabled ? "on" : "off", "Bot camps");
}

bool HandleCommand(ChatHandler* handler, std::string const& args)
{
    std::vector<std::string> const words = Words(args);
    std::string const verb = words.empty() ? "" : Lower(words[0]);
    if (verb == "add")
        return HandleAdd(handler, words);
    if (verb == "show")
        return HandleShow(handler, words);
    if (verb == "remove")
        return HandleRemove(handler, words);
    if (verb == "check")
        return HandleCheck(handler);
    if (verb == "now")
        return HandleNow(handler, words);
    if (verb == "status")
        return HandleStatus(handler, words);
    if (verb == "party")
        return HandleParty(handler, words);
    Say(handler, ".tb camp add [name] | show [range|all] | remove <id> | check | now <bot> [spotId|join] | status [bot] | party <player>");
    return true;
}
}  // namespace camp
}  // namespace tbhost

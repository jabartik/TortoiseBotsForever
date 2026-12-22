// `.tb probe`: see host/TbProbeQuery.h for the command and the line format. The rules are core-free in
// host/TbProbeQueryPure.h and tested by forever/tools/test_probe_query.cpp; this file reads the world and sends the line.
#include "host/TbProbeQuery.h"
#include "host/TbH3.h"
#include "host/TbProbeQueryPure.h"

#include "Chat.h"
#include "Player.h"
#include "SharedDefines.h"

#include <chrono>
#include <cmath>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1


#include "Map.h"
#include "PathGenerator.h"

#include "host/TbCoreGlue.h"
#include "host/TbUnitHelpers.h"

namespace TortoiseBots
{
namespace probeq
{
using namespace h3;

namespace
{
std::map<ObjectGuid, RateBucket>& Buckets()
{
    static std::map<ObjectGuid, RateBucket> buckets;
    return buckets;
}

std::uint64_t NowMs()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

void FillRefusalEcho(Answer& answer, std::vector<std::string> const& words)
{
    if (words.size() > 1)
        answer.aText = words[1];
    if (words.size() > 2)
    {
        answer.hasB = true;
        answer.bText = words[2];
    }
}
}

bool HandleProbe(ChatHandler* handler, Trinity::ChatCommands::Tail tail)
{
    Words const args = Split(tail);
    if (!RequireBuilt(handler, args, "probe"))
        return false;

    Player* sender = SenderPlayer(handler);
    ObjectGuid const caller = sender ? sender->GetGUID() : ObjectGuid::Empty;
    QueryResult const parsed = ParseQuery(args.w);
    Query const& query = parsed.query;

    // Rate: five a second per caller, before anything looks at the world (the same bucket rules as `.tb los`).
    std::uint64_t const now = NowMs();
    for (auto it = Buckets().begin(); it != Buckets().end();)
    {
        if (!(it->first == caller) && it->second.Idle(now))
            it = Buckets().erase(it);
        else
            ++it;
    }
    bool const overRate = !Buckets()[caller].Take(now);

    Answer answer;
    if (args.badToken || parsed.reason != Reason::None)
    {
        answer.reason = Reason::BadArgument;
        FillRefusalEcho(answer, args.w);
    }
    else if (overRate)
    {
        answer.reason = Reason::Rate;
        if (!query.aWord.empty() && ParsePosition(query.aWord, answer.a))
        {
            answer.aKnown = true;
            answer.aText.clear();
        }
        else
            answer.aText = query.aWord;
        answer.hasB = query.hasB;
        if (query.hasB)
        {
            if (ParsePosition(query.bWord, answer.b))
            {
                answer.bKnown = true;
                answer.bText.clear();
            }
            else
                answer.bText = query.bWord;
        }
    }
    else
    {
        Player* player = FindOnline(query.character);
        if (!player)
            answer.reason = Reason::UnknownUnit;
        else if (!MayLeadBots(handler, player->GetGUID()))
            answer.reason = Reason::NoAccess;
        else if (!player->IsInWorld() || !player->GetMap())
            answer.reason = Reason::NotInWorld;
        if (answer.reason != Reason::None)
        {
            FillRefusalEcho(answer, args.w);
            if (!query.aWord.empty() && ParsePosition(query.aWord, answer.a))
            {
                answer.aKnown = true;
                answer.aText.clear();
            }
            if (query.hasB && ParsePosition(query.bWord, answer.b))
            {
                answer.bKnown = true;
                answer.bText.clear();
            }
        }
        else
        {
            Map* map = player->GetMap();
            answer.mapKnown = true;
            answer.mapId = map->GetId();
            answer.aKnown = true;
            answer.a = query.a;
            answer.hasB = query.hasB;
            if (query.hasB)
            {
                answer.bKnown = true;
                answer.b = query.b;
            }

            // Floor: the room's height read with a 4 yd search (the plan's PointOnFloor search).
            float const floor = GetHeightCompat(map, query.a.x, query.a.y, query.a.z, true, 4.0f);
            answer.floorKnown = floor > INVALID_HEIGHT;
            answer.floorZ = answer.floorKnown ? floor : 0.0f;

            LiquidData liquid{};
            std::uint32_t const status = static_cast<std::uint32_t>(
                map->GetLiquidStatus(player->GetPhaseShift(), query.a.x, query.a.y, query.a.z, {}, &liquid));
            bool const magma = liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma);
            bool const slime = liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Slime);
            answer.liquid = LiquidOf(status, magma, slime);
            answer.liquidKnown = true;

            if (query.hasB)
            {
                PathGenerator path(player);
                bool const calculated = PathCalculateCompat(path, G3D::Vector3(query.a.x, query.a.y, query.a.z),
                    G3D::Vector3(query.b.x, query.b.y, query.b.z), false);
                std::uint32_t const type = PathTypeCompat(path);
                answer.path = PathKindOf(calculated, type);
                answer.pathLen = PathLengthCompat(path);
                G3D::Vector3 const end = PathActualEndCompat(path);
                answer.end = Vec3{ end.x, end.y, end.z };
                float const dx = end.x - query.b.x;
                float const dy = end.y - query.b.y;
                float const dz = end.z - query.b.z;
                answer.endGap = std::sqrt(dx * dx + dy * dy + dz * dz);
                answer.points = static_cast<std::uint32_t>(PathPointsCompat(path).size());
                answer.pathKnown = true;
            }
        }
    }

    std::string line = FormatAnswerLine(answer);
    if (!args.token.empty())
        line += " " + args.token;
    handler->SendSysMessage(line.c_str());
    return true;
}
}
}

#else

namespace TortoiseBots
{
namespace probeq
{
bool HandleProbe(ChatHandler* handler, Trinity::ChatCommands::Tail args) { return h3::NotBuilt(handler, args, "probe"); }
}
}

#endif

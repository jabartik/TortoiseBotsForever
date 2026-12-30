// Pure tests for `.tb probe`: host/TbProbeQueryPure.h. Every check here runs without a core, a server or an engine.
// Build & run:
//   g++ -std=c++17 -O1 -Wall -Wextra -I forever/src -I . forever/tools/test_probe_query.cpp -o /tmp/test_probe_query && /tmp/test_probe_query
#include "host/TbProbeQueryPure.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace TortoiseBots::probeq;

namespace
{
bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }

Query ParseOk(std::vector<std::string> const& words)
{
    QueryResult const result = ParseQuery(words);
    assert(result.reason == Reason::None);
    return result.query;
}

Reason ParseReason(std::vector<std::string> const& words)
{
    QueryResult const result = ParseQuery(words);
    assert(result.reason != Reason::None);
    return result.reason;
}

Answer FullAnswer()
{
    Answer answer;
    answer.mapKnown = true;
    answer.mapId = 230;
    answer.aKnown = true;
    answer.a = { 1.0f, 2.0f, 3.0f };
    answer.floorKnown = true;
    answer.floorZ = 4.25f;
    answer.liquidKnown = true;
    answer.liquid = LiquidKind::None;
    answer.hasB = true;
    answer.bKnown = true;
    answer.b = { 4.0f, 5.0f, 6.0f };
    answer.pathKnown = true;
    answer.path = PathKind::Normal;
    answer.pathLen = 12.34f;
    answer.end = { 4.0f, 5.0f, 6.0f };
    answer.endGap = 0.0f;
    answer.points = 3;
    return answer;
}
}

int main()
{
    // ---- parsing: a character name, a point, an optional second point ----
    {
        Query const q = ParseOk({ "Mtank", "1.0,2.0,3.0" });
        assert(q.character == "Mtank");
        assert(Near(q.a.x, 1.0f) && Near(q.a.y, 2.0f) && Near(q.a.z, 3.0f));
        assert(!q.hasB);
    }
    {
        Query const q = ParseOk({ "Pacer", "-601.25,-4250.5,38.9", "4,5,+6.5" });
        assert(q.character == "Pacer");
        assert(Near(q.a.x, -601.25f) && Near(q.a.y, -4250.5f) && Near(q.a.z, 38.9f));
        assert(q.hasB);
        assert(Near(q.b.x, 4.0f) && Near(q.b.y, 5.0f) && Near(q.b.z, 6.5f));
    }
    // A character word is a name only: target, a guid and a position are not a character.
    {
        assert(ParseReason({}) == Reason::BadArgument);
        assert(ParseReason({ "Mtank" }) == Reason::BadArgument);
        assert(ParseReason({ "Mtank", "1,2,3", "4,5,6", "7,8,9" }) == Reason::BadArgument);
        assert(ParseReason({ "target", "1,2,3" }) == Reason::BadArgument);
        assert(ParseReason({ "0000000000000000000000000000002A", "1,2,3" }) == Reason::BadArgument);
        assert(ParseReason({ "1,2,3", "4,5,6" }) == Reason::BadArgument);
        assert(ParseReason({ "Mtank", "1,2" }) == Reason::BadArgument);
        assert(ParseReason({ "Mtank", "1,2,3,4" }) == Reason::BadArgument);
        assert(ParseReason({ "Mtank", "1,two,3" }) == Reason::BadArgument);
        assert(ParseReason({ "Mtank", "1,2,3", "4,5" }) == Reason::BadArgument);
        assert(ParseReason({ "Mtank", "1,2,3", "4,5,6,7" }) == Reason::BadArgument);
        assert(ParseReason({ "Mtank!", "1,2,3" }) == Reason::BadArgument);
        assert(ParseReason({ "1bad", "1,2,3" }) == Reason::BadArgument);
        assert(ParseReason({ "A1234567890123456789012345", "1,2,3" }) == Reason::BadArgument);
    }
    {
        // The raw words stay available for a refusal echo.
        QueryResult const result = ParseQuery({ "Mtank", "bad" });
        assert(result.reason == Reason::BadArgument);
        assert(result.query.charWord == "Mtank");
        assert(result.query.aWord == "bad");
    }

    // ---- path kinds ----
    {
        assert(PathKindOf(false, 0) == PathKind::NoPath);
        assert(PathKindOf(true, kPathNoPath | kPathNormal) == PathKind::NoPath);
        assert(PathKindOf(true, kPathShortcut | kPathNormal) == PathKind::Shortcut);
        assert(PathKindOf(true, kPathNotUsingPath | kPathNormal) == PathKind::Shortcut);
        assert(PathKindOf(true, kPathIncomplete) == PathKind::Incomplete);
        assert(PathKindOf(true, 0) == PathKind::Incomplete);
        assert(PathKindOf(true, kPathNormal) == PathKind::Normal);
        assert(std::string(PathKindName(PathKind::Normal)) == "normal");
        assert(std::string(PathKindName(PathKind::Incomplete)) == "incomplete");
        assert(std::string(PathKindName(PathKind::NoPath)) == "nopath");
        assert(std::string(PathKindName(PathKind::Shortcut)) == "shortcut");
    }

    // ---- liquid kinds ----
    {
        assert(LiquidOf(0, true, true) == LiquidKind::None);
        assert(LiquidOf(0x01, false, false) == LiquidKind::Water);          // ABOVE_WATER
        assert(LiquidOf(0x02, false, false) == LiquidKind::Water);          // WATER_WALK
        assert(LiquidOf(0x04, false, false) == LiquidKind::Water);          // IN_WATER
        assert(LiquidOf(0x08, false, false) == LiquidKind::Deep);           // UNDER_WATER
        assert(LiquidOf(0x18, false, false) == LiquidKind::Deep);           // UNDER_WATER | OCEAN_FLOOR
        assert(LiquidOf(0x08, true, false) == LiquidKind::Magma);
        assert(LiquidOf(0x04, false, true) == LiquidKind::Slime);
        assert(std::string(LiquidName(LiquidKind::None)) == "none");
        assert(std::string(LiquidName(LiquidKind::Water)) == "water");
        assert(std::string(LiquidName(LiquidKind::Deep)) == "deep");
        assert(std::string(LiquidName(LiquidKind::Magma)) == "magma");
        assert(std::string(LiquidName(LiquidKind::Slime)) == "slime");
    }

    // ---- the one-line answer ----
    {
        assert(FormatAnswerLine(FullAnswer()) ==
            "probe map=230 a=1.00,2.00,3.00 floor_z=4.25 liquid=none "
            "b=4.00,5.00,6.00 path=normal path_len=12.3 end=4.00,5.00,6.00 end_gap=0.0 points=3");
        Answer answer = FullAnswer();
        answer.hasB = false;
        assert(FormatAnswerLine(answer) == "probe map=230 a=1.00,2.00,3.00 floor_z=4.25 liquid=none");
        Answer noFloor = FullAnswer();
        noFloor.floorKnown = false;
        noFloor.liquidKnown = true;
        noFloor.liquid = LiquidKind::Deep;
        noFloor.hasB = false;
        assert(FormatAnswerLine(noFloor) == "probe map=230 a=1.00,2.00,3.00 floor_z=none liquid=deep");
        Answer bad = FullAnswer();
        bad.reason = Reason::BadArgument;
        bad.aKnown = false;
        bad.aText = "bad";
        bad.bKnown = false;
        bad.bText = "worse";
        assert(FormatAnswerLine(bad) == "probe map= a=bad floor_z= liquid= b=worse reason=bad-argument");
        Answer rate = FullAnswer();
        rate.reason = Reason::Rate;
        assert(FormatAnswerLine(rate) ==
            "probe map= a=1.00,2.00,3.00 floor_z= liquid= b=4.00,5.00,6.00 reason=rate");
        Answer noAccess = FullAnswer();
        noAccess.reason = Reason::NoAccess;
        noAccess.aKnown = false;
        noAccess.aText = "Mtank";
        noAccess.hasB = false;
        assert(FormatAnswerLine(noAccess) == "probe map= a=Mtank floor_z= liquid= reason=no-access");
    }

    // ---- the refusal codes ----
    {
        assert(std::string(ReasonCode(Reason::BadArgument)) == "bad-argument");
        assert(std::string(ReasonCode(Reason::UnknownUnit)) == "unknown-unit");
        assert(std::string(ReasonCode(Reason::NotInWorld)) == "not-in-world");
        assert(std::string(ReasonCode(Reason::NoAccess)) == "no-access");
        assert(std::string(ReasonCode(Reason::Rate)) == "rate");
        assert(ReasonCode(Reason::None) == nullptr);
    }

    // ---- the rate bucket: the same five a second per caller as `.tb los` ----
    {
        RateBucket bucket;
        for (int i = 0; i < 5; ++i)
            assert(bucket.Take(1000));
        assert(!bucket.Take(1000));
        assert(!bucket.Take(1199));
        assert(bucket.Take(1200));
        assert(!bucket.Take(1200));
        for (int i = 0; i < 4; ++i)
            assert(bucket.Take(2000));
        assert(!bucket.Take(2000));
        assert(bucket.Take(2200));
        RateBucket rewound;
        assert(rewound.Take(5000));
        assert(rewound.Take(100));
        assert(rewound.Tokens() == 3);
        assert(rewound.Idle(6000));
    }

    std::cout << "test_probe_query: OK" << std::endl;
    return 0;
}

#include "../runtime/RunnerWatchPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots::RunnerWatch;

static Enemy Runner(float x = 0, bool fleeing = true)
{
    return {1, 8896, 12, {x, 0, 0}, fleeing};
}

static Enemy Joiner(Id id, float x)
{
    return {id, 23, 100, {x, 0, 0}, false};
}

struct Sample
{
    std::uint32_t ms;
    std::vector<Enemy> engaged;
    Deaths deaths = {};
    std::string expected = {};
};

static void CheckSamples(std::vector<Sample> const& samples)
{
    Watch watch;
    for (Sample const& sample : samples)
    {
        auto const reports = Tick(watch, sample.ms, sample.engaged, sample.deaths, false, {});
        CHECK(reports.size() == (sample.expected.empty() ? 0u : 1u));
        if (!reports.empty())
            CHECK(EventText(reports.front()) == sample.expected + "; guard off: slowed 0, held back 0" +
                ", refused slows 0, refused finishes 0");
    }
}

int main()
{
    std::vector<std::vector<Sample>> const cases{
        {{0, {Runner()}}, {1000, {}, {{1, {4, 0, 0}}}, "runner 8896 at 12 %, ran 4 yd, 1 s, dead"},
            {2000, {}, {{1, {4, 0, 0}}}}},
        {{0, {Runner()}}, {1000, {Runner(5, false)}}, {3999, {Runner(7, false)}},
            {4000, {Runner(8, false)}, {}, "runner 8896 at 12 %, ran 5 yd, 4 s, back"}},
        {{0, {Runner(), Joiner(2, 0)}}, {1000, {Runner(27), Joiner(2, 27)}},
            {5000, {Runner(27), Joiner(3, 57), Joiner(4, 29), Joiner(5, 30), Joiner(6, 31), Joiner(7, 32)}},
            {5500, {Runner(27), Joiner(8, 28)}},
            {6000, {Runner(27)}, {}, "runner 8896 at 12 %, ran 27 yd, 6 s, fetched 5"},
            {6500, {Runner(28, false)}}, {7000, {Runner(29)}},
            {8000, {Runner(30, false)}}, {11000, {Runner(30, false)}},
            {12000, {Runner(30)}}, {13000, {}, {{1, {34, 0, 0}}}, "runner 8896 at 12 %, ran 4 yd, 1 s, dead"}},
        {{0, {Runner()}}, {9999, {}}, {10000, {}, {}, "runner 8896 at 12 %, ran 0 yd, 10 s, lost"}, {11000, {}}},
        {{0, {Runner()}}, {1000, {Joiner(2, 4)}}, {10000, {}, {}, "runner 8896 at 12 %, ran 0 yd, 10 s, lost"}},
        {{0, {Runner()}}, {1000, {Joiner(2, 47)}, {{1, {7, 0, 0}}}, "runner 8896 at 12 %, ran 7 yd, 1 s, dead"}},
        {{0, {Runner()}}, {1000, {Runner(7), Joiner(2, 47)}}, {2000, {Runner(7, false), Joiner(2, 8)}},
            {5000, {Runner(7, false), Joiner(2, 8)}, {}, "runner 8896 at 12 %, ran 7 yd, 5 s, back"}},
        {{0, {Runner()}}, {1000, {Joiner(2, 9)}, {{1, {7, 0, 0}}}},
            {2000, {}, {}, "runner 8896 at 12 %, ran 7 yd, 2 s, fetched 1"}},
        {{0, {Runner()}}, {1000, {Runner(5, false)}},
            {4000, {Runner(5, false), Joiner(2, 6)}},
            {5000, {Runner(5, false)}, {}, "runner 8896 at 12 %, ran 5 yd, 5 s, fetched 1"}},
        {{0, {Runner()}}, {1000, {Runner(), Joiner(2, 1)}}, {1500, {Runner(), Joiner(3, 2)}},
            {2000, {Runner(), Joiner(2, 1), Joiner(4, 3)}},
            {3000, {Runner()}, {}, "runner 8896 at 12 %, ran 0 yd, 3 s, fetched 3"}},
        {{0, {Runner()}}, {1000, {Runner(), Joiner(2, 1)}},
            {2500, {Runner(), Joiner(3, 2)}, {}, "runner 8896 at 12 %, ran 0 yd, 2 s, fetched 1"},
            {2600, {Runner(0, false)}}, {2700, {Runner(), Joiner(4, 3)}}, {4000, {Runner()}}},
        {{0, {Runner()}}, {1000, {Runner(), Joiner(2, 1)}},
            {1500, {Joiner(3, 2)}, {{1, {4, 0, 0}}}}, {2000, {Joiner(4, 3)}},
            {3000, {}, {}, "runner 8896 at 12 %, ran 4 yd, 3 s, fetched 3"}},
        {{0, {Runner()}}, {1000, {Runner(), Joiner(2, 1)}}, {1750, {Runner(), Joiner(3, 2)}},
            {2500, {Runner(), Joiner(4, 3)}}, {3250, {Runner(), Joiner(5, 4)}},
            {4000, {Runner(), Joiner(6, 5)}, {}, "runner 8896 at 12 %, ran 0 yd, 4 s, fetched 4"}},
        {{0, {Runner()}}, {5001, {Runner(5, false), Joiner(2, 5)}},
            {8001, {Runner(5, false), Joiner(2, 5)}, {}, "runner 8896 at 12 %, ran 5 yd, 8 s, back"}},
        {{0, {Runner()}}, {1000, {Runner(5, false)}}, {3000, {Runner(5, false), Joiner(2, 45)}},
            {4000, {Runner(5, false), Joiner(2, 45)}},
            {6000, {Runner(5, false), Joiner(2, 45)}, {}, "runner 8896 at 12 %, ran 5 yd, 6 s, back"}},
        {{0, {Runner()}}, {1000, {Runner(5, false)}}, {3000, {}}, {4000, {Runner(5, false)}},
            {7000, {Runner(5, false)}, {}, "runner 8896 at 12 %, ran 5 yd, 7 s, back"}},
        {{0, {{1, 8896, 30, {}, true}}}, {1000, {}, {{1, {4, 0, 0}}}}},
    };
    for (auto const& samples : cases)
        CheckSamples(samples);

    Watch watch;
    Enemy const other{2, 8896, 23, {50, 0, 0}, true};
    CHECK(Tick(watch, 0, {Runner(), other}, {}, true,
        {{1, 3, RunnerNote::HeldBack}, {1, 3, RunnerNote::HeldBack}, {1, 4, RunnerNote::HeldBack},
            {1, 3, RunnerNote::Slowed}, {2, 3, RunnerNote::HeldBack},
            {1, 3, RunnerNote::SlowRefused, 0, "cooldown"},
            {2, 3, RunnerNote::SlowRefused, 0, "out of range"},
            {1, 4, RunnerNote::FinishRefused, 0, "veto: nearby pack"},
            {1, 4, RunnerNote::SlowRefused, 0, "veto: nearby pack"}}).empty());
    CHECK(Tick(watch, 1000, {other, Joiner(3, 5)}, {{1, {4, 0, 0}}}, true, {{1, 3, RunnerNote::HeldBack}}).empty());
    auto reports = Tick(watch, 2000, {other}, {}, true, {});
    CHECK(reports.size() == 1);
    CHECK(EventText(reports[0]) == "runner 8896 at 12 %, ran 4 yd, 2 s, fetched 1; guard on: slowed 1, held back 2"
        ", refused slows 2, refused finishes 1, main refusal: veto: nearby pack");
    reports = Tick(watch, 2100, {}, {{2, {55, 0, 0}}}, true, {});
    CHECK(reports.size() == 1);
    CHECK(EventText(reports[0]) == "runner 8896 at 23 %, ran 5 yd, 2 s, dead; guard on: slowed 0, held back 1"
        ", refused slows 1, refused finishes 0, main refusal: out of range");

    CHECK(Tick(watch, 3000, {Runner()}, {}, true, {{1, 3, RunnerNote::Slowed}}).empty());
    watch = {};
    CHECK(Tick(watch, 4000, {}, {{1, {4, 0, 0}}}, false, {}).empty());
    CHECK(Tick(watch, 5000, {Runner()}, {}, false, {}).empty());
    reports = Tick(watch, 6000, {}, {{1, {4, 0, 0}}}, false, {});
    CHECK(reports.size() == 1);
    CHECK(EventText(reports[0]) == "runner 8896 at 12 %, ran 4 yd, 1 s, dead; guard off: slowed 0, held back 0"
        ", refused slows 0, refused finishes 0");

    struct EarlySlowCase
    {
        char const* name;
        std::set<SlowAura> active;
        bool leftFight;
        std::size_t expected;
    };
    for (auto const& sample : std::vector<EarlySlowCase>{
             {"still slowed", {{3, 1715}}, false, 1},
             {"expired", {}, false, 0},
             {"another caster", {{4, 1715}}, false, 0},
             {"another spell", {{3, 116}}, false, 0},
             {"left combat", {{3, 1715}}, true, 0}})
    {
        std::cout << sample.name << '\n';
        watch = {};
        CHECK(Tick(watch, 0, {Runner(0, false)}, {}, true, {{1, 3, RunnerNote::EarlySlow, 1715}}).empty());
        CHECK(Tick(watch, 1000, {}, {}, true, {}, sample.leftFight).empty());
        Enemy fleeing = Runner();
        fleeing.activeSlows = sample.active;
        CHECK(Tick(watch, 2000, {fleeing}, {}, true, {}).empty());
        reports = Tick(watch, 3000, {}, {{1, {0, 0, 0}}}, true, {});
        CHECK(reports.size() == 1);
        CHECK(reports[0].slowed == sample.expected);
    }

    watch = {};
    CHECK(Tick(watch, 0, {Runner()}, {}, true, {{1, 3, RunnerNote::EarlySlow, 1715}}).empty());
    reports = Tick(watch, 1000, {}, {{1, {0, 0, 0}}}, true, {});
    CHECK(reports.size() == 1);
    CHECK(reports[0].slowed == 0);

    for (bool const leftFight : {false, true})
    {
        watch = {};
        CHECK(Tick(watch, 0, {Runner(0, false)}, {}, true,
            {{1, 3, RunnerNote::SlowRefused, 0, "spell cast result 7"},
                {1, 4, RunnerNote::SlowRefused, 0, "cooldown"},
                {1, 3, RunnerNote::SlowRefused, 0, "spell cast result 7"}}).empty());
        CHECK(Tick(watch, 1000, {}, {}, true, {}, leftFight).empty());
        CHECK(Tick(watch, 2000, {Runner()}, {}, true, {}).empty());
        reports = Tick(watch, 3000, {}, {{1, {4, 0, 0}}}, true, {});
        CHECK(reports.size() == 1);
        CHECK(reports[0].slowRefused == (leftFight ? 0u : 3u));
        CHECK(reports[0].mainRefusal == (leftFight ? "" : "spell cast result 7"));
    }

    std::cout << "Runner watch policy checks passed\n";
}

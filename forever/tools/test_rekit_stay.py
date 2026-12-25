"""Exercise the host's ApplyKit with a stale position map loaded during reset."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class RekitStay(unittest.TestCase):
    def test_live_orders_survive_snapshot_reload(self):
        host = Path(__file__).resolve().parents[1] / "src/host/TbOrders.cpp"
        source = host.read_text()
        start = source.index("void ApplyKit(PlayerbotAI* ai")
        body = source[start:source.index("\n}", start) + 2]
        start = source.index("    if (ai->KitPending()", source.index("    SuperviseSightHold(bot, ai);"))
        retry = source[start:source.index("\n\n", start)]
        scripts = (host.parents[1] / "TbScripts.cpp").read_text()
        # Exercise the player script callback and the host code it calls.
        start = source.index("void ForgetMapAnchors(Player*")
        entry = source[start:source.index("\n}", start) + 2]
        start = scripts.index("void OnMapChanged(Player*", scripts.index("class tortoisebots_player :"))
        callback = scripts[start:scripts.index("\n    }", start) + 6].replace(" override", "")
        engine = (host.parents[3] / "ai/playerbot/PlayerbotAI.cpp").read_text()
        start = engine.index("void PlayerbotAI::ReleasePullHold()")
        release = engine[start:engine.index("\n}", start) + 2]
        start = engine.index("void PlayerbotAI::SetMovementStrategy(")
        movement = engine[start:engine.index("\n}", start) + 2]
        start = source.find("void RebuildBoundKit(PlayerbotAI*")
        bound = source[start:source.index("\n}", start) + 2] if start >= 0 else ""
        header = (host.parents[3] / "ai/playerbot/PlayerbotAI.h").read_text()
        start = header.index("    bool KitPending()")
        pending = header[start:header.index("\n\n", start)]
        brain = (host.parent / "TbEngineBrain.cpp").read_text()
        start = brain.index("void ReapplyStrategies(Brain*")
        reapply = brain[start:brain.index("\n}", start) + 2]
        start = brain.index("void BindMaster(Brain*")
        bind = brain[start:brain.index("\n}", start) + 2]
        program = r"""
#include <cassert>
#include <map>
#include <sstream>
#include <string>
using uint8 = unsigned char;
enum class BotState { BOT_STATE_NON_COMBAT, BOT_STATE_COMBAT, BOT_STATE_REACTION };
struct Player;
namespace ai {
struct PositionEntry {
    int point = 0;
    bool isSet() { return point != 0; }
};
using PositionMap = std::map<std::string, PositionEntry>;
}
struct PlayerbotAI {
    using PositionMap = ai::PositionMap;
    PlayerbotAI* aiObjectContext = this;
    void ReleasePullHold();
    void EnsureDefaultMovementStrategy() { SetMovementStrategy("follow"); }
    ai::PositionMap live, saved;
    std::string mode = "stay";
    bool runHoldActive_ = false;
    bool& run = runHoldActive_;
    bool sight = false, owed = false, window = false;
    int resets = 0;
    uint8 role = 0;
    bool kitPending_ = false, kitAdoptionPending_ = false;
""" + pending + r"""
    bool HasPullWindow() { return window; }
    bool SightHoldActive() { return sight || owed; }
    void LiftRunHold(bool restore) {
        run = false;
        if (restore && mode == "stay") mode = "follow";
    }
    std::string underlying = "follow";
    bool SightHoldInstalled() { return sight; }
    void ReleaseSightHold(bool restore) {
        if (sight && restore) mode = underlying;
        sight = false;
    }
    bool passive[3] = {};
    void SetMaster(Player*) {}
    void Reset(bool) {}
    bool IsJumping() { return false; }
    void StopMoving() {}
    void EndPartyRaiseFollowHold() {}
    bool HasStrategy(std::string name, BotState state) {
        return name == "passive" ? passive[int(state)] : name == mode;
    }
    void ChangeStrategy(std::string edit, BotState state) {
        std::istringstream edits(edit);
        for (std::string token; std::getline(edits, token, ','); ) {
            auto name = token.substr(1);
            if (name == "passive") passive[int(state)] = token.front() == '+';
            else if (state == BotState::BOT_STATE_NON_COMBAT) {
                if (token.front() == '+') mode = name; // movement siblings
                else if (mode == name) mode.clear();
            }
        }
    }
    bool RunHoldActive() { return run; }
    void SetRunHoldActive(bool active) { run = active; }
    void SetForcedRole(uint8 value) { role = value; }
    uint8 GetForcedRole() { return role; }
    void ClearCachedItemUsage() {}
    PlayerbotAI* GetAiObjectContext() { return this; }
    template<class T> PlayerbotAI* GetValue(std::string name) {
        assert(name == "position"); return this;
    }
    ai::PositionMap& Get() { return live; }
    void ResetStrategies() { ++resets; live = saved; SetMovementStrategy("follow"); sight = false; }
    void SetMovementStrategy(const std::string&);
};
""" + movement + release + r"""
struct Player { PlayerbotAI* ai; int map, instance; };
PlayerbotAI* AiOf(Player* p) { return p->ai; }
namespace TortoiseBots { namespace h3 {
""" + entry + r"""
}}
""" + callback + body + r"""
struct Brain { PlayerbotAI* ai; Player* bot; };
namespace tbhost::worldpvp { void ApplyGrantedRole(Player*) {} }
namespace TortoiseBots::h3 {
""" + bound + r"""
}
""" + reapply + bind + r"""
void tick(PlayerbotAI* ai) {
""" + retry + r"""
}
void finishPull(PlayerbotAI& bot) {
    assert(bot.sight && bot.mode == "stay" && bot.KitPending());
    bot.ReleaseSightHold(true);
    tick(&bot);
    assert(!bot.KitPending());
}
int main(int argc, char** argv) {
    assert(argc == 2);
    std::string which = argv[1];
    PlayerbotAI bot;
    Player master{nullptr, 229, 1};
    Brain brain{&bot, nullptr};
    if (which == "adopt-free") {
        // A free bot's own movement, never an order: it follows the master, with its passive orders kept.
        for (std::string own : {"free", "wander"}) {
            for (int mask = 0; mask < 8; ++mask) {
                bot.mode = own;
                for (int i = 0; i < 3; ++i) bot.passive[i] = mask & (1 << i);
                BindMaster(&brain, &master);
                assert(bot.mode == "follow");
                for (int i = 0; i < 3; ++i) assert(bot.passive[i] == bool(mask & (1 << i)));
            }
            for (bool& on : bot.passive) on = false;
            bot.mode = own;
            bot.window = true;
            BindMaster(&brain, &master);
            ApplyKit(&bot, 0, false);
            bot.window = false;
            tick(&bot);
            assert(bot.mode == "follow");
            // The same mode under the master is an order: a rekit keeps it.
            bot.mode = own;
            ApplyKit(&bot, 0, false);
            assert(bot.mode == own);
        }
        return 0;
    }
    if (which == "rekit" || which.find("bind-") == 0) {
        for (std::string mode : {"guard", "wander", "stay", "follow"}) {
            if (which != "rekit" && which != "bind-" + mode) continue;
            for (int mask = 0; mask < 8; ++mask) {
                bot.mode = mode;
                bot.live["guard"] = {95};
                bot.saved["guard"] = {84};
                for (int i = 0; i < 3; ++i) bot.passive[i] = mask & (1 << i);
                if (which != "rekit") BindMaster(&brain, &master);
                ApplyKit(&bot, 0, false);
                assert(bot.mode == mode);
                assert(bot.live.at("guard").point == 95);
                for (int i = 0; i < 3; ++i) assert(bot.passive[i] == bool(mask & (1 << i)));
            }
        }
        return 0;
    }
    if (which == "sight-active") {
        bot.sight = true;
        bot.live = {{"stay",{84}}};
        ApplyKit(&bot, 0, false);
        assert(bot.sight && bot.mode == "stay");
        tick(&bot);
        assert(bot.resets == 0);
        finishPull(bot);
        assert(bot.mode == "follow" && bot.resets == 1);
        bot.owed = true;
        ApplyKit(&bot, 1, true);
        tick(&bot);
        assert(bot.owed && bot.KitPending() && bot.resets == 1);
        bot.owed = false;
        tick(&bot);
        assert(!bot.KitPending() && bot.resets == 2 && bot.role == 1);
        return 0;
    }
    if (which == "pull-transfer") {
        Player player{&bot, 229, 1};
        bot.window = true;
        bot.live = {{"stay",{84}}, {"pull hold",{84}}};
        ApplyKit(&bot, 0, false);
        assert(bot.KitPending() && !bot.run);
        player.instance = 2;
        OnMapChanged(&player);
        bot.window = false;
        bot.ReleasePullHold();
        tick(&bot);
        assert(!bot.KitPending() && bot.resets == 1);
        assert(bot.mode == "follow");
        return 0;
    }
    if (which == "run-transfer") {
        Player player{&bot, 229, 1};
        bot.run = true;
        bot.live = {{"stay",{84}}};
        player.instance = 2;
        OnMapChanged(&player);
        ApplyKit(&bot, 0, false);
        assert(bot.mode != "stay" || bot.run);
        assert(!bot.run && bot.mode == "follow");
        bot.mode = "stay"; // A more recent explicit stay has no run marker.
        bot.live["stay"] = {95};
        OnMapChanged(&player);
        assert(bot.mode == "stay" && !bot.run);
        return 0;
    }
    if (which == "sight") {
        bot.live = {{"stay",{84}}};
        bot.sight = true;
        ApplyKit(&bot, 0, false);
        finishPull(bot);
        assert(!bot.sight && bot.mode == "follow");
        bot.saved = {{"return",{84}}, {"random",{83}}};
        bot.mode = "stay";
        bot.sight = true;
        ApplyKit(&bot, 0, false);
        finishPull(bot);
        assert(bot.mode == "follow" && !bot.live.count("return") && !bot.live.count("random"));
        for (auto prior : {"guard", "wander"}) {
            bot.mode = "stay";
            bot.sight = true;
            bot.underlying = prior;
            bot.passive[1] = true;
            ApplyKit(&bot, 0, false);
            finishPull(bot);
            assert(bot.mode == prior && bot.passive[1]);
        }
        bot.mode = "stay";
        bot.sight = true;
        bot.underlying = "stay";
        bot.live = {{"stay",{95}}};
        ApplyKit(&bot, 0, false);
        finishPull(bot);
        assert(bot.mode == "stay" && bot.live.at("stay").point == 95);
        return 0;
    }
    if (which == "guard") {
        bot.mode = "guard";
        bot.saved = {{"guard",{84}}, {"return",{84}}, {"random",{83}}};
        bot.live = {{"guard",{95}}, {"return",{95}}};
        ApplyKit(&bot, 0, false);
        assert(bot.mode == "guard" && bot.live.at("guard").point == 95);
        assert(bot.live.at("return").point == 95 && !bot.live.count("random"));
        bot.live.clear();
        ApplyKit(&bot, 0, false);
        assert(!bot.live.count("guard") && !bot.live.count("return"));
        return 0;
    }
    if (which == "instance") {
        Player player{&bot, 229, 1};
        bot.live = {{"stay",{84}}, {"return",{84}}, {"guard",{83}}, {"random",{81}}, {"home",{1}}};
        bot.saved = bot.live;
        bot.run = true;
        player.instance = 2;
        OnMapChanged(&player);
        assert(bot.live.size() == 1 && bot.live.count("home") && !bot.run);
        ApplyKit(&bot, 0, false);
        assert(!bot.live.count("stay") && !bot.live.count("return") && !bot.live.count("random"));
        assert(!bot.live.count("guard"));
        bot.mode = "stay";
        bot.live["stay"] = {95};
        ApplyKit(&bot, 0, false);
        assert(bot.mode == "stay" && bot.live.at("stay").point == 95);
        return 0;
    }
    bot.saved = {{"stay",{84}}, {"return",{85}}, {"random",{86}}, {"home",{1}}};
    bot.live = {{"stay",{95}}, {"return",{95}}, {"home",{2}}};
    ApplyKit(&bot, 0, false);
    assert(bot.mode == "stay" && !bot.run);
    assert(bot.live.at("stay").point == 95 && bot.live.at("return").point == 95);
    assert(!bot.live.count("random") && bot.live.at("home").point == 2);
    bot.run = true;
    bot.live = {{"stay",{64}}, {"random",{66}}};
    ApplyKit(&bot, 1, true);
    assert(bot.run && bot.live.at("stay").point == 64);
    assert(!bot.live.count("return") && bot.live.at("random").point == 66);
    bot.mode = "follow";
    bot.run = false;
    ApplyKit(&bot, 0, false);
    assert(bot.mode == "follow" && bot.live.at("stay").point == 64);
    bot.mode = "stay";
    bot.live = {{"stay",{50}}, {"pull hold",{50}}};
    bot.saved.clear();
    bot.window = true;
    ApplyKit(&bot, 0, false);
    tick(&bot);
    assert(bot.KitPending() && bot.live.at("pull hold").point == 50);
    bot.window = false;
    tick(&bot);
    assert(!bot.KitPending() && !bot.live.count("stay") && !bot.live.count("pull hold"));
    ApplyKit(&bot, 0, false);
    assert(!bot.live.count("stay") && !bot.live.count("pull hold"));
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "rekit"
            subprocess.run(["g++", "-std=c++17", "-UNDEBUG", "-x", "c++", "-", "-o", binary],
                           input=program, text=True, check=True)
            for case in ("adopt-free", "bind-guard", "bind-stay", "bind-follow", "rekit",
                         "stay", "sight", "guard", "instance", "sight-active", "run-transfer", "pull-transfer"):
                with self.subTest(case=case):
                    subprocess.run([binary, case], cwd=tmp, check=True)


if __name__ == "__main__":
    unittest.main()

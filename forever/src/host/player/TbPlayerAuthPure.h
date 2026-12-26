// The `.bot` rule without the core: who may name which bot for which verb (D-2, D-3, D-4, D-7, D-8 of the player-command spec).
// No core header and no legacy type; tested standalone by forever/tools/test_player_auth.cpp. The host half that reads the live
// objects is forever/src/host/player/TbPlayerCmd.cpp (`FactsOf`).
#pragma once

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstddef>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace player
{
// One refusal of a `.bot` word that names a GameMaster `.tb` command in its old text: a GameMaster keeps the GM words,
// a player gets the plain sentence that names the `.bot` command that actually helps him.
inline std::string BotOrGmText(bool gm, std::string_view gmText, std::string_view playerText)
{
    return std::string(gm ? gmText : playerText);
}
// D-4: what a verb costs. `help` names no bot; the owner tier holds every later verb that moves items, money or account state,
// and every work nobody pinned lower (unknown words fail closed).
enum class Tier
{
    None,
    Tactical,
    Owner,
};

inline std::string LowerWord(std::string_view word)
{
    std::string out;
    out.reserve(word.size());
    for (char c : word)
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

// The class-choice commands (#133: `.bot totem`, `.bot behavior`, `.bot blessing`, `.bot choice`, `.bot service`). Every write and
// every cast is Owner tier; `status` and the bare service query read only and are Tactical. Fail closed: anything not pinned
// Tactical is Owner, and `TierOf` above is untouched by these verbs.
inline Tier TierOfChoice(std::string_view verb, std::string_view sub)
{
    std::string const verbWord = LowerWord(verb);
    std::string const subWord = LowerWord(sub);
    if (subWord == "status")
        return Tier::Tactical;
    if (verbWord == "service" && subWord.empty())
        return Tier::Tactical;
    return Tier::Owner;
}

inline Tier TierOf(std::string_view verb)
{
    auto lower = [](std::string_view word)
    {
        std::string out;
        out.reserve(word.size());
        for (char c : word)
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        return out;
    };
    std::string const word = lower(verb);
    if (word.empty() || word == "help")
        return Tier::None;
    if (word == "follow" || word == "stay" || word == "attack" || word == "flee" || word == "who" || word == "roster" ||
        word == "list" || word == "stats")
        return Tier::Tactical;
    if (word == "add" || word == "logout" || word == "remove" || word == "summon" || word == "revive")
        return Tier::Owner;
    return Tier::Owner;
}

// The caller and the bot, as the host reads them. Ownership is the Battle.net account (D-1 amendment, 2026-11-22):
// `Caller.account` is the Battle.net account of the caller's session; `BotFacts.account` is that same id when the bot
// character's game account belongs to the caller's Battle.net account (the bot's own is cached at its login), else 0.
// So two game accounts of one Battle.net account own the same bots. A guid is never a guess at ownership.
struct Caller
{
    bool gm = false;
    std::uint32_t account = 0;
    std::uint64_t guid = 0;
};

struct BotFacts
{
    bool isBot = false;
    std::uint32_t account = 0;
    std::uint64_t master = 0;
    bool commandedByCaller = false;
    std::uint64_t groupLeader = 0;
    bool leaderIsBot = false;
    bool inRun = false;
    bool runOrders = false;    // AiPlayerbot.DungeonRunBotKeysForPlayers: a tactical order may reach a bot in a running run (the run pauses itself)
    std::uint64_t hirer = 0;   // the recorded hirer of a hired companion (HireLifecycle::GetMaster), 0 = not a hire
    bool guildControl = false; // a guild bot the caller claimed, or one of the caller's guild when the caller's rank may edit officer notes
    bool owned = false;        // somebody's bot: an alt (`.bot add`), a hire, a claimed guild bot, or a character on a player's Battle.net account
    bool poolUnowned = false;  // #842: a world pool bot nobody owns: not an alt (`.bot add`), not a hire, not a claimed guild bot
};

enum class Verdict
{
    Allowed,
    NotABot,
    NotYours,
    InRun,
};

// The one owner rule of every surface: two characters are one owner's when both Battle.net ids are known and equal. Account 0 is
// "unknown" and never matches (fail closed); a guid is never compared here.
inline bool OwnsBnet(std::uint32_t callerBnet, std::uint32_t botBnet)
{
    return callerBnet != 0 && botBnet != 0 && callerBnet == botBnet;
}

inline Verdict Decide(Caller const& caller, BotFacts const& bot, Tier tier)
{
    if (tier == Tier::None)
        return Verdict::Allowed;                 // nothing is addressed, so no bot rule applies
    if (!bot.isBot)
        return Verdict::NotABot;
    // A running dungeon run refuses every caller, GMs included (`.tb run pause` is the GM's way). With AiPlayerbot.DungeonRunBotKeysForPlayers
    // on (the player bot-key switch), a TACTICAL order is let through instead and the run sees it as an outside order and pauses itself;
    // owner verbs stay refused.
    if (bot.inRun && !(bot.runOrders && tier == Tier::Tactical))
        return Verdict::InRun;
    if (caller.gm)
        return Verdict::Allowed;
    // The bot's own Battle.net account. Account 0 is "unknown", never a match between two characters without one.
    if (OwnsBnet(caller.account, bot.account) || bot.guildControl)
        return Verdict::Allowed;
    if (tier == Tier::Tactical)
    {
        if (bot.master != 0 && bot.master == caller.guid)
            return Verdict::Allowed;
        if (bot.commandedByCaller)
            return Verdict::Allowed;
        if (bot.groupLeader != 0 && bot.groupLeader == caller.guid && !bot.leaderIsBot)
            return Verdict::Allowed;
    }
    return Verdict::NotYours;
}

// The owner half of the rule on its own, with no answer about acting now: the bot's own Battle.net account (two game accounts
// of one Battle.net account own the same bots) or the recorded hirer of a hire. A guid of 0 is never an owner and account 0 is
// "unknown", never a match; a GameMaster's way in is Decide's, and `.bot revive all` asks `boundToCaller` for a GM instead.
inline bool OwnsBot(Caller const& caller, BotFacts const& bot)
{
    if (OwnsBnet(caller.account, bot.account) || bot.guildControl)
        return true;
    return bot.hirer != 0 && bot.hirer == caller.guid;
}

// A hired companion lives on a hire account, not on its hirer's Battle.net account, so `Decide` alone answers `not-yours` to the
// player who hired it. This is `OwnsBot` before the codes `Decide` reports; `Decide` itself is unchanged, so every other verb keeps
// its behaviour until a ticket widens it, and a run still refuses its owner.
inline Verdict DecideOwnerOrHirer(Caller const& caller, BotFacts const& bot)
{
    if (bot.isBot && !bot.inRun && OwnsBot(caller, bot))
        return Verdict::Allowed;
    return Decide(caller, bot, Tier::Owner);
}

// The game's own party invite aimed at a bot: a bot nobody owns goes with anybody the engine's rules let in; somebody's bot
// only with whom `.bot invite` would let (GM, owner, hirer, guild bot controller). An alt that plays on its own
// (`playsAlone`) may join a stranger's party (#872): he gets combat orders there, never the owner's words.
inline bool MayTakeInvite(Caller const& caller, BotFacts const& bot, bool playsAlone)
{
    return caller.gm || !bot.owned || playsAlone || OwnsBot(caller, bot);
}

// The master binding as a proof of ownership (the owner tier of the chat words): it counts for a bot nobody owns, and for a
// hire's hirer. Somebody's bot in another player's party has that player as its master, and he is not its owner.
inline bool MasterCountsAsOwner(Caller const& caller, BotFacts const& bot)
{
    if (bot.master == 0 || bot.master != caller.guid)
        return false;
    return !bot.owned || (bot.hirer != 0 && bot.hirer == caller.guid);
}

// `.bot summon` only (#842): who is "in your own party". Outside a raid, your party; in a raid, your own subgroup of it (the five the
// game shows as your party), never the whole raid: a raider in another subgroup is not in your party.
inline bool InCallersOwnParty(bool sameGroup, bool groupIsRaid, bool sameSubgroup)
{
    return sameGroup && (!groupIsRaid || sameSubgroup);
}

// `.bot summon` only (#842): the owner-or-hirer rule (owner, hirer, guild bot controller, GM; a running run refuses everyone), plus a
// world pool bot nobody owns (BotFacts::poolUnowned, and no hirer) in the caller's own party (InCallersOwnParty) that has no master or
// is bound to the caller: a pool bot another player invited (bound as its master) is that player's companion. Another player's alt, hire
// or invited bot is never reached through the party. `ownRights` is the owner-or-hirer answer alone: only it opens the summon's owner
// dials (raise a dead bot, summon in combat, repair: SummonDialsFor), the rights `.bot revive` asks for too.
struct SummonRight
{
    Verdict verdict = Verdict::NotYours;
    bool ownRights = false;
};

struct SummonRosterBot
{
    std::string name;
    bool sameMap;
    float distance;
};

inline std::string SummonUsageText(std::vector<SummonRosterBot> const& bots)
{
    std::string text = ".bot summon <bot>";
    if (bots.empty())
        return text;

    std::size_t away = 0;
    for (SummonRosterBot const& bot : bots)
    {
        if (bot.sameMap && bot.distance <= 40.0f)
            continue;
        if (away++ >= 8)
            continue;
        text += away == 1 ? ". Your bots that are not with you: " : ", ";
        text += bot.name;
    }
    if (away > 8)
        text += ", and " + std::to_string(away - 8) + " more";
    return text + (away == 0 ? ". All your bots are with you." : ".");
}

inline SummonRight DecideSummon(Caller const& caller, BotFacts const& bot, bool inCallersParty)
{
    SummonRight right;
    right.verdict = DecideOwnerOrHirer(caller, bot);
    right.ownRights = right.verdict == Verdict::Allowed;
    if (right.verdict == Verdict::NotYours && inCallersParty && bot.poolUnowned && bot.hirer == 0 &&
        (bot.master == 0 || bot.master == caller.guid))
        right.verdict = Verdict::Allowed;
    return right;
}

// `.bot summon`'s wait (#842): one stamp per caller and bot, so one player's summon never spends another's wait. The caller is its
// Battle.net account (every character of one account shares the wait), or its character guid when the account is unknown (0); the two
// never collide (the top bit marks an account).
inline std::uint64_t SummonStampCaller(Caller const& caller)
{
    return caller.account != 0 ? ((std::uint64_t(1) << 63) | caller.account) : caller.guid;
}

// The owner tier of the chat words (R5 fix, ADR 0005: ownership is the Battle.net account). The legacy whisper gate
// (PlayerbotAI::IsBotOwnerOrGm) asks this for a line from a real player to a bot: `callerBnet` is the sender's Battle.net account
// and `botOwnerBnet` is the bot character's own Battle.net account (cached at its login, the way `.bot` reads it: TbPlayerCmd.cpp
// FactsOf), else 0. A GM always passes; account 0 is "unknown" and never matches. Two game accounts of one Battle.net account own
// the same bots; a stranger or a group member who is not the owner does not.
inline bool ChatOwnerAllowed(bool gm, std::uint32_t callerBnet, std::uint32_t botOwnerBnet)
{
    if (gm)
        return true;
    return OwnsBnet(callerBnet, botOwnerBnet);
}

inline char const* CodeOf(Verdict verdict)
{
    switch (verdict)
    {
        case Verdict::Allowed:  return "";
        case Verdict::NotABot:  return "not-a-bot";
        case Verdict::NotYours: return "not-yours";
        case Verdict::InRun:    return "in-run";
    }
    return "";
}

struct UninviteRefusal
{
    char const* code = "";
    char const* text = "";
};

inline UninviteRefusal CheckUninvite(Caller const& caller, BotFacts const& bot, bool sameParty, bool hired)
{
    if (!sameParty)
        return {"not-in-your-party", "that bot is not in your party"};
    Verdict const verdict = DecideOwnerOrHirer(caller, bot);
    if (verdict == Verdict::InRun)
        return {CodeOf(verdict), "stop the run first with .bot run stop"};
    if (verdict != Verdict::Allowed)
        return {CodeOf(verdict), "you may not remove that bot from your party"};
    if (hired)
        return {"would-dismiss-hire", "leaving the party would dismiss this companion. Use .bot logout to dismiss it"};
    return {};
}

// What a refused order says. A run's refusal names what works instead: the run walks the bot until it is paused or stopped.
inline std::string OrderRefusalText(Verdict verdict, std::string const& bot)
{
    if (verdict != Verdict::InRun)
        return "you may not order that bot";
    return bot + " is in a running dungeon run, which walks it: .bot run pause first (then order it, .bot run resume goes on), or "
        ".bot run stop. A player-led run pulls nothing while you keep walking or stand away from the packs.";
}

// D-1: the entry claims the command text only when its first word is `bot`, case-insensitively, followed by the end or a space.
// `rest` is the text after that word (leading blanks dropped, the tail as typed).
inline bool ClaimsCommand(std::string_view text, std::string_view& rest)
{
    rest = {};
    std::size_t i = 0;
    while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i])))
        ++i;
    std::string_view const word = text.substr(i);
    if (word.size() < 3)
        return false;
    for (std::size_t k = 0; k < 3; ++k)
        if (std::tolower(static_cast<unsigned char>(word[k])) != "bot"[k])
            return false;
    if (word.size() > 3 && !std::isspace(static_cast<unsigned char>(word[3])))
        return false;
    rest = word.substr(3);
    while (!rest.empty() && std::isspace(static_cast<unsigned char>(rest.front())))
        rest.remove_prefix(1);
    return true;
}

// TortoiseBots.Player.MaxBots: the configured value as the owned-login cap, 0..39 (39 is the player's own group plus a full
// 40-player raid). A value above 39 is clamped; 0 refuses every owned login.
inline std::uint32_t MaxBotsCap(std::int32_t configured)
{
    return static_cast<std::uint32_t>(std::clamp<std::int32_t>(configured, 0, 39));
}

// Whether `.bot add` may fill a raid: a configured cap above the party's four (five with the player) and the raid feature on.
// The login path ANDs the answer with its own switch again; at a cap of four or less the party keeps the 5-man refusal.
inline bool OwnedLoginMayRaid(std::uint32_t maxBots, bool raidsEnabled)
{
    return raidsEnabled && maxBots > 4;
}

// D-3/D-7: an owned login may skip the one-bot-per-account rule only for a character on the owner's Battle.net account and
// only under the cap; a GM may log any character in. Both accounts are Battle.net ids. `code` is the reply word on
// refusal ("" when allowed).
inline bool MayLoginOwned(std::uint32_t callerAccount, std::uint32_t characterAccount, bool callerGm, std::uint32_t ownedOnline,
                          std::uint32_t maxBots, std::string& code)
{
    code.clear();
    if (callerGm)
        return true;
    if (callerAccount == 0 || characterAccount == 0 || callerAccount != characterAccount)
    {
        code = "not-yours";
        return false;
    }
    if (ownedOnline >= maxBots)
    {
        code = "too-many";
        return false;
    }
    return true;
}

// A bot that fights alone, far from its owner (live 12-23: a priest fought one low enemy for over four minutes and `.bot summon`
// kept answering in-combat). Never a way out of a real fight: only the owner or hirer, out of combat himself, with nobody else
// of the party or raid fighting, never from a boss or a player, and only on a second ask a minute after the first. The minute
// counts from the first ask of this player for this bot in this fight, whatever its foes do; it ends when the bot leaves
// combat or 3 minutes pass without an ask. Never in an instance (a dungeon or raid): no skipped part or locked door.
constexpr float kLoneFightFarYd = 60.0f;
constexpr std::uint64_t kLoneFightWaitMs = 60000;
constexpr std::uint64_t kLoneFightForgetMs = 180000;

struct LoneFight
{
    bool ownRights = false;
    bool callerInCombat = false;
    bool botInCombat = false;
    bool otherInCombat = false;   // any other member of the caller's or the bot's group
    bool farOff = false;          // another map, or more than kLoneFightFarYd away
    bool bossOrPlayer = false;    // the bot's fight is with a boss or a player
    bool inDuel = false;          // either side is dueling a player: the duel itself, also in a PvP lull
    bool inInstance = false;      // either side in a dungeon or raid: never a way past a door or skipped part
};

// The lone-fight minute: the first ask of this fight and the last ask.
struct LoneFightMinute
{
    std::uint64_t sinceMs = 0;
    std::uint64_t lastAskMs = 0;
};

enum class LoneFightVerdict : std::uint8_t { No, Wait, Come };

// Three minutes without an ask starts a new minute; leaving combat ends it through the ask table (the leave-combat hook).
// The host uses the minute up only when the summon started; a refused or failed teleport leaves it for the next ask.
inline LoneFightVerdict DecideLoneFight(LoneFight const& f, std::uint64_t nowMs, LoneFightMinute& minute, std::uint32_t& leftS)
{
    leftS = 0;
    if (!f.botInCombat)
    {
        minute = LoneFightMinute{};   // the bot left combat: this fight's minute ends
        return LoneFightVerdict::No;
    }
    if (!minute.sinceMs || !minute.lastAskMs || (nowMs > minute.lastAskMs && nowMs - minute.lastAskMs > kLoneFightForgetMs))
        minute.sinceMs = nowMs;   // the first ask of this fight, or after 3 minutes without one
    minute.lastAskMs = nowMs;
    if (!f.ownRights || f.callerInCombat || f.otherInCombat || !f.farOff || f.bossOrPlayer || f.inDuel || f.inInstance)
        return LoneFightVerdict::No;
    std::uint64_t const waited = nowMs - minute.sinceMs;
    if (waited >= kLoneFightWaitMs)
        return LoneFightVerdict::Come;
    leftS = static_cast<std::uint32_t>((kLoneFightWaitMs - waited + 999) / 1000);
    return LoneFightVerdict::Wait;
}

// One caller's lone-fight ask about one bot: the minute's state and the bot's guid counter (so the table stays pure).
struct LoneAsk
{
    LoneFightMinute minute;
    std::uint64_t botGuid = 0;
};

// The ask table: one entry per caller and bot. The command and the world tick run on the world thread, the combat hook on
// map threads, so one mutex inside the class guards every access; the atomic size lets the hook skip the lock while empty.
class LoneAskTable
{
public:
    using Key = std::pair<std::uint64_t, std::uint64_t>;

    bool Empty() const { return _size.load(std::memory_order_acquire) == 0; }

    LoneAsk Get(Key const& key) const
    {
        std::lock_guard<std::mutex> lock(_lock);
        auto const it = _asks.find(key);
        return it == _asks.end() ? LoneAsk{} : it->second;
    }

    void Put(Key const& key, LoneAsk const& ask)
    {
        std::lock_guard<std::mutex> lock(_lock);
        _asks[key] = ask;
        _size.store(_asks.size(), std::memory_order_release);
    }

    void Erase(Key const& key)
    {
        std::lock_guard<std::mutex> lock(_lock);
        if (_asks.erase(key))
            _size.store(_asks.size(), std::memory_order_release);
    }

    // Every ask about one bot, for all callers: leaving combat ends this fight for good.
    void EraseBot(std::uint64_t botGuid)
    {
        std::lock_guard<std::mutex> lock(_lock);
        for (auto it = _asks.begin(); it != _asks.end();)
            if (it->second.botGuid == botGuid)
                it = _asks.erase(it);
            else
                ++it;
        _size.store(_asks.size(), std::memory_order_release);
    }

    // Removes one ask only while it still holds the minute a snapshot saw, so an ask restarted meanwhile stays.
    void EraseIf(Key const& key, LoneFightMinute const& seen)
    {
        std::lock_guard<std::mutex> lock(_lock);
        auto const it = _asks.find(key);
        if (it != _asks.end() && it->second.minute.sinceMs == seen.sinceMs && it->second.minute.lastAskMs == seen.lastAskMs)
        {
            _asks.erase(it);
            _size.store(_asks.size(), std::memory_order_release);
        }
    }

    std::map<Key, LoneAsk> Snapshot() const
    {
        std::lock_guard<std::mutex> lock(_lock);
        return _asks;
    }

private:
    mutable std::mutex _lock;
    std::map<Key, LoneAsk> _asks;
    std::atomic<std::size_t> _size{0};
};

// D-8: whether the summon cooldown still holds. GMs are exempt, 0 seconds means no cooldown, and a stamp of 0 is "never summoned".
// A clock that went backwards counts as just stamped: the cooldown never reads as expired.
inline bool SummonCooldownLeft(std::uint64_t nowMs, std::uint64_t lastMs, std::uint32_t cooldownS, bool gm, std::uint32_t& leftS)
{
    leftS = 0;
    if (gm || cooldownS == 0 || lastMs == 0)
        return false;
    std::uint64_t const cooldownMs = std::uint64_t(cooldownS) * 1000;
    std::uint64_t const elapsed = nowMs >= lastMs ? nowMs - lastMs : 0;
    if (elapsed >= cooldownMs)
        return false;
    leftS = static_cast<std::uint32_t>((cooldownMs - elapsed + 999) / 1000);
    return true;
}

// D-6: every value of a `.tb` reply record is percent-encoded (TbH3.h `Rec`: a byte outside [A-Za-z0-9._-] as %XX, upper-case hex).
// The `.bot` lines are human text, so the summon handler decodes the shared teleport's own refusal message back before showing it to
// the player (D-8: the message is that function's, never a second copy of its wording). A '%' that does not start two hex digits is
// kept as typed: a malformed escape is shown, never guessed at.
inline std::string EncDecode(std::string_view text)
{
    auto hexDigit = [](char c) -> int
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    };
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '%' && i + 2 < text.size())
        {
            int const high = hexDigit(text[i + 1]);
            int const low = hexDigit(text[i + 2]);
            if (high >= 0 && low >= 0)
            {
                out.push_back(static_cast<char>(high * 16 + low));
                i += 2;
                continue;
            }
        }
        out.push_back(text[i]);
    }
    return out;
}
}
}

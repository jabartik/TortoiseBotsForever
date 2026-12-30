// The fakes the real `.bot invite` handler and BotMgr::Ungroup are played against (test_hire_invite_play.py).

#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <string_view>

#include "host/player/TbLogoutHireReplyPure.h"

namespace playercmd = TortoiseBots::playercmd;

struct ObjectGuid
{
    std::uint64_t id = 0;
    static ObjectGuid const Empty;
    bool IsEmpty() const { return !id; }
    bool operator<(ObjectGuid const& o) const { return id < o.id; }
};
ObjectGuid const ObjectGuid::Empty{};

struct Group { int id = 0; };

struct Player
{
    ObjectGuid guid;
    std::string name;
    Group* group = nullptr;
    int removed = 0; // times it was taken out of a party: for a hire each one is its deletion
    ObjectGuid GetGUID() const { return guid; }
    std::string const& GetName() const { return name; }
    Group* GetGroup() const { return group; }
    void RemoveFromGroup() { group = nullptr; ++removed; }
};

struct HireLifecycle
{
    std::set<std::uint64_t> hired;
    static HireLifecycle& Instance() { static HireLifecycle life; return life; }
    bool IsHired(ObjectGuid guid) const { return hired.count(guid.id) != 0; }
};

Player* g_bot = nullptr;
Player* g_caller = nullptr;

struct BotMgr
{
    struct Bot { ObjectGuid master; bool wantParty = true; bool masterAway = true; std::uint32_t returnInstance = 0; };
    std::map<ObjectGuid, Bot> _bots;
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    Player* FindBot(ObjectGuid) const { return g_bot; }
    std::string Ungroup(ObjectGuid botGuid);
    bool RaidsEnabled() const { return false; }
    std::string GroupWith(ObjectGuid, ObjectGuid, bool)
    {
        if (g_bot->group && g_bot->group != g_caller->group)
            return "the bot is already in another party (use .tb ungroup first)";
        g_bot->group = g_caller->group;
        return {};
    }
};

struct Caller { bool gm = false; };
struct OwnerScope {};
struct OwnerFacts {};
enum class Verdict { Allowed, NotYours };

std::string g_said;
static std::string_view FirstWord(std::string_view text) { return text.substr(0, text.find(' ')); }
static void Say(Player*, std::string const& line) { g_said = line; }
static void Refuse(Player*, std::string const& verb, std::string const& code, std::string const& words)
{
    g_said = verb + ": refused " + code + " " + words;
}
static bool ResolveBot(std::string_view, Player*& bot, std::string&) { bot = g_bot; return true; }
static OwnerFacts FactsOf(Player*, Player*, OwnerScope const&) { return {}; }
static Verdict DecideOwnerOrHirer(Caller const&, OwnerFacts const&) { return Verdict::Allowed; }
static char const* CodeOf(Verdict) { return "not-yours"; }

#include "ungroup.inc"
#include "invite.inc"

static int g_fail = 0;
#define CHECK(cond) do { if (!(cond)) { ++g_fail; std::printf("FAIL line %d: %s  [%s]\n", __LINE__, #cond, g_said.c_str()); } } while (0)

static bool Has(char const* words) { return g_said.find(words) != std::string::npos; }

struct Stage
{
    Group mine{ 1 }, other{ 2 };
    Player caller, bot;
    Stage(bool hired, Group* botGroup)
    {
        caller.guid.id = 1;
        caller.name = "Player";
        caller.group = &mine;
        bot.guid.id = 2;
        bot.name = "Aria";
        bot.group = botGroup == &mine ? &mine : botGroup ? &other : nullptr;
        g_bot = &bot;
        g_caller = &caller;
        g_said.clear();
        HireLifecycle::Instance().hired.clear();
        if (hired)
            HireLifecycle::Instance().hired.insert(bot.guid.id);
        BotMgr::Instance()._bots.clear();
        BotMgr::Instance()._bots[bot.guid].master = caller.guid;
    }
    void Put(bool elsewhere) { bot.group = elsewhere ? &other : &mine; }
    void Invite() { HandleInvite(&caller, Caller{}, OwnerScope{}, "Aria"); }
};

int main()
{
    {
        Stage s(true, nullptr);
        s.Put(true);
        s.Invite();
        CHECK(s.bot.removed == 0);
        CHECK(s.bot.group == &s.other);
        CHECK(BotMgr::Instance()._bots[s.bot.guid].master.id == 1); // nothing changed
        CHECK(Has("refused"));
        CHECK(Has("Aria is in another group"));
        CHECK(Has("dismiss"));
        CHECK(!Has(".bot logout"));
    }
    {
        Stage s(true, nullptr);
        s.Put(false);
        s.Invite();
        CHECK(s.bot.removed == 0);
        CHECK(Has("ok Aria is already with you"));
    }
    {
        Stage s(true, nullptr);
        s.Invite();
        CHECK(s.bot.group == &s.mine);
        CHECK(Has("ok joined your party"));
    }
    {
        Stage s(false, nullptr); // your own bot moves over as before
        s.Put(true);
        s.Invite();
        CHECK(s.bot.removed == 1);
        CHECK(s.bot.group == &s.mine);
        CHECK(Has("ok joined your party"));
    }
    {
        // `.tb ungroup` and the module's own crews go through Ungroup: it never takes a hire out either.
        Stage s(true, nullptr);
        s.Put(true);
        CHECK(!BotMgr::Instance().Ungroup(s.bot.guid).empty());
        CHECK(s.bot.removed == 0);
        CHECK(BotMgr::Instance()._bots[s.bot.guid].master.id == 1);
        HireLifecycle::Instance().hired.clear();
        CHECK(BotMgr::Instance().Ungroup(s.bot.guid).empty());
        CHECK(s.bot.removed == 1);
        CHECK(BotMgr::Instance()._bots[s.bot.guid].master.IsEmpty());
    }
    if (g_fail)
    {
        std::printf("hire invite play: %d checks failed\n", g_fail);
        return 1;
    }
    std::printf("hire invite play: passed\n");
    return 0;
}

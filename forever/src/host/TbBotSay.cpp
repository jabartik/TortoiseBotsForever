#include "host/TbBotSay.h"
#include "host/TbBotSayPure.h"
#include "host/TbText.h"

#include <atomic>

#include "Config.h"

namespace tbhost
{
namespace botsay
{

namespace
{
// Read once per config load: the engine asks per tick and per bot, and an old live file without the key must not make
// the config manager warn on every check.
std::atomic<bool> g_enabled{false};
}

void LoadConfig()
{
    g_enabled.store(sConfigMgr->GetBoolDefault("TortoiseBots.Chat.Say", false, true), std::memory_order_relaxed);
}

bool Enabled()
{
    return g_enabled.load(std::memory_order_relaxed);
}

std::string Line(std::string_view qualifier, std::uint32_t pick, std::uint32_t weaponSubclass)
{
    using namespace TortoiseBots::botsay::pure;
    if (!Enabled())
        return {};
    KindLines const* row = FindKind(qualifier);
    if (!row)
        return {};
    char const* key = PickLine(*row, pick);
    if (!IsAmmoCall(row->kind))
        return TortoiseBots::tbtext::For(nullptr, key);
    char const* ammo = AmmoWord(weaponSubclass);
    return ammo ? TortoiseBots::tbtext::For(nullptr, key, {ammo}) : std::string();
}

std::string SayItLine()
{
    if (!Enabled())
        return std::string();
    return TortoiseBots::tbtext::For(nullptr, TortoiseBots::botsay::pure::kSayItLine);
}

}
}

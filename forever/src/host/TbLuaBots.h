// The module's ForeverLua bot provider (TBF-B1, SPEC-forever-lua-bot-api.md section 7). Register() is called once from
// AddSC_tortoisebots when both modules are built; Shutdown() from TBF's WorldScript::OnShutdown. Without the engine the
// implementations are not compiled and both calls are compiled out at the call sites.
#pragma once

#include <cstdint>
#include <string>

class ObjectGuid;

namespace TortoiseBots
{
namespace luabots
{
// Hands the engine the module's provider (static lifetime, never unregistered). Available only when the module is built
// with TORTOISEBOTS_SLICE1 and TBF_WITH_FOREVER_LUA.
void Register();
// TortoiseBots.Enable changed (the world thread calls it after every config load): available() answers true only while the
// module is enabled. A shutdown is final: after Shutdown() the provider never becomes available again.
void SetEnabled(bool enabled);
// After the world shutdown the provider answers available() == false; the engine empties its snapshot on the next tick.
void Shutdown();
// A level or talent change: the bot's cached role/spec words are recomputed on the next snapshot (host/TbLuaBots.cpp).
void Invalidate(ObjectGuid const& bot);
// Whether a plan `lua` row can raise its named hook now: the provider registered with a hook-capable engine, the module
// is enabled, the engine is pumping the provider and the last pump is fresh. False when the module or engine is not
// built in (TbRun.cpp asks each tick).
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1 && defined(TBF_WITH_FOREVER_LUA) && TBF_WITH_FOREVER_LUA
bool RunHooksAvailable();
// Takes any Lua error reported by Tortulua for the active `lua` row so the run ends the row with a clear note.
bool TakeRunHookError(ObjectGuid const& leader, std::string const& plan, std::uint32_t step, std::uint8_t leg,
    std::string const& hook, std::string& errorOut);
#else
inline bool RunHooksAvailable() { return false; }
inline bool TakeRunHookError(ObjectGuid const&, std::string const&, std::uint32_t, std::uint8_t, std::string const&,
    std::string&) { return false; }
#endif
}  // namespace luabots
}  // namespace TortoiseBots

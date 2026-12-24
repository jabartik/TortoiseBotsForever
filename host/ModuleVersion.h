#pragma once

// The module's own version (BuildVersion) is baked in at build time from VERSION.txt and the checkout's commit:
// forever/src/TbVersion.h.
#include "TbVersion.h"

// Core revision the module is compiled into. The core's own compiled values
// from <revision.h> are always the source; ForeverCore's revision.h is
// GitRevision.h, a class rather than macros.
#include "GitRevision.h"
#ifndef REVISION_HASH
#include "GitRevision.h"
#define REVISION_HASH GitRevision::GetHash()
#define REVISION_DATE GitRevision::GetDate()
#endif
#include <string>

namespace TortoiseBots {

// Revision/date of the core the module runs inside.
inline std::string CoreRevision()
{
    return std::string(REVISION_HASH);
}

inline std::string CoreRevisionDate()
{
    return std::string(REVISION_DATE);
}

// Author credit and canonical source shown at startup, on login and by
// `.bot about`. This is the program's Appropriate Legal Notice under
// AGPL-3.0 section 5(d); modified versions must keep displaying it.
constexpr char const* kModuleAuthor = "Sagiroth";
constexpr char const* kModuleSourceUrl = "https://gitlab.com/tortoisebots/TortoiseBots";
constexpr char const* kModuleLicence = "AGPL-3.0";
constexpr char const* kAddonSourceUrl = "https://gitlab.com/tortoisebots/TortoiseBotsManager";

// Addon protocol levels sent as TBM:PROTO, separate from release numbers:
// the level this module speaks and the lowest TortoiseBotsManager level it
// works with. Raise them only when a change needs the addon updated too;
// fields appended at the end of a line need no raise.
constexpr unsigned kAddonProtocol = 1;
constexpr unsigned kMinAddonProtocol = 1;

inline std::string AttributionLine()
{
    return std::string("by ") + kModuleAuthor + " - " + kModuleSourceUrl +
        " (" + kModuleLicence + ", source available)";
}

} // namespace TortoiseBots

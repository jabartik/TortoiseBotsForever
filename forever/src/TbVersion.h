// The module's version, baked in at build time (forever/cmake/TbVersion.cmake, forever/src/TbVersion.cpp).
#pragma once

#include <string>

namespace TortoiseBots
{
// "1.0.0" from a release tag, "1.0.0+<commit>" from any other commit, "1.0.0" from a source archive without git.
std::string BuildVersion();
// BuildVersion() with the module's commit and the core's, for `.bot version` and `.tb version`.
std::string VersionReport();
}

// See TbVersion.h. The only file that reads the generated header, so a new commit recompiles one file.
#include "TbVersion.h"
#include "TbVersionPure.h"
#include "GitRevision.h"

#if __has_include("TbVersionData.h")
#include "TbVersionData.h"
#else   // compiled without the CMakeLists.txt step that writes the header: nothing is known
#define TB_VERSION_RELEASE ""
#define TB_VERSION_COMMIT ""
#define TB_VERSION_TAGGED 0
#define TB_VERSION_MODIFIED 0
#endif

namespace TortoiseBots
{
std::string BuildVersion()
{
    return versiontext::VersionText(TB_VERSION_RELEASE, TB_VERSION_COMMIT, TB_VERSION_TAGGED != 0, TB_VERSION_MODIFIED != 0);
}

std::string VersionReport()
{
    return versiontext::ReportText(BuildVersion(), TB_VERSION_COMMIT, TB_VERSION_MODIFIED != 0, GitRevision::GetHash());
}
}

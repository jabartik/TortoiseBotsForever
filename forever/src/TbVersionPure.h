// The module's version text (`.bot version`, `.tb version`). No core header; tested by forever/tools/test_version_pure.cpp.
#pragma once

#include <string>
#include <string_view>

namespace TortoiseBots
{
namespace versiontext
{
inline std::string CommitText(std::string_view commit, bool modified)
{
    return std::string(commit) + (modified ? "-modified" : "");
}

// "1.0.0" for a build of the release tag itself (or with no commit to tell it apart), else the last release plus the commit:
// "1.0.0+0123456789", "-modified" when tracked files differ from that commit.
inline std::string VersionText(std::string_view release, std::string_view commit, bool releaseTag, bool modified)
{
    std::string text = release.empty() ? std::string("unknown") : std::string(release);
    if (!commit.empty() && (!releaseTag || modified))
        text += "+" + CommitText(commit, modified);
    return text;
}

// What a fault report needs on one line: the version, the module's commit and the commit of the core it was built with.
inline std::string ReportText(std::string_view version, std::string_view commit, bool modified, std::string_view core)
{
    return std::string(version) +
        " (commit " + (commit.empty() ? std::string("unknown") : CommitText(commit, modified)) +
        ", core " + (core.empty() ? std::string("unknown") : std::string(core)) + ")";
}
} // namespace versiontext
} // namespace TortoiseBots

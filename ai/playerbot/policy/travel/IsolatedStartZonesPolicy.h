#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

// AiPlayerbot.IsolatedStartZones parsing and the `.reload config` apply rule, kept core-free so the
// startup parser and the reload path share one implementation and the reload sequence is testable
// (tools/test_isolated_start_zones_policy.cpp). PlayerbotAIConfig logs the rejected tokens.

namespace ai
{
namespace isolated_start_zones
{
    struct ParseResult
    {
        std::unordered_set<std::uint32_t> zones;
        std::vector<std::string> invalid;
    };

    // Comma-separated positive 32-bit zone/area ids; surrounding spaces and tabs are trimmed and
    // blank tokens skipped. Every malformed token is reported (in input spelling) and skipped, as at
    // startup.
    inline ParseResult ParseIsolatedStartZones(std::string const& value)
    {
        ParseResult result;
        std::string::size_type start = 0;
        while (start <= value.size())
        {
            std::string::size_type const comma = value.find(',', start);
            std::string const token = value.substr(start,
                comma == std::string::npos ? std::string::npos : comma - start);
            start = comma == std::string::npos ? value.size() + 1 : comma + 1;
            std::string::size_type const first = token.find_first_not_of(" \t");
            if (first == std::string::npos)
                continue;
            std::string::size_type const last = token.find_last_not_of(" \t");
            std::string const text = token.substr(first, last - first + 1);
            char* end = nullptr;
            unsigned long long const parsed = std::strtoull(text.c_str(), &end, 10);
            if (!end || *end != '\0' || text[0] == '-' || parsed == 0 || parsed > 0xFFFFFFFFull)
            {
                result.invalid.push_back(token);
                continue;
            }
            result.zones.insert(static_cast<std::uint32_t>(parsed));
        }
        return result;
    }

    // Applies a reread. A failed read (missing or unparsable aiplayerbot.conf) keeps the loaded set;
    // a successful one replaces it wholesale, so clearing the list turns the rescue off again.
    inline bool ApplyIsolatedStartZonesReload(bool readOk, std::string const& value,
        std::unordered_set<std::uint32_t>& current, std::vector<std::string>& invalid)
    {
        if (!readOk)
            return false;
        ParseResult parsed = ParseIsolatedStartZones(value);
        current = std::move(parsed.zones);
        invalid = std::move(parsed.invalid);
        return true;
    }
}
}

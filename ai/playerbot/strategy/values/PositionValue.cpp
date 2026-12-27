
#include "playerbot/playerbot.h"
#include "PositionValue.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>

using namespace ai;

PositionValue::PositionValue(PlayerbotAI* ai, std::string name)
    : ManualSetValue<ai::PositionMap&>(ai, positions, name)
{
}

std::string PositionValue::Save()
{
    std::ostringstream out;
    bool first = true;
    for (ai::PositionMap::iterator i = value.begin(); i != value.end(); ++i)
    {
        std::string name = i->first;
        ai::PositionEntry pos = i->second;
        if (pos.isSet())
        {
            if (!first) out << "^";
            else first = false;

            out << name << "=" << pos.x << "," << pos.y << "," << pos.z << "," << pos.mapId;
        }
    }
    return out.str();
}

bool PositionValue::Load(std::string text)
{
    PositionMap loaded;
    if (!text.empty() && text.back() == '^')
        return false;
    for (std::string const& entry : split(text, '^'))
    {
        std::size_t const separator = entry.find('=');
        if (separator == 0 || separator == std::string::npos)
            return false;

        std::istringstream coordinates(entry.substr(separator + 1));
        float x, y, z;
        std::int64_t mapId;
        char first, second, third;
        if (!(coordinates >> x >> first >> y >> second >> z >> third >> mapId) ||
            first != ',' || second != ',' || third != ',' || coordinates.peek() != std::char_traits<char>::eof() ||
            !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
            mapId < 0 || mapId > std::numeric_limits<uint32>::max())
            return false;

        loaded[entry.substr(0, separator)].Set(x, y, z, static_cast<uint32>(mapId));
    }
    value.swap(loaded);
    return true;
}

PositionEntry SinglePositionValue::Calculate()
{
    PositionMap& posMap = AI_VALUE(PositionMap&, "position");
    return posMap[getQualifier()];
}
void SinglePositionValue::Set(PositionEntry value)
{
    PositionMap& posMap = AI_VALUE(PositionMap&,"position");
    PositionEntry pos = posMap[getQualifier()];
    pos = value;
    posMap[getQualifier()] = pos;
}
void SinglePositionValue::Reset()
{
    PositionMap& posMap = AI_VALUE(PositionMap&, "position");
    PositionEntry pos = posMap[getQualifier()];
    pos.Reset();
    posMap[getQualifier()] = pos;
}

#pragma once

#include <cstring>

namespace ai
{
    // Whether a creature template name is a town-guard title. The hostile-town
    // index (WorldPosition::EnsureHostileTownIndex, WorldPosition.cpp) treats a
    // name match as a guard because the DB's guard bit is missing on guards
    // that kill bots: Splintertree 12903, Nijel's 8151, Guard Clarke 934, and
    // the Braves/Grunts/Watchers/Elites/Cavalrymen that carry the PVP flag
    // without the guard bit. Titles cover EN + FR/DE/ES client locales.
    //
    // Furbolg camps name their own camp guard "... Den Watcher" (Deadwood,
    // Winterfall, Timbermaw, Foulweald, Barkskin, Thistlefur, Blackmaw). Those
    // are not town guards: indexing them made the camps hostile towns, and the
    // order farm leg refused their ground ("route-blocked Felwood (hostile
    // town guards)", w14 Myraniel/Varcus). The camp mobs are handled by the
    // ordinary creature-level and route gates instead. No town guard carries
    // a "Den Watcher" name; the other "Watcher" templates (Sen'jin Watcher,
    // Bluffwatcher, the Duskwood Night Watch, Harvest Watcher and the like)
    // keep their old match.
    inline bool TownGuardNameIsGuardTitle(char const* name)
    {
        if (!name || !*name)
            return false;
        if (std::strstr(name, "Den Watcher") != nullptr)
            return false;
        return std::strstr(name, "Guard") != nullptr ||
            std::strstr(name, "Sentinel") != nullptr ||
            std::strstr(name, "Sentry") != nullptr ||
            std::strstr(name, "Deathguard") != nullptr ||
            std::strstr(name, "Brave") != nullptr ||
            std::strstr(name, "Grunt") != nullptr ||
            std::strstr(name, "Watcher") != nullptr ||
            std::strstr(name, "Elite") != nullptr ||
            std::strstr(name, "Cavalryman") != nullptr ||
            std::strstr(name, "Mountaineer") != nullptr ||
            std::strstr(name, "Gardien") != nullptr ||
            std::strstr(name, "Schildwache") != nullptr ||
            std::strstr(name, "Guardia") != nullptr;
    }
}

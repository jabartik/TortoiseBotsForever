#pragma once

#include "Common.h"
#include "playerbot/policy/rpg/CampPolicy.h"
#include "playerbot/policy/rpg/CampSpotLoaderPolicy.h"
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace TortoiseBots
{

struct CampSpot
{
    uint32 id = 0;
    uint32 map = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float orientation = 0.0f;
    uint32 zoneId = 0;
    std::string name;
    std::string note;
    uint8 source = 0;
};

// A camp a bot lit and still sits at. The owner keeps its session while this row exists: its fire would go out with it.
struct ActiveCampInfo
{
    uint32 botGuid = 0;
    uint32 mapId = 0;
    uint32 zoneId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float orientation = 0.0f;
    std::string spotName;
};

// The answer to a candidate spot on a loaded map: floor, outdoors, dry, the ground round it within the slope limit, and
// no other spot within 50 yd. The loader only checks the row's shape: it runs before any map is loaded.
struct CampSpotCheck
{
    bool ok = false;
    bool mapUnavailable = false;
    char const* reason = "";
    uint32 zoneId = 0;
    float floorZ = 0.0f;
};

class CampMgr
{
public:
    static CampMgr& Instance();

    void Load();

    std::optional<CampSpot> FindNearestSpot(uint32 mapId, float x, float y, float z, float maxRangeYd) const;
    std::optional<std::pair<CampSpot, float>> FindNearestSpotWithDist(uint32 mapId, float x, float y, float z, float maxRangeYd) const;
    void AddSpot(CampSpot const& spot);
    bool RemoveSpotById(uint32 id);
    std::vector<CampSpot> GetSpots() const;
    size_t GetSpotCount() const;

    // Checked on the world thread with the spot's map loaded: by the bot before it lights a fire there, and by the
    // GameMaster's commands. A spot that fails is set aside for this run with one log line.
    CampSpotCheck CheckSpot(uint32 mapId, float x, float y, float z, uint32 excludeSpotId = 0) const;
    void DisableSpot(uint32 id, char const* reason);
    bool IsSpotDisabled(uint32 id) const;

    // The fires the core offers, read from the client data at load (CampFireKit). Empty: no bot can light a fire.
    std::vector<CampFireKit> const& GetFireKits() const { return m_fireKits; }
    bool HasFireKits() const { return !m_fireKits.empty(); }

    void SetActiveCamp(ActiveCampInfo const& info);
    void ClearActiveCamp(uint32 botGuid);
    bool IsActiveCampOwner(uint32 botGuid) const;
    std::vector<ActiveCampInfo> GetActiveCamps() const;

    // Why each bot's last camp ended (a string literal), for `.tb camp status`.
    void SetLastEndReason(uint32 botGuid, char const* reason);
    char const* GetLastEndReason(uint32 botGuid) const;

private:
    CampMgr() = default;
    void LoadFireKits();

    mutable std::mutex m_spotsMutex;
    std::vector<CampSpot> m_spots;
    std::unordered_set<uint32> m_disabledSpots;

    std::vector<CampFireKit> m_fireKits;

    mutable std::mutex m_activeMutex;
    std::unordered_map<uint32, ActiveCampInfo> m_activeCamps;
    std::unordered_map<uint32, char const*> m_lastEndReasons;
};

}  // namespace TortoiseBots

#define sCampMgr (::TortoiseBots::CampMgr::Instance())

#include "DetourAlloc.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "MapDefines.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace
{
using Point = std::array<float, 3>;
Point const NearBox{3, 5, 3};
Point const TallBox{3, 50, 3};

struct Hop
{
    int map;
    std::string plan, from, to;
    Point start, end;
    std::string proof;
};

bool ReadPoint(std::istream& input, Point& point)
{
    // Detour uses the core's Y, Z, X order.
    return (input >> point[2] >> point[0] >> point[1]) &&
        std::all_of(point.begin(), point.end(), [](float value) { return std::abs(value) <= 100000; });
}

bool ReadHop(std::string const& line, Hop& hop)
{
    auto const tab = line.find('\t');
    std::istringstream fields(line.substr(0, tab));
    std::string extra;
    if (!(fields >> hop.map >> hop.plan >> hop.from >> hop.to) || hop.map < 0 ||
        !ReadPoint(fields, hop.start) || !ReadPoint(fields, hop.end) || (fields >> extra))
        return false;

    if (tab != std::string::npos)
    {
        auto const reason = line.find('\t', tab + 1);
        if (reason == std::string::npos || reason == tab + 1 || reason + 1 == line.size())
            return false;
        hop.proof = line.substr(tab);
    }
    return true;
}

float Distance(Point const& a, Point const& b)
{
    return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

std::string MapStem(int map, int width)
{
    std::ostringstream name;
    name << std::setfill('0') << std::setw(width) << map;
    return name.str();
}

[[noreturn]] void BadFile(fs::path const& file)
{
    throw std::runtime_error("cannot read walking map file " + file.string());
}

class WalkingMap
{
public:
    WalkingMap(fs::path const& directory, int map, std::ostream& errors) : _map(map), _errors(errors)
    {
        std::string stem = MapStem(map, 4);
        if (!fs::exists(directory / (stem + ".mmap")))
            stem = MapStem(map, 3);
        fs::path const file = directory / (stem + ".mmap");
        if (!fs::exists(file))
        {
            _errors << "missing walking map file for map " << map << '\n';
            return;
        }
        std::ifstream input(file, std::ios::binary);
        std::uint32_t magic{};
        if (!input.read(reinterpret_cast<char*>(&magic), sizeof(magic)))
            BadFile(file);
        bool const hasHeader = magic == MMAP_MAGIC;
        if (hasHeader)
        {
            std::uint32_t version{};
            if (!input.read(reinterpret_cast<char*>(&version), sizeof(version)))
                BadFile(file);
            if (version != MMAP_VERSION)
                throw std::runtime_error("walking map file " + file.string() + " has version " +
                    std::to_string(version) + ", expected " + std::to_string(MMAP_VERSION));
        }
        else
            input.seekg(0);

        dtNavMeshParams params{};
        std::uint32_t extraConnections{};
        if (!input.read(reinterpret_cast<char*>(&params), sizeof(params)) || params.maxTiles <= 0 ||
            (hasHeader && !input.read(reinterpret_cast<char*>(&extraConnections), sizeof(extraConnections))) ||
            (params.maxPolys <= 0 && (!hasHeader || sizeof(dtPolyRef) != 8)) ||
            !std::isfinite(params.tileWidth) || !std::isfinite(params.tileHeight) ||
            params.tileWidth <= 0 || params.tileHeight <= 0 ||
            !std::all_of(params.orig, params.orig + 3, [](float value) { return std::isfinite(value); }))
            BadFile(file);
        _mesh.reset(dtAllocNavMesh());
        if (!_mesh || dtStatusFailed(_mesh->init(&params)))
            BadFile(file);

        std::vector<fs::path> tiles;
        for (auto const& entry : fs::directory_iterator(directory))
        {
            std::string const name = entry.path().stem().string();
            if (entry.path().extension() != ".mmtile" || name.size() != stem.size() + 4 ||
                name.compare(0, stem.size(), stem) != 0 || name.find_first_not_of("0123456789", stem.size()) !=
                std::string::npos)
                continue;
            tiles.push_back(entry.path());
        }
        if (tiles.empty())
        {
            _errors << "missing map tiles for map " << map << '\n';
            return;
        }
        std::sort(tiles.begin(), tiles.end());
        for (auto const& tile : tiles)
            LoadTile(tile);

        _query.reset(dtAllocNavMeshQuery());
        if (!_query || dtStatusFailed(_query->init(_mesh.get(), 65535)))
            throw std::runtime_error("cannot start the walking map query");
        _filter.setIncludeFlags(NAV_GROUND | NAV_GROUND_STEEP | NAV_WATER | NAV_ROAD);
    }

    void Check(Hop const& hop, std::ostream& output)
    {
        if (!_query)
            return;

        Point start{}, end{};
        auto startRef = Nearest(hop.start, NearBox, start);
        if (!startRef)
            startRef = Nearest(hop.start, TallBox, start);
        auto const nearEnd = Nearest(hop.end, NearBox, end);
        auto const endRef = nearEnd ? nearEnd : Nearest(hop.end, TallBox, end);
        bool const startTile = startRef || HasTile(hop.start);
        bool const endTile = endRef || HasTile(hop.end);
        if (!startTile || !endTile)
            return;

        float shortBy = 0;
        if (nearEnd)
        {
            if (!startRef)
                return;
            std::array<dtPolyRef, 4096> path;
            int count = 0;
            dtStatus const status = _query->findPath(startRef, endRef, start.data(), end.data(), &_filter,
                path.data(), &count, path.size());
            if (dtStatusFailed(status) || dtStatusDetail(status, DT_OUT_OF_NODES | DT_BUFFER_TOO_SMALL) || !count)
            {
                _errors << "could not check path on map " << _map << " for " << hop.plan << ' '
                        << hop.from << " to " << hop.to << '\n';
                return;
            }
            if (path[count - 1] == endRef)
                return;
            Point last{};
            if (dtStatusFailed(_query->closestPointOnPoly(path[count - 1], end.data(), last.data(), nullptr)))
                throw std::runtime_error("cannot read the end of a walking map path");
            shortBy = Distance(last, hop.end);
            if (shortBy <= 5)
                return;
        }

        auto const bare = BareLine(hop.start, hop.end);
        if (!bare || (*bare < 8 && endRef))
            return;
        output << (hop.proof.empty() ? "hit" : "known") << '\t' << (nearEnd ? "hole" : "end")
               << '\t' << _map << '\t' << hop.plan << '\t' << hop.from << '\t' << hop.to
               << std::fixed << std::setprecision(1) << "\tbare " << *bare << " yd";
        if (nearEnd)
            output << "\tends " << shortBy << " yd short";
        output << hop.proof << '\n';
    }

    void WriteWay(Hop const& hop, std::ostream& output) const
    {
        char const* status;
        std::vector<Point> const corners = FindWay(hop, status);
        float length = 0;
        for (std::size_t i = 1; i < corners.size(); ++i)
            length += Distance(corners[i - 1], corners[i]);

        output << status << '\t' << _map << '\t' << hop.plan << '\t' << hop.from << '\t' << hop.to
               << '\t' << std::setprecision(std::numeric_limits<float>::max_digits10) << length;
        for (Point const& corner : corners)
            output << '\t' << corner[2] << ',' << corner[0] << ',' << corner[1];
        output << '\n';
    }

private:
    std::vector<Point> FindWay(Hop const& hop, char const*& result) const
    {
        result = "none";
        if (!_query)
            return {};

        Point start{}, end{};
        // The tall box can snap a point to a different floor.
        auto const startRef = Nearest(hop.start, NearBox, start);
        auto const endRef = Nearest(hop.end, NearBox, end);
        if (!startRef || !endRef)
            return {};

        std::array<dtPolyRef, 4096> path;
        int count = 0;
        dtStatus const status = _query->findPath(startRef, endRef, start.data(), end.data(), &_filter,
            path.data(), &count, path.size());
        if (dtStatusFailed(status) || !count)
            return {};

        dtPolyRef const last = path[count - 1];
        if (last != endRef)
        {
            Point onLast{};
            if (dtStatusFailed(_query->closestPointOnPoly(last, end.data(), onLast.data(), nullptr)))
                return {};
            end = onLast;
        }

        std::vector<float> points(3 * (path.size() + 2));
        int npoints = 0;
        dtStatus const straight = _query->findStraightPath(start.data(), end.data(), path.data(), count,
            points.data(), nullptr, nullptr, &npoints, points.size() / 3);
        if (dtStatusFailed(straight) || !npoints)
            return {};
        bool const partial = last != endRef || dtStatusDetail(status, DT_PARTIAL_RESULT | DT_BUFFER_TOO_SMALL) ||
            dtStatusDetail(straight, DT_PARTIAL_RESULT | DT_BUFFER_TOO_SMALL);
        result = partial ? "partial" : "full";
        std::vector<Point> corners;
        corners.reserve(npoints);
        for (int i = 0; i < npoints; ++i)
            corners.push_back({points[3 * i], points[3 * i + 1], points[3 * i + 2]});
        return corners;
    }

    void LoadTile(fs::path const& file)
    {
        std::ifstream input(file, std::ios::binary);
        MmapTileHeader header{};
        auto const fileSize = fs::file_size(file);
        if (!input.read(reinterpret_cast<char*>(&header), sizeof(header)) || header.mmapMagic != MMAP_MAGIC ||
            header.mmapVersion != MMAP_VERSION || header.dtVersion != DT_NAVMESH_VERSION ||
            header.size < sizeof(dtMeshHeader) || header.size > INT32_MAX || header.size != fileSize - sizeof(header))
            BadFile(file);
        std::unique_ptr<unsigned char, decltype(&dtFree)> data(
            static_cast<unsigned char*>(dtAlloc(header.size, DT_ALLOC_PERM)), dtFree);
        if (!data || !input.read(reinterpret_cast<char*>(data.get()), header.size) ||
            dtStatusFailed(_mesh->addTile(data.get(), header.size, DT_TILE_FREE_DATA, 0, nullptr)))
            BadFile(file);
        data.release();
    }

    dtPolyRef Nearest(Point const& point, Point const& box, Point& onMesh) const
    {
        dtPolyRef ref = 0;
        if (dtStatusFailed(_query->findNearestPoly(point.data(), box.data(), &_filter, &ref, onMesh.data())))
            throw std::runtime_error("cannot search the walking map");
        return ref;
    }

    bool HasTile(Point const& point)
    {
        int x, y;
        _mesh->calcTileLoc(point.data(), &x, &y);
        dtMeshTile const* tile = nullptr;
        if (_mesh->getTilesAt(x, y, &tile, 1))
            return true;
        if (_missing.emplace(x, y).second)
            _errors << "missing map tile " << x << ',' << y << " on map " << _map << '\n';
        return false;
    }

    std::optional<float> BareLine(Point const& start, Point const& end)
    {
        float const length = Distance(start, end);
        int const intervals = std::max(1, static_cast<int>(std::ceil(length / 2)));
        int run = 0, longest = 0;
        for (int i = 0; i <= intervals; ++i)
        {
            float const t = static_cast<float>(i) / intervals;
            Point sample{};
            for (std::size_t axis = 0; axis < sample.size(); ++axis)
                sample[axis] = start[axis] + t * (end[axis] - start[axis]);
            Point onMesh{};
            if (Nearest(sample, NearBox, onMesh))
                run = 0;
            else if (!HasTile(sample))
                return std::nullopt;
            else
                longest = std::max(longest, ++run);
        }
        return std::min(length, longest * (length / intervals));
    }

    int _map;
    std::ostream& _errors;
    std::unique_ptr<dtNavMesh, decltype(&dtFreeNavMesh)> _mesh{nullptr, dtFreeNavMesh};
    std::unique_ptr<dtNavMeshQuery, decltype(&dtFreeNavMeshQuery)> _query{nullptr, dtFreeNavMeshQuery};
    dtQueryFilter _filter;
    std::set<std::pair<int, int>> _missing;
};

int CheckHops(fs::path const& directory, std::istream& input, std::ostream& output, std::ostream& errors,
    bool ways = false)
{
    try
    {
        if (!fs::is_directory(directory))
            throw std::runtime_error("walking map directory is missing: " + directory.string());
        std::unique_ptr<WalkingMap> map;
        int current = -1;
        std::string line;
        for (int number = 1; std::getline(input, line); ++number)
        {
            Hop hop{};
            if (!ReadHop(line, hop))
                throw std::runtime_error("invalid hop on input line " + std::to_string(number));
            if (hop.map != current)
            {
                current = hop.map;
                map.reset();
                map = std::make_unique<WalkingMap>(directory, current, errors);
            }
            if (ways)
                map->WriteWay(hop, output);
            else
                map->Check(hop, output);
        }
        if (!input.eof())
            throw std::runtime_error("cannot read hop input");
    }
    catch (std::exception const& error)
    {
        errors << error.what() << '\n';
        return 2;
    }
    return 0;
}
}

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "--ways")
        return CheckHops(argv[2], std::cin, std::cout, std::cerr, true);
    if (argc != 2)
    {
        std::cerr << "usage: plan_mesh_holes MMAPS_DIRECTORY < HOPS\n";
        return 2;
    }
    return CheckHops(argv[1], std::cin, std::cout, std::cerr);
}

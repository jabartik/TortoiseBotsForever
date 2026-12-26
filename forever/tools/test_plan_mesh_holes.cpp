#define main plan_mesh_holes_main
#include "plan_mesh_holes.cpp"
#undef main

#include "DetourNavMeshBuilder.h"

#include <cstdlib>

namespace
{
void Require(bool condition, char const* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void WriteMesh(fs::path const& directory, std::string const& map, bool bridge)
{
    unsigned short const vertices[] = {
        0, 0, 0,  0, 0, 20,  10, 0, 20,  10, 0, 0,
        30, 0, 0,  30, 0, 20,  40, 0, 20,  40, 0, 0,
        0, 0, 30,  10, 0, 30,  30, 0, 30,  40, 0, 30,
    };
    unsigned short const wall = 0x800f;
    unsigned short const bridgeLink = bridge ? 4 : wall;
    unsigned short const polygons[] = {
        0, 1, 2, 3,   wall, 2, wall, wall,
        4, 5, 6, 7,   wall, 3, wall, wall,
        1, 8, 9, 2,   wall, wall, bridgeLink, 0,
        5, 10, 11, 6, bridgeLink, wall, wall, 1,
        2, 9, 10, 5,  2, wall, 3, wall,
    };
    unsigned short const flags[] = {NAV_GROUND, NAV_GROUND, NAV_GROUND, NAV_GROUND, NAV_GROUND};
    unsigned char const areas[] = {1, 1, 1, 1, 1};
    dtNavMeshCreateParams tile{};
    tile.verts = vertices;
    tile.vertCount = 12;
    tile.polys = polygons;
    tile.polyFlags = flags;
    tile.polyAreas = areas;
    tile.polyCount = bridge ? 5 : 4;
    tile.nvp = 4;
    tile.bmax[0] = tile.bmax[2] = 64;
    tile.bmax[1] = 2;
    tile.walkableHeight = 2;
    tile.walkableRadius = 0.5f;
    tile.walkableClimb = 0.5f;
    tile.cs = tile.ch = 1;
    tile.buildBvTree = true;
    unsigned char* data = nullptr;
    int size = 0;
    Require(dtCreateNavMeshData(&tile, &data, &size), "could not build test tile");

    dtNavMeshParams params{};
    params.tileWidth = params.tileHeight = 64;
    params.maxTiles = 4;
    params.maxPolys = 16;
    std::ofstream mapFile(directory / (map + ".mmap"), std::ios::binary);
    mapFile.write(reinterpret_cast<char const*>(&params), sizeof(params));
    Require(bool(mapFile), "could not write test map");
    MmapTileHeader header{};
    header.mmapMagic = MMAP_MAGIC;
    header.dtVersion = DT_NAVMESH_VERSION;
    header.mmapVersion = MMAP_VERSION;
    header.size = size;
    std::ofstream tileFile(directory / (map + "0000.mmtile"), std::ios::binary);
    tileFile.write(reinterpret_cast<char const*>(&header), sizeof(header));
    tileFile.write(reinterpret_cast<char const*>(data), size);
    dtFree(data);
    Require(bool(tileFile), "could not write test tile");
}

void TestHops(fs::path const& directory)
{
    WriteMesh(directory, "0001", false);
    WriteMesh(directory, "0002", true);
    std::istringstream hops(
        "1 test 0:1 0:2 5 5 0 5 35 0\n"
        "2 test 0:1 0:2 5 5 0 5 35 0\n"
        "2 test 0:1 0:3 5 5 0 25 5 0\n"
        "2 test 0:3 0:4 25 5 0 25 35 0\n"
        "2 test 0:4 0:2 25 35 0 5 35 0\n"
        "2 test 0:2 1:0 5 35 0 5 52 0\n"
        "1 test 0:5 0:6 5 5 0 5 35 0\t2026-12-25\tWalked in a full run\n"
        "2 test 0:2 1:1 5 35 0 5 75 0\n");
    std::ostringstream output, errors;
    Require(CheckHops(directory, hops, output, errors) == 0, "findings and missing tiles must exit zero");
    std::string const findings = output.str();
    Require(findings.find("hit\thole\t1\ttest\t0:1\t0:2\t") != std::string::npos, "long gap was missed");
    Require(findings.find("hit\tend\t2\ttest\t0:2\t1:0\t") != std::string::npos, "off-mesh end was missed");
    Require(findings.find("known\thole\t1\ttest\t0:5\t0:6\t") != std::string::npos, "known hop was missed");
    Require(findings.find("\t2026-12-25\tWalked in a full run\n") != std::string::npos, "known proof was omitted");
    Require(std::count(findings.begin(), findings.end(), '\n') == 3, "unexpected warning for a walkable hop");
    Require(errors.str().find("missing map tile 1,0 on map 2") != std::string::npos, "missing tile was not named");

    std::istringstream broken("1 test 0:1 0:2 5 5\n");
    Require(CheckHops(directory, broken, output, errors) == 2, "broken hop must exit nonzero");
}

void TestWays(fs::path const& directory)
{
    std::istringstream hops(
        "2 test 0:1 0:2 5 5 0 5 35 0\n"
        "1 test 0:1 0:2 5 5 0 5 35 0\n"
        "2 test 0:2 0:3 5 35 0 5 75 0\n"
        "2 test 0:3 0:4 5 5 0 5 5 0\n"
        "3 test 0:1 0:2 5 5 0 5 35 0\n");
    std::ostringstream output, errors;
    Require(CheckHops(directory, hops, output, errors, true) == 0, "ways must exit zero");
    std::istringstream ways(output.str());
    std::string full, partial, none, stationary, missing, extra;
    Require(bool(std::getline(ways, full) && std::getline(ways, partial) && std::getline(ways, none) &&
        std::getline(ways, stationary) && std::getline(ways, missing) && !std::getline(ways, extra)),
        "ways must give one line per hop");

    std::string const prefix = "full\t2\ttest\t0:1\t0:2\t";
    Require(full.compare(0, prefix.size(), prefix) == 0, "connected mesh must give a full way");
    Require(std::abs(std::stof(full.substr(prefix.size())) - (20 + 2 * std::hypot(5.f, 15.f))) < 0.01f,
        "the length must follow the corners around the gap");
    Require(full.substr(full.find('\t', prefix.size())) == "\t5,5,0\t20,10,0\t20,30,0\t5,35,0",
        "the way must give the corners in world coordinates");
    Require(partial.find("partial\t1\ttest\t0:1\t0:2\t") == 0, "disconnected mesh must give a partial way");
    Require(partial.rfind("\t5,5,0\t5,10,0") != std::string::npos, "partial way must end on the reachable polygon");
    Require(none == "none\t2\ttest\t0:2\t0:3\t0", "off-mesh end must give no way");
    Require(stationary == "full\t2\ttest\t0:3\t0:4\t0\t5,5,0", "stationary hop must give the stand point");
    Require(missing == "none\t3\ttest\t0:1\t0:2\t0", "missing map must give no way");
}
}

int main()
{
    char name[] = "plan-mesh-holes-test-XXXXXX";
    if (!mkdtemp(name))
        return 1;
    int result = 0;
    try
    {
        TestHops(name);
        TestWays(name);
        std::cout << "Plan mesh hole checks passed\n";
    }
    catch (std::exception const& error)
    {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    fs::remove_all(name);
    return result;
}

#include "gameplay_api.hpp"
#include "gameplay_chunk.hpp"
#include "gameplay_chunk_rendering.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {

void logResult(const std::string& name, bool ok, int& passed, int& failed) {
    if (ok) {
        ++passed;
        std::cout << "[pass] " << name << "\n";
    } else {
        ++failed;
        std::cout << "[fail] " << name << "\n";
    }
}

bool tilesMatch(const Tile& a, const Tile& b) {
    return a.type == b.type && a.richness == b.richness && a.elevation == b.elevation && a.walkable == b.walkable && a.mineable == b.mineable;
}

bool pixelMatch(const SurfacePixel& a, const SurfacePixel& b) {
    return a.worldX == b.worldX && a.worldY == b.worldY && a.glyph == b.glyph && a.fgR == b.fgR && a.fgG == b.fgG && a.fgB == b.fgB && a.bgR == b.bgR
        && a.bgG == b.bgG && a.bgB == b.bgB && a.light == b.light && a.elevation == b.elevation && a.hasCreature == b.hasCreature
        && a.hasFeature == b.hasFeature;
}

bool surfacePixelFramesMatch(const std::vector<SurfacePixel>& a, const std::vector<SurfacePixel>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!pixelMatch(a[i], b[i])) {
            return false;
        }
    }
    return true;
}

bool vectorsEqual(const std::vector<float>& a, const std::vector<float>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

bool missionOfferMatch(const Mission& lhs, const Mission& rhs) {
    return lhs.id == rhs.id && lhs.title == rhs.title && lhs.targetItem == rhs.targetItem && lhs.targetCount == rhs.targetCount
        && lhs.rewardCredits == rhs.rewardCredits && lhs.rewardFuel == rhs.rewardFuel && lhs.complete == rhs.complete;
}

bool tradeOfferMatch(const TradeOffer& lhs, const TradeOffer& rhs) {
    return lhs.item == rhs.item && lhs.buyPrice == rhs.buyPrice && lhs.sellPrice == rhs.sellPrice;
}

bool stationMatch(const SpaceStation& lhs, const SpaceStation& rhs) {
    if (lhs.name != rhs.name || lhs.buyOffers.size() != rhs.buyOffers.size() || lhs.missionOffers.size() != rhs.missionOffers.size()) {
        return false;
    }
    for (std::size_t i = 0; i < lhs.buyOffers.size(); ++i) {
        if (!tradeOfferMatch(lhs.buyOffers[i], rhs.buyOffers[i])) {
            return false;
        }
    }
    for (std::size_t i = 0; i < lhs.missionOffers.size(); ++i) {
        if (!missionOfferMatch(lhs.missionOffers[i], rhs.missionOffers[i])) {
            return false;
        }
    }
    return true;
}

bool planetBlueprintMatch(const PlanetBlueprint& lhs, const PlanetBlueprint& rhs) {
    return lhs.name == rhs.name && lhs.seed == rhs.seed && lhs.biome == rhs.biome && lhs.radius == rhs.radius;
}

bool systemsMatch(const StarSystem& lhs, const StarSystem& rhs) {
    if (lhs.sx != rhs.sx || lhs.sy != rhs.sy || lhs.seed != rhs.seed || lhs.name != rhs.name || lhs.starClass != rhs.starClass) {
        return false;
    }
    if (lhs.planets.size() != rhs.planets.size()) {
        return false;
    }
    for (std::size_t i = 0; i < lhs.planets.size(); ++i) {
        if (!planetBlueprintMatch(lhs.planets[i], rhs.planets[i])) {
            return false;
        }
    }
    return stationMatch(lhs.station, rhs.station);
}

bool renderFramesMatch(const SurfaceRenderContext& lhs, const SurfaceRenderContext& rhs) {
    return lhs.minLight == rhs.minLight && lhs.maxLight == rhs.maxLight && lhs.avgLight == rhs.avgLight
        && lhs.tileCount == rhs.tileCount && surfacePixelFramesMatch(lhs.frame.pixels, rhs.frame.pixels);
}

} // namespace

int main() {
    int passed = 0;
    int failed = 0;

    const u64 galaxySeed = 0x7F4A7C15A11D11ULL;
    const u64 systemSeed = 0x123456789ABCDEF0ULL;
    const u64 planetSeed = 0x5EEDBEEFCAFE1234ULL;

    {
        const StarSystem first = makeSystem(3, -4, systemSeed);
        const StarSystem second = makeSystem(3, -4, systemSeed);
        logResult("makeSystem deterministic for same inputs", systemsMatch(first, second), passed, failed);
    }

    {
        const PlanetBlueprint blueprint{"Deterministic-Prime", planetSeed, "Crystal", 100};
        Planet left(blueprint, galaxySeed);
        Planet right(blueprint, galaxySeed);
        const std::vector<std::pair<int, int>> points{
            {0, 0}, {1, 0}, {-1, 2}, {17, -11}, {-40, 7}, {27, 9}, {-13, 29}, {102, -63}
        };

        bool sampleTilesMatch = true;
        for (const auto& point : points) {
            const Tile& lhs = left.tileAt(point.first, point.second);
            const Tile& rhs = right.tileAt(point.first, point.second);
            if (!tilesMatch(lhs, rhs)) {
                sampleTilesMatch = false;
                break;
            }
        }
        logResult("Planet tile generation deterministic at sampled coordinates", sampleTilesMatch, passed, failed);

        bool creaturePresenceMatch = true;
        for (const auto& point : points) {
            if (left.hasCreatureAt(point.first, point.second) != right.hasCreatureAt(point.first, point.second)) {
                creaturePresenceMatch = false;
                break;
            }
            if (left.hasFeatureAt(point.first, point.second) != right.hasFeatureAt(point.first, point.second)) {
                creaturePresenceMatch = false;
                break;
            }
        }
        logResult("Planet entity feature presence deterministic at sampled coordinates", creaturePresenceMatch, passed, failed);
    }

    {
        PlanetBlueprint blueprint{"Surface-Determinism", planetSeed, "Arid", 120};
        Planet p1(blueprint, galaxySeed);
        Planet p2(blueprint, galaxySeed);
        Player player;
        player.x = 42;
        player.y = -15;

        const SurfaceRenderContext ctx1 =
            buildSurfaceRenderContext(p1, player, SurfaceRenderMode::ProceduralGraphics, SurfaceTerrainPassMode::FullBlend);
        const SurfaceRenderContext ctx2 =
            buildSurfaceRenderContext(p2, player, SurfaceRenderMode::ProceduralGraphics, SurfaceTerrainPassMode::FullBlend);
        logResult("Surface render context deterministic (procedural graphics)", renderFramesMatch(ctx1, ctx2), passed, failed);

        const std::vector<SurfacePixel> framePixels1 = buildSurfaceRenderFrame(p1, player, SurfaceRenderMode::ProceduralGraphics, SurfaceTerrainPassMode::FullBlend);
        const std::vector<SurfacePixel> framePixels2 = buildSurfaceRenderFrame(p2, player, SurfaceRenderMode::ProceduralGraphics, SurfaceTerrainPassMode::FullBlend);
        logResult("Surface render frame deterministic (procedural graphics)", surfacePixelFramesMatch(framePixels1, framePixels2), passed, failed);

        const NormalizedRgbaBuffer bg1 = buildSurfaceNormalizedRgbaBuffer(ctx1.frame, true);
        const NormalizedRgbaBuffer bg2 = buildSurfaceNormalizedRgbaBuffer(ctx2.frame, true);
        const bool rgbaMatch = bg1.width == bg2.width && bg1.height == bg2.height && vectorsEqual(bg1.rgba, bg2.rgba);
        logResult("Normalized RGBA buffer deterministic", rgbaMatch, passed, failed);
    }

    std::cout << "\nDeterministic test summary: " << passed << " passed, " << failed << " failed.\n";
    return failed == 0 ? 0 : 1;
}

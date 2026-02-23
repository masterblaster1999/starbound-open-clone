#include "gameplay_chunk_rendering.hpp"

#include <algorithm>
#include <chrono>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#if defined(_WIN32)
inline void ensureWin32AnsiOutput() {
    static bool initialized = false;
    if (initialized) {
        return;
    }
    initialized = true;

    HANDLE consoleHandle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (consoleHandle == INVALID_HANDLE_VALUE || consoleHandle == NULL) {
        return;
    }
    DWORD mode = 0;
    if (GetConsoleMode(consoleHandle, &mode)) {
        SetConsoleMode(consoleHandle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
}
#else
inline void ensureWin32AnsiOutput() {
}
#endif

namespace {
using RenderClock = std::chrono::high_resolution_clock;
using RenderMs = std::chrono::duration<double, std::milli>;
} // namespace

struct RenderColor {
    int r;
    int g;
    int b;
};

inline int clampChannel(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return value;
}

inline int floatChannelToByte(float value) {
    return clampChannel(static_cast<int>(std::round(value * 255.0f)));
}

inline double clampUnitRange(double value, double minValue, double maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

inline RenderColor clampColor(int r, int g, int b) {
    return {clampChannel(r), clampChannel(g), clampChannel(b)};
}

struct BiomeProfile {
    RenderColor terrainShift;
    RenderColor horizonWash;
    RenderColor featureGlow;
    double ambient;
    double paletteStrength;
    double slopeBias;
    double elevationBias;
};

inline RenderColor mixColor(const RenderColor& a, const RenderColor& b, double t) {
    const double blend = clampUnitRange(t, 0.0, 1.0);
    return clampColor(
        static_cast<int>(std::round(static_cast<double>(a.r) * (1.0 - blend) + static_cast<double>(b.r) * blend)),
        static_cast<int>(std::round(static_cast<double>(a.g) * (1.0 - blend) + static_cast<double>(b.g) * blend)),
        static_cast<int>(std::round(static_cast<double>(a.b) * (1.0 - blend) + static_cast<double>(b.b) * blend)));
}

inline bool startsWithIgnoreCase(const std::string& source, const std::size_t offset, const char* needle) {
    if (needle == nullptr || *needle == '\0' || offset >= source.size()) {
        return false;
    }
    for (std::size_t j = 0; needle[j] != '\0'; ++j) {
        if (offset + j >= source.size()) {
            return false;
        }
        char a = source[offset + j];
        char b = needle[j];
        if (a >= 'A' && a <= 'Z') {
            a += 32;
        }
        if (b >= 'A' && b <= 'Z') {
            b += 32;
        }
        if (a != b) {
            return false;
        }
    }
    return true;
}

inline bool containsIgnoreCase(const std::string& source, const char* needle) {
    if (needle == nullptr || *needle == '\0' || source.empty()) {
        return false;
    }
    for (std::size_t i = 0; i < source.size(); ++i) {
        if (startsWithIgnoreCase(source, i, needle)) {
            return true;
        }
    }
    return false;
}

inline BiomeProfile biomeProfileForPlanet(const Planet& planet) {
    const std::string& biome = planet.blueprint().biome;
    if (containsIgnoreCase(biome, "ice") || containsIgnoreCase(biome, "frost") || containsIgnoreCase(biome, "glacier")) {
        return {{140, 180, 255}, {190, 225, 255}, {220, 255, 255}, 0.72, 0.60, 0.58, 0.08};
    }
    if (containsIgnoreCase(biome, "lava") || containsIgnoreCase(biome, "magma") || containsIgnoreCase(biome, "volcan")) {
        return {{200, 90, 70}, {255, 140, 90}, {255, 200, 150}, 0.55, 0.40, 0.72, -0.02};
    }
    if (containsIgnoreCase(biome, "sand") || containsIgnoreCase(biome, "desert")) {
        return {{220, 190, 130}, {255, 220, 150}, {255, 245, 200}, 0.62, 0.45, 0.42, 0.04};
    }
    if (containsIgnoreCase(biome, "forest") || containsIgnoreCase(biome, "jungle") || containsIgnoreCase(biome, "wild")) {
        return {{65, 180, 95}, {120, 220, 120}, {220, 255, 180}, 0.64, 0.52, 0.40, 0.10};
    }

    const u64 h = splitmix64(planet.blueprint().seed ^ 0x3F0D6D6A6BFFULL);
    const double rr = hashTo01(static_cast<int>(h & 0x7FFFFFFF), static_cast<int>((h >> 17) & 0x7FFFFFFF), h);
    const double rg = hashTo01(static_cast<int>(h & 0x7FFFFF), static_cast<int>((h >> 31) & 0x7FFFFFFF), h ^ 0xA5A5A5A5ULL);
    const double rb = hashTo01(static_cast<int>(h & 0x7FFF), static_cast<int>((h >> 47) & 0x7FFFFFFF), h ^ 0x5A5A5A5AULL);
    return {{static_cast<int>(std::round(72 + 126.0 * rr)),
             static_cast<int>(std::round(82 + 122.0 * rg)),
             static_cast<int>(std::round(88 + 104.0 * rb))},
            RenderColor{180, 225, 210},
            RenderColor{255, 255, 255},
            0.62,
            0.34,
            0.50};
}

inline int hashBiome(int wx, int wy, u64 seed) {
    const u64 h = splitmix64(static_cast<u64>(wx) * 0x9E3779B97F4A7C15ULL + static_cast<u64>(wy) * 0xBF58476D1CE4E5B9ULL + seed);
    return static_cast<int>(h & 0x7FFFFFFF);
}

inline double slopeShadow(const Planet& planet, int wx, int wy, int elevation) {
    const int e = elevation;
    const int eN = planet.tileAt(wx, wy + 1).elevation;
    const int eS = planet.tileAt(wx, wy - 1).elevation;
    const int eE = planet.tileAt(wx + 1, wy).elevation;
    const int eW = planet.tileAt(wx - 1, wy).elevation;
    const double slope = (std::abs(eN - e) + std::abs(eS - e) + std::abs(eE - e) + std::abs(eW - e)) / 4.0;
    return clampUnitRange(1.0 - (slope / 55.0), 0.20, 1.0);
}

inline RenderColor baseTileColor(TileType type) {
    switch (type) {
        case TileType::Water:
            return {10, 70, 160};
        case TileType::Lava:
            return {160, 45, 25};
        case TileType::Sand:
            return {188, 164, 105};
        case TileType::Dirt:
            return {102, 86, 66};
        case TileType::Stone:
            return {128, 128, 128};
        case TileType::Ice:
            return {180, 220, 255};
        case TileType::Crystal:
            return {130, 190, 250};
        case TileType::Metal:
            return {130, 130, 145};
        case TileType::Forest:
            return {40, 120, 46};
        default:
            return {70, 70, 70};
    }
}

inline double viewRangeLightFalloff(int dx, int dy) {
    const double radius = static_cast<double>(VIEW_RADIUS);
    const double dist = std::sqrt(static_cast<double>(dx * dx + dy * dy));
    const double t = dist / (radius > 0.0 ? (radius + 1.0) : 1.0);
    return clampUnitRange(1.0 - (t * 0.55), 0.52, 1.0);
}

inline char asciiTerrainGlyph(TileType tileType, int seed) {
    switch (tileType) {
        case TileType::Water:
            return (seed % 4 == 0) ? '~' : (seed % 2 == 0 ? ':' : '.');
        case TileType::Lava:
            return (seed % 3 == 0) ? '*' : (seed % 2 == 0 ? '+' : '^');
        case TileType::Sand:
            return (seed % 5 == 0) ? ':' : '.';
        case TileType::Dirt:
            return (seed % 4 == 0) ? ',' : '.';
        case TileType::Stone:
            return (seed % 3 == 0) ? ';' : (seed % 2 == 0 ? ',' : '.');
        case TileType::Ice:
            return (seed % 3 == 0) ? '\'' : '`';
        case TileType::Crystal:
            return (seed % 2 == 0) ? '*' : '+';
        case TileType::Metal:
            return (seed % 3 == 0) ? '+' : '#';
        case TileType::Forest:
            return (seed % 3 == 0) ? 'w' : '"';
        default:
            return '.';
    }
}

inline RenderColor applyLight(const RenderColor& color, double light) {
    const double clamped = clampUnitRange(light, 0.2, 1.35);
    return clampColor(static_cast<int>(std::round(static_cast<double>(color.r) * clamped)),
                      static_cast<int>(std::round(static_cast<double>(color.g) * clamped)),
                      static_cast<int>(std::round(static_cast<double>(color.b) * clamped)));
}

inline double normalizeElevation(int elevation) {
    return clampUnitRange((static_cast<double>(elevation) + 120.0) / 240.0, 0.0, 1.0);
}

inline RenderColor applyBiomeRenderPass(const RenderColor& base,
                                       const BiomeProfile& biome,
                                       TileType tileType,
                                       int elevation,
                                       double light,
                                       int terrainSeed) {
    const double elevationNorm = normalizeElevation(elevation);
    const double biomeBaseMix = clampUnitRange(0.22 + (elevationNorm * 0.34) + (terrainSeed % 15) / 50.0, 0.10, 0.70);
    RenderColor color = mixColor(base, biome.terrainShift, biomeBaseMix * 0.65);
    const double wash = clampUnitRange(0.05 + (1.0 - clampUnitRange(light, 0.2, 1.35)) * 0.35 + (terrainSeed % 17) / 100.0, 0.05, 0.45);
    color = mixColor(color, biome.horizonWash, wash);

    if (tileType == TileType::Water) {
        color = mixColor(color, biome.horizonWash, clampUnitRange(0.08 + (terrainSeed % 11) * 0.008, 0.08, 0.30));
    } else if (tileType == TileType::Lava) {
        color = mixColor(color, biome.terrainShift, clampUnitRange(0.12 + (terrainSeed % 13) * 0.01, 0.12, 0.40));
    } else if (tileType == TileType::Ice) {
        color = mixColor(color, RenderColor{225, 245, 255}, clampUnitRange(0.15 + (terrainSeed % 19) * 0.006, 0.10, 0.35));
    } else if (tileType == TileType::Crystal) {
        color = mixColor(color, RenderColor{255, 255, 255}, clampUnitRange(0.20 + (terrainSeed % 31) * 0.006, 0.12, 0.45));
    } else if (tileType == TileType::Forest) {
        color = mixColor(color, biome.featureGlow, clampUnitRange(0.06 + (terrainSeed % 23) * 0.007, 0.05, 0.28));
    } else if (tileType == TileType::Stone) {
        color = mixColor(color, biome.terrainShift, clampUnitRange(0.06 + (1.0 - clampUnitRange(light, 0.2, 1.35)) * 0.14, 0.02, 0.20));
    }

    return color;
}

inline RenderColor proceduralTileColor(const Planet& planet,
                                     int wx,
                                     int wy,
                                     TileType tileType,
                                     int elevation,
                                     double& outLight) {
    const RenderColor base = baseTileColor(tileType);
    const BiomeProfile biome = biomeProfileForPlanet(planet);
    const u64 seed = planet.blueprint().seed;
    const int terrainSeed = hashBiome(wx, wy, seed);

    const double macro = fbmNoise(static_cast<double>(wx) * 0.07 + 123.0,
                                 static_cast<double>(wy) * 0.07 + 123.0,
                                 seed,
                                 3,
                                 0.62);
    const double ridge = fbmNoise(static_cast<double>(wx) * 0.18 + 9.0,
                                 static_cast<double>(wy) * 0.18 - 9.0,
                                 seed ^ 0xC0FFEEULL,
                                 2,
                                 0.55);
    const double grain = fbmNoise(static_cast<double>(wx) * 0.52 + 31.0,
                                 static_cast<double>(wy) * 0.52 - 91.0,
                                 seed ^ 0xDAD5EULL,
                                 1,
                                 0.5);

    const int macroShift = static_cast<int>(std::round((macro - 0.5) * 24.0));
    const int ridgeShift = static_cast<int>(std::round((ridge - 0.5) * 18.0));
    const int grainShift = static_cast<int>(std::round((grain - 0.5) * 10.0));
    RenderColor material = clampColor(base.r + macroShift + grainShift,
                                     base.g + ridgeShift + (grainShift / 2),
                                     base.b + (macroShift + ridgeShift) / 4);
    material = mixColor(material, biome.terrainShift, biome.paletteStrength);

    const double elevationN = normalizeElevation(elevation);
    const double slope = slopeShadow(planet, wx, wy, elevation);
    const double horizon = fbmNoise(static_cast<double>(wx) * 0.015 + static_cast<double>(wy) * 0.018,
                                   1.0,
                                   seed ^ 0xB1D42DULL,
                                   1,
                                   0.5);
    const double noiseBias = (hashTo01((wx * 17), (wy * 37), seed ^ 0xBEEF00DULL) - 0.5);
    const double biomeBias = std::sin((static_cast<double>(wx) + 0.5 * static_cast<double>(wy) + 33.0) * 0.07 + horizon * 2.5)
                                * 0.06;

    const RenderColor contourWash = mixColor(
        {biome.horizonWash.r, biome.horizonWash.g, biome.horizonWash.b},
        {material.r, material.g, material.b},
        clampUnitRange(1.0 - std::abs(elevationN - 0.5) * 2.0 + 0.05, 0.0, 1.0));
    material = mixColor(material, contourWash, 0.20 + (elevationN * 0.20));

    const double terrainLight = clampUnitRange((biome.ambient + (slope * biome.slopeBias) + (elevationN * biome.elevationBias) + (noiseBias * 0.12) + biomeBias),
                                           0.16,
                                           1.35);
    outLight = terrainLight;

    material = applyLight(material, terrainLight);

    if (tileType == TileType::Water) {
        const int wave = static_cast<int>((hashBiome(wx, wy, seed) % 18) - 9);
        material = clampColor(material.r + 7 + wave / 2, material.g + 13 + wave / 3, material.b + 26 + wave);
        if ((terrainSeed % 11) < 3) {
            material = clampColor(material.r + 8, material.g + 18, material.b + 26);
        }
    } else if (tileType == TileType::Lava) {
        const int pulse = static_cast<int>((hashBiome(wx * 2, wy * 2, seed ^ 0xD00DULL) % 16));
        material = clampColor(material.r + pulse, material.g - (pulse / 2), material.b - (pulse / 3));
        if ((terrainSeed % 7) == 0) {
            material = clampColor(material.r + 26, material.g - 8, material.b - 8);
        }
    } else if (tileType == TileType::Ice) {
        material = clampColor(material.r + 8, material.g + 8, material.b + 16);
    } else if (tileType == TileType::Crystal) {
        if ((terrainSeed % 9) == 0) {
            material = clampColor(material.r + 18, material.g + 12, material.b + 30);
        } else if ((terrainSeed % 5) == 0) {
            material = clampColor(material.r + 8, material.g + 5, material.b + 15);
        }
    }
    return material;
}

inline std::string ansiColor(const RenderColor& fg, const RenderColor& bg) {
    return std::string("\x1b[38;2;") + std::to_string(fg.r) + ";" + std::to_string(fg.g) + ";" + std::to_string(fg.b)
         + "m\x1b[48;2;" + std::to_string(bg.r) + ";" + std::to_string(bg.g) + ";" + std::to_string(bg.b) + "m";
}

struct SurfaceCellView {
    bool hasCreature = false;
    bool hasFeature = false;
    TileType tileType = TileType::Dirt;
    int elevation = 0;
    char terrainGlyph = '?';
};

inline SurfaceCellView resolveSurfaceCell(const Planet& planet, int wx, int wy, bool discovered) {
    if (!discovered) {
        return {false, false, TileType::Dirt, 0, ' '};
    }
    const Tile& tile = planet.tileAt(wx, wy);
    if (planet.hasCreatureAt(wx, wy)) {
        return {true, false, tile.type, tile.elevation, '!'};
    }
    if (planet.hasFeatureAt(wx, wy)) {
        return {false, true, tile.type, tile.elevation, 'C'};
    }
    return {false, false, tile.type, tile.elevation, tileGlyph(tile.type)};
}

void printSurfaceMinimap(const Planet& planet, const Player& player, int radius) {
    const int clampedRadius = std::max(2, std::min(radius, 20));
    std::cout << "\n--- MINI MAP (discovered) ---\n";
    std::cout << "R " << clampedRadius << " around player at (" << player.x << ", " << player.y << ")\n";
    for (int dy = clampedRadius; dy >= -clampedRadius; --dy) {
        for (int dx = -clampedRadius; dx <= clampedRadius; ++dx) {
            const int wx = player.x + dx;
            const int wy = player.y + dy;
            if (wx == player.x && wy == player.y) {
                std::cout << "@";
                continue;
            }
            if (!planet.isDiscovered(wx, wy)) {
                std::cout << " ";
                continue;
            }
            if (planet.hasCreatureAt(wx, wy)) {
                std::cout << "!";
                continue;
            }
            if (planet.hasFeatureAt(wx, wy)) {
                std::cout << "C";
                continue;
            }
            const Tile& tile = planet.tileAt(wx, wy);
            const char terrainGlyph = tileGlyph(tile.type);
            std::cout << terrainGlyph;
        }
        std::cout << "\n";
    }
}

inline int cellRadius() {
    return VIEW_RADIUS * 2 + 1;
}

SurfaceRenderContext buildSurfaceRenderContext(const Planet& planet,
                                             const Player& player,
                                             SurfaceRenderMode mode,
                                             SurfaceTerrainPassMode terrainPassMode,
                                             SurfaceRenderProfile* profiling,
                                             const SurfaceWeatherState* weather) {
    const RenderClock::time_point contextStart = RenderClock::now();
    const bool useGraphics = mode == SurfaceRenderMode::ProceduralGraphics;
    const double weatherLight = std::clamp(weather ? weather->lightMultiplier : 1.0, 0.05, 1.8);
    const double weatherVisibility = std::clamp(weather ? weather->visibility : 1.0, 0.05, 1.0);
    const int width = cellRadius();
    const int height = width;
    SurfaceRenderContext context;
    context.frame.width = width;
    context.frame.height = height;
    context.frame.centerX = player.x;
    context.frame.centerY = player.y;
    const BiomeProfile biomeProfile = biomeProfileForPlanet(planet);
    context.frame.pixels.reserve(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    context.minLight = 1000.0;
    context.maxLight = 0.0;
    context.avgLight = 0.0;
    context.tileCount = 0;
    double lightAccum = 0.0;

    const RenderColor playerColor = {255, 252, 132};
    const RenderColor creatureColor = {255, 100, 100};
    const RenderColor featureColor = {255, 255, 140};
    const RenderColor asciiDefault = {220, 220, 220};

    for (int dy = VIEW_RADIUS; dy >= -VIEW_RADIUS; --dy) {
        for (int dx = -VIEW_RADIUS; dx <= VIEW_RADIUS; ++dx) {
            const int worldX = player.x + dx;
            const int worldY = player.y + dy;
            const bool isPlayer = (dx == 0 && dy == 0);
            const bool discovered = planet.isDiscovered(worldX, worldY);
            const SurfaceCellView cell = resolveSurfaceCell(planet, worldX, worldY, discovered);
            if (!discovered) {
                const double fogLight = clampUnitRange(0.2 * weatherLight * weatherVisibility, 0.04, 1.35);
                const RenderColor fogFg = applyLight({45, 62, 88}, std::clamp(weatherVisibility * weatherLight, 0.05, 1.0));
                const RenderColor fogBg = applyLight({10, 14, 22}, std::clamp(weatherVisibility * weatherLight, 0.05, 1.0));
                context.frame.pixels.push_back({worldX,
                                               worldY,
                                               '?',
                                               fogFg.r,
                                               fogFg.g,
                                               fogFg.b,
                                               fogBg.r,
                                               fogBg.g,
                                               fogBg.b,
                                               fogLight,
                                               0,
                                               false,
                                               false});
                context.minLight = std::min(context.minLight, fogLight);
                context.maxLight = std::max(context.maxLight, fogLight);
                lightAccum += fogLight;
                ++context.tileCount;
                continue;
            }
            const int terrainSeed = hashBiome(worldX, worldY, planet.blueprint().seed);
            const double rangeLight = viewRangeLightFalloff(dx, dy);
            const bool visibleCreature = cell.hasCreature && weatherVisibility > 0.33;
            const bool visibleFeature = cell.hasFeature && weatherVisibility > 0.45;
            double surfaceLight = 1.0;
            const RenderColor terrainColor = proceduralTileColor(planet,
                                                                worldX,
                                                                worldY,
                                                                cell.tileType,
                                                                cell.elevation,
                                                                surfaceLight);
            surfaceLight *= (rangeLight * weatherLight * weatherVisibility);

            RenderColor litBackground = RenderColor{0, 0, 0};
            if (useGraphics) {
                if (terrainPassMode == SurfaceTerrainPassMode::BiomeOnly) {
                    litBackground = applyBiomeRenderPass(terrainColor, biomeProfile, cell.tileType, cell.elevation, 1.0, terrainSeed);
                } else if (terrainPassMode == SurfaceTerrainPassMode::LightmapOnly) {
                    litBackground = applyLight(terrainColor, clampUnitRange(surfaceLight, 0.2, 1.35));
                } else {
                    litBackground = applyBiomeRenderPass(terrainColor,
                                                        biomeProfile,
                                                        cell.tileType,
                                                        cell.elevation,
                                                        surfaceLight,
                                                        terrainSeed);
                    litBackground = applyLight(litBackground, clampUnitRange(surfaceLight, 0.2, 1.35));
                }
            }
            const RenderColor foregroundBase = useGraphics ? asciiDefault : applyLight(asciiDefault, surfaceLight);

            char glyph = isPlayer ? '@' : cell.terrainGlyph;
            RenderColor fg = {230, 230, 230};

            if (isPlayer) {
                fg = playerColor;
            } else if (visibleCreature) {
                glyph = '!';
                fg = creatureColor;
            } else if (visibleFeature) {
                glyph = 'C';
                fg = featureColor;
            } else if (weatherVisibility < 0.30 && !isPlayer) {
                glyph = '.';
            }

            if (!useGraphics && !isPlayer && !visibleCreature && !visibleFeature) {
                glyph = asciiTerrainGlyph(cell.tileType, terrainSeed);
            }

            if (useGraphics) {
                if (terrainSeed % 3 == 0 && !isPlayer && cell.tileType == TileType::Water) {
                    glyph = '~';
                    if (surfaceLight > 1.12 && (terrainSeed % 5) == 0) {
                        glyph = '=';
                    }
                }
                if (terrainSeed % 7 == 0 && !isPlayer && cell.tileType == TileType::Water) {
                    glyph = '~';
                }
                if (terrainSeed % 3 == 1 && !isPlayer && cell.tileType == TileType::Forest) {
                    glyph = (terrainSeed % 2 == 0) ? 'w' : 'T';
                    if ((terrainSeed % 5) == 0) {
                        glyph = (terrainSeed % 2 == 0) ? 'Y' : 'V';
                    }
                }
                if (terrainSeed % 4 == 0 && !isPlayer && cell.tileType == TileType::Lava) {
                    glyph = '^';
                    fg = {255, 210, 150};
                }
                if ((terrainSeed % 12 == 0) && !isPlayer && cell.tileType == TileType::Ice) {
                    glyph = '\'';
                }
                if (terrainSeed % 11 == 0 && !isPlayer && cell.tileType == TileType::Sand) {
                    glyph = '.';
                }
                if (terrainSeed % 9 == 0 && !isPlayer && cell.tileType == TileType::Dirt) {
                    glyph = ',';
                }
                if ((terrainSeed % 5 == 0 || terrainSeed % 13 == 0) && !isPlayer && cell.tileType == TileType::Stone) {
                    glyph = (terrainSeed % 2 == 0) ? '.' : ',';
                    if (surfaceLight > 1.08 && (terrainSeed % 11) == 0) {
                        glyph = '*';
                    }
                }
                if ((terrainSeed % 17 == 0) && !isPlayer && cell.tileType == TileType::Crystal) {
                    glyph = '*';
                    fg = {255, 240, 190};
                    surfaceLight = std::min(1.4, surfaceLight + 0.20);
                    if ((terrainSeed % 23) == 0) {
                        glyph = '+';
                        fg = {255, 255, 255};
                    }
                }
            }

            if (useGraphics) {
                fg = applyLight(fg, surfaceLight);
            } else if (isPlayer || visibleCreature || visibleFeature) {
                fg = applyLight(fg, surfaceLight);
            } else {
                fg = foregroundBase;
            }

            if (visibleCreature) {
                litBackground = mixColor(litBackground, biomeProfile.featureGlow, 0.20);
            } else if (visibleFeature) {
                litBackground = mixColor(litBackground, biomeProfile.featureGlow, 0.10);
            } else if (cell.tileType == TileType::Water) {
                litBackground = mixColor(litBackground, biomeProfile.horizonWash, 0.06);
            } else if (cell.tileType == TileType::Lava) {
                litBackground = mixColor(litBackground, biomeProfile.terrainShift, 0.10);
            }

            if (useGraphics) {
                litBackground = applyLight(litBackground, clampUnitRange(surfaceLight, 0.2, 1.35));
            } else {
                litBackground = {0, 0, 0};
            }

            context.frame.pixels.push_back({worldX,
                                           worldY,
                                           glyph,
                                           fg.r,
                                           fg.g,
                                           fg.b,
                                           litBackground.r,
                                           litBackground.g,
                                           litBackground.b,
                                           surfaceLight,
                                           cell.elevation,
                                           cell.hasCreature,
                                           cell.hasFeature});
            context.minLight = std::min(context.minLight, surfaceLight);
            context.maxLight = std::max(context.maxLight, surfaceLight);
            lightAccum += surfaceLight;
            ++context.tileCount;
        }
    }

    if (context.tileCount > 0) {
        context.avgLight = lightAccum / static_cast<double>(context.tileCount);
    }
    if (context.tileCount == 0) {
        context.minLight = 0.0;
        context.maxLight = 0.0;
    }
    if (profiling != nullptr) {
        profiling->proceduralPassMs = RenderMs(RenderClock::now() - contextStart).count();
    }
    return context;
}

SurfaceGuiFrame buildSurfaceGuiFrame(const SurfaceRenderContext& context) {
    SurfaceGuiFrame guiFrame;
    guiFrame.width = context.frame.width;
    guiFrame.height = context.frame.height;
    guiFrame.centerWorldX = context.frame.centerX;
    guiFrame.centerWorldY = context.frame.centerY;
    guiFrame.topLeftWorldX = context.frame.centerX - (context.frame.width / 2);
    guiFrame.topLeftWorldY = context.frame.centerY + (context.frame.height / 2) - 1;

    const std::size_t total = static_cast<std::size_t>(context.frame.width) * static_cast<std::size_t>(context.frame.height);
    guiFrame.terrainColors.reserve(total);
    guiFrame.glyphColors.reserve(total);
    guiFrame.glyphs.reserve(total);
    guiFrame.overlayMask.reserve(total);

    for (const auto& pixel : context.frame.pixels) {
        guiFrame.terrainColors.push_back({pixel.bgR, pixel.bgG, pixel.bgB, 255});
        guiFrame.glyphColors.push_back({pixel.fgR, pixel.fgG, pixel.fgB, 255});
        guiFrame.glyphs.push_back(pixel.glyph);
        int mask = 0;
        if (pixel.hasCreature) {
            mask |= 1;
        }
        if (pixel.hasFeature) {
            mask |= 2;
        }
        if (pixel.worldX == context.frame.centerX && pixel.worldY == context.frame.centerY) {
            mask |= 4;
        }
        guiFrame.overlayMask.push_back(mask);
    }

    return guiFrame;
}

NormalizedRgbaBuffer buildSurfaceNormalizedRgbaBuffer(const SurfaceFrame& frame, bool useBackground) {
    NormalizedRgbaBuffer buffer;
    buffer.width = frame.width;
    buffer.height = frame.height;
    if (frame.width <= 0 || frame.height <= 0 || frame.pixels.empty()) {
        return buffer;
    }

    const std::size_t total = static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height) * 4;
    buffer.rgba.reserve(total);

    const float inv = 1.0f / 255.0f;
    for (const auto& pixel : frame.pixels) {
        const int r = useBackground ? pixel.bgR : pixel.fgR;
        const int g = useBackground ? pixel.bgG : pixel.fgG;
        const int b = useBackground ? pixel.bgB : pixel.fgB;
        buffer.rgba.push_back(static_cast<float>(std::max(0, std::min(255, r))) * inv);
        buffer.rgba.push_back(static_cast<float>(std::max(0, std::min(255, g))) * inv);
        buffer.rgba.push_back(static_cast<float>(std::max(0, std::min(255, b))) * inv);
        buffer.rgba.push_back(1.0f);
    }

    return buffer;
}

SurfaceTileBatch buildSurfaceGuiTileVertices(const SurfaceFrame& frame,
                                            int tileWidth,
                                            int tileHeight,
                                            int originX,
                                            int originY) {
    SurfaceTileBatch batch;
    batch.width = frame.width;
    batch.height = frame.height;
    batch.tileWidth = tileWidth;
    batch.tileHeight = tileHeight;
    batch.originX = originX;
    batch.originY = originY;

    if (frame.width <= 0 || frame.height <= 0 || tileWidth <= 0 || tileHeight <= 0 || frame.pixels.empty()) {
        return batch;
    }

    const std::size_t total = static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height);
    batch.tiles.reserve(total);
    const float inv = 1.0f / 255.0f;

    iterateSurfaceFramePixels(frame, [&](int screenX, int screenY, int worldX, int worldY, const SurfacePixel& pixel) {
        const float left = static_cast<float>(originX + screenX * tileWidth);
        const float top = static_cast<float>(originY + screenY * tileHeight);
        const float right = left + static_cast<float>(tileWidth);
        const float bottom = top + static_cast<float>(tileHeight);

        int mask = 0;
        if (pixel.hasCreature) {
            mask |= 1;
        }
        if (pixel.hasFeature) {
            mask |= 2;
        }
        if (worldX == frame.centerX && worldY == frame.centerY) {
            mask |= 4;
        }

        batch.tiles.push_back({left,
                              top,
                              right,
                              bottom,
                              clampChannel(pixel.bgR) * inv,
                              clampChannel(pixel.bgG) * inv,
                              clampChannel(pixel.bgB) * inv,
                              1.0f,
                              clampChannel(pixel.fgR) * inv,
                              clampChannel(pixel.fgG) * inv,
                              clampChannel(pixel.fgB) * inv,
                              1.0f,
                              pixel.glyph,
                              worldX,
                              worldY,
                              mask});
    });

    return batch;
}

void emitSurfaceTileVertices(const SurfaceTileBatch& batch, const SurfaceTileDrawCallbacks& callbacks) {
    if (callbacks.onBegin != nullptr) {
        callbacks.onBegin(callbacks.userData, batch);
    }

    iterateSurfaceTileVertices(batch, [&](std::size_t, const SurfaceTileVertex& tile) {
        if (callbacks.onTile != nullptr) {
            callbacks.onTile(callbacks.userData, tile);
        }
    });

    if (callbacks.onEnd != nullptr) {
        callbacks.onEnd(callbacks.userData, batch);
    }
}

namespace {

inline const SurfaceTileOverlayStyles& selectSurfaceTileOverlayStyles(const SurfaceTileOverlayStyles* overrideStyles) {
    static const SurfaceTileOverlayStyles defaultStyles = makeDefaultSurfaceTileOverlayStyles();
    if (overrideStyles == nullptr) {
        return defaultStyles;
    }
    return *overrideStyles;
}

struct SurfaceBatchRenderState {
    std::size_t x = 0;
    std::size_t width = 0;
};

void renderSurfaceTileBatchTerminal(const SurfaceTileBatch& batch) {
    SurfaceBatchRenderState state;
    state.width = static_cast<std::size_t>(std::max(1, batch.width));

    SurfaceTileDrawCallbacks callbacks{};
    callbacks.userData = &state;
    callbacks.onBegin = [](void* userData, const SurfaceTileBatch& batch) {
        auto* renderState = static_cast<SurfaceBatchRenderState*>(userData);
        renderState->x = 0;
        renderState->width = static_cast<std::size_t>(std::max(1, batch.width));
    };
    callbacks.onTile = [](void* userData, const SurfaceTileVertex& tile) {
        auto* renderState = static_cast<SurfaceBatchRenderState*>(userData);
        const RenderColor fg = {floatChannelToByte(tile.fgR), floatChannelToByte(tile.fgG), floatChannelToByte(tile.fgB)};
        const RenderColor bg = {floatChannelToByte(tile.bgR), floatChannelToByte(tile.bgG), floatChannelToByte(tile.bgB)};
        std::cout << ansiColor(fg, bg) << tile.glyph << tile.glyph;
        ++renderState->x;
        if (renderState->x >= renderState->width) {
            std::cout << "\x1b[0m\n";
            renderState->x = 0;
        }
    };
    callbacks.onEnd = [](void* userData, const SurfaceTileBatch&) {
        auto* renderState = static_cast<SurfaceBatchRenderState*>(userData);
        if (renderState->x != 0) {
            std::cout << "\x1b[0m\n";
            renderState->x = 0;
        }
    };

    emitSurfaceTileVertices(batch, static_cast<const SurfaceTileDrawCallbacks&>(callbacks));
}

} // namespace

void renderSurfaceTileBatch(const SurfaceTileBatch& batch, const SurfaceTileBatchRenderTarget& target, SurfaceRenderProfile* profiling) {
    (void)profiling;
    if (batch.width <= 0 || batch.height <= 0 || batch.tiles.empty()) {
        return;
    }

    const SurfaceTileOverlayStyles& overlayStyles = selectSurfaceTileOverlayStyles(target.overlayStyles);
    (void)overlayStyles;

    switch (target.backend) {
        case SurfaceTileBatchBackend::Terminal:
            renderSurfaceTileBatchTerminal(batch);
            return;
#if defined(STARSHIP_WITH_GLFW)
        case SurfaceTileBatchBackend::Glfw: {
            const RenderClock::time_point batchStart = RenderClock::now();
            renderSurfaceTileBatchGlfw(static_cast<GLFWwindow*>(target.handle), batch, target.drawGrid, overlayStyles, profiling);
            if (profiling != nullptr) {
                profiling->tileBatchPassMs += RenderMs(RenderClock::now() - batchStart).count();
            }
            return;
        }
#endif
#if defined(STARSHIP_WITH_SFML)
        case SurfaceTileBatchBackend::Sfml: {
            const RenderClock::time_point batchStart = RenderClock::now();
            auto* targetPtr = static_cast<sf::RenderTarget*>(target.handle);
            auto* fontPtr = static_cast<sf::Font*>(target.auxHandle);
            if (targetPtr == nullptr || fontPtr == nullptr) {
                return;
            }
            renderSurfaceTileBatchSfml(*targetPtr, batch, *fontPtr, target.glyphScale, overlayStyles, profiling);
            if (profiling != nullptr) {
                profiling->tileBatchPassMs += RenderMs(RenderClock::now() - batchStart).count();
            }
            return;
        }
#endif
        default:
            renderSurfaceTileBatchTerminal(batch);
            return;
    }
}

void renderSurfaceAscii(const Planet& planet, const Player& player, const SurfaceFrame& frame, SurfaceRenderProfile* profiling) {
    const RenderClock::time_point asciiStart = RenderClock::now();
    const Quest& quest = planet.quest();
    const int oxygen = player.oxygen;
    const int oxygenMax = player.maxOxygen;
    const int hp = player.hp;
    const int hpMax = player.maxHp;

    std::cout << "\n=== SURFACE : " << planet.blueprint().name << " ===\n";
    std::cout << "Biome: " << planet.blueprint().biome
              << " | Quest: " << quest.description << "\n";
    std::cout << "HP " << hp << "/" << hpMax
              << " | O2 " << oxygen << "/" << oxygenMax
              << " | Position: (" << player.x << ", " << player.y << ")"
              << " | Quest: " << (quest.complete ? "Complete" : "Active")
              << "\n";

    const std::size_t width = static_cast<std::size_t>(frame.width);
    const auto& pixels = frame.pixels;
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        const auto& pixel = pixels[i];
        std::cout << pixel.glyph;
        if ((i + 1) % width == 0) {
            std::cout << "\n";
        }
    }
    std::cout << "Controls: w a s d move, m mine, l loot cache, c1/2/3 craft, u use consumable, p missions, i inventory, g galaxy, x quit, v visual mode\n";
    if (profiling != nullptr) {
        profiling->asciiPassMs += RenderMs(RenderClock::now() - asciiStart).count();
    }
}

void renderSurfaceGraphics(const Planet& planet, const Player& player, const SurfaceFrame& frame, SurfaceRenderProfile* profiling) {
    const Quest& quest = planet.quest();
    const int oxygen = player.oxygen;
    const int oxygenMax = player.maxOxygen;
    const int hp = player.hp;
    const int hpMax = player.maxHp;
    ensureWin32AnsiOutput();
    const RenderClock::time_point tileBuildStart = RenderClock::now();
    const SurfaceTileBatch tileBatch = buildSurfaceGuiTileVertices(frame, 1, 1, 0, 0);
    if (profiling != nullptr) {
        profiling->vertexBuildMs = RenderMs(RenderClock::now() - tileBuildStart).count();
    }

    if (tileBatch.width <= 0 || tileBatch.height <= 0 || tileBatch.tiles.empty()) {
        std::cout << "Surface frame unavailable.\n";
        return;
    }

    std::cout << "\x1b[2J\x1b[H";
    std::cout << "=== SURFACE (PROCEDURAL GRAPHICS) : " << planet.blueprint().name << " ===\n";
    std::cout << "Biome: " << planet.blueprint().biome
              << " | Quest: " << quest.description << "\n";
    std::cout << "HP " << hp << "/" << hpMax
              << " | O2 " << oxygen << "/" << oxygenMax
              << " | Position: (" << player.x << ", " << player.y << ")"
              << " | Quest: " << (quest.complete ? "Complete" : "Active")
              << "\n";
    SurfaceTileBatchRenderTarget target;
    target.backend = SurfaceTileBatchBackend::Terminal;
    renderSurfaceTileBatch(tileBatch, target, profiling);

    std::cout << "Controls: w a s d move, m mine, l loot cache, c1/2/3 craft, u use consumable, p missions, i inventory, g galaxy, v visual mode, x quit\n";
}





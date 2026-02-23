#pragma once

#include "gameplay_chunk.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

struct SurfacePixel {
    int worldX;
    int worldY;
    char glyph;
    int fgR;
    int fgG;
    int fgB;
    int bgR;
    int bgG;
    int bgB;
    double light;
    int elevation;
    bool hasCreature;
    bool hasFeature;
};

struct RgbaTile {
    int r;
    int g;
    int b;
    int a;
};

struct NormalizedRgbaBuffer {
    int width = 0;
    int height = 0;
    std::vector<float> rgba;
};

struct SurfaceGuiFrame {
    int width = 0;
    int height = 0;
    int topLeftWorldX = 0;
    int topLeftWorldY = 0;
    int centerWorldX = 0;
    int centerWorldY = 0;
    std::vector<RgbaTile> terrainColors;
    std::vector<RgbaTile> glyphColors;
    std::vector<char> glyphs;
    std::vector<int> overlayMask;
};

struct SurfaceTileVertex {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    float bgR = 0.0f;
    float bgG = 0.0f;
    float bgB = 0.0f;
    float bgA = 1.0f;
    float fgR = 0.0f;
    float fgG = 0.0f;
    float fgB = 0.0f;
    float fgA = 1.0f;
    char glyph = ' ';
    int worldX = 0;
    int worldY = 0;
    int overlayMask = 0;
};

struct SurfaceTileBatch {
    int width = 0;
    int height = 0;
    int tileWidth = 0;
    int tileHeight = 0;
    int originX = 0;
    int originY = 0;
    std::vector<SurfaceTileVertex> tiles;
};

struct SurfaceTileDrawCallbacks {
    void* userData = nullptr;
    void (*onBegin)(void* userData, const SurfaceTileBatch& batch) = nullptr;
    void (*onTile)(void* userData, const SurfaceTileVertex& tile) = nullptr;
    void (*onEnd)(void* userData, const SurfaceTileBatch& batch) = nullptr;
};

enum SurfaceTileOverlayMask {
    SurfaceTileOverlayCreature = 1,
    SurfaceTileOverlayFeature = 2,
    SurfaceTileOverlayPlayer = 4
};

struct SurfaceTileOverlayCallbacks {
    void* userData = nullptr;
    void (*onBegin)(void* userData, const SurfaceTileBatch& batch) = nullptr;
    void (*onLayerBegin)(void* userData, int overlayMask, float r, float g, float b, float a, float thickness) = nullptr;
    void (*onTile)(void* userData, const SurfaceTileVertex& tile) = nullptr;
    void (*onLayerEnd)(void* userData, int overlayMask, std::size_t tilesInLayer) = nullptr;
    void (*onEnd)(void* userData, const SurfaceTileBatch& batch) = nullptr;
};

struct SurfaceTileOverlayStyle {
    int overlayMask = 0;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
    float thickness = 1.0f;
    bool enabled = true;
};

using SurfaceTileOverlayStyles = std::array<SurfaceTileOverlayStyle, 3>;

enum class SurfaceTileBatchBackend {
    Terminal,
    Glfw,
    Sfml
};

struct SurfaceTileBatchRenderTarget {
    SurfaceTileBatchBackend backend = SurfaceTileBatchBackend::Terminal;
    void* handle = nullptr;
    void* auxHandle = nullptr;
    bool drawGrid = false;
    float glyphScale = 0.85f;
    const SurfaceTileOverlayStyles* overlayStyles = nullptr;
};

SurfaceTileOverlayStyle makeSurfaceTileOverlayStyle(int overlayMask,
                                                   float r,
                                                   float g,
                                                   float b,
                                                   float a = 1.0f,
                                                   float thickness = 1.0f,
                                                   bool enabled = true);
SurfaceTileOverlayStyles makeDefaultSurfaceTileOverlayStyles();
SurfaceTileOverlayStyles makeDefaultSurfaceTileOverlayStyles(bool enableCreature, bool enableFeature, bool enablePlayer);
SurfaceTileOverlayStyles makeSurfaceTileOverlayStyles(const SurfaceTileOverlayStyle& creatureStyle,
                                                    const SurfaceTileOverlayStyle& featureStyle,
                                                    const SurfaceTileOverlayStyle& playerStyle);

struct SurfaceFrame {
    int width = 0;
    int height = 0;
    int centerX = 0;
    int centerY = 0;
    std::vector<SurfacePixel> pixels;
};

template <typename DrawFn>
void iterateSurfaceFramePixels(const SurfaceFrame& frame, DrawFn&& drawFn) {
    const int width = frame.width;
    const int height = frame.height;
    if (width <= 0 || height <= 0 || frame.pixels.empty()) {
        return;
    }
    for (int row = 0; row < height; ++row) {
        const int screenY = row;
        const std::size_t rowBase = static_cast<std::size_t>(row) * static_cast<std::size_t>(width);
        for (int col = 0; col < width; ++col) {
            const std::size_t index = rowBase + static_cast<std::size_t>(col);
            const SurfacePixel& pixel = frame.pixels[index];
            drawFn(col, screenY, pixel.worldX, pixel.worldY, pixel);
        }
    }
}

struct SurfaceRenderContext {
    SurfaceFrame frame;
    double minLight = 0.0;
    double maxLight = 0.0;
    double avgLight = 0.0;
    int tileCount = 0;
};

SurfaceRenderContext buildSurfaceRenderContext(const Planet& planet,
                                             const Player& player,
                                             SurfaceRenderMode mode,
                                             SurfaceTerrainPassMode terrainPassMode = SurfaceTerrainPassMode::FullBlend,
                                             SurfaceRenderProfile* profiling = nullptr,
                                             const SurfaceWeatherState* weather = nullptr);
std::vector<SurfacePixel> buildSurfaceRenderFrame(const Planet& planet,
                                                 const Player& player,
                                                 SurfaceRenderMode mode,
                                                 SurfaceTerrainPassMode terrainPassMode = SurfaceTerrainPassMode::FullBlend,
                                                 SurfaceRenderProfile* profiling = nullptr,
                                                 const SurfaceWeatherState* weather = nullptr);
SurfaceGuiFrame buildSurfaceGuiFrame(const SurfaceRenderContext& context);
NormalizedRgbaBuffer buildSurfaceNormalizedRgbaBuffer(const SurfaceFrame& frame, bool useBackground = true);
SurfaceTileBatch buildSurfaceGuiTileVertices(const SurfaceFrame& frame, int tileWidth = 16, int tileHeight = 16, int originX = 0, int originY = 0);
void renderSurfaceTileBatch(const SurfaceTileBatch& batch,
                           const SurfaceTileBatchRenderTarget& target = SurfaceTileBatchRenderTarget{},
                           SurfaceRenderProfile* profiling = nullptr);
void emitSurfaceTileVertices(const SurfaceTileBatch& batch, const SurfaceTileDrawCallbacks& callbacks);
void renderSurfaceAscii(const Planet& planet, const Player& player, const SurfaceFrame& frame, SurfaceRenderProfile* profiling = nullptr);
void renderSurfaceGraphics(const Planet& planet, const Player& player, const SurfaceFrame& frame, SurfaceRenderProfile* profiling = nullptr);
void emitSurfaceTileOverlayPasses(const SurfaceTileBatch& batch, const SurfaceTileOverlayCallbacks& callbacks);
void emitSurfaceTileOverlayPasses(const SurfaceTileBatch& batch,
                                 const SurfaceTileOverlayCallbacks& callbacks,
                                 const SurfaceTileOverlayStyles& styles);
template <typename DrawFn>
void iterateSurfaceTileVertices(const SurfaceTileBatch& batch, DrawFn&& drawFn) {
    const std::size_t count = batch.tiles.size();
    for (std::size_t i = 0; i < count; ++i) {
        drawFn(i, batch.tiles[i]);
    }
}
template <typename DrawFn>
void emitSurfaceTileVertices(const SurfaceTileBatch& batch, DrawFn&& drawTileFn) {
    iterateSurfaceTileVertices(batch, [&](std::size_t, const SurfaceTileVertex& tile) {
        drawTileFn(tile);
    });
}

template <typename BeginFn, typename DrawFn, typename EndFn>
void emitSurfaceTileVertices(const SurfaceTileBatch& batch, BeginFn&& beginFn, DrawFn&& drawTileFn, EndFn&& endFn) {
    beginFn(batch);
    iterateSurfaceTileVertices(batch, [&](std::size_t, const SurfaceTileVertex& tile) {
        drawTileFn(tile);
    });
    endFn(batch);
}

#if defined(STARSHIP_WITH_GLFW)
struct GLFWwindow;
void renderSurfaceTileBatchGlfw(GLFWwindow* window, const SurfaceTileBatch& batch, bool drawGrid = false, SurfaceRenderProfile* profiling = nullptr);
void renderSurfaceTileBatchGlfw(GLFWwindow* window,
                               const SurfaceTileBatch& batch,
                               bool drawGrid,
                               const SurfaceTileOverlayStyles& overlayStyles,
                               SurfaceRenderProfile* profiling = nullptr);
#endif

#if defined(STARSHIP_WITH_SFML)
namespace sf {
class Font;
class RenderTarget;
}

void renderSurfaceTileBatchSfml(sf::RenderTarget& target,
                               const SurfaceTileBatch& batch,
                               const sf::Font& font,
                               float glyphScale = 0.85f,
                               SurfaceRenderProfile* profiling = nullptr);
void renderSurfaceTileBatchSfml(sf::RenderTarget& target,
                               const SurfaceTileBatch& batch,
                               const sf::Font& font,
                               float glyphScale,
                               const SurfaceTileOverlayStyles& overlayStyles,
                               SurfaceRenderProfile* profiling = nullptr);
#endif

#include "gameplay_chunk_rendering.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <chrono>

#if defined(STARSHIP_WITH_GLFW)
#include <GLFW/glfw3.h>
#endif

#if defined(STARSHIP_WITH_SFML)
#include <SFML/Graphics.hpp>
#endif

namespace {

inline std::uint8_t floatToByte(float value) {
    const int v = static_cast<int>(std::round(std::clamp(value, 0.0f, 1.0f) * 255.0f));
    if (v < 0) {
        return 0;
    }
    if (v > 255) {
        return 255;
    }
    return static_cast<std::uint8_t>(v);
}

inline bool isWhitespaceGlyph(char glyph) {
    return glyph == ' ' || glyph == '\0';
}

constexpr SurfaceTileOverlayStyle kDefaultCreatureStyle = {
    SurfaceTileOverlayCreature, 1.00f, 0.10f, 0.10f, 0.95f, 1.25f, true
};
constexpr SurfaceTileOverlayStyle kDefaultFeatureStyle = {
    SurfaceTileOverlayFeature, 1.00f, 0.95f, 0.20f, 0.90f, 1.25f, true
};
constexpr SurfaceTileOverlayStyle kDefaultPlayerStyle = {
    SurfaceTileOverlayPlayer, 0.20f, 0.95f, 1.00f, 0.90f, 1.75f, true
};

} // namespace

SurfaceTileOverlayStyle makeSurfaceTileOverlayStyle(int overlayMask, float r, float g, float b, float a, float thickness, bool enabled) {
    SurfaceTileOverlayStyle style;
    style.overlayMask = overlayMask;
    style.r = r;
    style.g = g;
    style.b = b;
    style.a = a;
    style.thickness = thickness;
    style.enabled = enabled;
    return style;
}

SurfaceTileOverlayStyles makeDefaultSurfaceTileOverlayStyles() {
    return {kDefaultCreatureStyle, kDefaultFeatureStyle, kDefaultPlayerStyle};
}

SurfaceTileOverlayStyles makeDefaultSurfaceTileOverlayStyles(bool enableCreature, bool enableFeature, bool enablePlayer) {
    SurfaceTileOverlayStyles styles = makeDefaultSurfaceTileOverlayStyles();
    styles[0].enabled = enableCreature;
    styles[1].enabled = enableFeature;
    styles[2].enabled = enablePlayer;
    return styles;
}

SurfaceTileOverlayStyles makeSurfaceTileOverlayStyles(const SurfaceTileOverlayStyle& creatureStyle,
                                                    const SurfaceTileOverlayStyle& featureStyle,
                                                    const SurfaceTileOverlayStyle& playerStyle) {
    SurfaceTileOverlayStyles styles;
    styles[0] = creatureStyle;
    styles[1] = featureStyle;
    styles[2] = playerStyle;
    return styles;
}

void emitSurfaceTileOverlayPasses(const SurfaceTileBatch& batch, const SurfaceTileOverlayCallbacks& callbacks) {
    emitSurfaceTileOverlayPasses(batch, callbacks, makeDefaultSurfaceTileOverlayStyles());
}

void emitSurfaceTileOverlayPasses(const SurfaceTileBatch& batch,
                                 const SurfaceTileOverlayCallbacks& callbacks,
                                 const SurfaceTileOverlayStyles& styles) {
    if (batch.width <= 0 || batch.height <= 0 || batch.tiles.empty()) {
        return;
    }

    if (callbacks.onBegin != nullptr) {
        callbacks.onBegin(callbacks.userData, batch);
    }

    for (const auto& layer : styles) {
        if (!layer.enabled) {
            continue;
        }
        std::size_t tilesInLayer = 0;
        for (const auto& tile : batch.tiles) {
            if ((tile.overlayMask & layer.overlayMask) == 0) {
                continue;
            }
            if (tilesInLayer == 0 && callbacks.onLayerBegin != nullptr) {
                callbacks.onLayerBegin(callbacks.userData, layer.overlayMask, layer.r, layer.g, layer.b, layer.a, layer.thickness);
            }
            if (callbacks.onTile != nullptr) {
                callbacks.onTile(callbacks.userData, tile);
            }
            ++tilesInLayer;
        }
        if (tilesInLayer > 0 && callbacks.onLayerEnd != nullptr) {
            callbacks.onLayerEnd(callbacks.userData, layer.overlayMask, tilesInLayer);
        }
    }

    if (callbacks.onEnd != nullptr) {
        callbacks.onEnd(callbacks.userData, batch);
    }
}

#if defined(STARSHIP_WITH_GLFW)
void renderSurfaceTileBatchGlfw(GLFWwindow* window, const SurfaceTileBatch& batch, bool drawGrid, SurfaceRenderProfile* profiling) {
    renderSurfaceTileBatchGlfw(window, batch, drawGrid, makeDefaultSurfaceTileOverlayStyles(), profiling);
}

void renderSurfaceTileBatchGlfw(GLFWwindow* window,
                               const SurfaceTileBatch& batch,
                               bool drawGrid,
                               const SurfaceTileOverlayStyles& overlayStyles,
                               SurfaceRenderProfile* profiling) {
    if (!window) {
        return;
    }
    if (batch.width <= 0 || batch.height <= 0 || batch.tiles.empty()) {
        return;
    }

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    if (framebufferWidth <= 0 || framebufferHeight <= 0) {
        return;
    }

    glViewport(0, 0, framebufferWidth, framebufferHeight);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(framebufferWidth), static_cast<double>(framebufferHeight), 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glBegin(GL_QUADS);
    for (const auto& tile : batch.tiles) {
        glColor4f(tile.bgR, tile.bgG, tile.bgB, tile.bgA);
        glVertex2f(tile.x0, tile.y0);
        glVertex2f(tile.x1, tile.y0);
        glVertex2f(tile.x1, tile.y1);
        glVertex2f(tile.x0, tile.y1);
    }
    glEnd();

    glBegin(GL_QUADS);
    for (const auto& tile : batch.tiles) {
        if (isWhitespaceGlyph(tile.glyph)) {
            continue;
        }
        glColor4f(tile.fgR, tile.fgG, tile.fgB, tile.fgA);
        const float cx = tile.x0 + ((tile.x1 - tile.x0) * 0.40f);
        const float cy = tile.y0 + ((tile.y1 - tile.y0) * 0.55f);
        const float size = static_cast<float>(std::max(1, std::min(batch.tileWidth, batch.tileHeight) / 4));
        glVertex2f(cx, cy);
        glVertex2f(cx + size, cy);
        glVertex2f(cx + size, cy + size);
        glVertex2f(cx, cy + size);
    }
    glEnd();

    if (drawGrid) {
        glColor4f(0.0f, 0.0f, 0.0f, 0.25f);
        glLineWidth(1.0f);
        glBegin(GL_LINES);
        for (const auto& tile : batch.tiles) {
            glVertex2f(tile.x0, tile.y0);
            glVertex2f(tile.x1, tile.y0);
            glVertex2f(tile.x1, tile.y0);
            glVertex2f(tile.x1, tile.y1);
            glVertex2f(tile.x1, tile.y1);
            glVertex2f(tile.x0, tile.y1);
            glVertex2f(tile.x0, tile.y1);
            glVertex2f(tile.x0, tile.y0);
        }
        glEnd();
    }

    SurfaceTileOverlayCallbacks overlayCallbacks{};
    overlayCallbacks.onLayerBegin = [](void*, int, float r, float g, float b, float a, float thickness) {
        glColor4f(r, g, b, a);
        glLineWidth(thickness);
        glBegin(GL_LINES);
    };
    overlayCallbacks.onTile = [](void*, const SurfaceTileVertex& tile) {
        glVertex2f(tile.x0, tile.y0);
        glVertex2f(tile.x1, tile.y0);
        glVertex2f(tile.x1, tile.y0);
        glVertex2f(tile.x1, tile.y1);
        glVertex2f(tile.x1, tile.y1);
        glVertex2f(tile.x0, tile.y1);
        glVertex2f(tile.x0, tile.y1);
        glVertex2f(tile.x0, tile.y0);
    };
    overlayCallbacks.onLayerEnd = [](void*, int, std::size_t) {
        glEnd();
    };
    if (profiling != nullptr) {
        const auto overlayStart = std::chrono::high_resolution_clock::now();
        emitSurfaceTileOverlayPasses(batch, overlayCallbacks, overlayStyles);
        profiling->overlayPassMs += std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - overlayStart).count();
    } else {
        emitSurfaceTileOverlayPasses(batch, overlayCallbacks, overlayStyles);
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}
#endif

#if defined(STARSHIP_WITH_SFML)
void renderSurfaceTileBatchSfml(sf::RenderTarget& target,
                               const SurfaceTileBatch& batch,
                               const sf::Font& font,
                               float glyphScale,
                               SurfaceRenderProfile* profiling) {
    renderSurfaceTileBatchSfml(target, batch, font, glyphScale, makeDefaultSurfaceTileOverlayStyles(), profiling);
}

void renderSurfaceTileBatchSfml(sf::RenderTarget& target,
                               const SurfaceTileBatch& batch,
                               const sf::Font& font,
                               float glyphScale,
                               const SurfaceTileOverlayStyles& overlayStyles,
                               SurfaceRenderProfile* profiling) {
    if (batch.width <= 0 || batch.height <= 0 || batch.tiles.empty()) {
        return;
    }

    const float tileWidth = static_cast<float>(std::max(1, batch.tileWidth));
    const float tileHeight = static_cast<float>(std::max(1, batch.tileHeight));
    const int baseSize = static_cast<int>(std::max(6.0f, std::min(tileWidth, tileHeight) * std::max(0.2f, glyphScale)));

    sf::RectangleShape tileRect(sf::Vector2f(tileWidth, tileHeight));
    sf::Text glyphText;
    glyphText.setFont(font);
    glyphText.setCharacterSize(baseSize);

    for (const auto& tile : batch.tiles) {
        tileRect.setPosition(tile.x0, tile.y0);
        tileRect.setSize(sf::Vector2f(tile.x1 - tile.x0, tile.y1 - tile.y0));
        tileRect.setFillColor(sf::Color(floatToByte(tile.bgR), floatToByte(tile.bgG), floatToByte(tile.bgB), floatToByte(tile.bgA)));
        tileRect.setOutlineThickness(0.0f);
        target.draw(tileRect);

        if (!isWhitespaceGlyph(tile.glyph)) {
            glyphText.setString(std::string(1, tile.glyph));
            glyphText.setFillColor(sf::Color(floatToByte(tile.fgR),
                                            floatToByte(tile.fgG),
                                            floatToByte(tile.fgB),
                                            floatToByte(tile.fgA)));
            const float gx = tile.x0 + 2.0f;
            const float gy = tile.y0 + std::max(0.0f, tileHeight - static_cast<float>(baseSize)) * 0.35f;
            glyphText.setPosition(gx, gy);
            target.draw(glyphText);
        }
    }

    struct SfmlOverlayContext {
        sf::RenderTarget* target = nullptr;
        sf::RectangleShape* rect = nullptr;
    };

    SfmlOverlayContext overlayContext{&target, &tileRect};
    SurfaceTileOverlayCallbacks overlayCallbacks{};
    overlayCallbacks.userData = &overlayContext;
    overlayCallbacks.onLayerBegin = [](void* userData, int, float r, float g, float b, float a, float thickness) {
        auto* context = static_cast<SfmlOverlayContext*>(userData);
        auto* rect = context->rect;
        rect->setFillColor(sf::Color::Transparent);
        rect->setOutlineColor(sf::Color(floatToByte(r), floatToByte(g), floatToByte(b), floatToByte(a)));
        rect->setOutlineThickness(thickness);
    };
    overlayCallbacks.onTile = [](void* userData, const SurfaceTileVertex& tile) {
        auto* context = static_cast<SfmlOverlayContext*>(userData);
        auto* target = context->target;
        auto* rect = context->rect;
        rect->setPosition(tile.x0, tile.y0);
        rect->setSize(sf::Vector2f(tile.x1 - tile.x0, tile.y1 - tile.y0));
        target->draw(*rect);
    };
    if (profiling != nullptr) {
        const auto overlayStart = std::chrono::high_resolution_clock::now();
        emitSurfaceTileOverlayPasses(batch, overlayCallbacks, overlayStyles);
        profiling->overlayPassMs += std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - overlayStart).count();
    } else {
        emitSurfaceTileOverlayPasses(batch, overlayCallbacks, overlayStyles);
    }
}
#endif

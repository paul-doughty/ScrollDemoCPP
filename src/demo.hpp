#pragma once

#include <SDL.h>

#include <filesystem>
#include <string>
#include <vector>

class Demo {
public:
    /**
     * Runtime switches used to alter demo startup behavior.
     */
    struct Config {
        /// Filesystem location containing the required BMP/PT3 assets.
        std::filesystem::path assetDirectory;
        /// If true, all reveal animations/effect gates are shown immediately.
        bool instant = false;
        /// If true, rendering still runs but in a hidden/headless window mode.
        bool headless = false;
    };

    /**
     * @param renderer SDL renderer configured for 256x192 logical output.
     * @param config   Runtime configuration (assets and startup behavior).
     */
    Demo(SDL_Renderer* renderer, Config config);
    ~Demo();

    /**
     * Loads all graphics assets and prepares internal state.
     * @return true on success, false if any required asset failed to load.
     */
    bool initialize();

    /**
     * Advances simulation by a fixed-timestep delta.
     * Handles effect reveals, scroller offsets, and ball physics.
     */
    void update(double deltaSeconds);

    /**
     * Draws the complete frame in compositor order.
     */
    void render();

    /**
     * Resets all effect timers, reveal counters, and animated entities.
     */
    void reset();

private:
    struct Texture {
        /// SDL texture handle loaded from a BMP asset.
        SDL_Texture* handle = nullptr;
        /// Source texture width in pixels.
        int width = 0;
        /// Source texture height in pixels.
        int height = 0;
    };

    struct Scroller {
        /// Message string rendered by this scroller strip.
        const char* text = "";
        /// Font atlas to use for this scroller.
        Texture* font = nullptr;
        /// Horizontal scroll position in source pixel space.
        double offset = 0.0;
        /// Horizontal speed in pixels per fixed update frame.
        double speed = 1.0;
        /// Effect start delay in seconds from demo reset.
        double delay = 0.0;
        /// Destination Y position for this strip.
        int y = 0;
        /// Reserved phase slot retained for future per-strip color effects.
        double palettePhase = 0.0;
    };

    struct Ball {
        /// Current top-left render position.
        float x = 0.0F;
        float y = 0.0F;
        /// Horizontal and vertical velocity components.
        float velocityX = 0.0F;
        float velocityY = 0.0F;
        /// Effect start delay in seconds from demo reset.
        double delay = 0.0;
        /// Controls whether this ball is drawn behind or in front of logo/text.
        bool inFront = true;
    };

    Texture loadTexture(const char* fileName, bool transparent) const;
    static void destroyTexture(Texture& texture);
    void drawGlyph(Texture& font, char character, int x, int y) const;
    void drawText(Texture& font, const std::string& text, int x, int y) const;
    void drawWavyText(
        Texture& font,
        const std::string& text,
        int x,
        int y,
        double phase) const;
    void drawSpriteCell(int index, int x, int y) const;
    void drawBackground() const;
    void drawColourBars() const;
    void drawScrollers() const;
    void drawLogo() const;
    void drawBall(const Ball& ball, bool inFront);
    void drawCorners() const;

    SDL_Renderer* renderer_ = nullptr;
    Config config_;
    Texture background_;
    Texture sprites_;
    Texture balls1_;
    Texture balls2_;
    Texture font1_;
    Texture font2_;
    Texture font3_;
    Texture font4_;
    std::vector<Scroller> scrollers_;
    Ball balls_[2]{};
    double elapsed_ = 0.0;
    double fixedFrame_ = 0.0;
    int backgroundReveal_ = 0;
    int spriteReveal_ = 0;
};


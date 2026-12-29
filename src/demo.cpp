#include "demo.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <utility>

namespace {

constexpr int kScreenWidth = 256;
constexpr int kScreenHeight = 192;
constexpr double kPi = 3.14159265358979323846;
// Sequenced feature timeline:
// t=0s  : wavy footer text (always visible)
// t=4s  : logo reveal
// t=8s+ : each scroller strip enters every 4 seconds
constexpr double kEffectStepSeconds = 4.0;
constexpr double kLogoStartSeconds = kEffectStepSeconds;
constexpr double kScrollerStartSeconds = kEffectStepSeconds * 2.0;

const char* kScroller1 =
    "\"FLASH\" HERE WELCOMING YOU ALL TO OUR LATEST CODING DEMO "
    "'SCROLLNUTTER'. THIS DEMO USES A HOST OF FEATURES OF THE WONDERFUL NEXT, "
    "INCLUDING SCROLLING, MEMORY BANKING, COPPER, DMA, AUDIO, LORES, SPRITES, "
    "PRIORITIES, AND SOME OTHER THINGS. ";

const char* kScroller2 =
    "HI ALL BAGGERS # HERE :) HOPE YOU ALL ENJOY LOOKING THROUGH THIS DEMO "
    "CODE WHICH WILL HELP YOU GET TO GRIPS WITH SCROLLING, USING THE COPPER, "
    "AND CHANGING COLOURS. ";

const char* kScroller3 =
    "JUST TO FILL THE SCROLLERS UP, HERE IS THE WHIZZY BIT IN THE MIDDLE. "
    "THIS SCROLLER IS PRETTY SHY AND NOT TOO TALKATIVE. DON'T SIT TOO CLOSE "
    "TO THE SCREEN. ";

const char* kScroller4 =
    "\"FLASH\" HERE AGAIN, LUMBERED WITH THE CREDITS SCROLLER. ALL CODE BY "
    "TEAM RUSTY PIXELS. MAIN LOGO GRAPHICS BY LOBO. THANKS TO EVERYONE WHO "
    "MADE THIS DEMO POSSIBLE. ";

const char* kScroller5 =
    "WELCOME TO THE FINAL SCROLLER. TAKE A GANDER AT THE SOURCE CODE AND "
    "SEE HOW EASY IT SHOULD BE TO REUSE THESE EFFECTS IN YOUR OWN PROJECTS. ";

SDL_Rect makeRect(int x, int y, int width, int height) {
    return SDL_Rect{x, y, width, height};
}

}  // namespace

Demo::Demo(SDL_Renderer* renderer, Config config)
    : renderer_(renderer), config_(std::move(config)) {}

Demo::~Demo() {
    destroyTexture(background_);
    destroyTexture(sprites_);
    destroyTexture(balls1_);
    destroyTexture(balls2_);
    destroyTexture(font1_);
    destroyTexture(font2_);
    destroyTexture(font3_);
    destroyTexture(font4_);
}

Demo::Texture Demo::loadTexture(const char* fileName, bool transparent) const {
    const std::filesystem::path path = config_.assetDirectory / fileName;
    SDL_Surface* surface = SDL_LoadBMP(path.string().c_str());
    if (surface == nullptr) {
        std::cerr << "Unable to load asset " << path << ": " << SDL_GetError() << '\n';
        return {};
    }

    if (transparent) {
        const Uint32 key = SDL_MapRGB(surface->format, 255, 0, 255);
        if (SDL_SetColorKey(surface, SDL_TRUE, key) != 0) {
            std::cerr << "Unable to set transparency for " << path << ": "
                      << SDL_GetError() << '\n';
        }
    }

    Texture texture{
        SDL_CreateTextureFromSurface(renderer_, surface),
        surface->w,
        surface->h,
    };
    SDL_FreeSurface(surface);
    if (texture.handle == nullptr) {
        std::cerr << "Unable to create texture for " << path << ": "
                  << SDL_GetError() << '\n';
        return {};
    }
    SDL_SetTextureBlendMode(texture.handle, SDL_BLENDMODE_BLEND);
    return texture;
}

void Demo::destroyTexture(Texture& texture) {
    if (texture.handle != nullptr) {
        SDL_DestroyTexture(texture.handle);
        texture.handle = nullptr;
    }
}

bool Demo::initialize() {
    background_ = loadTexture("Bg.bmp", false);
    sprites_ = loadTexture("Sprites.bmp", true);
    balls1_ = loadTexture("Balls01.bmp", true);
    balls2_ = loadTexture("Balls02.bmp", true);
    font1_ = loadTexture("Font.bmp", true);
    font2_ = loadTexture("Font2.bmp", true);
    font3_ = loadTexture("Font3.bmp", true);
    font4_ = loadTexture("Font4.bmp", true);

    if (background_.handle == nullptr || sprites_.handle == nullptr ||
        balls1_.handle == nullptr || balls2_.handle == nullptr ||
        font1_.handle == nullptr || font2_.handle == nullptr ||
        font3_.handle == nullptr || font4_.handle == nullptr) {
        return false;
    }

    reset();
    return true;
}

void Demo::reset() {
    elapsed_ = 0.0;
    fixedFrame_ = 0.0;
    backgroundReveal_ = config_.instant ? kScreenHeight : 0;
    spriteReveal_ = config_.instant ? 192 : 0;

    const double scrollerStart = config_.instant ? 0.0 : kScrollerStartSeconds;
    scrollers_ = {
        {kScroller1, &font1_, 0.0, 60.0 / 50.0, scrollerStart + 0.0 * kEffectStepSeconds, 0, 0.0},
        {kScroller2, &font2_, 0.0, 60.0 / 25.0, scrollerStart + 1.0 * kEffectStepSeconds, 32, 0.8},
        {kScroller3, &font3_, 0.0, 60.0 / 12.5, scrollerStart + 2.0 * kEffectStepSeconds, 64, 1.6},
        {kScroller4, &font2_, 0.0, 60.0 / 25.0, scrollerStart + 3.0 * kEffectStepSeconds, 96, 2.4},
        {kScroller5, &font1_, 0.0, 60.0 / 50.0, scrollerStart + 4.0 * kEffectStepSeconds, 128, 3.2},
    };

    const double initialDelay = config_.instant ? 0.0 : 0.8;
    balls_[0] = {48.0F, 4.0F, 0.80F, -1.0F, initialDelay + 5.0, false};
    balls_[1] = {208.0F, 144.0F, -0.65F, -2.5F, initialDelay + 8.0, true};
}

void Demo::update(double deltaSeconds) {
    elapsed_ += deltaSeconds;
    fixedFrame_ += 50.0 * deltaSeconds;

    if (elapsed_ > 2.0 || config_.instant) {
        backgroundReveal_ = std::min(kScreenHeight, backgroundReveal_ + 3);
    }
    if (elapsed_ > 0.8 || config_.instant) {
        spriteReveal_ = std::min(192, spriteReveal_ + 1);
    }

    for (auto& scroller : scrollers_) {
        if (elapsed_ >= scroller.delay) {
            scroller.offset += scroller.speed;
        }
    }

    for (auto& ball : balls_) {
        if (elapsed_ < ball.delay) {
            continue;
        }

        ball.x += ball.velocityX;
        ball.velocityY += 0.075F;
        ball.y += ball.velocityY;

        if (ball.x <= 16.0F || ball.x >= 240.0F - 48.0F) {
            ball.velocityX = -ball.velocityX;
            ball.x = std::clamp(ball.x, 16.0F, 192.0F);
        }
        if (ball.y >= 144.0F) {
            ball.y = 144.0F;
            ball.velocityY = -3.15F;
            ball.inFront = !ball.inFront;
        }
        if (ball.y < 24.0F) {
            ball.y = 24.0F;
            ball.velocityY = std::abs(ball.velocityY);
        }
    }
}

void Demo::drawGlyph(Texture& font, char character, int x, int y) const {
    const int code = static_cast<unsigned char>(character);
    const int glyph = std::clamp(code - 32, 0, 63);
    const int cellSize = font.height == 256 ? 32 : 16;
    const int cellsPerRow = font.width / cellSize;
    const SDL_Rect source = makeRect(
        (glyph % cellsPerRow) * cellSize,
        (glyph / cellsPerRow) * cellSize,
        cellSize,
        cellSize);
    const SDL_Rect destination = makeRect(x, y, cellSize, cellSize);
    SDL_RenderCopy(renderer_, font.handle, &source, &destination);
}

void Demo::drawText(Texture& font, const std::string& text, int x, int y) const {
    const int advance = font.height == 256 ? 32 : 16;
    for (std::size_t index = 0; index < text.size(); ++index) {
        drawGlyph(font, text[index], x + advance * static_cast<int>(index), y);
    }
}

void Demo::drawWavyText(
    Texture& font,
    const std::string& text,
    int x,
    int y,
    double phase) const {
    const int glyphHeight = font.height == 256 ? 32 : 16;
    for (int row = 0; row < glyphHeight; ++row) {
        // Per-row horizontal offset creates a vertical sine distortion.
        const int offsetX =
            static_cast<int>(std::sin(phase + row * 0.45) * 3.0);
        const SDL_Rect clip = makeRect(0, y + row, kScreenWidth, 1);
        SDL_RenderSetClipRect(renderer_, &clip);
        drawText(font, text, x + offsetX, y);
    }
    SDL_RenderSetClipRect(renderer_, nullptr);
}

void Demo::drawBackground() const {
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    if (backgroundReveal_ <= 0) {
        return;
    }

    const int xOffset = static_cast<int>(std::sin(elapsed_ * 0.31) * 18.0) + 18;
    const int yOffset = static_cast<int>(std::sin(elapsed_ * 0.23) * 7.0) + 7;
    // Source image is 128x96 and each source row is doubled to 2 pixels.
    const int visibleRows = std::min(backgroundReveal_ / 2, 96);

    SDL_Rect clip = makeRect(0, 0, kScreenWidth, backgroundReveal_);
    SDL_RenderSetClipRect(renderer_, &clip);
    for (int row = 0; row < visibleRows; ++row) {
        const int sourceY = (row + yOffset) % background_.height;
        const int wibble = row >= 80
                               ? static_cast<int>(
                                     std::sin(elapsed_ * 3.0 + row * 0.29) * 4.0)
                               : 0;
        const int firstWidth = background_.width - xOffset;

        SDL_Rect source = makeRect(xOffset, sourceY, firstWidth, 1);
        SDL_Rect destination = makeRect(wibble, row * 2, firstWidth * 2, 2);
        SDL_RenderCopy(renderer_, background_.handle, &source, &destination);

        source = makeRect(0, sourceY, xOffset, 1);
        destination = makeRect(wibble + firstWidth * 2, row * 2, xOffset * 2, 2);
        SDL_RenderCopy(renderer_, background_.handle, &source, &destination);

        source = makeRect(0, sourceY, 128, 1);
        destination = makeRect(
            wibble - static_cast<int>(background_.width) * 2,
            row * 2,
            background_.width * 2,
            2);
        SDL_RenderCopy(renderer_, background_.handle, &source, &destination);
    }
    SDL_RenderSetClipRect(renderer_, nullptr);
}

void Demo::drawColourBars() const {
    if (elapsed_ < (config_.instant ? 0.0 : 1.4)) {
        return;
    }

    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    const double barStart = config_.instant ? 0.0 : 1.4;
    const int visible = std::min(10, 1 + static_cast<int>((elapsed_ - barStart) / 0.28));
    static constexpr std::array<SDL_Color, 4> palettes{{
        {240, 30, 40, 210},
        {30, 220, 245, 210},
        {145, 35, 240, 210},
        {55, 235, 70, 210},
    }};

    for (int bar = 0; bar < visible; ++bar) {
        const double phase = elapsed_ * 0.95 + bar * 0.62;
        const int y = 24 + static_cast<int>(
                               (std::sin(phase) * 0.5 + 0.5) * 112.0);
        const SDL_Color base = palettes[
            ((static_cast<int>(elapsed_ / 8.0) + bar) % palettes.size())];

        for (int line = 0; line < 12; ++line) {
            const double intensity =
                std::sin((line + 1.0) / 13.0 * kPi);
            SDL_SetRenderDrawColor(
                renderer_,
                static_cast<Uint8>(base.r * intensity),
                static_cast<Uint8>(base.g * intensity),
                static_cast<Uint8>(base.b * intensity),
                base.a);
            const SDL_Rect strip = makeRect(0, y + line, kScreenWidth, 1);
            SDL_RenderFillRect(renderer_, &strip);
        }
    }
}

void Demo::drawScrollers() const {
    for (const auto& scroller : scrollers_) {
        if (elapsed_ < scroller.delay) {
            continue;
        }

        const SDL_Rect clip = makeRect(0, scroller.y, kScreenWidth, 32);
        SDL_RenderSetClipRect(renderer_, &clip);

        const int textLength = static_cast<int>(std::char_traits<char>::length(
            scroller.text));
        // Glyphs are 32x32 here, so one complete scroll cycle is textLength*32.
        const int cycleWidth = textLength * 32;
        const int offset = static_cast<int>(scroller.offset) % cycleWidth;

        for (int character = 0, x = -offset; x < kScreenWidth;
             ++character, x += 32) {
            drawGlyph(
                *scroller.font,
                scroller.text[character % textLength],
                x,
                scroller.y);
        }
        SDL_RenderSetClipRect(renderer_, nullptr);
    }
}

void Demo::drawSpriteCell(int index, int x, int y) const {
    const SDL_Rect source = makeRect((index % 16) * 16, (index / 16) * 16, 16, 16);
    const SDL_Rect destination = makeRect(x, y, 16, 16);
    SDL_RenderCopy(renderer_, sprites_.handle, &source, &destination);
}

void Demo::drawLogo() const {
    const double logoDelay = config_.instant ? 0.0 : kLogoStartSeconds;
    if (spriteReveal_ <= 0 || elapsed_ < logoDelay) {
        return;
    }

    const int x = 80 + static_cast<int>(std::sin(elapsed_ * 1.7) * 10.0);
    const int y = 42 + static_cast<int>(std::sin(elapsed_ * 1.15) * 6.0);
    const SDL_Rect clip = makeRect(0, 0, kScreenWidth, spriteReveal_);
    SDL_RenderSetClipRect(renderer_, &clip);

    for (int index = 0; index < 20; ++index) {
        drawSpriteCell(index, x + (index % 4) * 16, y + (index / 4) * 16);
    }
    for (int index = 20; index < 32; ++index) {
        const int rowIndex = index - 20;
        drawSpriteCell(
            index,
            x - 16 + (rowIndex % 6) * 16,
            y + 80 + (rowIndex / 6) * 16);
    }
    SDL_RenderSetClipRect(renderer_, nullptr);
}

void Demo::drawBall(const Ball& ball, bool inFront) {
    if ((elapsed_ < ball.delay) || ball.inFront != inFront) {
        return;
    }

    const int frame = static_cast<int>(fixedFrame_ / 2.0) % 11;
    Texture* texture = frame < 7 ? &balls1_ : &balls2_;
    const int localFrame = frame < 7 ? frame : frame - 7;
    const SDL_Rect source = makeRect(0, localFrame * 48, 48, 48);
    const SDL_Rect destination = makeRect(
        static_cast<int>(ball.x),
        static_cast<int>(ball.y),
        48,
        48);
    SDL_RenderCopy(renderer_, texture->handle, &source, &destination);
}

void Demo::drawCorners() const {
    drawSpriteCell(32, 0, 0);
    drawSpriteCell(33, 240, 0);
    drawSpriteCell(34, 0, 176);
    drawSpriteCell(35, 240, 176);
}

void Demo::render() {
    drawBackground();
    drawColourBars();
    drawBall(balls_[0], false);
    drawBall(balls_[1], false);
    drawScrollers();
    drawLogo();
    drawBall(balls_[0], true);
    drawBall(balls_[1], true);

    const double wavePhase = elapsed_ * 8.0;
    drawWavyText(font4_, "  SCROLLNUTTER  ", 0, 160, wavePhase);
    drawWavyText(font4_, "   NEXT DEMO    ", 0, 176, wavePhase + 0.9);
    drawCorners();
}


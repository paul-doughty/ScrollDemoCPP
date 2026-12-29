#include "audio.hpp"
#include "demo.hpp"

#include <SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr int kScreenWidth = 256;
constexpr int kScreenHeight = 192;

struct Options {
    // Optional override of asset lookup location.
    std::filesystem::path assetDirectory;
    // Skip progressive reveals and timing gates.
    bool instant = false;
    // Start audio muted.
    bool muted = false;
    // Render N frames without showing a window, then exit.
    int headlessFrames = 0;
};

void printUsage(const char* executable) {
    std::cout << "Usage: " << executable
              << " [--instant] [--mute] [--assets PATH]\n"
                 "          [--headless-frames N]\n\n"
                 "Controls: Esc quit, Space pause, F fullscreen, M mute, "
                 "R restart\n";
}

bool parseInteger(const std::string& value, int& result) {
    char* end = nullptr;
    const long parsed = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str() || *end != '\0' || parsed < 0 ||
        parsed > 1000000) {
        return false;
    }
    result = static_cast<int>(parsed);
    return true;
}

bool parseOptions(int argc, char** argv, Options& options) {
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--instant") {
            options.instant = true;
        } else if (argument == "--mute") {
            options.muted = true;
        } else if (argument == "--assets") {
            if (++index >= argc) {
                std::cerr << "--assets requires a path\n";
                return false;
            }
            options.assetDirectory = argv[index];
        } else if (argument == "--headless-frames") {
            if (++index >= argc || !parseInteger(argv[index], options.headlessFrames)) {
                std::cerr << "--headless-frames requires a non-negative frame count\n";
                return false;
            }
        } else if (argument == "--help" || argument == "-h") {
            printUsage(argv[0]);
            std::exit(0);
        } else {
            std::cerr << "Unknown argument: " << argument << '\n';
            printUsage(argv[0]);
            return false;
        }
    }
    return true;
}

std::filesystem::path findAssetDirectory(
    const std::filesystem::path& requested) {
    if (!requested.empty()) {
        return requested;
    }

    // Search locations in run-time order:
    // 1) beside executable, 2) installed share path, 3) source-relative assets.
    std::vector<std::filesystem::path> candidates;
    char* basePath = SDL_GetBasePath();
    if (basePath != nullptr) {
        candidates.emplace_back(std::filesystem::path(basePath) / "assets");
        candidates.emplace_back(
            std::filesystem::path(basePath) / ".." / "share" /
            "scrolldemocpp" / "assets");
        SDL_free(basePath);
    }
    candidates.emplace_back("assets");

    for (const auto& candidate : candidates) {
        std::error_code error;
        if (std::filesystem::is_regular_file(
                candidate / "Bg.bmp", error) &&
            !error) {
            return std::filesystem::weakly_canonical(candidate);
        }
    }
    return std::filesystem::path("assets");
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseOptions(argc, argv, options)) {
        return 2;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
        std::cerr << "SDL initialization failed: " << SDL_GetError() << '\n';
        return 1;
    }

    const bool headless = options.headlessFrames > 0;
    const Uint32 windowFlags =
        static_cast<Uint32>(SDL_WINDOW_RESIZABLE) |
        (headless ? static_cast<Uint32>(SDL_WINDOW_HIDDEN) : 0U);
    SDL_Window* window = SDL_CreateWindow(
        "Scrollnutter C++ / SDL2",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1024,
        768,
        windowFlags);
    if (window == nullptr) {
        std::cerr << "Unable to create window: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    const Uint32 rendererFlags = headless ? SDL_RENDERER_SOFTWARE
                                         : (SDL_RENDERER_ACCELERATED |
                                            SDL_RENDERER_PRESENTVSYNC);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, rendererFlags);
    if (renderer == nullptr) {
        std::cerr << "Unable to create renderer: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    if (SDL_RenderSetLogicalSize(renderer, kScreenWidth, kScreenHeight) != 0 ||
        SDL_RenderSetIntegerScale(renderer, SDL_TRUE) != 0) {
        std::cerr << "Unable to configure logical renderer: " << SDL_GetError()
                  << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    const std::filesystem::path assetDirectory =
        findAssetDirectory(options.assetDirectory);

    Demo demo(
        renderer,
        Demo::Config{
            assetDirectory,
            options.instant,
            headless,
        });
    if (!demo.initialize()) {
        std::cerr << "Use --assets PATH to select the asset directory.\n";
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    AudioEngine audio;
    if (!headless && (audio.start(assetDirectory))) {
        audio.setMuted(options.muted);
    }

    bool running = true;
    bool paused = false;
    int renderedFrames = 0;
    auto previous = std::chrono::steady_clock::now();
    double accumulator = 0.0;
    constexpr double kFixedStep = 1.0 / 50.0;

    while (running) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                switch (event.key.keysym.sym) {
                    case SDLK_ESCAPE:
                        running = false;
                        break;
                    case SDLK_SPACE:
                        paused = !paused;
                        break;
                    case SDLK_f: {
                        const Uint32 flags = SDL_GetWindowFlags(window);
                        const bool fullscreen =
                            (flags & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
                        SDL_SetWindowFullscreen(
                            window,
                            fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                        break;
                    }
                    case SDLK_m:
                        audio.setMuted(!audio.isMuted());
                        break;
                    case SDLK_r:
                        demo.reset();
                        accumulator = 0.0;
                        break;
                    default:
                        break;
                }
            }
        }

        const auto now = std::chrono::steady_clock::now();
        const double frameSeconds =
            std::chrono::duration<double>(now - previous).count();
        previous = now;

        if (!paused) {
            // Fixed-step simulation keeps motion deterministic and
            // aligned to classic 50 Hz demo timing regardless of render rate.
            accumulator += std::min(frameSeconds, 0.1);
            while (accumulator >= kFixedStep) {
                demo.update(kFixedStep);
                accumulator -= kFixedStep;
            }
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        demo.render();
        SDL_RenderPresent(renderer);

        ++renderedFrames;
        if (headless && renderedFrames >= options.headlessFrames) {
            running = false;
        }
        if (headless) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}


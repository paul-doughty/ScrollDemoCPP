# Scrollnutter C++ / SDL2

This repository is a C++17/SDL2 recreation of core visual/audio ideas from the ZX Spectrum Next **Scrollnutter** demo, structured so you can study and reuse each effect as a standalone technique.

The runtime renders to a fixed **256x192 logical frame** (retro-native coordinate space), then SDL scales that frame to the window with nearest-neighbor sampling. Audio is streamed in real time from PT3 music data through an AY emulation bridge.

---

## What this project demonstrates

- Fixed-step 50 Hz simulation loop decoupled from render cadence
- Layered raster-style composition (background, bars, sprites, text, overlays)
- Multi-strip scrollers with independent delays and speeds
- Per-scanline text wave distortion
- Basic sprite physics and depth toggling for “behind/in-front” composition
- PT3 + AY chip audio playback through SDL callback

---

## Build and run

### Dependencies

- CMake 3.16+
- C++17 compiler
- SDL2 development package
- Ninja (optional; required only for preset use)

Debian/Ubuntu:

```sh
sudo apt install cmake ninja-build libsdl2-dev
```

### Build

Preset path:

```sh
cmake --preset default
cmake --build --preset default
```

Generic path:

```sh
cmake -S . -B build
cmake --build build
```

### Run

```sh
./build/scrolldemo
```

CLI switches:

```sh
./build/scrolldemo --instant
./build/scrolldemo --mute
./build/scrolldemo --assets /path/to/assets
./build/scrolldemo --headless-frames 300
```

Controls:

- `Esc`: quit
- `Space`: pause simulation updates
- `F`: toggle fullscreen desktop mode
- `M`: mute/unmute
- `R`: reset demo timeline/state

---

## Codebase map (where to learn each topic)

- `src/main.cpp`  
  Application setup, command-line parsing, SDL init, fixed-step loop, event handling.
- `src/demo.hpp` / `src/demo.cpp`  
  Visual system: asset loading, effect state, update logic, render ordering, per-effect drawing.
- `src/audio.hpp` / `src/audio.cpp`  
  SDL audio device setup + PT3 module loading + callback glue.
- `src/pt3_bridge.h` / `src/pt3_bridge.c`  
  Bridge around bundled C PT3/AY code, stereo frame generation, tone shaping.
- `third_party/libpt3/*`  
  Embedded PT3 reader + AY renderer sources used by the bridge.

---

## High-level architecture

```mermaid
flowchart TD
    A[main.cpp] --> B[Parse CLI options]
    B --> C[SDL init: video + audio + timer]
    C --> D[Create window + renderer]
    D --> E[Resolve asset directory]
    E --> F[Demo::initialize]
    E --> G[AudioEngine::start]
    F --> H[Main loop]
    G --> H
    H --> I[Poll events]
    H --> J[Fixed-step Demo::update at 50 Hz]
    H --> K[Demo::render]
    H --> L[SDL_RenderPresent]
    G --> M[SDL audio callback]
    M --> N[pt3_render stereo PCM]
```

---

## Startup and lifecycle walkthrough

### 1) CLI parsing and startup options

`main.cpp` parses options into an `Options` struct:

- `--instant`: bypass staged reveals/delays
- `--mute`: starts audio muted
- `--assets`: explicit asset directory
- `--headless-frames N`: run hidden window for N frames then exit (useful for CI/smoke tests)

### 2) Asset discovery strategy

If `--assets` is not provided, `findAssetDirectory()` checks:

1. `<executable_dir>/assets`
2. `<executable_dir>/../share/scrolldemocpp/assets` (install layout)
3. `./assets` (source/build tree default)

It validates by checking for `Bg.bmp`.

### 3) SDL renderer setup

Renderer is configured for:

- Logical size `256x192`
- Integer scaling enabled
- Nearest-neighbor sampling (`SDL_HINT_RENDER_SCALE_QUALITY=nearest`)

This preserves blocky retro pixels at any window size.

### 4) Fixed-step simulation

Main loop uses an accumulator with `kFixedStep = 1/50` seconds.

This means update logic progresses at 50 Hz even if render/display timing fluctuates. This is important for deterministic effect timing and matching old-demo motion feel.

```mermaid
flowchart LR
    A["Measure frame delta"] --> B["Clamp delta to 0.1s max"]
    B --> C["Add delta to accumulator"]
    C --> D{"accumulator >= fixed step?"}
    D -->|Yes| E["Call Demo update (fixed step)"]
    E --> F["Subtract fixed step from accumulator"]
    F --> D
    D -->|No| G["Call Demo render"]
```

---

## Visual pipeline in detail (`Demo`)

### Internal state model

`Demo` keeps:

- Texture atlas handles (`background_`, `sprites_`, `font1_...font4_`, ball strips)
- Scroller descriptors (`text`, `font`, `offset`, `speed`, `delay`, `y`)
- Ball state (`x`, `y`, `velocityX`, `velocityY`, `delay`, front/back layer flag)
- Timers/counters:
  - `elapsed_`: wall-clock simulation time
  - `fixedFrame_`: frame-like counter in 50 Hz units
  - `backgroundReveal_`: top-to-bottom reveal amount
  - `spriteReveal_`: logo clip reveal amount

### Effect timeline (default mode)

The current sequencing is intentionally staged:

| Time | Effect |
|---|---|
| `0s` | Wavy footer text (always rendered) |
| `~0.8s` | Sprite reveal starts progressing |
| `~1.4s` | Colour bars begin appearing |
| `~2.0s` | Background reveal progresses faster |
| `4s` | Logo becomes eligible to render |
| `8s` | Scroller #1 starts |
| `12s` | Scroller #2 starts |
| `16s` | Scroller #3 starts |
| `20s` | Scroller #4 starts |
| `24s` | Scroller #5 starts |

`--instant` removes these gates by forcing reveal state and delays to zero.

### Render order (compositing)

`Demo::render()` draws in this order:

1. Background
2. Colour bars
3. Back-layer balls
4. Scrollers
5. Logo
6. Front-layer balls
7. Wavy footer text
8. Corner sprites

This order is what creates depth and overlap cues.

```mermaid
flowchart TD
    A[drawBackground] --> B[drawColourBars]
    B --> C[drawBall back]
    C --> D[drawScrollers]
    D --> E[drawLogo]
    E --> F[drawBall front]
    F --> G[drawWavyText lines]
    G --> H[drawCorners]
```

---

## How each visual effect works

### 1) Background scroll + wobble

`drawBackground()` uses `Bg.bmp` as a tiled source.

- Horizontal and vertical offsets are sine-driven (`xOffset`, `yOffset`)
- Each source row is copied to 2 destination rows (96 -> 192 vertical scaling)
- Lower rows apply an extra small sine “wibble” for raster instability feel

### 2) Colour bars

`drawColourBars()`:

- Uses alpha-blended horizontal strips
- Each bar has a phase-shifted sine position
- Line intensity inside each bar follows a sine envelope for softer edges
- Palette index cycles over time

### 3) Scrollers

Each `Scroller` has:

- Own text content
- Own font atlas
- Own speed
- Own start delay
- Own Y-band clip rectangle

Horizontal wrap is implemented by:

- `cycleWidth = textLength * glyphWidth`
- `offset = int(scroller.offset) % cycleWidth`
- Repeating glyph drawing from `x = -offset` until screen end

### 4) Wavy footer text (vertical wave)

`drawWavyText()` performs a per-scanline distortion:

- For each row in glyph height:
  - Compute `offsetX = sin(phase + row * frequency) * amplitude`
  - Set clip rect to exactly that 1-pixel row
  - Render full text shifted by `offsetX`

Because each row has a different horizontal shift, the text appears as a vertical sine wave.

### 5) Logo sprites

Logo is built from indexed sprite cells in `Sprites.bmp`:

- First block: cells `0..19` in a 4-column layout
- Second block: cells `20..31` in a 6-column layout under it
- Whole logo anchor gently drifts with sine-based x/y motion

### 6) Bouncing balls

Each ball:

- Integrates `x += vx`, `vy += gravity`, `y += vy`
- Reflects on horizontal bounds
- On floor hit, sets `vy` to a negative bounce impulse
- Flips `inFront` each floor bounce to alternate depth layer

Animation frame is selected from `fixedFrame_` and sourced from `Balls01.bmp`/`Balls02.bmp`.

---

## Audio pipeline in detail

`AudioEngine::start()`:

1. Loads `Music1.pt3` and `Music2.pt3` into memory
2. Opens SDL audio device (`S16`, stereo, callback mode)
3. Creates PT3 context at actual obtained sample rate
4. Applies tone shaping mix
5. Unpauses device

`AudioEngine::callback()`:

- Clears stream to silence first
- Returns early if muted/uninitialized
- Converts byte length to stereo frame count
- Calls `pt3_render()` to fill interleaved PCM16

`pt3_render()` details:

- Advances PT3 pattern state at 50 Hz tick cadence
- Writes AY register state, then mixes chip output each sample
- Averages active players
- Adds low-pass “warmth” component
- Applies gentle `tanh` soft saturation
- Clamps to signed 16-bit range

```mermaid
flowchart LR
    A[SDL callback] --> B[Compute frameCount]
    B --> C[pt3_render]
    C --> D[PT3 step on tick boundary]
    D --> E[AY mix per player]
    E --> F[Normalize mix]
    F --> G[Low-pass warmth blend]
    G --> H[tanh soft clip]
    H --> I[Clamp int16 stereo output]
```

---

## Build system notes (`CMakeLists.txt`)

- Tries `find_package(SDL2 CONFIG)` first (modern CMake package)
- Falls back to classic `find_package(SDL2)` and then `pkg-config sdl2` if needed
- Builds single executable: `scrolldemo`
- Copies `assets/` beside executable post-build
- Install layout:
  - Binary -> `bin`
  - Assets -> `share/scrolldemocpp/assets`

---

## Reuse guide (for tutorials / your own effects)

Suggested extraction order if teaching:

1. **Framework skeleton**: SDL init + fixed-step loop + logical scaling  
2. **Asset system**: `loadTexture()` + texture lifetime management  
3. **Single effect**: implement one scroller strip  
4. **Compositor ordering**: layer multiple effects deterministically  
5. **Timeline gating**: delays/reveals for demo choreography  
6. **Audio callback**: stream generated PCM in sync with app lifetime

This progression mirrors how the project is structured, so each stage can be demonstrated and validated independently.

---

## Credits

Original demo: Rusty Pixels (Michael "Flash" Ware and Jim Bagley), with logo graphics by Lobo.  
This C++ conversion reuses source asset material from `paul-doughty/ScrollDemo_Z80_Next`.


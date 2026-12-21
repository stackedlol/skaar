# Plan SURF: a standalone surf / bhop micro-game

Side project next to the main phases (decided by the human 2026-12-14). It doesn't change P1–P7 or Phase 2.
SURF is a small momentum game that runs **in any terminal** and also as a **small always-on-top window** that floats
over an IDE. It works as a playable prototype of the Source-style surf ruleset from BRIEF §1.5 / M7 before
that ruleset lands in the engine.

## The game
- **Movement:** QW/Source-style air strafing (wishspeed cap 30 in the air, high air accelerate), surf on ramps steeper
  than 45.6° (normal.z < 0.7 isn't ground), auto-hop for bhop. Fixed 128 Hz tick. Re-implemented from the GPL Quake
  1/3 movement code in this repo (PM_Accelerate, PM_AirMove, PM_SlideMove, CM_TraceThroughBrush) plus public surf
  server settings. No Source SDK code.
- **Runs and tape:** the run timer starts when you leave the start zone and stops in the end zone. The camcorder (E) has to be
  recording for a run to count. Without tape, the run never happened. Recorded runs are saved as clips, and the best clip
  plays back as a ghost.
- **Held items:** a random item in hand each run (Q cycles, F inspects): slim sugar-free energy can, white energy can,
  butterfly knife (balisong, flips on inspect), karambit, camcorder, spray can. They're generic and drawn by us; no brand names in the UI.
- **Look:** low-res software renderer, flat-shaded low-poly, heavy distance fog, ordered dithering. Each map has its own fog palette.
  The setting is foggy industrial sites. Original maps; no other game's names, levels or art.
- Genre inspiration (internal note only): momentum platformers such as Clipmatrix, and CS surf servers.

## Architecture (C++20, zero new dependencies)
```
game/surf/
  CMakeLists.txt     standalone project: cmake -S game/surf -B build-surf (doesn't need the engine build)
  surf               launcher script: builds on first run, then `surf`, `surf window`, `surf overlay`, `surf demo`
  src/
    vec.h            vectors, angles, colours
    world.*          convex brushes from points, box trace (Q3 cm_trace style), zones
    move.*           player movement: friction, accelerate, air accelerate, slide/step move, ground check
    maps.cpp         the built-in maps
    bot.*            the demo bot (also drives the self-test: what the demo shows is what the test proves)
    agent.*          the agent panel: tails the newest Claude Code session log (read only) for status
    game.*           run state, timer, tape/clips/ghost, items, menu, HUD list, save data
    render.*         software rasterizer, fog/sky, ghost, viewmodel (hand + items), outline, dithering, 5x7 font
    term.cpp         terminal frontend: kitty graphics (pixels) or truecolor half-blocks, kitty keyboard protocol or legacy keys
    window.cpp       SDL2 frontend: borderless always-on-top window, relative mouse, opacity
    main.cpp         args, `--shot` (render a frame to PPM), `--selftest` (physics checks)
```
- SDL2 is the vendored copy already in `code/thirdparty` (macOS dylib) or the system SDL2 on Linux. If it can't be found, SURF builds terminal-only.
- Data: `~/.local/share/skaar-surf/` (best times, clips). Nothing is written in the repo.

## Tasks
1. Core: math, world/trace, movement, two maps (surf + bhop), `--selftest` physics checks.
2. Renderer and `--shot` frames, iterated by looking at the frames.
3. Game: menu, timer, zones, tape, clips, ghost, items and inspect animations, HUD.
4. SDL window frontend (the best way to play: raw mouse).
5. Terminal frontend (kitty graphics + half-block fallback, both key protocols).
6. Launcher script, `docs/surf.md` (how to play, controls), third map if time allows.

## Done when
- `game/surf/surf` builds and starts on macOS arm64 with no warnings under `-Wall -Wextra -Werror`.
- `surf --selftest` passes: no falling through floors, a surf ramp converts the fall into speed, auto-hop with strafing gains speed.
- You can finish a surf map in both the window and the terminal; a recorded run saves a clip and comes back as a ghost.

## Status (2026-12-14)
All six tasks are done. `surf test` passes 18 checks. The bot finishes all three maps through the same physics a player uses,
and a recorded run saves a clip and a PB, and the ghost loads back. Checked on macOS arm64 in kitty (graphics + full keys), in the
SDL window, and in the kitty quick-access overlay; half-block output was checked under `script`.
Four maps: HAZE (surf), LOT (bhop, four sprints), SODIUM (surf), LOGGIA (surf, white haze: tiled ramps on arched
viaducts, added after a visual pass against reference footage). HUD: minimal by default (a small timer, a dot
crosshair, speed with decimals under it, a red dot while recording; splits flash as one line), H switches to the camcorder
viewfinder with scanlines. Viewmodel: a fingerless-glove hand built from tapered limbs and ellipsoids that wraps
each item, cel-shaded in three tones with ink outlines (outer silhouette and inner depth edges), leaning into strafes.

### Update (2026-12-15)
`surf test` passes 25 checks. A fifth map, MONO (HAZE in black and white; only the held item keeps colour). Surf maps use
gravity 1000, the FOV widens with speed, and speed lines appear past ~900 ups. The renderer draws the world in parallel
bands (960x540: 14 ms to 5.5 ms per frame). The menu is the logo, the map names and ENTER. The window is 400x460 by
default; with the mouse free, drag anywhere moves it and a click plays. The glove is plain: one colour, a dark cuff, no sleeve.
Cans are smaller. Knives: eight types with nine random finishes, a light streak and a tip glint, a twirl when drawn, and an
inspect that flips them over. Agent panel (`src/agent.*`): reads the newest Claude Code session log (local, read only) to
show working or waiting, the current tool, the model and context size.

### Update (2026-12-15, knives only)
The cans, camcorder and spray can are gone: every run hands you a knife. There are fourteen types (talon, skeleton, navaja,
kukri, tanto and push dagger are new) and seventeen finishes (chrome, gold, oil slick, emerald, ruby, lava, carbon and arctic
are new). Blades can mirror the map's palette (view-space environment: sky, a dark horizon band, ground, a soft box),
glow in places (lava, sparkles), and animate (oil slick, sparkles, lava pulse). The flip knife and navaja flick open after
the draw.

### Update (2026-12-19, camera out, smoke shop in)
The human asked to remove the camera. The camcorder mechanic is gone: no REC / E key, viewfinder HUD, scanlines, `--autorec`,
`--rec` or timestamped clips. Every finished run counts, and a new best saves its ghost. H now switches between the minimal
and a full HUD (`--hud full`). This replaces the tape rules under "The game" and in the earlier updates.
Seven new held items next to the knives: pouch tin, box mod, pod vape, e-rig, bong, flip lighter, glass pipe (`--item 14-20`).
They have generic names and shapes, no brands. The viewmodel renderer got a see-through pass for glass, smoke and flame
(the nearest sheet per pixel, blended once). `surf test` passes 26 checks; the new one draws every item.

## Not in v0
Crouch, sound, JSON map files, online leaderboards, wiring into the root CMake / `scripts/skaar` / `install.sh`
(those files are claimed by P1; a `skaar surf` subcommand is a follow-up once the owner OKs it).

## File claims (parallel sessions, see CLAUDE.md)
- **surf session**: `game/surf/**`, `docs/plan-SURF.md`, `docs/surf.md`. Nothing else is touched.

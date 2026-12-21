# SURF

A small surf / bhop momentum game that lives next to Skaar. It runs in a terminal, in a small window that stays on top of
your IDE, or as a floating kitty panel over everything. Find a line down foggy industrial ramps
and beat your own ghost.

It builds on its own (a C++20 compiler, plus CMake if you have it; no engine build, no new dependencies) and the launcher builds it on first run.

## Install

macOS or Linux:

```sh
curl -fsSL https://skaar.lol/surf | sh
```

This downloads the ready-made build for your system from the repo's rolling
[`surf` release](https://github.com/stackedlol/skaar/releases/tag/surf), checks its SHA-256, unpacks it into
`~/.local/share/skaar-surf-app` and links `~/.local/bin/surf`. Nothing else is needed: the macOS build is universal
(Apple Silicon and Intel, macOS 11+) and the Linux builds (x86_64, arm64; glibc 2.35+, e.g. Ubuntu 22.04, Debian 12,
Fedora 36 and later) have SDL2 built in. Run it again, or `surf update`, to update. To uninstall:
`rm -rf ~/.local/share/skaar-surf-app ~/.local/bin/surf`.

With no build for your system (or `SURF_FROM_SOURCE=1`) it builds from source instead: a shallow, sparse clone of just
`game/surf` and the SDL2 files it needs (about 3 MB) into `~/.local/share/skaar-surf-src`, built with CMake if you have
it, otherwise with `c++` directly. That needs git and a C++20 compiler (macOS: Apple's Command Line Tools; Linux: SDL2
dev files for the window, otherwise you get the terminal version).

Windows 10 or 11, in PowerShell:

```powershell
irm https://skaar.lol/surf.ps1 | iex
```

This installs the x64 build into `%LOCALAPPDATA%\Programs\skaar-surf`, puts it on your user PATH and adds `surf` to the
Start menu. No admin rights needed. Run it again to update. On Windows surf plays in the window (the terminal mode needs a
POSIX terminal); times live in `%LOCALAPPDATA%\skaar-surf`.

The installers are `site/public/surf` and `site/public/surf.ps1` in this repo; read them before you pipe them to a shell.
`.github/workflows/surf.yml` builds, tests and publishes the downloads on every push to `main` that touches `game/surf`.

## Play

From a clone of the repo, `game/surf/surf install` puts the same `surf` command on your PATH (`~/.local/bin/surf`). After that, from any folder:

```sh
surf                        # open the floating window and get your prompt straight back
surf stop                   # close it
surf here                   # play in this terminal instead
```

Everything else (also works as `game/surf/surf ...` without installing):

```sh
game/surf/surf window       # the floating window, attached to this terminal
game/surf/surf overlay      # a floating, see-through kitty panel over every window (kitty 0.42+)
game/surf/surf demo         # watch the bot play; add `window` or `overlay` to watch it there
game/surf/surf test         # the self-test (movement, maps, bots, save data)
game/surf/surf install      # link it as ~/.local/bin/surf
game/surf/surf help         # every option
```

Options go after the mode: `surf --map 1` (skip the menu), `surf window --sens 1.5`, `surf here --hud full`.

## Maps

**MONO** is the one map: an overpass in black and white, like ink on paper, where only the item in your hand keeps its
colour. Seven ramps: a long straight one off the start deck, then six banked curves, each turning toward the face you
ride, so the course snakes left and right down to a landing deck. (The colour maps were cut on 2026-12-21. The course
changed then too, so it saves under a new name, `surf_mono2`, and older times and ghosts don't carry over.)

The curves are built from short straight pieces that share their end sections exactly. The movement code clips against
each piece's face as you cross the seam, and if a surf move ever runs head-on into the next piece's edge it retries the
move from a hair above the ramp, so the seams don't catch (the surf "ramp bug").

Surf runs at gravity 1000, so every ramp gives you more speed. The view widens as you speed up, and past ~900 ups thin
speed lines stream out from where you're heading.

## Controls

| Key | |
|---|---|
| A / D | strafe. On a ramp, hold the key **into** the ramp (the HUD tells you which). Never W. |
| W / S | forward / back (on the ground; S in the air brakes hard) |
| Space (or right mouse in the window, left mouse in the terminal) | jump; hold it to auto-hop |
| Mouse or ← → ↑ ↓ | look |
| R | restart the run (new random item) |
| Q / F | next item / inspect it |
| Esc | menu (Esc again quits) |
| H | switch the HUD: minimal (timer, a dot, speed) or full (best time, checkpoints, item, speed bar) |
| Enter | start the map from the menu (or click it in the window) |
| Window only | Tab frees the mouse. Then drag anywhere to move the window, click to play again. `[` `]` opacity, `-` `=` pixel size, edges resize |

## How it works

- **Surf:** a ramp steeper than ~45° isn't ground. You slide on it, and holding strafe into it turns your fall into
  speed. Aim slightly down the slope.
- **Bhop:** hold jump and you hop the moment you land. In the air, strafe and turn the same way at the same time
  (A + turn left, D + turn right) to gain speed.
- **Runs:** the timer starts when you leave the start zone, and every finished run counts. Your best run on each map
  plays back as a see-through ghost. Times and ghosts go to `~/.local/share/skaar-surf/` (or `$SURF_HOME`).
- **Items:** a random item in hand every run (Q cycles, F inspects): eleven knives and five smoke shop items.
- **Knives:** butterfly, karambit, talon,
  bayonet, flip, bowie, stiletto, skeleton, navaja, tanto and push dagger. Each comes up with one
  of seventeen random finishes: fade, nebula, damascus, case hardened, spiderweb, tiger stripe, blackout, sapphire,
  marble, chrome, gold, oil slick, emerald, ruby, lava, carbon and arctic. Chrome and gold mirror the map's own sky and
  ground, oil slick shimmers as it moves, emerald and ruby sparkle, and lava's cracks glow. Every knife twirls into
  your hand, and the flip knife and navaja flick open. A streak of light slides across the blade as you move, and a
  glint flashes on the tip. F flips the plain blades to show both sides, spins the butterfly and spins the karambit and
  talon round their rings. All of it is modelled in code with generic names; no game's models or skins are used.
- **Smoke shop:** pouch tin, box mod, pod vape, bong and flip lighter, in the same seventeen
  finishes (glass takes them as a tint). F takes a hit from anything you can smoke: it comes up to your face, the bowl
  or screen lights, the bong bubbles, and you breathe out a cloud. F opens the tin and snaps the lighter shut and back
  open. Generic shapes and names only, no brands.
- **Agent panel:** bottom left, a light and two short lines about the Claude Code session next to you. Amber means it's
  working (the tool it's running and for how long), green means it's waiting on you, and when it finishes mid-run you
  get "CLAUDE IS DONE". Below that: the model and how full its context is. SURF only reads the newest session log under
  `~/.claude/projects/` (or `$CLAUDE_CONFIG_DIR/projects/`), preferring the one for the folder you started SURF in. It
  reads, never writes, and nothing leaves your machine. `SURF_AGENT_LOG=<file>` picks a log, `SURF_AGENT=off` hides it.

## Terminals

- **kitty, Ghostty, WezTerm** (kitty graphics protocol): real pixels. kitty and Ghostty also send key releases (the kitty
  keyboard protocol), so holding keys feels like a game.
- **Anything else with truecolor:** two pixels per character cell, drawn with half-block characters. A key counts as held while the
  terminal repeats it, which feels looser, so use `surf window` for serious runs.
- **tmux:** always half-blocks. Force a mode with `SURF_TERM_MODE=halfblock` or `SURF_TERM_MODE=graphics`.
- The overlay's size and see-through level can be changed with `SURF_COLS`, `SURF_LINES`, `SURF_OPACITY`.

## Code

`game/surf/` (C++20, GPLv2+): `world` (convex brushes, Q3-style box trace), `move` (QW/Source air movement,
slide/step move), `maps`, `bot`, `game` (runs, ghost, HUD), `render` (software rasterizer drawn in parallel
bands, fog, viewmodel, dither), `agent` (reads the agent's session log), `term` / `window` (frontends). See `docs/plan-SURF.md`.

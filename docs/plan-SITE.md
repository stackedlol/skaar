# Plan SITE: skaar.lol landing page + public surf install

Asked for by the human on 2026-12-21. It's a side project like SURF and doesn't change P1–P7 or Phase 2.
The human bought **skaar.lol** for this page.

## The page
- An ultra-minimal landing page in the style of andrewhunter.lol and the README: black stage, lowercase serif, one
  list, bracketed links, the Skaar mark drawn as a halftone over the README's gold.
- Background: a **3D interaction lab**. A tiny software renderer in ordered dither, the same look as surf. Each list
  line is a specimen you can hover or tap: aim range (click the spheres), movement (bhop, click to double jump),
  tac range (click to fire, with recoil), surf (ramps in fog, click to pump). A mono HUD in the corners shows the
  figure and a live readout.
- No build step and no dependencies. `site/public/` is the deploy root. `node site/dev.mjs` serves it with live reload.
- No trademarked names in the copy (CLAUDE.md). The movement line says "movement lab", not the mode's original name.

## Public surf install
- `curl -fsSL https://skaar.lol/surf | sh` (the file is `site/public/surf`) does a shallow, sparse clone of only what surf
  needs (`game/surf`, the vendored SDL2 headers and macOS dylib, about 3 MB instead of ~100 MB), builds it and links
  `~/.local/bin/surf`. Run it again to update.
- `game/surf/surf` builds without CMake when CMake is missing, using the system C++ compiler, so on a Mac only the
  Command Line Tools are needed.
- Player builds turn off `-Werror` (`SURF_WERROR=OFF`), so a newer compiler's new warning can't break someone's
  install. Dev builds (`cmake -S game/surf ...`) keep it on.

## Prebuilt downloads (macOS, Linux, Windows)
- `.github/workflows/surf.yml` builds surf on four runners (macOS universal, Linux x86_64 and arm64 on Ubuntu 22.04,
  Windows x64 with MSVC), runs `--selftest` and a shot on each, packs them with `game/surf/package.sh` and uploads them
  plus `SHA256SUMS` to the rolling `surf` release (the tag moves to each new build).
- Linux links SDL2 (built from the 2.32.8 source, X11/Wayland loaded at run time) and libstdc++ statically
  (`SURF_PORTABLE`), so the binary only needs glibc 2.35+. Windows uses the vendored `SDL2.dll` and the static MSVC
  runtime. macOS ships the vendored universal dylib next to the binary.
- `site/public/surf` downloads the build for the machine, checks the hash, smoke-tests it and links it; it falls back to
  the source build when there's no download. `site/public/surf.ps1` does the same on Windows (user PATH, Start menu).
  The launcher runs a prebuilt `bin/surf` without building and adds `surf update`.
- Windows has no terminal mode: `RunTerminal` opens the window there, and a double-clicked `surf.exe` drops its console.

## Tasks
1. `site/public/{index.html,style.css,lab.js,mark.png,icon.png,favicon.ico,surf,vercel.json}`, `site/dev.mjs`.
2. Installer + launcher fallback + `SURF_WERROR`, tested from a scratch clone with and without CMake.
3. README surf section, `docs/surf.md` install section.
4. Prebuilt downloads for macOS, Linux and Windows (above).
5. Next: a `skaar surf` subcommand (`scripts/skaar` is skaar-47's).

## Status (2026-12-21)
Tasks 1–3 done and pushed to `main`. Hosting: the Vercel project `skaar` (GitHub-linked) has Root Directory
`site/public`, no framework or build, and serves **skaar.lol** (www redirects to it). `site/public/vercel.json` skips
deploys when a commit doesn't touch the site, and serves `/surf` as text. The page runs on `node site/dev.mjs`. All four specimens were checked in headless
Chrome at 1440x900 and 390x844 with no console errors. The installer was tested end to end against a scratch repo with
surf committed: with CMake, without CMake (`PATH=/usr/bin:/bin`), and re-run as an update. The installed build passes
`surf test`, and the download is 2.3 MB of git data. Dev builds still use `-Werror` and pass `surf test`. Linux is untested.
Checked live the same day: a fresh `curl -fsSL https://skaar.lol/surf | sh` from GitHub installs in about 7 s, and the build passes `surf test`.

## File claims (parallel sessions, see CLAUDE.md)
- **site session (2026-12-21)**: `site/**`, `docs/plan-SITE.md`.
- Taken over from the surf session (finished 2026-12-19, no session active since): `game/surf/surf`,
  `game/surf/CMakeLists.txt`, `docs/surf.md`, for the install work only; and `game/surf/src/main.cpp` for one
  shot-mode flag (`--no-hud`, clean renders of the viewmodel for a local-only item gallery).
- `README.md` (skaar-31): one new surf section, at the human's request. Nothing else in it changes.
- Item trim (2026-12-21, at the human's request): `game/surf/src/{render.cpp,render.h,game.cpp}` for removing five
  items and redrawing the push dagger and pouch tin.
- Prebuilt downloads (2026-12-21): `.github/workflows/surf.yml` (new), `game/surf/src/{main,term,agent,window}.cpp` for
  Windows portability only, and one row in `docs/deps.md`.
- One map (2026-12-21, at the human's request): `game/surf/src/{maps.cpp,world.cpp,world.h,move.cpp,main.cpp}` to cut
  every map but MONO, give it seven ramps with banked curves (`MapBuilder::RampPath`), look ahead in units in
  `GuideRamp`, and stop curved-ramp seams from catching in `SlideMove`.

# Dependencies

Every dependency, with the reason for it. Add an entry before adding a dependency.

## Package management
Vendored sources under `code/thirdparty/`, following the ioq3 convention. No vcpkg or CPM yet:
the engine's deps already ship in-tree, and vendoring keeps builds offline and reproducible.
Revisit if we add several C++ libraries (CPM.cmake would be the pick).

## Inherited from ioquake3 (in `code/thirdparty/`)
SDL2 2.32.8 (bundled dylib on macOS/Windows), zlib, libjpeg, libogg, libvorbis, opus/opusfile, OpenAL Soft headers, curl headers.
Licenses are compatible with GPLv2. See each directory.

## Added by Skaar
| Dependency | Version | License | Where | Why |
|---|---|---|---|---|
| nlohmann/json | 3.11.3 (`json.hpp`, sha256 `9bea4c80…103ea6`) | MIT | `code/thirdparty/nlohmann-json-3.11.3/` | JSON parsing for tools (mapc), later scenario files. The brief's stack choice. |
| SDL2 source | 2.32.8 (`SDL2-2.32.8.tar.gz`, sha256 `0ca83e9c…51c787e`) | zlib | downloaded in CI only (`.github/workflows/surf.yml`) | The same SDL2 version we vendor, built as a static library for the Linux surf downloads so players don't need SDL2 installed. Not in the repo. |

## Dev tools (not linked)
| Tool | Why |
|---|---|
| CMake ≥ 3.25, Ninja | build |
| ccache | fast rebuilds (`scripts/build.sh` uses it if present) |
| fswatch | file watching for `scripts/dev-watch.sh` |
| lldb (macOS) / gdb (Linux) | crash backtraces in `scripts/dev.sh` |
| perl | millisecond timing in dev-watch status lines (falls back to seconds without it) |
| Python 3 + Pillow | only for regenerating placeholder assets (`tools/gen_assets.py`) |

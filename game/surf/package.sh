#!/bin/sh
# Pack a built surf into the archive the installers download (.github/workflows/surf.yml runs this). GPLv2 or later.
#
#   game/surf/package.sh BUILD_DIR NAME OUT_DIR
#
# NAME is macos-universal, linux-x86_64, linux-arm64 or windows-x64.
#   macOS/Linux: surf-NAME.tar.gz with the `surf` launcher, bin/surf (and bin/libSDL2-2.0.0.dylib on macOS),
#                LICENSE and README.txt. The launcher runs bin/surf and never tries to build.
#   Windows:     surf-NAME.zip with surf.exe, SDL2.dll, LICENSE.txt and README.txt.
set -eu
build=$1 name=$2
mkdir -p "$3"
out=$(CDPATH= cd -- "$3" && pwd)
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$here/../.." && pwd)
rev=$(git -C "$root" rev-parse --short HEAD 2>/dev/null || echo unknown)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT

readme() {
    cat <<TXT
surf: a surf / bhop micro-game from Skaar (https://skaar.lol). Build $rev for $name.

$1

Your best times and ghosts are kept in $2.

GPLv2 or later: see LICENSE. The source for this build is
https://github.com/stackedlol/skaar/tree/$rev/game/surf
The window uses SDL2 (https://libsdl.org, zlib license).
TXT
}

case $name in
    windows-*)
        bin=$build/Release
        [ -f "$bin/surf.exe" ] || bin=$build
        cp "$bin/surf.exe" "$bin/SDL2.dll" "$stage/"
        cp "$root/LICENSE" "$stage/LICENSE.txt"
        readme "Open surf from the Start menu, or type \`surf\` in a terminal (\`surf --help\` lists the options).
Installed with: irm https://skaar.lol/surf.ps1 | iex   (run it again to update)" '%LOCALAPPDATA%\skaar-surf' |
            sed 's/$/\r/' >"$stage/README.txt"
        rm -f "$out/surf-$name.zip"
        (cd "$stage" && 7z a -tzip -bd "$out/surf-$name.zip" . >/dev/null)
        ;;
    *)
        mkdir "$stage/bin"
        cp "$build/surf" "$stage/bin/surf"
        if [ -f "$build/libSDL2-2.0.0.dylib" ]; then cp "$build/libSDL2-2.0.0.dylib" "$stage/bin/"; fi
        cp "$here/surf" "$stage/surf"
        cp "$root/LICENSE" "$stage/LICENSE"
        readme "Type \`surf\` to play (\`surf here\` plays in this terminal, \`surf help\` lists the rest).
Installed with: curl -fsSL https://skaar.lol/surf | sh   (or \`surf update\`)" '~/.local/share/skaar-surf' >"$stage/README.txt"
        chmod 755 "$stage/surf" "$stage/bin/surf"
        tar -czf "$out/surf-$name.tar.gz" -C "$stage" .
        ;;
esac
ls "$out"/surf-"$name".*

#!/bin/bash
# Package the four release archives from the clean release builds.
# Layout matches the auto-updater contract in version.json.
set -e
cd "$(dirname "$0")/.."

# Version consistency gate: the package must never ship with version.json
# disagreeing with the CMake project version — that drift is what made a
# 0.5.0 build introduce itself as v0.4.0.
CMAKE_VER=$(grep -oE 'project\(WarChaos LANGUAGES CXX VERSION [0-9.]+' CMakeLists.txt | grep -oE '[0-9.]+$')
JSON_VER=$(python3 -c "import json; print(json.load(open('version.json'))['version'])")
if [ "$CMAKE_VER" != "$JSON_VER" ]; then
    echo "VERSION MISMATCH: CMakeLists=$CMAKE_VER version.json=$JSON_VER — bump them together" >&2
    exit 1
fi
echo "packaging v$CMAKE_VER (version.json agrees)"
rm -f WarChaos-mac.zip WarChaos-windows.zip Launcher_Mac.zip Launcher_Win.zip
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT

copy_assets() {
    mkdir -p "$1/assets/textures"
    # Only textures the game actually loads — the 4k .jpg source files are
    # repository source material, not runtime assets (55 MB of dead weight).
    cp assets/textures/grass_4k.png assets/textures/grass_ground_diff_1k.png        assets/textures/farm_soil_diff_1k.png assets/textures/asphalt_02_diff_1k.png        assets/textures/tread_atlas.png "$1/assets/textures/"
    cp -R assets/shaders "$1/assets/shaders"
    cp assets/CC0-SOURCES.txt "$1/assets/"
    cp assets/logo.png "$1/assets/"
    mkdir -p "$1/assets/music"
    cp assets/music/*.ogg "$1/assets/music/"
    mkdir -p "$1/assets/models"
    cp assets/models/*.glb assets/models/*.json assets/models/CREDITS.txt "$1/assets/models/"
    cp -R assets/models/buildings "$1/assets/models/buildings"
    cp -R assets/models/aircraft "$1/assets/models/aircraft"
    cp -R assets/fonts "$1/assets/fonts"
}

# ---- WarChaos-mac.zip ----
mkdir -p "$STAGE/mac"
cp build-release-mac/WarChaos "$STAGE/mac/WarChaos"
chmod +x "$STAGE/mac/WarChaos"
copy_assets "$STAGE/mac"
( cd "$STAGE/mac" && zip -qry "$OLDPWD/WarChaos-mac.zip" WarChaos assets )

# ---- WarChaos-windows.zip ----
mkdir -p "$STAGE/win"
cp build-release-win/WarChaos.exe "$STAGE/win/WarChaos.exe"
x86_64-w64-mingw32-strip "$STAGE/win/WarChaos.exe"
cp vendor/win64/bin/raylib.dll "$STAGE/win/"
cp /opt/homebrew/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32/bin/libwinpthread-1.dll "$STAGE/win/"
copy_assets "$STAGE/win"
( cd "$STAGE/win" && zip -qry "$OLDPWD/WarChaos-windows.zip" WarChaos.exe raylib.dll libwinpthread-1.dll assets )

# ---- Launcher_Mac.zip ----
mkdir -p "$STAGE/lmac"
cp -R "build-release-mac/War Chaos Launcher.app" "$STAGE/lmac/War Chaos Launcher.app"
chmod +x "$STAGE/lmac/War Chaos Launcher.app/Contents/MacOS/WarChaosLauncher"
( cd "$STAGE/lmac" && zip -qry "$OLDPWD/Launcher_Mac.zip" "War Chaos Launcher.app" )

# ---- Launcher_Win.zip ----
mkdir -p "$STAGE/lwin/audio"
cp build-release-win/WarChaosLauncher.exe "$STAGE/lwin/WarChaosLauncher.exe"
x86_64-w64-mingw32-strip "$STAGE/lwin/WarChaosLauncher.exe"
cp vendor/win64/bin/raylib.dll "$STAGE/lwin/"
cp /opt/homebrew/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32/bin/libwinpthread-1.dll "$STAGE/lwin/"
cp website/audio/war-theme.ogg website/audio/battle-theme-a.mp3 "$STAGE/lwin/audio/"
( cd "$STAGE/lwin" && zip -qry "$OLDPWD/Launcher_Win.zip" WarChaosLauncher.exe raylib.dll libwinpthread-1.dll audio )

echo 'packaging complete'
ls -la WarChaos-mac.zip WarChaos-windows.zip Launcher_Mac.zip Launcher_Win.zip

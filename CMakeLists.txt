cmake_minimum_required(VERSION 3.20)
project(WarChaos LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE AND EXISTS "/opt/homebrew/opt/raylib")
    list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew/opt/raylib")
endif()

find_package(raylib CONFIG REQUIRED)

function(link_raylib_library target_name)
    if(APPLE AND EXISTS "/opt/homebrew/opt/raylib/lib/libraylib.a")
        target_include_directories(${target_name} PRIVATE "/opt/homebrew/opt/raylib/include")
        target_compile_definitions(${target_name} PRIVATE PLATFORM_DESKTOP GRAPHICS_API_OPENGL_33)
        target_link_libraries(${target_name} PRIVATE
            "/opt/homebrew/opt/raylib/lib/libraylib.a"
            "-framework OpenGL"
            "-framework Cocoa"
            "-framework IOKit"
            "-framework QuartzCore"
            "-framework CoreFoundation"
            "-framework AppKit"
            "-framework CoreGraphics"
            "-framework CoreServices"
            "-framework Foundation"
            objc)
    else()
        target_link_libraries(${target_name} PRIVATE raylib)
        if(WIN32)
            target_link_options(${target_name} PRIVATE -static-libgcc -static-libstdc++)
        endif()
    endif()
endfunction()

add_executable(ww2_dogfight
    src/shared/gamedata.cpp
    src/game/sim_aircraft.cpp
    src/game/sim_tank.cpp
    src/game/net.cpp
    src/client/render.cpp
    src/client/menus.cpp
    src/client/audio.cpp
    src/client/main.cpp)
if(WIN32)
    # GUI subsystem: no console window alongside the game.
    set_target_properties(ww2_dogfight PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
link_raylib_library(ww2_dogfight)

if(WIN32)
    target_link_libraries(ww2_dogfight PRIVATE ws2_32)
endif()

add_custom_command(TARGET ww2_dogfight POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:ww2_dogfight>/assets)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(ww2_dogfight PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ── War Chaos Launcher — the double-clickable front door ─────────────────
add_executable(warchaos_launcher src/launcher/main.cpp)
link_raylib_library(warchaos_launcher)

if(APPLE)
    # Assemble "War Chaos Launcher.app": launcher + game binary + assets,
    # all inside the bundle so it works from anywhere, no terminal needed.
    set(APP_DIR "${CMAKE_BINARY_DIR}/War Chaos Launcher.app")
    file(WRITE "${CMAKE_BINARY_DIR}/Info.plist.in" [=[
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>warchaos_launcher</string>
    <key>CFBundleName</key><string>War Chaos Launcher</string>
    <key>CFBundleDisplayName</key><string>War Chaos Launcher</string>
    <key>CFBundleIdentifier</key><string>com.warchaos.launcher</string>
    <key>CFBundleVersion</key><string>1.0</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleIconFile</key><string>icon</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
]=])
    add_custom_command(TARGET warchaos_launcher POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${APP_DIR}/Contents/MacOS" "${APP_DIR}/Contents/Resources" "${APP_DIR}/Contents/MacOS/audio"
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/Info.plist.in" "${APP_DIR}/Contents/Info.plist"
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:warchaos_launcher> "${APP_DIR}/Contents/MacOS/warchaos_launcher"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/website/audio" "${APP_DIR}/Contents/MacOS/audio"
    )
endif()

cmake_minimum_required(VERSION 3.20)
project(WarChaos LANGUAGES CXX VERSION 1.0.4)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Single source of truth for version strings: client, launcher and bundle
# metadata all derive from the project() version above — drift between them
# is what made a 0.5.0 client introduce itself as v0.4.0.
configure_file(${CMAKE_SOURCE_DIR}/src/shared/version.h.in ${CMAKE_BINARY_DIR}/generated/version.h @ONLY)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")

if(APPLE AND EXISTS "/opt/homebrew/opt/raylib")
    list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew/opt/raylib")
endif()

find_package(raylib CONFIG REQUIRED)

function(link_raylib_library target_name)
    # nlohmann/json.hpp is a header-only JSON parser vendored under vendor/include.
    target_include_directories(${target_name} PRIVATE "${CMAKE_SOURCE_DIR}/vendor/include" "${CMAKE_BINARY_DIR}/generated")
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

add_executable(WarChaos
    src/shared/gamedata.cpp
    src/shared/i18n.cpp
    src/game/sim_aircraft.cpp
    src/game/sim_tank.cpp
    src/game/net.cpp
    src/client/render.cpp
    src/client/menus.cpp
    src/client/audio.cpp
    src/client/main.cpp)
if(APPLE)
    # Keyboard-focus activation for unbundled launches: without this the
    # window can never become key when the launcher spawns the binary.
    target_sources(WarChaos PRIVATE src/client/mac_activate.mm)
    target_link_libraries(WarChaos PRIVATE "-framework Cocoa")
endif()
if(WIN32)
    # Embed the application icon: windres compiles assets/icon.rc (which
    # references assets/icon.ico) into the executable resources.
    set(ICON_RES "${CMAKE_BINARY_DIR}/icon_res.o")
    add_custom_command(OUTPUT ${ICON_RES}
        COMMAND ${CMAKE_RC_COMPILER} -I "${CMAKE_SOURCE_DIR}/assets" -O coff
                "${CMAKE_SOURCE_DIR}/assets/icon.rc" -o ${ICON_RES}
        DEPENDS "${CMAKE_SOURCE_DIR}/assets/icon.rc" "${CMAKE_SOURCE_DIR}/assets/icon.ico")
    target_sources(WarChaos PRIVATE ${ICON_RES})
endif()
if(WIN32)
    # GUI subsystem: no console window alongside the game.
    set_target_properties(WarChaos PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
link_raylib_library(WarChaos)

if(WIN32)
    target_link_libraries(WarChaos PRIVATE ws2_32)
endif()

add_custom_command(TARGET WarChaos POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:WarChaos>/assets)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(WarChaos PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()

# ── War Chaos Launcher — the double-clickable front door ─────────────────
add_executable(WarChaosLauncher src/launcher/main.cpp)
link_raylib_library(WarChaosLauncher)
if(WIN32)
    # GUI subsystem for the launcher too: users should never see a console
    # window (and its scary extraction diagnostics) behind the UI.
    set_target_properties(WarChaosLauncher PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(APPLE)
    # Assemble "War Chaos Launcher.app": launcher + game binary + assets,
    # all inside the bundle so it works from anywhere, no terminal needed.
    set(APP_DIR "${CMAKE_BINARY_DIR}/War Chaos Launcher.app")
    file(WRITE "${CMAKE_BINARY_DIR}/Info.plist.in" [=[
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>WarChaosLauncher</string>
    <key>CFBundleName</key><string>War Chaos Launcher</string>
    <key>CFBundleDisplayName</key><string>War Chaos Launcher</string>
    <key>CFBundleIdentifier</key><string>com.warchaos.launcher</string>
    <key>CFBundleVersion</key><string>WC_VERSION_PLACEHOLDER</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleIconFile</key><string>icon</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
]=])
    # The bracket literal above cannot expand variables — splice the project
    # version in at configure time so the bundle metadata tracks releases.
    file(READ "${CMAKE_BINARY_DIR}/Info.plist.in" PLIST_TEMPLATE)
    string(REPLACE "WC_VERSION_PLACEHOLDER" "${WarChaos_VERSION}" PLIST_TEMPLATE "${PLIST_TEMPLATE}")
    file(WRITE "${CMAKE_BINARY_DIR}/Info.plist.in" "${PLIST_TEMPLATE}")
    add_custom_command(TARGET WarChaosLauncher POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${APP_DIR}/Contents/MacOS" "${APP_DIR}/Contents/Resources" "${APP_DIR}/Contents/MacOS/audio"
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/Info.plist.in" "${APP_DIR}/Contents/Info.plist"
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:WarChaosLauncher> "${APP_DIR}/Contents/MacOS/WarChaosLauncher"
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/assets/icon.icns" "${APP_DIR}/Contents/Resources/icon.icns"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/website/audio" "${APP_DIR}/Contents/MacOS/audio"
    )
endif()

# MinGW-w64 x86_64 cross-compilation toolchain for targeting 64-bit Windows
# from macOS. Usage: cmake -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake -B build-win

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(triple x86_64-w64-mingw32)

set(CMAKE_C_COMPILER   /opt/homebrew/bin/${triple}-gcc)
set(CMAKE_CXX_COMPILER /opt/homebrew/bin/${triple}-g++)
set(CMAKE_AR           /opt/homebrew/bin/${triple}-ar)
set(CMAKE_NM           /opt/homebrew/bin/${triple}-nm)
set(CMAKE_OBJDUMP      /opt/homebrew/bin/${triple}-objdump)
set(CMAKE_RC_COMPILER  /opt/homebrew/bin/${triple}-windres)
set(CMAKE_STRIP        /opt/homebrew/bin/${triple}-strip)

# Cross-compiling: do not look in the host (macOS) system root.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Bundle raylib as a DLL next to the .exe; provide its import library here.
set(RAYLIB_ROOT "${CMAKE_SOURCE_DIR}/vendor/win64")
list(APPEND CMAKE_PREFIX_PATH "${RAYLIB_ROOT}")

# Prefer the bundled raylib import library.
set(raylib_DIR "${RAYLIB_ROOT}/lib/cmake/raylib" CACHE PATH "raylib cmake dir" FORCE)

# raylib CMake config package (bundled MinGW-w64 import build).
get_filename_component(RAYLIB_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../include" ABSOLUTE)
get_filename_component(RAYLIB_IMPORT_LIB "${CMAKE_CURRENT_LIST_DIR}/../../libraylib.dll.a" ABSOLUTE)
get_filename_component(RAYLIB_DLL "${CMAKE_CURRENT_LIST_DIR}/../../../bin/raylib.dll" ABSOLUTE)
if(NOT EXISTS "${RAYLIB_INCLUDE_DIR}/raylib.h")
    message(FATAL_ERROR "raylib headers not found at ${RAYLIB_INCLUDE_DIR}")
endif()
if(NOT EXISTS "${RAYLIB_IMPORT_LIB}")
    message(FATAL_ERROR "raylib import library not found at ${RAYLIB_IMPORT_LIB}")
endif()
if(NOT EXISTS "${RAYLIB_DLL}")
    message(FATAL_ERROR "raylib.dll not found at ${RAYLIB_DLL}")
endif()

add_library(raylib SHARED IMPORTED)
set_target_properties(raylib PROPERTIES
    IMPORTED_LOCATION "${RAYLIB_DLL}"
    IMPORTED_IMPLIB "${RAYLIB_IMPORT_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${RAYLIB_INCLUDE_DIR}"
    INTERFACE_LINK_LIBRARIES ""
)

# raylib on Windows needs the multimedia and socket libraries.
if(WIN32)
    set_property(TARGET raylib PROPERTY INTERFACE_LINK_LIBRARIES "winmm;ws2_32")
endif()

mark_as_advanced(RAYLIB_INCLUDE_DIR RAYLIB_IMPORT_LIB RAYLIB_DLL)

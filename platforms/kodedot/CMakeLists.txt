# Kode Dot build of Mazethingie: the game's own sources with the PLATFORM_KODEDOT platform
# (source/mazethingie_embedded/PlatformKodeDot.*), ESP-IDF 6.1 and kode-sdk.
#
# The Kode Dot is an ESP32-P4 that runs kodeOS, and the game is one of its apps: a kode-sdk app
# (https://github.com/kodediy/kode-sdk), so this is an ESP-IDF project and not a plain CMake one.
# It is built with idf.py, not with cmake directly. From this folder, with ESP-IDF 6.1 exported:
#   idf.py build
# gives build/Mazethingie.bin, the app image kodeOS installs: from the Arduino IDE's way in (the
# mailbox), from kodeOS's console (`install`), or in the emulator with
#   kode-emu install build/Mazethingie.bin
#
# kode-sdk is not part of this repository either: main/idf_component.yml pins it, and ESP-IDF's
# component manager fetches it into managed_components/ on the first build.
#
# Never write flash, PSRAM or partition settings into sdkconfig.defaults: kode-sdk's board package
# (kbsp) carries them in its sdkconfig.board, read below before this project's own defaults.

cmake_minimum_required(VERSION 3.22)

# The chip has to be named before anything else, see below
set(IDF_TARGET esp32p4)

set(GAME_NAME Mazethingie)
# What the app says about itself, for kodeOS's launcher: its version (ESP-IDF stamps it in the
# image's own descriptor; without it the version is git describe's) and the shelves it is filed
# on, at most four of 15 characters each. The name is GAME_NAME
set(PROJECT_VER "1.0")
set(GAME_CATEGORIES "game,puzzle")

# the game's folder, next to this one unless a build copies this folder somewhere else
set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../source/mazethingie_embedded" CACHE PATH "the game's source folder")

# where drawing goes, see SCREENBUFFER in PlatformKodeDot.h: 0 (straight to the display), 1, 8 or 16.
# Only a buffered frame can be scaled up, and only a buffered frame is sent as what changed
set(SCREENBUFFER 16 CACHE STRING "SCREENBUFFER setting: 0, 1, 8 or 16")
set_property(CACHE SCREENBUFFER PROPERTY STRINGS 0 1 8 16)
if(NOT SCREENBUFFER MATCHES "^(0|1|8|16)$")
    message(FATAL_ERROR "SCREENBUFFER has to be 0, 1, 8 or 16, not ${SCREENBUFFER}")
endif()
# 1 = the colours of an image are spread over the ones the buffer can hold instead of every colour
# becoming the nearest one there is, 0 = they are not. An 8 bpp and a 1 bpp buffer have something
# to gain from it, see DITHERING in defines.h
set(DITHERING 0 CACHE STRING "DITHERING setting: 0 or 1")
if(NOT DITHERING MATCHES "^(0|1)$")
    message(FATAL_ERROR "DITHERING has to be 0 or 1, not ${DITHERING}")
endif()

# 1 scales the frame three times to 384x384 in the middle of the glass, 0 shows it 1:1
set(SCALESCREEN 1 CACHE STRING "1 to scale the frame to 384x384, 0 for 1:1")
# -1 = every skin, n = only skin n
set(FORCESKIN -1 CACHE STRING "-1 for the default skin, or the number of the only skin to build")
# 1 shows the debug header
set(FORCEDEBUG 0 CACHE STRING "1 to show the debug header")
# the glass's brightness, 1 to 100 percent
set(BACKLIGHT 80 CACHE STRING "brightness in percent, 1 to 100")
# 1 draws the L and R pads under the game, touched on the glass: the Kode Dot has no side buttons.
# Mazethingie has no use for L and R, so they are left out
set(KODEDOT_TOUCH_LR 0 CACHE STRING "1 for the L and R touch pads, 0 without them")
# 0, or every how many frames the console says what a frame cost to send (time and fills)
set(KODEDOT_TIMING 0 CACHE STRING "0, or every how many frames to log the cost of a frame")

# ---- kode-sdk's board settings, fetched rather than copied -----------------
#
# The way kode-sdk's own examples do it (examples/*/CMakeLists.txt there, which say more): the
# board's settings are kbsp's sdkconfig.board, which the component manager fetches. It fetches
# inside project(), after SDKCONFIG_DEFAULTS has been read, so a clean folder configures twice:
# a throwaway configure in a folder of its own only to fetch, then the real one with the file.
set(KBSP_BOARD "${CMAKE_CURRENT_LIST_DIR}/managed_components/kodediy__kbsp/sdkconfig.board")

if(NOT EXISTS "${KBSP_BOARD}" AND NOT KBSP_FETCH_PASS)
    message(STATUS "Fetching kode-sdk and the board settings (first build only)")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -G "${CMAKE_GENERATOR}"
                -S "${CMAKE_CURRENT_LIST_DIR}"
                -B "${CMAKE_BINARY_DIR}/kbsp_fetch"
                -DKBSP_FETCH_PASS=ON
                "-DSDKCONFIG=${CMAKE_BINARY_DIR}/kbsp_fetch/sdkconfig"
                "-DGAME_DIR=${GAME_DIR}"
        RESULT_VARIABLE KBSP_FETCH_RC)
    file(REMOVE_RECURSE "${CMAKE_BINARY_DIR}/kbsp_fetch")
    if(NOT EXISTS "${KBSP_BOARD}")
        message(FATAL_ERROR
            "kode-sdk could not be fetched (cmake ended with ${KBSP_FETCH_RC}). "
            "Read the first error above: usually the registry could not be reached, "
            "or the version in main/idf_component.yml does not exist.")
    endif()
endif()

if(EXISTS "${KBSP_BOARD}")
    set(SDKCONFIG_DEFAULTS "${KBSP_BOARD};${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
else()
    # the throwaway configure, which runs without the board settings
    set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
endif()

# the generated sdkconfig goes with the build, not next to this file: it is the board package's
# settings and this project's defaults put together, and is made again from them
if(NOT SDKCONFIG)
    set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(${GAME_NAME})

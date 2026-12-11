# Wii and GameCube builds of Mazethingie: the game's own sources with the PLATFORM_OGC platform
# (source/mazethingie_embedded/PlatformOGC.*), devkitPPC and libogc (toolchain.cmake, C:/devkitarm by
# default). OGC_CONSOLE picks the console, wii (the default) or gamecube.
#
# With MSYS2's cmake and ninja, from this folder:
#   cmake -S . -B build -G Ninja -DOGC_CONSOLE=wii
#   cmake --build build
# gives build/Mazethingie.dol and, for the Wii, the folder the Homebrew Channel lists it from:
# build/apps/Mazethingie with boot.dol, icon.png (made from metadata/boxart.png) and meta.xml. Copy the
# apps folder to the root of the SD card. A GameCube build's Mazethingie.dol runs from Swiss or
# Dolphin. The save is a file in apps/Mazethingie/ on the card.

cmake_minimum_required(VERSION 3.16)

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/toolchain.cmake")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

project(mazethingie_ogc C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

set(GAME_NAME Mazethingie)
# what the Homebrew Channel shows for the game, in meta.xml
set(APP_TITLE "Mazethingie")
set(APP_AUTHOR "Willems Davy")
set(APP_VERSION "1.1")
set(APP_SHORT "A maze generator and player")
set(APP_LONG "A maze generator and player. Hold the Wii Remote sideways or upright, or use a Classic or GameCube controller. HOME goes back to the Homebrew Channel.")

set(OGC_CONSOLE wii CACHE STRING "the console: wii or gamecube")
set_property(CACHE OGC_CONSOLE PROPERTY STRINGS wii gamecube)
if(OGC_CONSOLE STREQUAL "wii")
    set(OGC_LIBDIR "${DEVKITPRO}/libogc/lib/wii")
    set(MACHDEP -DGEKKO -DHW_RVL -mrvl -mcpu=750 -meabi -mhard-float)
    # the Wii Remote and the Bluetooth under it come after the libraries that use them
    set(OGC_LIBS fat asnd wiiuse bte ogc m)
elseif(OGC_CONSOLE STREQUAL "gamecube")
    set(OGC_LIBDIR "${DEVKITPRO}/libogc/lib/cube")
    set(MACHDEP -DGEKKO -DHW_DOL -mogc -mcpu=750 -meabi -mhard-float)
    set(OGC_LIBS fat asnd ogc m)
else()
    message(FATAL_ERROR "OGC_CONSOLE has to be wii or gamecube, not ${OGC_CONSOLE}")
endif()

if(NOT EXISTS "${DEVKITPRO}/libogc/include/gccore.h")
    message(FATAL_ERROR "libogc not found in ${DEVKITPRO}/libogc, pass -DDEVKITPRO=<folder>")
endif()

# the game's folder, next to this one unless a build copies this folder somewhere else
set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../source/mazethingie_embedded" CACHE PATH "the game's source folder")

# where drawing goes, see SCREENBUFFER in PlatformOGC.h: 1, 8 or 16, the screen is never drawn to
# straight
set(SCREENBUFFER 16 CACHE STRING "SCREENBUFFER setting: 1, 8 or 16")
set_property(CACHE SCREENBUFFER PROPERTY STRINGS 1 8 16)
if(NOT SCREENBUFFER MATCHES "^(1|8|16)$")
    message(FATAL_ERROR "SCREENBUFFER has to be 1, 8 or 16, not ${SCREENBUFFER}")
endif()
# 1 = the colours of an image are spread over the ones the buffer can hold, see DITHERING in
# defines.h
set(DITHERING 0 CACHE STRING "DITHERING setting: 0 or 1")
if(NOT DITHERING MATCHES "^(0|1)$")
    message(FATAL_ERROR "DITHERING has to be 0 or 1, not ${DITHERING}")
endif()

# 1 = scaled to the picture's height, 0 = 1:1 in the middle, see SCALESCREEN in PlatformOGC.h
set(SCALESCREEN 1 CACHE STRING "SCALESCREEN setting: 1 or 0")

# 1 = the debug header is always shown, 0 = the debug combination shows and hides it, see FORCEDEBUG
# in defines.h
set(FORCEDEBUG 0 CACHE STRING "FORCEDEBUG setting: 0 or 1")

# the game's files, not the ESPboy platform or its library (lib/ is not globbed)
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS "${GAME_DIR}/*.cpp")
list(FILTER GAME_SOURCES EXCLUDE REGEX "PlatformESPboy\\.cpp$")

add_executable(${GAME_NAME}.elf ${GAME_SOURCES})
target_compile_definitions(${GAME_NAME}.elf PRIVATE PLATFORM_OGC
    SCREENBUFFER=${SCREENBUFFER}
    DITHERING=${DITHERING} SCALESCREEN=${SCALESCREEN}
    FORCEDEBUG=${FORCEDEBUG})
target_include_directories(${GAME_NAME}.elf PRIVATE "${GAME_DIR}" "${DEVKITPRO}/libogc/include")
target_compile_options(${GAME_NAME}.elf PRIVATE ${MACHDEP} -O3 -ffunction-sections -fdata-sections
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
# -mrvl and -mogc bring the start up code and linker script of the console
target_link_options(${GAME_NAME}.elf PRIVATE ${MACHDEP} -Wl,--gc-sections
    "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${GAME_NAME}.map")
target_link_directories(${GAME_NAME}.elf PRIVATE "${OGC_LIBDIR}")
target_link_libraries(${GAME_NAME}.elf PRIVATE ${OGC_LIBS})

add_custom_command(TARGET ${GAME_NAME}.elf POST_BUILD
    COMMAND ${ELF2DOL} ${GAME_NAME}.elf ${GAME_NAME}.dol
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

if(OGC_CONSOLE STREQUAL "wii")
    # the folder the Homebrew Channel lists the game from
    string(TIMESTAMP APP_RELEASE_DATE "%Y%m%d000000" UTC)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/meta.xml.in" "${CMAKE_CURRENT_BINARY_DIR}/apps/${GAME_NAME}/meta.xml" @ONLY)
    add_custom_command(TARGET ${GAME_NAME}.elf POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy ${GAME_NAME}.dol apps/${GAME_NAME}/boot.dol
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/icon.png" apps/${GAME_NAME}/icon.png
        # the same folder as one file, unzipped into the root of the SD card
        COMMAND ${CMAKE_COMMAND} -E rm -f ${GAME_NAME}.zip
        COMMAND ${CMAKE_COMMAND} -E tar cf ${GAME_NAME}.zip --format=zip apps
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()

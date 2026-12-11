# Wii U build of Mazethingie: the game's own sources with the PLATFORM_WIIU platform
# (source/mazethingie_embedded/PlatformWiiU.*), devkitPPC, wut and SDL2 (toolchain.cmake, C:/devkitarm
# by default).
#
# With MSYS2's cmake and ninja, from this folder:
#   cmake -S . -B build -G Ninja
#   cmake --build build
# gives build/Mazethingie.wuhb, for Aroma (copy it into wiiu/apps/ on the SD card) or Cemu. Its icon and
# the splash screens of the television and the GamePad are icon.png, tv.png and drc.png, made from
# metadata/boxart.png. Its save is a file in wiiu/Mazethingie_v1.0/ on the SD card.

cmake_minimum_required(VERSION 3.16)

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/toolchain.cmake")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

project(mazethingie_wiiu C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

set(GAME_NAME Mazethingie)
# what Aroma's menu shows for the game
set(APP_TITLE "Mazethingie")
set(APP_SHORT_TITLE "Mazethingie")
set(APP_AUTHOR "Willems Davy")

set(WUT_ROOT "${DEVKITPRO}/wut")
set(WIIU_PORTLIBS "${DEVKITPRO}/portlibs/wiiu")
if(NOT EXISTS "${WUT_ROOT}/include/wut.h")
    message(FATAL_ERROR "wut not found in ${WUT_ROOT}, pass -DDEVKITPRO=<folder>")
endif()
if(NOT EXISTS "${WIIU_PORTLIBS}/include/SDL2/SDL.h")
    message(FATAL_ERROR "SDL2 for the Wii U not found in ${WIIU_PORTLIBS}, it is devkitPro's wiiu-sdl2")
endif()

# the game's folder, next to this one unless a build copies this folder somewhere else
set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../source/mazethingie_embedded" CACHE PATH "the game's source folder")

# where drawing goes, see SCREENBUFFER in PlatformWiiU.h: 1, 8 or 16, the screen is never drawn to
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

# 1 = scaled to the screen's height, 0 = 1:1 in the middle, see SCALESCREEN in PlatformWiiU.h
set(SCALESCREEN 1 CACHE STRING "SCALESCREEN setting: 1 or 0")

# 1 = the debug header is always shown, 0 = the debug combination shows and hides it, see FORCEDEBUG
# in defines.h
set(FORCEDEBUG 0 CACHE STRING "FORCEDEBUG setting: 0 or 1")

# the game's files, not the ESPboy platform or its library (lib/ is not globbed)
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS "${GAME_DIR}/*.cpp")
list(FILTER GAME_SOURCES EXCLUDE REGEX "PlatformESPboy\\.cpp$")

# the Wii U's Espresso
set(MACHDEP -DESPRESSO -mcpu=750 -meabi -mhard-float)

add_executable(${GAME_NAME}.elf ${GAME_SOURCES})
target_compile_definitions(${GAME_NAME}.elf PRIVATE PLATFORM_WIIU __WIIU__ __WUT__
    SCREENBUFFER=${SCREENBUFFER}
    DITHERING=${DITHERING} SCALESCREEN=${SCALESCREEN}
    FORCEDEBUG=${FORCEDEBUG})
target_include_directories(${GAME_NAME}.elf PRIVATE "${GAME_DIR}" "${WUT_ROOT}/include"
    "${WIIU_PORTLIBS}/include" "${WIIU_PORTLIBS}/include/SDL2")
target_compile_options(${GAME_NAME}.elf PRIVATE ${MACHDEP} -O3 -ffunction-sections -fdata-sections
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
# wut.specs: the start up code and linker script of a Wii U program. It finds the linker script
# through the DEVKITPRO environment variable, so a copy with the folder filled in is linked with
# instead and the build does not depend on the environment
file(READ "${WUT_ROOT}/share/wut.specs" WUT_SPECS)
string(REPLACE "%:getenv(DEVKITPRO /wut/share/wut.ld)" "${WUT_ROOT}/share/wut.ld" WUT_SPECS "${WUT_SPECS}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/wut.specs" "${WUT_SPECS}")
target_link_options(${GAME_NAME}.elf PRIVATE ${MACHDEP} "-specs=${CMAKE_CURRENT_BINARY_DIR}/wut.specs"
    "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${GAME_NAME}.map")
target_link_directories(${GAME_NAME}.elf PRIVATE "${WIIU_PORTLIBS}/lib" "${WUT_ROOT}/lib")
target_link_libraries(${GAME_NAME}.elf PRIVATE SDL2 m wut)

# the program the Wii U runs, and the bundle Aroma lists with its icon and splash screens
add_custom_command(TARGET ${GAME_NAME}.elf POST_BUILD
    COMMAND ${ELF2RPL} ${GAME_NAME}.elf ${GAME_NAME}.rpx
    COMMAND ${WUHBTOOL} ${GAME_NAME}.rpx ${GAME_NAME}.wuhb "--name=${APP_TITLE}"
            "--short-name=${APP_SHORT_TITLE}" "--author=${APP_AUTHOR}"
            "--icon=${CMAKE_CURRENT_SOURCE_DIR}/icon.png"
            "--tv-image=${CMAKE_CURRENT_SOURCE_DIR}/tv.png"
            "--drc-image=${CMAKE_CURRENT_SOURCE_DIR}/drc.png"
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

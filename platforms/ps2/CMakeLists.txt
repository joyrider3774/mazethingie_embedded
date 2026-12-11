# PlayStation 2 build of Mazethingie: the game's own sources with the PLATFORM_PS2 platform
# (source/mazethingie_embedded/PlatformPS2.*), ps2dev and its SDL2 (toolchain.cmake, C:/ps2_dev by
# default).
#
# With MSYS2's cmake and ninja, from this folder:
#   cmake -S . -B build -G Ninja
#   cmake --build build
# gives build/Mazethingie.elf and build/Mazethingie.zip: the folder OPL lists homebrew from,
# APPS/Mazethingie/ with the ELF and its title.cfg. The ELF also starts from uLaunchELF or FreeMcBoot,
# or in an emulator. Its save goes on the memory card in slot 1, in a folder named after the
# game's title ID with an icon made from metadata/boxart.png (icon.icn, see tools/ps2icn.py).

cmake_minimum_required(VERSION 3.16)

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/toolchain.cmake")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

project(mazethingie_ps2 C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

set(GAME_NAME Mazethingie)
# what OPL and the memory card browser show for the game
set(APP_TITLE "Mazethingie")
set(APP_VERSION "1.1")
# The memory card folder of the save, in step with the game's Vita title ID: unique among these
# games, and in the form a PlayStation title ID takes
set(APP_TITLEID "JOYR00009")

if(NOT EXISTS "${PS2SDK}/ee/include/kernel.h")
    message(FATAL_ERROR "ps2sdk not found in ${PS2SDK}, pass -DPS2DEV=<folder>")
endif()

# the game's folder, next to this one unless a build copies this folder somewhere else
set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../source/mazethingie_embedded" CACHE PATH "the game's source folder")

# where drawing goes, see SCREENBUFFER in PlatformPS2.h: 1, 8 or 16, the screen is never drawn to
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

# 1 = scaled to the picture's height, 0 = 1:1 in the middle, see SCALESCREEN in PlatformPS2.h
set(SCALESCREEN 1 CACHE STRING "SCALESCREEN setting: 1 or 0")

# 1 = the debug header is always shown, 0 = the debug combination shows and hides it, see FORCEDEBUG
# in defines.h
set(FORCEDEBUG 0 CACHE STRING "FORCEDEBUG setting: 0 or 1")

# the game's files, not the ESPboy platform or its library (lib/ is not globbed)
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS "${GAME_DIR}/*.cpp")
list(FILTER GAME_SOURCES EXCLUDE REGEX "PlatformESPboy\\.cpp$")

# the memory card icon as a C array
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/ps2_icon.c
    COMMAND ${BIN2C} "${CMAKE_CURRENT_SOURCE_DIR}/icon.icn" ${CMAKE_CURRENT_BINARY_DIR}/ps2_icon.c ps2_icon_icn
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icon.icn")

set(EE_FLAGS -D_EE -DPS2 -D__PS2__ -G0)

add_executable(${GAME_NAME}.elf ${GAME_SOURCES} ${CMAKE_CURRENT_BINARY_DIR}/ps2_icon.c)
target_compile_definitions(${GAME_NAME}.elf PRIVATE PLATFORM_PS2
    "PS2_TITLE_ID=\"${APP_TITLEID}\"" "PS2_TITLE=\"${APP_TITLE}\""
    SCREENBUFFER=${SCREENBUFFER}
    DITHERING=${DITHERING} SCALESCREEN=${SCALESCREEN}
    FORCEDEBUG=${FORCEDEBUG})
target_include_directories(${GAME_NAME}.elf PRIVATE "${GAME_DIR}" "${PS2SDK}/ee/include"
    "${PS2SDK}/common/include" "${PS2DEV}/gsKit/include" "${PS2SDK}/ports/include"
    "${PS2SDK}/ports/include/SDL2")
target_compile_options(${GAME_NAME}.elf PRIVATE ${EE_FLAGS} -O2 -ffunction-sections -fdata-sections
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
# the start up code and memory map of an Emotion Engine program. Some of ps2sdk's libraries are
# link time optimised, and with more than one job gcc hands their last step to whatever make
# is on the PATH, which on Windows need not be one that works: one job keeps it in gcc itself
target_link_options(${GAME_NAME}.elf PRIVATE -flto=1 -Wl,-zmax-page-size=128 "-T${PS2SDK}/ee/startup/linkfile"
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${GAME_NAME}.map")
target_link_directories(${GAME_NAME}.elf PRIVATE "${PS2SDK}/ports/lib" "${PS2DEV}/gsKit/lib" "${PS2SDK}/ee/lib")
# not SDL2main, see main in PlatformPS2.cpp
target_link_libraries(${GAME_NAME}.elf PRIVATE SDL2 m patches gskit dmakit ps2_drivers mc)

# what OPL needs to list it among its apps: the folder, the ELF and title.cfg
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/title.cfg" "title=${APP_TITLE}\nboot=${GAME_NAME}.ELF\ndescription=${APP_TITLE} ${APP_VERSION}\n")
add_custom_command(TARGET ${GAME_NAME}.elf POST_BUILD
    COMMAND ${CMAKE_STRIP} -s ${GAME_NAME}.elf -o ${GAME_NAME}_stripped.elf
    COMMAND ${CMAKE_COMMAND} -E rm -rf APPS ${GAME_NAME}.zip
    COMMAND ${CMAKE_COMMAND} -E make_directory APPS/${GAME_NAME}
    COMMAND ${CMAKE_COMMAND} -E copy ${GAME_NAME}_stripped.elf APPS/${GAME_NAME}/${GAME_NAME}.ELF
    COMMAND ${CMAKE_COMMAND} -E copy title.cfg APPS/${GAME_NAME}/title.cfg
    COMMAND ${CMAKE_COMMAND} -E tar cf ${GAME_NAME}.zip --format=zip APPS
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Nintendo Switch build of Mazethingie: the game's own sources with the PLATFORM_SWITCH platform
# (source/mazethingie_embedded/PlatformSwitch.*), devkitA64 and libnx (toolchain.cmake, C:/devkitarm by
# default).
#
# With MSYS2's cmake and ninja, from this folder:
#   cmake -S . -B build -G Ninja
#   cmake --build build
# gives build/Mazethingie.nro, for the Homebrew Menu (copy it into sdmc:/switch/) or an emulator. Its
# icon is icon.jpg, made from metadata/boxart.png, and its save is a file in sdmc:/switch/Mazethingie/.

cmake_minimum_required(VERSION 3.16)

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/toolchain.cmake")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

project(mazethingie_switch C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

set(GAME_NAME Mazethingie)
# what the Homebrew Menu shows for the game
set(APP_TITLE "Mazethingie")
set(APP_AUTHOR "Willems Davy")
set(APP_VERSION "1.1")
# The application ID, unique among these games and in step with their Vita title IDs (JOYR00009
# here): 05 keeps it out of Nintendo's own range, 4A4F5952 is JOYR, 009 is game 9, and an
# application's ID ends in 000
set(APP_TITLEID "054A4F5952009000")

if(NOT EXISTS "${DEVKITPRO}/libnx/include/switch.h")
    message(FATAL_ERROR "libnx not found in ${DEVKITPRO}/libnx, pass -DDEVKITPRO=<folder>")
endif()

# the game's folder, next to this one unless a build copies this folder somewhere else
set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../source/mazethingie_embedded" CACHE PATH "the game's source folder")

# where drawing goes, see SCREENBUFFER in PlatformSwitch.h: 1, 8 or 16, the screen is never drawn
# to straight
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

# 1 = scaled to 720x720, 0 = 1:1 in the middle, see SCALESCREEN in PlatformSwitch.h
set(SCALESCREEN 1 CACHE STRING "SCALESCREEN setting: 1 or 0")

# 1 = the debug header is always shown, 0 = the debug combination shows and hides it, see FORCEDEBUG
# in defines.h
set(FORCEDEBUG 0 CACHE STRING "FORCEDEBUG setting: 0 or 1")

# the game's files, not the ESPboy platform or its library (lib/ is not globbed)
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS "${GAME_DIR}/*.cpp")
list(FILTER GAME_SOURCES EXCLUDE REGEX "PlatformESPboy\\.cpp$")

# the Cortex-A57 of the Switch
set(ARCH_FLAGS -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE)

add_executable(${GAME_NAME}.elf ${GAME_SOURCES})
target_compile_definitions(${GAME_NAME}.elf PRIVATE PLATFORM_SWITCH __SWITCH__
    SCREENBUFFER=${SCREENBUFFER}
    DITHERING=${DITHERING} SCALESCREEN=${SCALESCREEN}
    FORCEDEBUG=${FORCEDEBUG})
target_include_directories(${GAME_NAME}.elf PRIVATE "${GAME_DIR}" "${DEVKITPRO}/libnx/include")
target_compile_options(${GAME_NAME}.elf PRIVATE ${ARCH_FLAGS} -O3 -ffunction-sections -fdata-sections
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
# switch.specs: the start up code and linker script of a Homebrew Menu program. It finds the linker
# script through the DEVKITPRO environment variable, so a copy with the folder filled in is linked
# with instead and the build does not depend on the environment
file(READ "${DEVKITPRO}/libnx/switch.specs" SWITCH_SPECS)
string(REPLACE "%:getenv(DEVKITPRO /libnx/switch.ld)" "${DEVKITPRO}/libnx/switch.ld" SWITCH_SPECS "${SWITCH_SPECS}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/switch.specs" "${SWITCH_SPECS}")
target_link_options(${GAME_NAME}.elf PRIVATE ${ARCH_FLAGS} "-specs=${CMAKE_CURRENT_BINARY_DIR}/switch.specs"
    -Wl,--gc-sections "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${GAME_NAME}.map")
target_link_directories(${GAME_NAME}.elf PRIVATE "${DEVKITPRO}/libnx/lib")
target_link_libraries(${GAME_NAME}.elf PRIVATE nx m)

# the game's details and icon, and the program the Homebrew Menu runs
add_custom_command(TARGET ${GAME_NAME}.elf POST_BUILD
    COMMAND ${NACPTOOL} --create "${APP_TITLE}" "${APP_AUTHOR}" "${APP_VERSION}" ${GAME_NAME}.nacp
            --titleid=${APP_TITLEID}
    COMMAND ${ELF2NRO} ${GAME_NAME}.elf ${GAME_NAME}.nro "--icon=${CMAKE_CURRENT_SOURCE_DIR}/icon.jpg"
            --nacp=${GAME_NAME}.nacp
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

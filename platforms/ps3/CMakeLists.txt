# PlayStation 3 build of Mazethingie: the game's own sources with the PLATFORM_PS3 platform
# (source/mazethingie_embedded/PlatformPS3.*), ps3dev and PSL1GHT (toolchain.cmake). ps3dev only runs
# on Linux and macOS: on Windows build it from WSL.
#
# From this folder:
#   cmake -S . -B build -DPS3DEV=/path/to/ps3dev
#   cmake --build build
# gives build/Mazethingie.pkg, to install from the XMB's Package Manager on a console with custom
# firmware or HEN, or in RPCS3. Its title ID, which is also the folder it is installed in, follows
# the game's Vita title ID; its icon (ICON0.PNG) and background (PIC1.PNG) are made from
# metadata/boxart.png, and PARAM.SFO from sfo.xml.in. Its save is a file in that folder's USRDIR.

cmake_minimum_required(VERSION 3.21)

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/toolchain.cmake")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

project(mazethingie_ps3 C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

set(GAME_NAME Mazethingie)
# what the XMB shows for the game
set(APP_TITLE "Mazethingie")
set(APP_VERSION "1.1")
# The title ID, unique among these games and the same as their Vita title IDs: four letters and
# five digits, the form the PlayStation 3 wants. The content ID around it is the usual one of
# homebrew
set(APP_TITLEID "JOYR00009")
set(APP_CONTENTID "UP0001-${APP_TITLEID}_00-0000000000000000")
# PARAM.SFO's versions are written 01.00
string(REPLACE "." ";" APP_VERSION_PARTS "${APP_VERSION}")
list(GET APP_VERSION_PARTS 0 APP_VERSION_MAJOR)
list(GET APP_VERSION_PARTS 1 APP_VERSION_MINOR)
math(EXPR APP_VERSION_MINOR "${APP_VERSION_MINOR} * 10" OUTPUT_FORMAT DECIMAL)
if(APP_VERSION_MINOR LESS 10)
    set(APP_VERSION_MINOR "0${APP_VERSION_MINOR}")
endif()
if(APP_VERSION_MAJOR LESS 10)
    set(APP_VERSION_MAJOR "0${APP_VERSION_MAJOR}")
endif()
set(APP_SFO_VERSION "${APP_VERSION_MAJOR}.${APP_VERSION_MINOR}")

if(NOT EXISTS "${PSL1GHT}/ppu/include/rsx/rsx.h")
    message(FATAL_ERROR "PSL1GHT not found in ${PSL1GHT}, pass -DPS3DEV=<folder>")
endif()

# the game's folder, next to this one unless a build copies this folder somewhere else
set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../source/mazethingie_embedded" CACHE PATH "the game's source folder")

# where drawing goes, see SCREENBUFFER in PlatformPS3.h: 1, 8 or 16, the screen is never drawn to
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

# 1 = scaled to the screen's height, 0 = 1:1 in the middle, see SCALESCREEN in PlatformPS3.h
set(SCALESCREEN 1 CACHE STRING "SCALESCREEN setting: 1 or 0")

# 1 = the debug header is always shown, 0 = the debug combination shows and hides it, see FORCEDEBUG
# in defines.h
set(FORCEDEBUG 0 CACHE STRING "FORCEDEBUG setting: 0 or 1")

# the game's files, not the ESPboy platform or its library (lib/ is not globbed)
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS "${GAME_DIR}/*.cpp")
list(FILTER GAME_SOURCES EXCLUDE REGEX "PlatformESPboy\\.cpp$")

# the Cell's PowerPC core
set(MACHDEP -mhard-float -fmodulo-sched -ffunction-sections -fdata-sections -mcpu=cell)

add_executable(${GAME_NAME}.elf ${GAME_SOURCES})
target_compile_definitions(${GAME_NAME}.elf PRIVATE PLATFORM_PS3 "PS3_TITLE_ID=\"${APP_TITLEID}\""
    _GLIBCXX11_USE_C99_STDIO
    SCREENBUFFER=${SCREENBUFFER}
    DITHERING=${DITHERING} SCALESCREEN=${SCALESCREEN}
    FORCEDEBUG=${FORCEDEBUG})
target_include_directories(${GAME_NAME}.elf PRIVATE "${GAME_DIR}" "${PSL1GHT}/ppu/include"
    "${PSL1GHT}/ppu/include/simdmath")
target_compile_options(${GAME_NAME}.elf PRIVATE ${MACHDEP} -O2
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
target_link_options(${GAME_NAME}.elf PRIVATE ${MACHDEP} -Wl,--gc-sections
    "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${GAME_NAME}.map")
target_link_directories(${GAME_NAME}.elf PRIVATE "${PSL1GHT}/ppu/lib" "${PS3DEV}/portlibs/ppu/lib")
target_link_libraries(${GAME_NAME}.elf PRIVATE gcm_sys rsx sysutil io audio rt lv2 m)
# the compiler's link specs find PSL1GHT's start up code through the PSL1GHT environment variable,
# which the link is given here so the build does not depend on the shell it runs in
set_property(TARGET ${GAME_NAME}.elf PROPERTY CXX_LINKER_LAUNCHER ${CMAKE_COMMAND} -E env "PSL1GHT=${PSL1GHT}")

# the package: the program signed the way homebrew is (EBOOT.BIN), its details (PARAM.SFO) and its
# pictures, in the folder the console installs it to
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/sfo.xml.in" "${CMAKE_CURRENT_BINARY_DIR}/sfo.xml" @ONLY)
set(PS3BIN "${PS3DEV}/bin")
add_custom_command(TARGET ${GAME_NAME}.elf POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf pkg ${GAME_NAME}.pkg ${GAME_NAME}.gnpdrm.pkg
    COMMAND ${CMAKE_COMMAND} -E make_directory pkg/USRDIR
    COMMAND ${CMAKE_STRIP} ${GAME_NAME}.elf -o ${GAME_NAME}_stripped.elf
    COMMAND "${PS3BIN}/sprxlinker" ${GAME_NAME}_stripped.elf
    COMMAND "${PS3BIN}/make_self_npdrm" ${GAME_NAME}_stripped.elf pkg/USRDIR/EBOOT.BIN ${APP_CONTENTID}
    COMMAND "${PS3BIN}/sfo" -f sfo.xml pkg/PARAM.SFO
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/ICON0.PNG" pkg/ICON0.PNG
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/PIC1.PNG" pkg/PIC1.PNG
    COMMAND "${PS3BIN}/pkg" --contentid ${APP_CONTENTID} pkg/ ${GAME_NAME}.pkg
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

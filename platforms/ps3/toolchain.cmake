# ps3dev and PSL1GHT for the PlayStation 3's PowerPC core. PS3DEV is the folder holding ppu, bin and
# psl1ght (/usr/local/ps3dev by default, or the PS3DEV environment variable). ps3dev has no Windows
# build, so on Windows this runs in WSL, see tools/build_releases.py.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR powerpc64)

if(DEFINED ENV{PS3DEV} AND NOT PS3DEV)
    set(PS3DEV "$ENV{PS3DEV}")
endif()
if(NOT PS3DEV)
    set(PS3DEV "/usr/local/ps3dev")
endif()
set(PS3DEV "${PS3DEV}" CACHE PATH "folder with ppu, bin and psl1ght")
set(PSL1GHT "${PS3DEV}/psl1ght")

set(CMAKE_C_COMPILER "${PS3DEV}/ppu/bin/ppu-gcc")
set(CMAKE_CXX_COMPILER "${PS3DEV}/ppu/bin/ppu-g++")
set(CMAKE_ASM_COMPILER "${PS3DEV}/ppu/bin/ppu-gcc")
set(CMAKE_STRIP "${PS3DEV}/ppu/bin/ppu-strip" CACHE FILEPATH "strip")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

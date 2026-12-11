# devkitPPC for the Wii U. DEVKITPRO is the folder holding devkitPPC, wut, portlibs/wiiu (SDL2) and tools
# (C:/devkitarm by default, or the DEVKITPRO environment variable).

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR powerpc)

if(DEFINED ENV{DEVKITPRO} AND NOT DEVKITPRO)
    file(TO_CMAKE_PATH "$ENV{DEVKITPRO}" DEVKITPRO)
endif()
if(NOT DEVKITPRO)
    set(DEVKITPRO "C:/devkitarm")
endif()
set(DEVKITPRO "${DEVKITPRO}" CACHE PATH "folder with devkitPPC, wut, SDL2 and tools")

if(CMAKE_HOST_WIN32)
    set(EXE_SUFFIX ".exe")
else()
    set(EXE_SUFFIX "")
endif()

set(CMAKE_C_COMPILER "${DEVKITPRO}/devkitPPC/bin/powerpc-eabi-gcc${EXE_SUFFIX}")
set(CMAKE_CXX_COMPILER "${DEVKITPRO}/devkitPPC/bin/powerpc-eabi-g++${EXE_SUFFIX}")
set(CMAKE_ASM_COMPILER "${DEVKITPRO}/devkitPPC/bin/powerpc-eabi-gcc${EXE_SUFFIX}")
# turn the program into the .rpx the Wii U runs, and that into the .wuhb Aroma lists with its icon
set(ELF2RPL "${DEVKITPRO}/tools/bin/elf2rpl${EXE_SUFFIX}" CACHE FILEPATH "elf2rpl")
set(WUHBTOOL "${DEVKITPRO}/tools/bin/wuhbtool${EXE_SUFFIX}" CACHE FILEPATH "wuhbtool")

# the compiler check links a static library, a Wii U program needs wut.specs to link
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

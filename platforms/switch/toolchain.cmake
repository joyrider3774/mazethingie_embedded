# devkitA64 for the Nintendo Switch. DEVKITPRO is the folder holding devkitA64, libnx and tools
# (C:/devkitarm by default, or the DEVKITPRO environment variable).

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(DEFINED ENV{DEVKITPRO} AND NOT DEVKITPRO)
    file(TO_CMAKE_PATH "$ENV{DEVKITPRO}" DEVKITPRO)
endif()
if(NOT DEVKITPRO)
    set(DEVKITPRO "C:/devkitarm")
endif()
set(DEVKITPRO "${DEVKITPRO}" CACHE PATH "folder with devkitA64, libnx and tools")

if(CMAKE_HOST_WIN32)
    set(EXE_SUFFIX ".exe")
else()
    set(EXE_SUFFIX "")
endif()

set(CMAKE_C_COMPILER "${DEVKITPRO}/devkitA64/bin/aarch64-none-elf-gcc${EXE_SUFFIX}")
set(CMAKE_CXX_COMPILER "${DEVKITPRO}/devkitA64/bin/aarch64-none-elf-g++${EXE_SUFFIX}")
set(CMAKE_ASM_COMPILER "${DEVKITPRO}/devkitA64/bin/aarch64-none-elf-gcc${EXE_SUFFIX}")
# the game's details and the program the Homebrew Menu runs
set(NACPTOOL "${DEVKITPRO}/tools/bin/nacptool${EXE_SUFFIX}" CACHE FILEPATH "nacptool")
set(ELF2NRO "${DEVKITPRO}/tools/bin/elf2nro${EXE_SUFFIX}" CACHE FILEPATH "elf2nro")

# the compiler check links a static library, a Switch program needs switch.specs to link
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# ps2dev for the PlayStation 2's Emotion Engine. PS2DEV is the folder holding ee, ps2sdk and gsKit
# (C:/ps2_dev by default, or the PS2DEV environment variable).

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR mips)

if(DEFINED ENV{PS2DEV} AND NOT PS2DEV)
    file(TO_CMAKE_PATH "$ENV{PS2DEV}" PS2DEV)
endif()
if(NOT PS2DEV)
    set(PS2DEV "C:/ps2_dev")
endif()
set(PS2DEV "${PS2DEV}" CACHE PATH "folder with ee, ps2sdk and gsKit")
set(PS2SDK "${PS2DEV}/ps2sdk")

if(CMAKE_HOST_WIN32)
    set(EXE_SUFFIX ".exe")
else()
    set(EXE_SUFFIX "")
endif()

set(CMAKE_C_COMPILER "${PS2DEV}/ee/bin/mips64r5900el-ps2-elf-gcc${EXE_SUFFIX}")
set(CMAKE_CXX_COMPILER "${PS2DEV}/ee/bin/mips64r5900el-ps2-elf-g++${EXE_SUFFIX}")
set(CMAKE_ASM_COMPILER "${PS2DEV}/ee/bin/mips64r5900el-ps2-elf-gcc${EXE_SUFFIX}")
set(CMAKE_STRIP "${PS2DEV}/ee/bin/mips64r5900el-ps2-elf-strip${EXE_SUFFIX}" CACHE FILEPATH "strip")
# turns the memory card icon into a C array that is linked in
set(BIN2C "${PS2SDK}/bin/bin2c${EXE_SUFFIX}" CACHE FILEPATH "bin2c")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

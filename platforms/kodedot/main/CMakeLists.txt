# The game itself as the project's "main" component. The sources are the game's own folder,
# the same set every other platform builds, minus the platform sources of other devices:
# each of those is behind its own #ifdef, but they include headers this device does not have.

file(GLOB GAME_SOURCES "${GAME_DIR}/*.cpp")
# the screen's Active Object is C, QP/C's headers are written for a C compiler
list(APPEND GAME_SOURCES "${GAME_DIR}/PlatformKodeDotScreen.c")
# every platform's source compiles to nothing unless its own PLATFORM_ define is set, but the
# ones that include a library this build has no headers for cannot be handed to the compiler
list(FILTER GAME_SOURCES EXCLUDE REGEX "Platform(ESPboy|Gamebuino|PyBadge|PicoSystem|Explorer|Tufty|Thumby|SDL|Web|DOS|Playdate|Libretro|GBA|NDS|3DS|PSX|N64|PSP|Vita|Aka|CHGame)\.cpp$")

# kode is kode-sdk's kode.h, kscreen LVGL on the glass from the game's own Active Object, which
# brings kodeOS's UI kit and LVGL with it: see main/idf_component.yml
idf_component_register(
    SRCS ${GAME_SOURCES}
    INCLUDE_DIRS "${GAME_DIR}"
    REQUIRES kode kscreen esp_timer
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    PLATFORM_KODEDOT
    "KODEDOT_APP_NAME=\"${GAME_NAME}\""
    "KODEDOT_APP_CATEGORIES=\"${GAME_CATEGORIES}\""
    SCREENBUFFER=${SCREENBUFFER}
    DITHERING=${DITHERING}
    SCALESCREEN=${SCALESCREEN}
    FORCESKIN=${FORCESKIN}
    FORCEDEBUG=${FORCEDEBUG}
    BACKLIGHT=${BACKLIGHT}
    KODEDOT_TOUCH_LR=${KODEDOT_TOUCH_LR}
    KODEDOT_TIMING=${KODEDOT_TIMING})

# the game is not written to ESP-IDF's warning settings, and it is not this port's place to
# change the game's own sources over them
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wno-error=all -Wno-error=extra -Wno-unused-variable -Wno-unused-function
    -Wno-missing-field-initializers -Wno-narrowing -Wno-sign-compare -Wno-char-subscripts
    -Wno-error=format-truncation)

#ifndef PLATFORM_KODEDOT_SCREEN_H
#define PLATFORM_KODEDOT_SCREEN_H

//The Kode Dot's screen, for PlatformKodeDot.cpp: kode-sdk's kscreen (LVGL on the glass) driven by
//an Active Object of its own, in PlatformKodeDotScreen.c. The game's frame is a 128x128 RGB565
//picture in PSRAM, which the P4's pixel accelerator scales onto the glass in one pass, so a frame
//costs the same whatever changed in it.
//
//C, not C++: an Active Object is QP/C's, and its headers are written for a C compiler.

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

//The glass, and where the game's screen sits on it: the frame scaled three times to 384x384 in
//the middle, or shown 1:1 in the middle when scale is 1
#define KODEDOT_GLASS_W 410
#define KODEDOT_GLASS_H 502

//The L and R pads in the bar under the game's screen, in glass pixels, each PAD_W x PAD_H and
//PAD_MARGIN in from its side. The renderer draws them and says when a finger is on one
#define KODEDOT_PAD_W 120
#define KODEDOT_PAD_H 40
#define KODEDOT_PAD_MARGIN 20

//Starts the renderer for a game screen of w x h pixels shown scale times its size (1 or 3), with
//the L and R pads when pads is true, at brightness percent. Call once, after kode_init()
void KodeDotScreen_Start(uint16_t w, uint16_t h, uint8_t scale, bool pads, uint8_t brightness);

//The game's screen: w x h RGB565 pixels, rows one after another, in the chip's own byte order.
//NULL until the panel is up. Drawing into it shows at the next KodeDotScreen_Present
uint16_t* KodeDotScreen_Pixels(void);

//Waits until the renderer is done with the last frame, at most timeoutMs: true when the pixels
//can be written. False while the panel is not up, or when the renderer did not finish in time
bool KodeDotScreen_Begin(uint32_t timeoutMs);

//Hands the frame written since KodeDotScreen_Begin to the renderer, which scales it onto the glass
void KodeDotScreen_Present(void);

//Which pad a finger is on: 0 none, 1 L, 2 R
uint8_t KodeDotScreen_Pad(void);

#ifdef __cplusplus
}
#endif

#endif

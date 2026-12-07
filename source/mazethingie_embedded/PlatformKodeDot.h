#ifndef PLATFORM_KODEDOT_H
#define PLATFORM_KODEDOT_H

//The Kode Dot part of Platform.h, included by it. See "The device" in Platform.h for what this
//supplies, the functions are in PlatformKodeDot.cpp.
//
//The Kode Dot is an ESP32-P4 at 400 MHz with 32 MB of PSRAM, 32 MB of flash and a 410x502 AMOLED.
//It runs kodeOS, and the game is one of its apps: a kode-sdk app (github.com/kodediy/kode-sdk),
//built with ESP-IDF 6.1 from platforms/kodedot and installed into kodeOS like any app of
//apps.kode.diy. The screen is kode-sdk's kscreen, LVGL on the glass driven by an Active Object of
//the game's own (PlatformKodeDotScreen.c); everything else goes through kode-sdk's kode.h:
//kode_button_read_all for the buttons, the audio stream for the sound and kodeOS's files for the
//save. Nothing here touches the panel or a register, kodeOS owns them.
//
//The game's 128x128 frame is a picture the P4's pixel accelerator scales three times to 384x384 in
//the middle of the glass, a game pixel 3x3 display pixels. SCALESCREEN 0 shows it 1:1 instead.

#include <stdint.h>
#include <stddef.h>
#include <string.h>

//the display class offers LovyanGFX's calls, so the game takes its LovyanGFX drawing paths
#define LOVYANGFX 1

//Where drawing goes, the modes are described in PlatformESPboy.h. Only a buffered frame can be
//scaled, and there is PSRAM to spare: a 16 bpp buffer of the game's size is 32 KB. A frame
//drawn straight to the display can show half drawn, a buffered one never does. A build can
//still set it itself
#ifndef SCREENBUFFER
#define SCREENBUFFER 16
#endif
#if (SCREENBUFFER != 0) && (SCREENBUFFER != 1) && (SCREENBUFFER != 8) && (SCREENBUFFER != 16)
#error "the Kode Dot has the RAM for SCREENBUFFER 0, 1, 8 or 16"
#endif

//1 has the frame scaled three times to 384x384 in the middle of the glass, 0 shows it 1:1 in the
//middle. Only a frame from a screen buffer can be scaled, drawn straight to the display
//(SCREENBUFFER 0) the game is always shown 1:1. A build can still set it itself
#ifndef SCALESCREEN
#define SCALESCREEN 1
#endif

//the glass's brightness in percent, 1 to 100. A build can still set it itself
#ifndef BACKLIGHT
#define BACKLIGHT 80
#endif

//image set to build with, 1 or 2, see IMAGESET in Defines.h. A build can still set it itself
#ifndef IMAGESET
#define IMAGESET 2
#endif

//-1 = the default skin, or the black & white one with a 1 bpp buffer, n = only skin n is
//built in and used, see FORCESKIN in defines.h. A build can still set it itself
#ifndef FORCESKIN
#define FORCESKIN -1
#endif

//What the game draws with, shared by the display and the screen buffer: rectangles and the
//text of the GLCD font, with the arguments LovyanGFX takes
class PlatformKodeDotGFX
{
public:
	virtual ~PlatformKodeDotGFX() {}

	//RGB565 from 8 bit channels, as every other device makes it, and what the screen's picture
	//holds
	static uint16_t color565(uint8_t r, uint8_t g, uint8_t b)
	{
		return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
	}

	virtual void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) = 0;
	void drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);

	//a background the same as the text colour is not painted, as in LovyanGFX
	void setTextColor(uint16_t fg, uint16_t bg) { textColor = fg; textBackground = bg; }
	void setTextSize(uint8_t size) { textSize = size ? size : 1; }
	virtual size_t drawChar(uint16_t c, int32_t x, int32_t y);

	//a transaction around a group of drawing calls, the picture is memory and needs none
	virtual void startWrite(void) {}
	virtual void endWrite(void) {}

protected:
	uint16_t textColor = 0xFFFF;
	uint16_t textBackground = 0x0000;
	uint8_t textSize = 1;
};

//the display itself: the screen's picture of the game, WINDOW_WIDTH x WINDOW_HEIGHT, which the
//renderer shows in the middle of the 410x502 glass
class PlatformKodeDotDisplay : public PlatformKodeDotGFX
{
public:
	void init(void);

	//the area the pixels written next fill, left to right and top to bottom
	void setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h);
	//swap true: the values are plain RGB565. False: they are already byte swapped
	void writePixels(const uint16_t* data, int32_t length, bool swap = true);
	//length pixels of one RGB565 colour
	void writeColor(uint16_t color, uint32_t length);
	//bytes as they are, two per pixel, high byte first
	void writeBytes(const uint8_t* data, uint32_t length);
	void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) override;

private:
	//where the pixels written next go, and how far along that run is
	int32_t windowX = 0, windowY = 0, windowW = 0, windowH = 0;
	int32_t windowPos = 0;
	void putNext(uint16_t color);
};

//An off screen buffer of the game's size, laid out the way LovyanGFX's sprites keep them:
//16 bpp byte swapped, RGB332, or 1 bpp packed most significant bit first
class PlatformKodeDotBuffer : public PlatformKodeDotGFX
{
public:
	void setColorDepth(uint8_t bits) { depth = bits; }
	bool createSprite(int32_t w, int32_t h);
	void* getBuffer(void) { return pixels; }
	void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) override;

private:
	uint8_t* pixels = nullptr;
	uint8_t depth = 16;
};

typedef PlatformKodeDotDisplay PlatformDisplay;
typedef PlatformKodeDotBuffer PlatformBuffer;
#define SCREENBUFFER_PIXELS() screenBuffer.getBuffer()

//flash is memory mapped on the ESP32-P4, const data can be read through a pointer of its own
//type. The images are little endian RGB565 like the chip itself
#define PLATFORM_PROGMEM
#define PLATFORM_READ_BYTE(addr) (*(const uint8_t*)(addr))

static inline uint16_t PlatformKodeDot_ReadWord(const void* addr)
{
	uint16_t value;
	memcpy(&value, addr, sizeof(value));
	return value;
}
#define PLATFORM_READ_WORD(addr) PlatformKodeDot_ReadWord(addr)
#define PLATFORM_READ_BYTES(dst, addr, len) memcpy((dst), (addr), (len))

#endif

#ifndef PLATFORM_PS3_H
#define PLATFORM_PS3_H

//The PlayStation 3 part of Platform.h, included by it. See "The device" in Platform.h for what this
//supplies, the functions are in PlatformPS3.cpp.
//
//The PlayStation 3 runs the game as a homebrew package (.pkg, installed to the XMB's Game column) on
//its Cell's PowerPC core at 3.2 GHz with 256 MB of memory, and shows it on the television at the
//resolution the console is set to (720p, 1080p, ...). It is built with ps3dev and PSL1GHT, see
//ps3/CMakeLists.txt. The display class is a small one of its own below, as on the 3DS: it offers the
//LovyanGFX calls the game makes, the same way LovyanGFX takes them, so the game's LOVYANGFX drawing
//paths work unchanged.
//
//The game is drawn into a screen buffer and that buffer is written to the screen when the frame is
//done, scaled to the screen's height in its middle, or 1:1 with SCALESCREEN 0.

#include <stdint.h>
#include <stddef.h>
#include <string.h>

//the display class offers LovyanGFX's calls, so the game takes its LovyanGFX drawing paths
#define LOVYANGFX 1

//Where drawing goes, the modes are described in PlatformESPboy.h. 16 is the default here: the
//PlayStation 3 has memory to spare and the frame is shown as a whole anyway. A build can still set it
//itself
#ifndef SCREENBUFFER
#define SCREENBUFFER 16
#endif
#if (SCREENBUFFER != 1) && (SCREENBUFFER != 8) && (SCREENBUFFER != 16)
#error "SCREENBUFFER has to be 1, 8 or 16 on the PlayStation 3, the game is never drawn straight to the screen"
#endif

//1 = the frame is scaled to the screen's height in its middle. 0 = it is shown 1:1 in
//the middle. A build can still set it itself
#ifndef SCALESCREEN
#define SCALESCREEN 1
#endif

//how loud tones play, 0 (silent) to 100. A build can still set it itself
#ifndef SOUNDVOLUME
#define SOUNDVOLUME 60
#endif

//What the game draws with, shared by the display and the screen buffer: rectangles and the text of
//the GLCD font, with the arguments LovyanGFX takes
class PlatformPS3GFX
{
public:
	virtual ~PlatformPS3GFX() {}

	//RGB565 from 8 bit channels
	static uint16_t color565(uint8_t r, uint8_t g, uint8_t b)
	{
		return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
	}

	virtual void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) = 0;
	void drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);

	//a background the same as the text colour is not painted, as in LovyanGFX
	void setTextColor(uint16_t fg, uint16_t bg) { textColor = fg; textBackground = bg; }
	void setTextSize(uint8_t size) { textSize = size ? size : 1; }
	//draws character c of the GLCD font at x,y and returns how far the text moves on
	size_t drawChar(uint16_t c, int32_t x, int32_t y);

	//a transaction around a group of drawing calls, nothing to do on the PlayStation 3
	void startWrite(void) {}
	void endWrite(void) {}

protected:
	uint16_t textColor = 0xFFFF;
	uint16_t textBackground = 0x0000;
	uint8_t textSize = 1;
};

//The screen itself. Everything is drawn into the buffer, so the game only uses this for color565,
//but the unbuffered drawing paths of the game still ask for these calls
class PlatformPS3Display : public PlatformPS3GFX
{
public:
	void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) override;
	//the area the pixels written next fill, left to right and top to bottom
	void setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h);
	//swap true: the values are plain RGB565. False: they are byte swapped
	void writePixels(const uint16_t* data, int32_t length, bool swap = true);
	//length pixels of one RGB565 colour
	void writeColor(uint16_t color, uint32_t length);
};

//An off screen buffer of the game's size, 1, 8 or 16 bits per pixel, laid out the way LovyanGFX's
//sprites keep them: byte swapped RGB565, RGB332, or 1 bpp packed most significant bit first
class PlatformPS3Buffer : public PlatformPS3GFX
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

typedef PlatformPS3Display PlatformDisplay;
typedef PlatformPS3Buffer PlatformBuffer;
#define SCREENBUFFER_PIXELS() screenBuffer.getBuffer()

//data in flash is part of the program, which the loader reads into memory
#define PLATFORM_PROGMEM
#define PLATFORM_READ_BYTE(addr) (*(const uint8_t*)(addr))

//A 16 bit value the compiler put in flash, like the values of a tune: it lies there the way this
//machine reads it, which is big endian. memcpy keeps a read of an address a 16 bit load can not
//take well defined
static inline uint16_t PlatformPS3_ReadWord(const void* addr)
{
	uint16_t value;
	memcpy(&value, addr, sizeof(value));
	return value;
}

//A pixel of an image, which is a byte array holding little endian RGB565 whatever the machine
//reading it is, so its two bytes are put together by hand, as on the Nintendo 64
static inline uint16_t PlatformPS3_ReadPixel(const void* addr)
{
	const uint8_t* p = (const uint8_t*)addr;
	return (uint16_t)(p[0] | (p[1] << 8));
}

//Everything copied out of flash this way is pixels: whole rows of images, which the game reads
//back as 16 bit values. The two bytes of every pixel change places on the way, so what lands in
//memory is RGB565 the way this machine reads it
static inline void PlatformPS3_ReadBytes(void* dst, const void* src, size_t length)
{
	uint8_t* d = (uint8_t*)dst;
	const uint8_t* s = (const uint8_t*)src;
	for (size_t pixels = length >> 1; pixels; pixels--, d += 2, s += 2)
	{
		d[0] = s[1];
		d[1] = s[0];
	}
	//pixel data is never an odd number of bytes, this is here so nothing is lost if it ever is
	if (length & 1)
		*d = *s;
}

#define PLATFORM_READ_WORD(addr) PlatformPS3_ReadWord(addr)
#define PLATFORM_READ_PIXEL(addr) PlatformPS3_ReadPixel(addr)
#define PLATFORM_READ_BYTES(dst, addr, len) PlatformPS3_ReadBytes((dst), (addr), (len))

#endif

//Platform.h for the Nintendo Switch, built with devkitA64 and libnx (see switch/CMakeLists.txt):
//  display  the whole screen, 1280x720 of RGB565 pixels. The game's 128x128 screen buffer is
//           written into it scaled to 720x720 in the middle, the rest stays black
//  buttons  d-pad or left stick, A, B, L/ZL and R/ZR of any controller. + goes back to the
//           Homebrew Menu
//  sound    a square wave, made on a thread of its own and played through audout at 48 kHz
//  saves    a file on the SD card, in sdmc:/switch/<game>/
//  time     the CPU's system tick, microseconds
//
//main() here starts the game and runs Game_Loop once every frame, the game holds its frames to its
//own frame rate itself.

#include "Platform.h"
//every platform's source sits in the sketch folder, only the one being built compiles
#ifdef PLATFORM_SWITCH

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <sys/stat.h>
#include <switch.h>
#include "PlatformGamebuinoFont.h"

//the screen the game is shown on
#define SCREEN_SWITCH_WIDTH 1280
#define SCREEN_SWITCH_HEIGHT 720

static PlatformSwitchDisplay display;
PlatformDisplay& platformDisplay = display;

//the whole frame is drawn in here and written to the screen when the frame is done
PlatformBuffer screenBuffer;

#if SCREENBUFFER == 1
//the two colours a 1 bpp frame is shown in
static uint16_t bufferSetColor = 0xFFFF, bufferClearColor = 0x0000;
#endif
#if SCREENBUFFER == 8
//every RGB332 value as an RGB565 pixel
static uint16_t bufferPalette[256];
#endif

//the screen and its two buffers, written in plain rows and turned into the GPU's layout by libnx
static Framebuffer framebuffer;
static bool framebufferReady = false;
//the game pixel every screen row and column of the frame comes from, worked out once
static uint16_t frameColumn[SCREEN_SWITCH_HEIGHT], frameRow[SCREEN_SWITCH_HEIGHT];
//where the frame sits on the screen and how big it is
static int frameX = 0, frameY = 0, frameSize = WINDOW_WIDTH;

//the controllers the game listens to
static PadState pad;

//set by Platform_Exit, ends the loop in main
static bool exitRequested = false;

static void SoundInit(void);
static void SoundExit(void);
static void StorageFlush(void);

// ===========================================================================
// Program start
// ===========================================================================

int main(void)
{
	Game_Setup();
	while (appletMainLoop() && !exitRequested)
	{
		Game_Loop();
		//a save that was written this frame reaches the card here, once the drawing is done
		StorageFlush();
	}
	StorageFlush();
	SoundExit();
	if (framebufferReady)
		framebufferClose(&framebuffer);
	return 0;
}

void Platform_Exit(void)
{
	exitRequested = true;
}

// ===========================================================================
// Display
// ===========================================================================

//clips x, y, w, h to the game's screen, false when nothing of it is left
static bool ClipRect(int32_t& x, int32_t& y, int32_t& w, int32_t& h)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > WINDOW_WIDTH) w = WINDOW_WIDTH - x;
	if (y + h > WINDOW_HEIGHT) h = WINDOW_HEIGHT - y;
	return (w > 0) && (h > 0);
}

//everything is drawn into the screen buffer, these are here for the paths that ask for them
void PlatformSwitchDisplay::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)color;
}

void PlatformSwitchDisplay::setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
}

void PlatformSwitchDisplay::writePixels(const uint16_t* data, int32_t length, bool swap)
{
	(void)data;
	(void)length;
	(void)swap;
}

void PlatformSwitchDisplay::writeColor(uint16_t color, uint32_t length)
{
	(void)color;
	(void)length;
}

void PlatformSwitchGFX::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	if ((w <= 0) || (h <= 0))
		return;
	fillRect(x, y, w, 1, color);
	fillRect(x, y + h - 1, w, 1, color);
	if (h > 2)
	{
		fillRect(x, y + 1, 1, h - 2, color);
		fillRect(x + w - 1, y + 1, 1, h - 2, color);
	}
}

//Draws the character the way LovyanGFX draws its default font: a 6x8 cell times the text size, the
//5 columns of the glyph and a column of background, the background only when it differs from the
//text colour. Every column goes out as runs of one colour
size_t PlatformSwitchGFX::drawChar(uint16_t c, int32_t x, int32_t y)
{
	const int32_t size = textSize;
	//the 'classic' character set LovyanGFX uses unless told otherwise
	if (c >= 176)
		c++;
	if (c > 255)
		return 6 * size;
	const bool fillBackground = (textBackground != textColor);
	const uint8_t* glyph = &platformFont[c * 5];
	for (int32_t column = 0; column < 5; column++)
	{
		const uint8_t bits = glyph[column];
		int32_t row = 0;
		while (row < 8)
		{
			const bool set = ((bits >> row) & 1) != 0;
			int32_t end = row + 1;
			while ((end < 8) && ((((bits >> end) & 1) != 0) == set))
				end++;
			if (set || fillBackground)
				fillRect(x + column * size, y + row * size, size, (end - row) * size, set ? textColor : textBackground);
			row = end;
		}
	}
	if (fillBackground)
		fillRect(x + 5 * size, y, size, 8 * size, textBackground);
	return 6 * size;
}

//the screen buffer, read and written for every pixel the game draws and again when the frame is sent
bool PlatformSwitchBuffer::createSprite(int32_t w, int32_t h)
{
	const size_t bytes = (depth == 1) ? (size_t)((w + 7) / 8) * h : (size_t)w * h * ((depth == 16) ? 2 : 1);
	if (pixels)
		free(pixels);
	pixels = (uint8_t*)malloc(bytes);
	if (!pixels)
		return false;
	memset(pixels, 0, bytes);
	return true;
}

void PlatformSwitchBuffer::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	if (!pixels || !ClipRect(x, y, w, h))
		return;
	(void)depth;
#if SCREENBUFFER == 16
	//a 16 bpp sprite keeps its pixels byte swapped
	const uint16_t value = (uint16_t)((color >> 8) | (color << 8));
	for (int32_t row = y; row < y + h; row++)
	{
		uint16_t* d = &((uint16_t*)(void*)pixels)[row * WINDOW_WIDTH + x];
		for (int32_t column = 0; column < w; column++)
			d[column] = value;
	}
#elif SCREENBUFFER == 8
	const uint8_t value = (uint8_t)(((color & 0xE000) >> 8) | ((color & 0x0700) >> 6) | ((color & 0x0018) >> 3));
	for (int32_t row = y; row < y + h; row++)
		memset(&pixels[row * WINDOW_WIDTH + x], value, w);
#else
	for (int32_t row = y; row < y + h; row++)
		for (int32_t column = x; column < x + w; column++)
			SetBufferBit(pixels, column, row, color);
#endif
}

void Platform_SetBufferColors(uint16_t setColor, uint16_t clearColor)
{
#if SCREENBUFFER == 1
	bufferSetColor = setColor;
	bufferClearColor = clearColor;
#else
	(void)setColor;
	(void)clearColor;
#endif
}

//bytes of one row of the screen buffer
#if SCREENBUFFER == 16
#define BUFFER_ROW_BYTES (WINDOW_WIDTH * 2)
#elif SCREENBUFFER == 8
#define BUFFER_ROW_BYTES WINDOW_WIDTH
#else
#define BUFFER_ROW_BYTES ((WINDOW_WIDTH + 7) / 8)
#endif

//the RGB565 pixel of game pixel x of a buffer row
static inline uint16_t BufferPixel(const uint8_t* row, uint16_t x)
{
#if SCREENBUFFER == 16
	//byte swapped in the buffer
	return (uint16_t)((row[x * 2] << 8) | row[x * 2 + 1]);
#elif SCREENBUFFER == 8
	return bufferPalette[row[x]];
#else
	//most significant bit first as SetBufferBit writes
	return (row[x >> 3] & (0x80 >> (x & 7))) ? bufferSetColor : bufferClearColor;
#endif
}

//Writes the frame the game drew to the screen. framebufferBegin waits for a buffer the screen is
//done with, which holds the game to the screen's 60 frames a second at most
void Platform_PresentFrame(void)
{
	const uint8_t* src = (const uint8_t*)SCREENBUFFER_PIXELS();
	if (!src || !framebufferReady)
		return;
	u32 stride = 0;
	uint8_t* fb = (uint8_t*)framebufferBegin(&framebuffer, &stride);
	if (!fb)
		return;
	//one screen row of the frame, built once for every game row and copied to the screen rows that
	//show it
	static uint16_t line[SCREEN_SWITCH_HEIGHT];
	int lastRow = -1;
	for (int row = 0; row < SCREEN_SWITCH_HEIGHT; row++)
	{
		uint16_t* d = (uint16_t*)(void*)(fb + (size_t)row * stride);
		if ((row < frameY) || (row >= frameY + frameSize))
		{
			memset(d, 0, SCREEN_SWITCH_WIDTH * sizeof(uint16_t));
			continue;
		}
		const int gameRow = frameRow[row - frameY];
		if (gameRow != lastRow)
		{
			const uint8_t* bufferRow = &src[gameRow * BUFFER_ROW_BYTES];
			for (int column = 0; column < frameSize; column++)
				line[column] = BufferPixel(bufferRow, frameColumn[column]);
			lastRow = gameRow;
		}
		memset(d, 0, frameX * sizeof(uint16_t));
		memcpy(&d[frameX], line, frameSize * sizeof(uint16_t));
		memset(&d[frameX + frameSize], 0, (SCREEN_SWITCH_WIDTH - frameX - frameSize) * sizeof(uint16_t));
	}
	framebufferEnd(&framebuffer);
}

static void DisplayInit(void)
{
	//RGB565 like the game's own pixels, two buffers so one is written while the other is shown
	if (R_FAILED(framebufferCreate(&framebuffer, nwindowGetDefault(), SCREEN_SWITCH_WIDTH, SCREEN_SWITCH_HEIGHT, PIXEL_FORMAT_RGB_565, 2)))
		return;
	framebufferMakeLinear(&framebuffer);
	framebufferReady = true;

	//how big the frame is on screen and which game pixel every screen pixel of it comes from
#if SCALESCREEN
	frameSize = SCREEN_SWITCH_HEIGHT;
#else
	frameSize = WINDOW_WIDTH;
#endif
	frameX = (SCREEN_SWITCH_WIDTH - frameSize) / 2;
	frameY = (SCREEN_SWITCH_HEIGHT - frameSize) / 2;
	for (int i = 0; i < frameSize; i++)
	{
		frameColumn[i] = (uint16_t)((i * WINDOW_WIDTH) / frameSize);
		frameRow[i] = (uint16_t)((i * WINDOW_HEIGHT) / frameSize);
	}
}

// ===========================================================================
// Buttons
// ===========================================================================

uint8_t Platform_GetButtons(void)
{
	padUpdate(&pad);
	//the Any masks are the d-pad and both sticks together
	const u64 keys = padGetButtons(&pad);
	if (keys & HidNpadButton_Plus)
		Platform_Exit();
	uint8_t buttons = 0;
	if (keys & HidNpadButton_AnyLeft)
		buttons |= BUTTON_LEFT;
	if (keys & HidNpadButton_AnyUp)
		buttons |= BUTTON_UP;
	if (keys & HidNpadButton_AnyDown)
		buttons |= BUTTON_DOWN;
	if (keys & HidNpadButton_AnyRight)
		buttons |= BUTTON_RIGHT;
	if (keys & HidNpadButton_A)
		buttons |= BUTTON_A;
	if (keys & HidNpadButton_B)
		buttons |= BUTTON_B;
	if (keys & (HidNpadButton_L | HidNpadButton_ZL))
		buttons |= BUTTON_L;
	if (keys & (HidNpadButton_R | HidNpadButton_ZR))
		buttons |= BUTTON_R;
	return buttons;
}

static void ButtonsInit(void)
{
	//one player, any of the usual controllers: the Joy-Con in the hand, a pair or a Pro Controller
	padConfigureInput(1, HidNpadStyleSet_NpadStandard);
	padInitializeDefault(&pad);
}

// ===========================================================================
// Time, sound and memory
// ===========================================================================

//the tick the game started at, so the microseconds start near zero and wrap where the game expects
static uint64_t startTick = 0;

uint32_t Platform_Micros(void)
{
	return (uint32_t)(armTicksToNs(armGetSystemTick() - startTick) / 1000u);
}

//The tone is a square wave made by a thread of its own, which hands audout a buffer each time one
//has played. audout takes 48 kHz stereo 16 bit samples in buffers aligned to 4 KB, 1024 of them a
//buffer is 21 ms, and four in flight keep it from running dry while the game waits for its frame
#define TONE_RATE 48000
#define TONE_BUFFER_FRAMES 1024
#define TONE_BUFFERS 4
#define TONE_AMPLITUDE (SOUNDVOLUME * 8000 / 100)
static int16_t toneData[TONE_BUFFERS][TONE_BUFFER_FRAMES * 2] __attribute__((aligned(0x1000)));
static AudioOutBuffer toneBuffers[TONE_BUFFERS];
//how far through a cycle the wave moves each sample, a 32 bit fraction of a cycle, 0 is silence
static volatile uint32_t toneStep = 0;
//the microsecond the tone ends at, 0 while it plays until the next one
static volatile uint32_t toneEnd = 0;
static uint32_t tonePhase = 0;
static Thread toneThread;
static volatile bool toneRunning = false;
static bool soundReady = false;

static void ToneFill(int16_t* samples)
{
	uint32_t step = toneStep;
	const uint32_t end = toneEnd;
	if (step && end && ((int32_t)(Platform_Micros() - end) >= 0))
	{
		toneStep = 0;
		step = 0;
	}
	if (!step)
	{
		memset(samples, 0, TONE_BUFFER_FRAMES * 2 * sizeof(int16_t));
		tonePhase = 0;
		return;
	}
	for (int i = 0; i < TONE_BUFFER_FRAMES; i++)
	{
		const int16_t value = (tonePhase & 0x80000000u) ? -TONE_AMPLITUDE : TONE_AMPLITUDE;
		samples[i * 2] = value;
		samples[i * 2 + 1] = value;
		tonePhase += step;
	}
}

static void ToneThread(void* arg)
{
	(void)arg;
	while (toneRunning)
	{
		AudioOutBuffer* released = NULL;
		u32 count = 0;
		//a tenth of a second at most, so the thread sees toneRunning go false
		if (R_FAILED(audoutWaitPlayFinish(&released, &count, 100000000ULL)) || !released)
			continue;
		ToneFill((int16_t*)released->buffer);
		audoutAppendAudioOutBuffer(released);
	}
}

static void SoundInit(void)
{
	if (R_FAILED(audoutInitialize()))
	{
		Platform_Log("sound: audout did not start, the game plays without it\n");
		return;
	}
	if (R_FAILED(audoutStartAudioOut()))
	{
		audoutExit();
		return;
	}
	for (int i = 0; i < TONE_BUFFERS; i++)
	{
		memset(toneData[i], 0, sizeof(toneData[i]));
		toneBuffers[i].next = NULL;
		toneBuffers[i].buffer = toneData[i];
		toneBuffers[i].buffer_size = sizeof(toneData[i]);
		toneBuffers[i].data_size = sizeof(toneData[i]);
		toneBuffers[i].data_offset = 0;
		audoutAppendAudioOutBuffer(&toneBuffers[i]);
	}
	toneRunning = true;
	//a priority just above the game's, on whichever core is free
	if (R_FAILED(threadCreate(&toneThread, ToneThread, NULL, NULL, 0x4000, 0x2B, -2)) || R_FAILED(threadStart(&toneThread)))
	{
		toneRunning = false;
		audoutStopAudioOut();
		audoutExit();
		return;
	}
	soundReady = true;
}

static void SoundExit(void)
{
	if (!soundReady)
		return;
	toneRunning = false;
	threadWaitForExit(&toneThread);
	threadClose(&toneThread);
	audoutStopAudioOut();
	audoutExit();
	soundReady = false;
}

void Platform_PlayTone(uint16_t freq, uint16_t duration)
{
	if (!soundReady)
		return;
	//a frequency of 0 is a rest
	if (freq == 0)
	{
		toneStep = 0;
		toneEnd = 0;
		return;
	}
	//0 keeps playing until the next tone, the others end in Platform_Micros' own time
	uint32_t end = 0;
	if (duration)
	{
		end = Platform_Micros() + (uint32_t)duration * 1000u;
		//a tone that ends exactly at 0 microseconds would be taken for one that plays on
		if (end == 0)
			end = 1;
	}
	toneEnd = end;
	toneStep = (uint32_t)(((uint64_t)freq << 32) / TONE_RATE);
}

uint32_t Platform_FreeHeap(void)
{
	//what malloc has been given back plus what it has not taken from the system yet, which on a
	//console with gigabytes of it is more than 32 bits hold
	const uint64_t free = (uint64_t)mallinfo().fordblks + 64u * 1024u * 1024u;
	return (free > 0xFFFFFFFFu) ? 0xFFFFFFFFu : (uint32_t)free;
}

//libnx gives the main thread a stack of 1 MB unless the program asks for another size. What is
//left is counted from where the stack stood when the game started
static char* stackStart = NULL;
#define SWITCH_MAIN_STACK (1024 * 1024)

uint32_t Platform_FreeStack(void)
{
	if (!stackStart)
		return SWITCH_MAIN_STACK;
	const uint32_t used = (uint32_t)(stackStart - (char*)__builtin_frame_address(0));
	return (used < SWITCH_MAIN_STACK) ? (SWITCH_MAIN_STACK - used) : 0;
}

uint32_t Platform_RandomSeed(void)
{
	uint32_t seed = 0;
	randomGet(&seed, sizeof(seed));
	return seed ^ (uint32_t)armGetSystemTick();
}

void Platform_Log(const char* format, ...)
{
	//goes to the debugger of an emulator, the screen is the game's
	char message[128];
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	svcOutputDebugString(message, strlen(message));
}

// ===========================================================================
// Saved data
//
// The whole storage block is kept in memory and in a file on the SD card, which is written at the
// end of a frame it changed in.
// ===========================================================================

static uint8_t storage[PLATFORM_STORAGE_SIZE];
static char storagePath[96];
static bool storageChanged = false;

static void StorageInit(const char* appName)
{
	memset(storage, 0xFF, sizeof(storage));
	char name[32];
	snprintf(name, sizeof(name), "%s", (appName && appName[0]) ? appName : "game");
	//the name is a folder on the card, a space in it would do no harm but is easier to type without
	for (char* c = name; *c; c++)
		if ((*c == ' ') || (*c == '/') || (*c == '\\'))
			*c = '_';
	//libnx mounts the card as sdmc: before main
	char folder[64];
	snprintf(folder, sizeof(folder), "sdmc:/switch/%s", name);
	mkdir("sdmc:/switch", 0777);
	mkdir(folder, 0777);
	snprintf(storagePath, sizeof(storagePath), "%s/%s.sav", folder, name);
	FILE* file = fopen(storagePath, "rb");
	if (!file)
		return;
	fread(storage, 1, sizeof(storage), file);
	fclose(file);
}

//writes the block to the card, called at the end of a frame it changed in
static void StorageFlush(void)
{
	if (!storageChanged)
		return;
	storageChanged = false;
	FILE* file = fopen(storagePath, "wb");
	if (!file)
		return;
	fwrite(storage, 1, sizeof(storage), file);
	fclose(file);
}

void Platform_StorageRead(uint16_t offset, uint8_t* data, uint16_t length)
{
	memcpy(data, storage + offset, length);
}

void Platform_StorageWrite(uint16_t offset, const uint8_t* data, uint16_t length)
{
	if (memcmp(storage + offset, data, length) == 0)
		return;
	memcpy(storage + offset, data, length);
	storageChanged = true;
}

// ===========================================================================
// Start
// ===========================================================================

void Platform_Init(const char* appName)
{
	startTick = armGetSystemTick();
	stackStart = (char*)__builtin_frame_address(0);
	DisplayInit();
	ButtonsInit();
	SoundInit();
	StorageInit(appName);
	screenBuffer.setColorDepth(SCREENBUFFER);
	screenBuffer.createSprite(WINDOW_WIDTH, WINDOW_HEIGHT);
#if SCREENBUFFER == 8
	//RGB332 to RGB565 the way LovyanGFX converts it, so the colours match the other devices
	for (uint16_t i = 0; i < 256; i++)
	{
		const uint8_t r3 = i >> 5, g3 = (i >> 2) & 7, b2 = i & 3;
		bufferPalette[i] = (uint16_t)((((r3 * 9) >> 1) << 11) | ((g3 * 9) << 5) | ((b2 * 0x55) >> 3));
	}
#endif
}

#endif

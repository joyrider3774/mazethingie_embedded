//Platform.h for the PlayStation 3, built with ps3dev and PSL1GHT (see ps3/CMakeLists.txt):
//  display  the television at the console's own resolution, two XRGB frame buffers the RSX shows
//           in turn. The game's 128x128 screen buffer is written into the one that is not shown,
//           scaled to the screen's height in the middle, and shown from the next vertical blank on
//  buttons  the first controller: d-pad or left stick, Cross = A, Circle = B, L1/L2 = L, R1/R2 = R.
//           The PS button is the console's own menu, which can also end the game
//  sound    a square wave written into the audio port's ring of blocks, 48 kHz stereo
//  saves    a file in the game's own folder, /dev_hdd0/game/<title ID>/USRDIR/
//  time     the system time, microseconds
//
//main() here starts the game and runs Game_Loop once every frame, the game holds its frames to its
//own frame rate itself.

#include "Platform.h"
//every platform's source sits in the sketch folder, only the one being built compiles
#ifdef PLATFORM_PS3

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <unistd.h>
#include <sys/stat.h>
#include <ppu-lv2.h>
#include <lv2/systime.h>
#include <sysutil/video.h>
#include <sysutil/sysutil.h>
#include <rsx/gcm_sys.h>
#include <rsx/rsx.h>
#include <io/pad.h>
#include <audio/audio.h>
#include "PlatformGamebuinoFont.h"

//the game's title ID, which is also the folder it is installed in, set by ps3/CMakeLists.txt
#ifndef PS3_TITLE_ID
#define PS3_TITLE_ID "JOYR00000"
#endif

static PlatformPS3Display display;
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

//the RSX's command buffer and the memory it shares with the PowerPC core
#define RSX_COMMAND_SIZE 0x80000
#define RSX_HOST_SIZE (1024 * 1024)
static gcmContextData* rsxContext = NULL;
static void* rsxHostMemory = NULL;
//the two frame buffers, one shown while the other is written
static uint32_t* frameBuffers[2] = { NULL, NULL };
static uint32_t frameOffsets[2];
static int frameNext = 0;
static bool firstFlip = true;
//the screen's size, and where the frame sits on it and how big it is
static uint16_t screenWidth = 1280, screenHeight = 720;
static int frameX = 0, frameY = 0, frameSize = WINDOW_WIDTH;
//the game pixel every screen row and column of the frame comes from, worked out once
static uint16_t* frameColumn = NULL;
static uint16_t* frameRow = NULL;
//every RGB565 colour as the XRGB the screen takes, worked out once
static uint32_t* xrgbOf = NULL;

//set when the console asks the game to end, from its menu
static volatile bool exitRequested = false;

static void ToneUpdate(void);
static void SoundExit(void);
static void StorageFlush(void);

// ===========================================================================
// Program start
// ===========================================================================

//what the console says while the game runs: it ends the game from its menu with SYSUTIL_EXIT_GAME
static void SystemEvent(u64 status, u64 param, void* userdata)
{
	(void)param;
	(void)userdata;
	if (status == SYSUTIL_EXIT_GAME)
		exitRequested = true;
}

int main(s32 argc, const char* argv[])
{
	(void)argc;
	(void)argv;
	sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, SystemEvent, NULL);
	Game_Setup();
	while (!exitRequested)
	{
		sysUtilCheckCallback();
		//the sound is topped up here, Game_Loop comes back at once until it is time for a frame
		ToneUpdate();
		Game_Loop();
		//a save that was written this frame reaches the disk here, once the drawing is done
		StorageFlush();
	}
	StorageFlush();
	SoundExit();
	ioPadEnd();
	if (rsxContext)
	{
		gcmSetWaitFlip(rsxContext);
		rsxFinish(rsxContext, 1);
	}
	sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
	return 0;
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
void PlatformPS3Display::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)color;
}

void PlatformPS3Display::setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
}

void PlatformPS3Display::writePixels(const uint16_t* data, int32_t length, bool swap)
{
	(void)data;
	(void)length;
	(void)swap;
}

void PlatformPS3Display::writeColor(uint16_t color, uint32_t length)
{
	(void)color;
	(void)length;
}

void PlatformPS3GFX::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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
size_t PlatformPS3GFX::drawChar(uint16_t c, int32_t x, int32_t y)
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
bool PlatformPS3Buffer::createSprite(int32_t w, int32_t h)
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

void PlatformPS3Buffer::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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
	//The game keeps every pixel byte swapped, as a 16 bit value it writes the way this machine
	//does, so it is read back the same way and swapped once more
	uint16_t value;
	memcpy(&value, &row[x * 2], sizeof(value));
	return (uint16_t)((value >> 8) | (value << 8));
#elif SCREENBUFFER == 8
	return bufferPalette[row[x]];
#else
	//most significant bit first as SetBufferBit writes
	return (row[x >> 3] & (0x80 >> (x & 7))) ? bufferSetColor : bufferClearColor;
#endif
}

//waits until the screen shows the buffer it was last given, so the other one is free
static void WaitFlip(void)
{
	while (gcmGetFlipStatus() != 0)
		usleep(200);
	gcmResetFlipStatus();
}

//Writes the frame the game drew into the buffer that is not shown and shows it from the next
//vertical blank on. Only the frame's square is written: the black around it was written to both
//buffers once, at the start
void Platform_PresentFrame(void)
{
	const uint8_t* src = (const uint8_t*)SCREENBUFFER_PIXELS();
	if (!src || !rsxContext || !frameBuffers[0] || !xrgbOf)
		return;
	if (!firstFlip)
		WaitFlip();
	uint32_t* fb = frameBuffers[frameNext];
	static uint32_t line[2160];
	int lastRow = -1;
	for (int row = 0; row < frameSize; row++)
	{
		const int gameRow = frameRow[row];
		if (gameRow != lastRow)
		{
			const uint8_t* bufferRow = &src[gameRow * BUFFER_ROW_BYTES];
			for (int column = 0; column < frameSize; column++)
				line[column] = xrgbOf[BufferPixel(bufferRow, frameColumn[column])];
			lastRow = gameRow;
		}
		memcpy(&fb[(size_t)(frameY + row) * screenWidth + frameX], line, (size_t)frameSize * sizeof(uint32_t));
	}
	if (gcmSetFlip(rsxContext, frameNext) == 0)
	{
		rsxFlushBuffer(rsxContext);
		gcmSetWaitFlip(rsxContext);
	}
	firstFlip = false;
	frameNext ^= 1;
}

static void DisplayInit(void)
{
	rsxHostMemory = memalign(1024 * 1024, RSX_HOST_SIZE);
	if (!rsxHostMemory)
		return;
	rsxInit(&rsxContext, RSX_COMMAND_SIZE, RSX_HOST_SIZE, rsxHostMemory);
	if (!rsxContext)
		return;
	videoState state;
	videoResolution resolution;
	if ((videoGetState(0, 0, &state) != 0) || (state.state != 0) ||
	    (videoGetResolution(state.displayMode.resolution, &resolution) != 0))
	{
		rsxContext = NULL;
		return;
	}
	screenWidth = resolution.width;
	screenHeight = resolution.height;
	//XRGB, the screen's own width a row
	videoConfiguration config;
	memset(&config, 0, sizeof(config));
	config.resolution = state.displayMode.resolution;
	config.format = VIDEO_BUFFER_FORMAT_XRGB;
	config.pitch = screenWidth * sizeof(uint32_t);
	config.aspect = state.displayMode.aspect;
	if (videoConfigure(0, &config, NULL, 0) != 0)
	{
		rsxContext = NULL;
		return;
	}
	gcmSetFlipMode(GCM_FLIP_VSYNC);
	const size_t bytes = (size_t)screenWidth * screenHeight * sizeof(uint32_t);
	for (int i = 0; i < 2; i++)
	{
		frameBuffers[i] = (uint32_t*)rsxMemalign(64, bytes);
		if (!frameBuffers[i] || (rsxAddressToOffset(frameBuffers[i], &frameOffsets[i]) != 0) ||
		    (gcmSetDisplayBuffer(i, frameOffsets[i], screenWidth * sizeof(uint32_t), screenWidth, screenHeight) != 0))
		{
			frameBuffers[0] = NULL;
			return;
		}
		memset(frameBuffers[i], 0, bytes);
	}
	gcmResetFlipStatus();

	//RGB565 to XRGB, the five and six bits spread over the whole eight
	xrgbOf = (uint32_t*)malloc(65536 * sizeof(uint32_t));
	if (xrgbOf)
		for (uint32_t c = 0; c < 65536; c++)
		{
			const uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
			xrgbOf[c] = (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2));
		}

	//how big the frame is on screen and which game pixel every screen pixel of it comes from
#if SCALESCREEN
	frameSize = screenHeight;
#else
	frameSize = WINDOW_WIDTH;
#endif
	//a row of the frame is built in a line of 2160 pixels, the height of a 4K screen
	if (frameSize > 2160)
		frameSize = 2160;
	frameX = (screenWidth - frameSize) / 2;
	frameY = (screenHeight - frameSize) / 2;
	frameColumn = (uint16_t*)malloc(frameSize * sizeof(uint16_t));
	frameRow = (uint16_t*)malloc(frameSize * sizeof(uint16_t));
	if (!frameColumn || !frameRow)
	{
		frameBuffers[0] = NULL;
		return;
	}
	for (int i = 0; i < frameSize; i++)
	{
		frameColumn[i] = (uint16_t)((i * WINDOW_WIDTH) / frameSize);
		frameRow[i] = (uint16_t)((i * WINDOW_HEIGHT) / frameSize);
	}
}

// ===========================================================================
// Buttons
// ===========================================================================

//how far the left stick has to be pushed from its middle (128) to count as the d-pad
#define STICK_DEADZONE 64

uint8_t Platform_GetButtons(void)
{
	//What the first controller last said. ioPadGetData only fills in a packet when something
	//changed since the last one, and hands back an empty one (len 0, every field 0) otherwise:
	//read as it is that would let every held button go for a moment and put the stick in its top
	//left corner, so an empty packet keeps what was there
	static uint8_t buttons = 0;
	padInfo info;
	if (ioPadGetInfo(&info) != 0)
		return buttons;
	for (int i = 0; i < MAX_PADS; i++)
	{
		if (!info.status[i])
			continue;
		padData pad;
		memset(&pad, 0, sizeof(pad));
		if ((ioPadGetData(i, &pad) != 0) || (pad.len == 0))
			return buttons;
		const int x = (int)pad.ANA_L_H - 128, y = (int)pad.ANA_L_V - 128;
		buttons = 0;
		if (pad.BTN_LEFT || (x < -STICK_DEADZONE))
			buttons |= BUTTON_LEFT;
		if (pad.BTN_RIGHT || (x > STICK_DEADZONE))
			buttons |= BUTTON_RIGHT;
		if (pad.BTN_UP || (y < -STICK_DEADZONE))
			buttons |= BUTTON_UP;
		if (pad.BTN_DOWN || (y > STICK_DEADZONE))
			buttons |= BUTTON_DOWN;
		if (pad.BTN_CROSS)
			buttons |= BUTTON_A;
		if (pad.BTN_CIRCLE)
			buttons |= BUTTON_B;
		if (pad.BTN_L1 || pad.BTN_L2)
			buttons |= BUTTON_L;
		if (pad.BTN_R1 || pad.BTN_R2)
			buttons |= BUTTON_R;
		return buttons;
	}
	//no controller connected
	buttons = 0;
	return buttons;
}

static void ButtonsInit(void)
{
	ioPadInit(7);
}

// ===========================================================================
// Time, sound and memory
// ===========================================================================

//the system time the game started at, so the microseconds start near zero and wrap where the game
//expects
static s64 startTime = 0;

uint32_t Platform_Micros(void)
{
	return (uint32_t)(sysGetSystemTime() - startTime);
}

//The audio port plays a ring of 8 blocks of 256 stereo samples at 48 kHz, as floats, and says which
//block it is playing. The blocks ahead of it are filled with the square wave from the main loop,
//which comes round far more often than a block lasts (5 ms)
#define TONE_RATE 48000
#define TONE_AMPLITUDE (SOUNDVOLUME * 0.25f / 100.0f)
static bool soundReady = false;
static u32 audioPort = 0;
static audioPortConfig audioConfig;
static uint32_t toneBlock = 1;
//how far through a cycle the wave moves each sample, a 32 bit fraction of a cycle, 0 is silence
static uint32_t toneStep = 0;
//the microsecond the tone ends at, 0 while it plays until the next one
static uint32_t toneEnd = 0;
static uint32_t tonePhase = 0;

static void ToneUpdate(void)
{
	if (!soundReady)
		return;
	if (toneStep && toneEnd && ((int32_t)(Platform_Micros() - toneEnd) >= 0))
	{
		toneStep = 0;
		toneEnd = 0;
	}
	const u64 playing = *(volatile u64*)(u64)audioConfig.readIndex;
	//every block from the one after the last filled up to the one being played
	while (toneBlock != playing)
	{
		float* samples = (float*)(u64)audioConfig.audioDataStart + 2 * AUDIO_BLOCK_SAMPLES * toneBlock;
		for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
		{
			float value = 0.0f;
			if (toneStep)
			{
				value = (tonePhase & 0x80000000u) ? -TONE_AMPLITUDE : TONE_AMPLITUDE;
				tonePhase += toneStep;
			}
			samples[i * 2] = value;
			samples[i * 2 + 1] = value;
		}
		toneBlock = (toneBlock + 1) % AUDIO_BLOCK_8;
	}
}

static void SoundInit(void)
{
	if (audioInit() != 0)
		return;
	audioPortParam params;
	params.numChannels = AUDIO_PORT_2CH;
	params.numBlocks = AUDIO_BLOCK_8;
	params.attrib = 0;
	params.level = 1.0f;
	if ((audioPortOpen(&params, &audioPort) != 0) || (audioGetPortConfig(audioPort, &audioConfig) != 0))
	{
		audioQuit();
		return;
	}
	memset((void*)(u64)audioConfig.audioDataStart, 0, audioConfig.portSize);
	if (audioPortStart(audioPort) != 0)
	{
		audioPortClose(audioPort);
		audioQuit();
		return;
	}
	soundReady = true;
}

static void SoundExit(void)
{
	if (!soundReady)
		return;
	audioPortStop(audioPort);
	audioPortClose(audioPort);
	audioQuit();
	soundReady = false;
}

void Platform_PlayTone(uint16_t freq, uint16_t duration)
{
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
	//what malloc has been given back plus what it has not taken from the system yet, which with
	//hundreds of MB is far more than the game will ever want
	return (uint32_t)mallinfo().fordblks + 64u * 1024u * 1024u;
}

//PSL1GHT gives the main thread a stack of 64 KB unless the program asks for another size. What is
//left is counted from where the stack stood when the game started
static char* stackStart = NULL;
#define PS3_MAIN_STACK (64 * 1024)

uint32_t Platform_FreeStack(void)
{
	if (!stackStart)
		return PS3_MAIN_STACK;
	const uint32_t used = (uint32_t)(stackStart - (char*)__builtin_frame_address(0));
	return (used < PS3_MAIN_STACK) ? (PS3_MAIN_STACK - used) : 0;
}

uint32_t Platform_RandomSeed(void)
{
	return (uint32_t)sysGetSystemTime();
}

void Platform_Log(const char* format, ...)
{
	//goes to the TTY, which an emulator shows, the screen is the game's
	va_list args;
	va_start(args, format);
	vprintf(format, args);
	va_end(args);
}

// ===========================================================================
// Saved data
//
// The whole storage block is kept in memory and in a file in the game's own folder, which is
// written at the end of a frame it changed in.
// ===========================================================================

static uint8_t storage[PLATFORM_STORAGE_SIZE];
static char storagePath[128];
static bool storageChanged = false;

static void StorageInit(const char* appName)
{
	memset(storage, 0xFF, sizeof(storage));
	char name[32];
	snprintf(name, sizeof(name), "%s", (appName && appName[0]) ? appName : "game");
	for (char* c = name; *c; c++)
		if ((*c == ' ') || (*c == '/') || (*c == '\\'))
			*c = '_';
	//the folder the package was installed in, the console made it
	snprintf(storagePath, sizeof(storagePath), "/dev_hdd0/game/%s/USRDIR/%s.sav", PS3_TITLE_ID, name);
	FILE* file = fopen(storagePath, "rb");
	if (!file)
		return;
	fread(storage, 1, sizeof(storage), file);
	fclose(file);
}

//writes the block to the disk, called at the end of a frame it changed in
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
	startTime = sysGetSystemTime();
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

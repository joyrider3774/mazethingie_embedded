//Platform.h for the Wii U, built with devkitPPC, wut and SDL2 (see wiiu/CMakeLists.txt):
//  display  the television and the GamePad together, through SDL2. The game's 128x128 screen
//           buffer goes into a texture of its own size, which is drawn scaled to the screen's
//           height in the middle, the rest stays black
//  buttons  the GamePad (d-pad or left stick), a Pro Controller, a Classic Controller or a Wii
//           Remote held sideways (2 = A, 1 = B, - = L, + = R). HOME is the console's own menu
//  sound    a square wave, made in SDL2's audio callback at 48 kHz
//  saves    a file on the SD card, in wiiu/<game>/
//  time     the PowerPC's time base, microseconds
//
//main() here starts the game and runs Game_Loop once every frame, the game holds its frames to its
//own frame rate itself.

#include "Platform.h"
//every platform's source sits in the sketch folder, only the one being built compiles
#ifdef PLATFORM_WIIU

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <sys/stat.h>
#include <SDL.h>
#include <coreinit/time.h>
#include <coreinit/debug.h>
#include <vpad/input.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include "PlatformGamebuinoFont.h"

//the size SDL2 gives the window, the television's; the GamePad shows the same picture scaled
#define SCREEN_WIIU_WIDTH 1280
#define SCREEN_WIIU_HEIGHT 720

static PlatformWiiUDisplay display;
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

//the window, what draws into it and the texture the frame goes through
static SDL_Window* window = NULL;
static SDL_Renderer* renderer = NULL;
static SDL_Texture* frameTexture = NULL;
//where the frame sits on the screen
static SDL_Rect frameRect;
//the frame as RGB565 values the way this machine reads them, what the texture is filled from
static uint16_t framePixels[WINDOW_WIDTH * WINDOW_HEIGHT];

//set when the console asks the program to end, from the HOME menu
static bool exitRequested = false;

static void SoundExit(void);
static void StorageFlush(void);

// ===========================================================================
// Program start
// ===========================================================================

int main(int argc, char** argv)
{
	(void)argc;
	(void)argv;
	Game_Setup();
	while (!exitRequested)
	{
		//SDL2 answers the HOME menu and the console's requests to end in here
		SDL_Event event;
		while (SDL_PollEvent(&event))
			if (event.type == SDL_QUIT)
				exitRequested = true;
		if (exitRequested)
			break;
		Game_Loop();
		//a save that was written this frame reaches the card here, once the drawing is done
		StorageFlush();
	}
	StorageFlush();
	SoundExit();
	KPADShutdown();
	if (frameTexture)
		SDL_DestroyTexture(frameTexture);
	if (renderer)
		SDL_DestroyRenderer(renderer);
	if (window)
		SDL_DestroyWindow(window);
	SDL_Quit();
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
void PlatformWiiUDisplay::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)color;
}

void PlatformWiiUDisplay::setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
}

void PlatformWiiUDisplay::writePixels(const uint16_t* data, int32_t length, bool swap)
{
	(void)data;
	(void)length;
	(void)swap;
}

void PlatformWiiUDisplay::writeColor(uint16_t color, uint32_t length)
{
	(void)color;
	(void)length;
}

void PlatformWiiUGFX::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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
size_t PlatformWiiUGFX::drawChar(uint16_t c, int32_t x, int32_t y)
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
bool PlatformWiiUBuffer::createSprite(int32_t w, int32_t h)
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

void PlatformWiiUBuffer::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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

//Hands the frame the game drew to SDL2, which scales it onto the television and the GamePad.
//SDL_RenderPresent waits for the screen, which holds the game to 60 frames a second at most
void Platform_PresentFrame(void)
{
	const uint8_t* src = (const uint8_t*)SCREENBUFFER_PIXELS();
	if (!src || !frameTexture)
		return;
	for (int y = 0; y < WINDOW_HEIGHT; y++)
	{
		const uint8_t* row = &src[y * BUFFER_ROW_BYTES];
		uint16_t* d = &framePixels[y * WINDOW_WIDTH];
		for (int x = 0; x < WINDOW_WIDTH; x++)
			d[x] = BufferPixel(row, (uint16_t)x);
	}
	SDL_UpdateTexture(frameTexture, NULL, framePixels, WINDOW_WIDTH * sizeof(uint16_t));
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	SDL_RenderClear(renderer);
	SDL_RenderCopy(renderer, frameTexture, NULL, &frameRect);
	SDL_RenderPresent(renderer);
}

static void DisplayInit(void)
{
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0)
	{
		Platform_Log("SDL_Init failed: %s\n", SDL_GetError());
		return;
	}
	//the pixels stay square blocks when they are scaled
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
	window = SDL_CreateWindow("Mazethingie", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
	                          SCREEN_WIIU_WIDTH, SCREEN_WIIU_HEIGHT, SDL_WINDOW_FULLSCREEN);
	if (!window)
		return;
	renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!renderer)
		return;
	//the window's own size, whatever the television is set to
	SDL_RenderSetLogicalSize(renderer, SCREEN_WIIU_WIDTH, SCREEN_WIIU_HEIGHT);
	//RGB565 like the game's own pixels, as 16 bit values the way this machine reads them
	frameTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING,
	                                 WINDOW_WIDTH, WINDOW_HEIGHT);

	//how big the frame is on screen
#if SCALESCREEN
	const int size = SCREEN_WIIU_HEIGHT;
#else
	const int size = WINDOW_WIDTH;
#endif
	frameRect.w = size;
	frameRect.h = size;
	frameRect.x = (SCREEN_WIIU_WIDTH - size) / 2;
	frameRect.y = (SCREEN_WIIU_HEIGHT - size) / 2;
}

// ===========================================================================
// Buttons
// ===========================================================================

uint8_t Platform_GetButtons(void)
{
	uint8_t buttons = 0;

	//the GamePad, its left stick counts as the d-pad
	VPADStatus vpad;
	VPADReadError vpadError = VPAD_READ_SUCCESS;
	if ((VPADRead(VPAD_CHAN_0, &vpad, 1, &vpadError) > 0) && (vpadError == VPAD_READ_SUCCESS))
	{
		const uint32_t hold = vpad.hold;
		if (hold & (VPAD_BUTTON_LEFT | VPAD_STICK_L_EMULATION_LEFT))
			buttons |= BUTTON_LEFT;
		if (hold & (VPAD_BUTTON_RIGHT | VPAD_STICK_L_EMULATION_RIGHT))
			buttons |= BUTTON_RIGHT;
		if (hold & (VPAD_BUTTON_UP | VPAD_STICK_L_EMULATION_UP))
			buttons |= BUTTON_UP;
		if (hold & (VPAD_BUTTON_DOWN | VPAD_STICK_L_EMULATION_DOWN))
			buttons |= BUTTON_DOWN;
		if (hold & VPAD_BUTTON_A)
			buttons |= BUTTON_A;
		if (hold & VPAD_BUTTON_B)
			buttons |= BUTTON_B;
		if (hold & (VPAD_BUTTON_L | VPAD_BUTTON_ZL))
			buttons |= BUTTON_L;
		if (hold & (VPAD_BUTTON_R | VPAD_BUTTON_ZR))
			buttons |= BUTTON_R;
	}

	//the first Wii Remote, Pro Controller or Classic Controller
	KPADStatus kpad;
	KPADError kpadError = KPAD_ERROR_OK;
	if ((KPADReadEx(WPAD_CHAN_0, &kpad, 1, &kpadError) > 0) && (kpadError == KPAD_ERROR_OK))
	{
		if (kpad.extensionType == WPAD_EXT_PRO_CONTROLLER)
		{
			const uint32_t hold = kpad.pro.hold;
			if (hold & (WPAD_PRO_BUTTON_LEFT | WPAD_PRO_STICK_L_EMULATION_LEFT))
				buttons |= BUTTON_LEFT;
			if (hold & (WPAD_PRO_BUTTON_RIGHT | WPAD_PRO_STICK_L_EMULATION_RIGHT))
				buttons |= BUTTON_RIGHT;
			if (hold & (WPAD_PRO_BUTTON_UP | WPAD_PRO_STICK_L_EMULATION_UP))
				buttons |= BUTTON_UP;
			if (hold & (WPAD_PRO_BUTTON_DOWN | WPAD_PRO_STICK_L_EMULATION_DOWN))
				buttons |= BUTTON_DOWN;
			if (hold & WPAD_PRO_BUTTON_A)
				buttons |= BUTTON_A;
			if (hold & WPAD_PRO_BUTTON_B)
				buttons |= BUTTON_B;
			if (hold & (WPAD_PRO_TRIGGER_L | WPAD_PRO_TRIGGER_ZL))
				buttons |= BUTTON_L;
			if (hold & (WPAD_PRO_TRIGGER_R | WPAD_PRO_TRIGGER_ZR))
				buttons |= BUTTON_R;
		}
		else if (kpad.extensionType == WPAD_EXT_CLASSIC)
		{
			const uint32_t hold = kpad.classic.hold;
			if (hold & WPAD_CLASSIC_BUTTON_LEFT)
				buttons |= BUTTON_LEFT;
			if (hold & WPAD_CLASSIC_BUTTON_RIGHT)
				buttons |= BUTTON_RIGHT;
			if (hold & WPAD_CLASSIC_BUTTON_UP)
				buttons |= BUTTON_UP;
			if (hold & WPAD_CLASSIC_BUTTON_DOWN)
				buttons |= BUTTON_DOWN;
			if (hold & WPAD_CLASSIC_BUTTON_A)
				buttons |= BUTTON_A;
			if (hold & WPAD_CLASSIC_BUTTON_B)
				buttons |= BUTTON_B;
			if (hold & (WPAD_CLASSIC_BUTTON_L | WPAD_CLASSIC_BUTTON_ZL))
				buttons |= BUTTON_L;
			if (hold & (WPAD_CLASSIC_BUTTON_R | WPAD_CLASSIC_BUTTON_ZR))
				buttons |= BUTTON_R;
		}
		else
		{
			//a Wii Remote on its own, held sideways with its d-pad on the left: what points up on
			//it points left
			const uint32_t hold = kpad.hold;
			if (hold & WPAD_BUTTON_UP)
				buttons |= BUTTON_LEFT;
			if (hold & WPAD_BUTTON_DOWN)
				buttons |= BUTTON_RIGHT;
			if (hold & WPAD_BUTTON_RIGHT)
				buttons |= BUTTON_UP;
			if (hold & WPAD_BUTTON_LEFT)
				buttons |= BUTTON_DOWN;
			if (hold & WPAD_BUTTON_2)
				buttons |= BUTTON_A;
			if (hold & WPAD_BUTTON_1)
				buttons |= BUTTON_B;
			if (hold & WPAD_BUTTON_MINUS)
				buttons |= BUTTON_L;
			if (hold & WPAD_BUTTON_PLUS)
				buttons |= BUTTON_R;
		}
	}
	return buttons;
}

static void ButtonsInit(void)
{
	//the GamePad is set up by the system, the other controllers go through KPAD
	KPADInit();
	WPADEnableURCC(TRUE);
}

// ===========================================================================
// Time, sound and memory
// ===========================================================================

//the time base the game started at, so the microseconds start near zero and wrap where the game
//expects
static OSTime startTime = 0;

uint32_t Platform_Micros(void)
{
	return (uint32_t)OSTicksToMicroseconds(OSGetSystemTime() - startTime);
}

//The tone is a square wave made in SDL2's audio callback, which asks for 16 bit samples at 48 kHz
//from a thread of its own
#define TONE_RATE 48000
#define TONE_AMPLITUDE (SOUNDVOLUME * 8000 / 100)
static SDL_AudioDeviceID audioDevice = 0;
//how far through a cycle the wave moves each sample, a 32 bit fraction of a cycle, 0 is silence
static volatile uint32_t toneStep = 0;
//the microsecond the tone ends at, 0 while it plays until the next one
static volatile uint32_t toneEnd = 0;
static uint32_t tonePhase = 0;
static int toneChannels = 2;

static void ToneCallback(void* userdata, Uint8* stream, int length)
{
	(void)userdata;
	int16_t* samples = (int16_t*)(void*)stream;
	const int frames = length / (int)(sizeof(int16_t) * toneChannels);
	uint32_t step = toneStep;
	const uint32_t end = toneEnd;
	if (step && end && ((int32_t)(Platform_Micros() - end) >= 0))
	{
		toneStep = 0;
		step = 0;
	}
	if (!step)
	{
		memset(stream, 0, (size_t)length);
		tonePhase = 0;
		return;
	}
	for (int i = 0; i < frames; i++)
	{
		const int16_t value = (tonePhase & 0x80000000u) ? -TONE_AMPLITUDE : TONE_AMPLITUDE;
		for (int c = 0; c < toneChannels; c++)
			samples[i * toneChannels + c] = value;
		tonePhase += step;
	}
}

static void SoundInit(void)
{
	SDL_AudioSpec want, have;
	SDL_zero(want);
	want.freq = TONE_RATE;
	want.format = AUDIO_S16SYS;
	want.channels = 2;
	want.samples = 1024;
	want.callback = ToneCallback;
	audioDevice = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
	if (!audioDevice)
	{
		Platform_Log("sound: %s, the game plays without it\n", SDL_GetError());
		return;
	}
	toneChannels = have.channels ? have.channels : 2;
	SDL_PauseAudioDevice(audioDevice, 0);
}

static void SoundExit(void)
{
	if (audioDevice)
		SDL_CloseAudioDevice(audioDevice);
	audioDevice = 0;
}

void Platform_PlayTone(uint16_t freq, uint16_t duration)
{
	if (!audioDevice)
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
	//console with gigabytes of it is more than the game will ever want
	const uint64_t free = (uint64_t)mallinfo().fordblks + 64u * 1024u * 1024u;
	return (free > 0xFFFFFFFFu) ? 0xFFFFFFFFu : (uint32_t)free;
}

//wut gives the main thread its stack and nothing says how big it is, so it is taken as 128 KB and
//what is left counted from where the stack stood when the game started
static char* stackStart = NULL;
#define WIIU_MAIN_STACK (128 * 1024)

uint32_t Platform_FreeStack(void)
{
	if (!stackStart)
		return WIIU_MAIN_STACK;
	const uint32_t used = (uint32_t)(stackStart - (char*)__builtin_frame_address(0));
	return (used < WIIU_MAIN_STACK) ? (WIIU_MAIN_STACK - used) : 0;
}

uint32_t Platform_RandomSeed(void)
{
	return (uint32_t)OSGetSystemTime();
}

void Platform_Log(const char* format, ...)
{
	//goes to the system log, which an emulator shows, the screens are the game's
	char message[128];
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	OSReport("%s", message);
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
	//wut mounts the SD card under fs:/vol/external01 before main
	char folder[64];
	snprintf(folder, sizeof(folder), "fs:/vol/external01/wiiu/%s", name);
	mkdir("fs:/vol/external01/wiiu", 0777);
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
	startTime = OSGetSystemTime();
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

//Platform.h for the PlayStation 2, built with ps2dev and its SDL2 (see ps2/CMakeLists.txt):
//  display  the television picture through SDL2 and gsKit. The game's 128x128 screen buffer goes
//           into a texture of its own size, which is drawn scaled to the picture's height in the
//           middle and kept square, the rest stays black
//  buttons  the first controller: d-pad or left stick, Cross = A, Circle = B, L1/L2 = L, R1/R2 = R
//  sound    a square wave, made in SDL2's audio callback at 48 kHz and played through audsrv
//  saves    a file on the memory card in slot 1, in a folder named after the game's title ID
//           (PS2_TITLE_ID, JOYR00009 for Mazethingie) with an icon.sys and an icon, so the console's
//           own browser shows it with the game's name and box art
//  time     SDL2's performance counter, microseconds
//
//main() here starts the game and runs Game_Loop once every frame, the game holds its frames to its
//own frame rate itself.

#include "Platform.h"
//every platform's source sits in the sketch folder, only the one being built compiles
#ifdef PLATFORM_PS2

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>
//main is this file's own, not SDL2main's: that one loads every filesystem driver there is,
//among them the hard disk's, which waits for a network adapter most consoles do not have
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <kernel.h>
#include <sifrpc.h>
#include <iopcontrol.h>
#include <sbv_patches.h>
#include <libmc.h>
#include <ps2_memcard_driver.h>
#include "PlatformGamebuinoFont.h"

//the folder of the save on the memory card and the name the console's browser shows for it, set by
//ps2/CMakeLists.txt
#ifndef PS2_TITLE_ID
#define PS2_TITLE_ID "JOYR00000"
#endif
#ifndef PS2_TITLE
#define PS2_TITLE "Game"
#endif

//the icon of the save, made from the box art by tools/ps2icn.py, linked in by ps2/CMakeLists.txt
extern "C" {
extern unsigned char ps2_icon_icn[];
extern unsigned int size_ps2_icon_icn;
}

//the size SDL2 gives the window, an NTSC picture; a PAL console shows the same scaled
#define SCREEN_PS2_WIDTH 640
#define SCREEN_PS2_HEIGHT 448

static PlatformPS2Display display;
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
//the frame as RGB565 values, what the texture is filled from
static uint16_t framePixels[WINDOW_WIDTH * WINDOW_HEIGHT];
//the first controller, opened when SDL2 finds it
static SDL_GameController* controller = NULL;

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
	//The IOP as the console starts it, without what the loader that started the game left
	//running, and patched so modules can be loaded from the EE's memory: SDL2's sound and
	//controller drivers and the memory card's are linked into the program
	SifInitRpc(0);
	while (!SifIopReset("", 0))
		;
	while (!SifIopSync())
		;
	SifInitRpc(0);
	sbv_patch_enable_lmb();
	sbv_patch_disable_prefix_check();
	SDL_SetMainReady();
	Game_Setup();
	while (!exitRequested)
	{
		//controllers that are plugged in or pulled out, and SDL2's own housekeeping
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_QUIT)
				exitRequested = true;
			else if ((event.type == SDL_CONTROLLERDEVICEADDED) && !controller)
				controller = SDL_GameControllerOpen(event.cdevice.which);
			else if ((event.type == SDL_CONTROLLERDEVICEREMOVED) && controller &&
			         (event.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller))))
			{
				SDL_GameControllerClose(controller);
				controller = NULL;
			}
		}
		Game_Loop();
		//a save that was written this frame reaches the memory card here, once the drawing is done
		StorageFlush();
		//The Emotion Engine's threads take turns only when one of them waits, and Game_Loop comes
		//back at once until it is time for the next frame: without this pause the thread that
		//makes the sound never runs, and neither does anything else
		SDL_Delay(1);
	}
	StorageFlush();
	SoundExit();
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
void PlatformPS2Display::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)color;
}

void PlatformPS2Display::setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
}

void PlatformPS2Display::writePixels(const uint16_t* data, int32_t length, bool swap)
{
	(void)data;
	(void)length;
	(void)swap;
}

void PlatformPS2Display::writeColor(uint16_t color, uint32_t length)
{
	(void)color;
	(void)length;
}

void PlatformPS2GFX::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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
size_t PlatformPS2GFX::drawChar(uint16_t c, int32_t x, int32_t y)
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
bool PlatformPS2Buffer::createSprite(int32_t w, int32_t h)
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

void PlatformPS2Buffer::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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

//Hands the frame the game drew to SDL2, which scales it onto the picture. SDL_RenderPresent waits
//for the vertical blank, which holds the game to the television's 60 (or 50) frames a second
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
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0)
	{
		Platform_Log("SDL_Init failed: %s\n", SDL_GetError());
		return;
	}
	//the pixels stay square blocks when they are scaled
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
	window = SDL_CreateWindow("Game", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
	                          SCREEN_PS2_WIDTH, SCREEN_PS2_HEIGHT, 0);
	if (!window)
		return;
	renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!renderer)
		return;
	SDL_RenderSetLogicalSize(renderer, SCREEN_PS2_WIDTH, SCREEN_PS2_HEIGHT);
	frameTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING,
	                                 WINDOW_WIDTH, WINDOW_HEIGHT);
	//The GS multiplies a texture by the colour it is drawn with, and to it 0x80 is 1.0: SDL2 draws
	//with its full white, 0xFF, which doubles every colour. Half of it leaves the colours as they are
	if (frameTexture)
		SDL_SetTextureColorMod(frameTexture, 128, 128, 128);

	//how big the frame is on screen: 640 pixels across a 4:3 picture of 448 lines are a little
	//narrower than they are high, so the frame takes more of them across to stay square
#if SCALESCREEN
	const int height = SCREEN_PS2_HEIGHT;
#else
	const int height = WINDOW_HEIGHT;
#endif
	frameRect.h = height;
	frameRect.w = height * 3 * SCREEN_PS2_WIDTH / (4 * SCREEN_PS2_HEIGHT);
	frameRect.x = (SCREEN_PS2_WIDTH - frameRect.w) / 2;
	frameRect.y = (SCREEN_PS2_HEIGHT - frameRect.h) / 2;
}

// ===========================================================================
// Buttons
// ===========================================================================

//how far the left stick has to be pushed to count as the d-pad
#define STICK_DEADZONE 12000

uint8_t Platform_GetButtons(void)
{
	uint8_t buttons = 0;
	if (!controller)
		return buttons;
	const int x = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
	const int y = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || (x < -STICK_DEADZONE))
		buttons |= BUTTON_LEFT;
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || (x > STICK_DEADZONE))
		buttons |= BUTTON_RIGHT;
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_UP) || (y < -STICK_DEADZONE))
		buttons |= BUTTON_UP;
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || (y > STICK_DEADZONE))
		buttons |= BUTTON_DOWN;
	//SDL2 calls the bottom face button A, on the PlayStation's controller that is Cross
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_A))
		buttons |= BUTTON_A;
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_B))
		buttons |= BUTTON_B;
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) ||
	    (SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16384))
		buttons |= BUTTON_L;
	if (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) ||
	    (SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16384))
		buttons |= BUTTON_R;
	return buttons;
}

static void ButtonsInit(void)
{
	//a controller already plugged in is there before the first event comes
	for (int i = 0; (i < SDL_NumJoysticks()) && !controller; i++)
		if (SDL_IsGameController(i))
			controller = SDL_GameControllerOpen(i);
}

// ===========================================================================
// Time, sound and memory
// ===========================================================================

//the counter the game started at, so the microseconds start near zero and wrap where the game
//expects
static uint64_t startCount = 0;
static uint64_t countsPerSecond = 1;

uint32_t Platform_Micros(void)
{
	return (uint32_t)((SDL_GetPerformanceCounter() - startCount) * 1000000ull / countsPerSecond);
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
	//what malloc was given back, plus what it can still take: the 32 MB less what the program and
	//its stack hold, which the heap's own end says
	extern char end[];
	const uint32_t taken = (uint32_t)(uintptr_t)sbrk(0) - (uint32_t)(uintptr_t)end;
	const uint32_t total = 32u * 1024u * 1024u - (uint32_t)(uintptr_t)end;
	return (uint32_t)mallinfo().fordblks + ((taken < total) ? (total - taken) : 0);
}

//ps2sdk gives the main thread a stack of 128 KB unless the program asks for another size. What is
//left is counted from where the stack stood when the game started
static char* stackStart = NULL;
#define PS2_MAIN_STACK (128 * 1024)

uint32_t Platform_FreeStack(void)
{
	if (!stackStart)
		return PS2_MAIN_STACK;
	const uint32_t used = (uint32_t)(stackStart - (char*)__builtin_frame_address(0));
	return (used < PS2_MAIN_STACK) ? (PS2_MAIN_STACK - used) : 0;
}

uint32_t Platform_RandomSeed(void)
{
	return (uint32_t)SDL_GetPerformanceCounter();
}

void Platform_Log(const char* format, ...)
{
	//goes to ps2link or the log of an emulator, the picture is the game's
	va_list args;
	va_start(args, format);
	vprintf(format, args);
	va_end(args);
}

// ===========================================================================
// Saved data
//
// The whole storage block is kept in memory and in a file on the memory card in slot 1, which is
// written at the end of a frame it changed in. The folder it is in has an icon.sys and an icon, so
// the console's browser shows the save with the game's name and its box art.
// ===========================================================================

static uint8_t storage[PLATFORM_STORAGE_SIZE];
static char storagePath[96];
static bool storageOnCard = false;
static bool storageChanged = false;

//ASCII as the full width Shift-JIS the browser shows a save's name in, two bytes a character
static void TitleToSjis(uint8_t* out, size_t room, const char* text, size_t* bytes)
{
	size_t n = 0;
	for (; *text && (n + 2 <= room); text++)
	{
		const unsigned char c = (unsigned char)*text;
		unsigned code = 0x8140;
		if ((c >= '0') && (c <= '9'))
			code = 0x824F + (c - '0');
		else if ((c >= 'A') && (c <= 'Z'))
			code = 0x8260 + (c - 'A');
		else if ((c >= 'a') && (c <= 'z'))
			code = 0x8281 + (c - 'a');
		else
			switch (c)
			{
				case '.': code = 0x8144; break;
				case ',': code = 0x8143; break;
				case ':': code = 0x8146; break;
				case '-': code = 0x817C; break;
				case '!': code = 0x8149; break;
				case '?': code = 0x8148; break;
				case '&': code = 0x8195; break;
				case '\'': code = 0x8166; break;
				case '(': code = 0x8169; break;
				case ')': code = 0x816A; break;
				case '_': code = 0x8151; break;
				default: code = 0x8140; break;
			}
		out[n++] = (uint8_t)(code >> 8);
		out[n++] = (uint8_t)(code & 0xFF);
	}
	*bytes = n;
}

//Writes the folder's icon.sys and the icon it names, which is what makes the console's browser show
//the save with a name and a picture rather than as corrupted data
static void StorageWriteIcon(const char* folder)
{
	static mcIcon icon __attribute__((aligned(64)));
	static const iconIVECTOR background[4] = {
		{ 32, 32, 48, 0 }, { 32, 32, 48, 0 }, { 8, 8, 16, 0 }, { 8, 8, 16, 0 },
	};
	static const iconFVECTOR lightDirection[3] = {
		{ 0.5f, 0.5f, 0.5f, 0.0f }, { 0.0f, -0.4f, -0.1f, 0.0f }, { -0.5f, -0.5f, 0.5f, 0.0f },
	};
	static const iconFVECTOR lightColour[3] = {
		{ 0.3f, 0.3f, 0.3f, 0.0f }, { 0.4f, 0.4f, 0.4f, 0.0f }, { 0.5f, 0.5f, 0.5f, 0.0f },
	};
	static const iconFVECTOR ambient = { 0.5f, 0.5f, 0.5f, 0.0f };
	memset(&icon, 0, sizeof(icon));
	memcpy(icon.head, "PS2D", 4);
	size_t titleBytes = 0;
	TitleToSjis((uint8_t*)icon.title, sizeof(icon.title) - 2, PS2_TITLE, &titleBytes);
	//the whole name on the first line
	icon.nlOffset = (unsigned short)titleBytes;
	icon.trans = 0x60;
	memcpy(icon.bgCol, background, sizeof(background));
	memcpy(icon.lightDir, lightDirection, sizeof(lightDirection));
	memcpy(icon.lightCol, lightColour, sizeof(lightColour));
	memcpy(icon.lightAmbient, ambient, sizeof(ambient));
	strcpy((char*)icon.view, "icon.icn");
	strcpy((char*)icon.copy, "icon.icn");
	strcpy((char*)icon.del, "icon.icn");
	char path[96];
	snprintf(path, sizeof(path), "%s/icon.sys", folder);
	FILE* file = fopen(path, "wb");
	if (file)
	{
		fwrite(&icon, 1, sizeof(icon), file);
		fclose(file);
	}
	snprintf(path, sizeof(path), "%s/icon.icn", folder);
	file = fopen(path, "wb");
	if (file)
	{
		fwrite(ps2_icon_icn, 1, size_ps2_icon_icn, file);
		fclose(file);
	}
}

static void StorageInit(const char* appName)
{
	memset(storage, 0xFF, sizeof(storage));
	char name[32];
	snprintf(name, sizeof(name), "%s", (appName && appName[0]) ? appName : "game");
	for (char* c = name; *c; c++)
		if ((*c == ' ') || (*c == '/') || (*c == '\\'))
			*c = '_';
	//the memory card's own drivers, and what they need
	if (init_memcard_driver(true) < 0)
	{
		Platform_Log("save: no memory card driver, the save lasts while the game runs\n");
		return;
	}
	char folder[32];
	snprintf(folder, sizeof(folder), "mc0:/%s", PS2_TITLE_ID);
	snprintf(storagePath, sizeof(storagePath), "%s/%s.sav", folder, name);
	storageOnCard = true;
	FILE* file = fopen(storagePath, "rb");
	if (!file)
		return;
	fread(storage, 1, sizeof(storage), file);
	fclose(file);
}

//writes the block to the memory card, called at the end of a frame it changed in. The folder and its
//icon are made the first time
static void StorageFlush(void)
{
	if (!storageChanged)
		return;
	storageChanged = false;
	if (!storageOnCard)
		return;
	FILE* file = fopen(storagePath, "wb");
	if (!file)
	{
		char folder[32];
		snprintf(folder, sizeof(folder), "mc0:/%s", PS2_TITLE_ID);
		mkdir(folder, 0777);
		StorageWriteIcon(folder);
		file = fopen(storagePath, "wb");
		if (!file)
			return;
	}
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
	stackStart = (char*)__builtin_frame_address(0);
	DisplayInit();
	countsPerSecond = SDL_GetPerformanceFrequency();
	if (!countsPerSecond)
		countsPerSecond = 1;
	startCount = SDL_GetPerformanceCounter();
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

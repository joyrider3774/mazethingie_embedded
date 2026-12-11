//Platform.h for the Wii and the GameCube, built with devkitPPC and libogc (see ogc/CMakeLists.txt):
//  display  the television picture, 640 pixels wide and 480 lines high (574 on a PAL one), which
//           the video interface reads as YUV, two pixels to a 32 bit word. The game's 128x128 screen
//           buffer is written into it scaled to the picture's height in the middle, narrowed on a
//           Wii set to 16:9 so it stays square
//  buttons  Wii: a Wii Remote held sideways or upright, its accelerometer says which (2 or A = A,
//           1 or B = B, - = L, + = R), a Classic Controller or a GameCube controller. GameCube: a GameCube controller, its stick works as the d-pad.
//           HOME on the Wii, START on the GameCube or the reset button go back to the loader
//  sound    a square wave on one of ASND's voices, looped for as long as the note plays
//  saves    a file beside the .dol on the SD card (or USB drive on the Wii, SD Gecko or SD2SP2 on
//           the GameCube), so apps/Puztrix/ for the Homebrew Channel, or apps/<game>/ when the
//           loader does not say where the .dol is. Without a card the save lasts while it runs
//  time     the PowerPC's time base, microseconds
//
//main() here starts the game and runs Game_Loop once every frame, the game holds its frames to its
//own frame rate itself.

#include "Platform.h"
//every platform's source sits in the sketch folder, only the one being built compiles
#ifdef PLATFORM_OGC

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <dirent.h>
#include <sys/stat.h>
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <asndlib.h>
#include <fat.h>
#ifdef HW_RVL
#include <wiiuse/wpad.h>
#endif
#include "PlatformGamebuinoFont.h"

//how wide the picture is, its height comes from the video mode
#define SCREEN_OGC_WIDTH 640
//the tallest picture there is, a PAL one
#define SCREEN_OGC_MAX_HEIGHT 576

static PlatformOGCDisplay display;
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

//the video mode and the two pictures, one shown while the other is written
static GXRModeObj* videoMode = NULL;
static uint32_t* pictures[2] = { NULL, NULL };
static int pictureNext = 0;
static int pictureHeight = 480;
//the game pixel every picture row and column of the frame comes from, worked out once
static uint16_t frameColumn[SCREEN_OGC_WIDTH], frameRow[SCREEN_OGC_MAX_HEIGHT];
//where the frame sits in the picture and how big it is: frameX is even, the picture keeps two
//pixels to a word
static int frameX = 0, frameY = 0, frameWidth = WINDOW_WIDTH, frameHeight = WINDOW_HEIGHT;
//every RGB565 colour as a pair of equal pixels, Y Cb Y Cr, worked out once
static uint32_t* yuvOf = NULL;

//set by Platform_Exit or the console's buttons, ends the loop in main
static volatile bool exitRequested = false;
//the Wii's power button, which switches the console off once the loop has ended
static volatile bool powerOff = false;

//whether sound started, and the microsecond a tone ends at, 0 while none has to end
static bool soundReady = false;
static uint32_t toneEnd = 0;

static void ToneOff(void);
static void StorageFlush(void);

// ===========================================================================
// Program start
// ===========================================================================

static void ResetPressed(uint32_t irq, void* context)
{
	(void)irq;
	(void)context;
	exitRequested = true;
}

#ifdef HW_RVL
static void PowerPressed(void)
{
	powerOff = true;
	exitRequested = true;
}
#endif

//the folder the loader started the game from, "sd:/apps/Puztrix" for the Homebrew Channel, empty
//when the loader did not say
static char launchFolder[64] = "";

int main(int argc, char** argv)
{
	//the Homebrew Channel and Swiss pass the path of the .dol, the save goes beside it
	if ((argc > 0) && argv && argv[0] && strstr(argv[0], ":/"))
	{
		snprintf(launchFolder, sizeof(launchFolder), "%s", argv[0]);
		char* slash = strrchr(launchFolder, '/');
		if (slash)
			*slash = 0;
		else
			launchFolder[0] = 0;
	}
	SYS_SetResetCallback(ResetPressed);
#ifdef HW_RVL
	SYS_SetPowerCallback(PowerPressed);
#endif
	Game_Setup();
	while (!exitRequested)
	{
		//a tone that has played long enough stops here, the ones with no length of their own play
		//until the next tone
		if (toneEnd && ((int32_t)(Platform_Micros() - toneEnd) >= 0))
			ToneOff();
		Game_Loop();
		//a save that was written this frame reaches the card here, once the drawing is done
		StorageFlush();
	}
	ToneOff();
	StorageFlush();
	if (soundReady)
		ASND_End();
#ifdef HW_RVL
	WPAD_Shutdown();
	if (powerOff)
		SYS_ResetSystem(SYS_POWEROFF, 0, 0);
#endif
	//back to the loader that started the game, the Homebrew Channel or Swiss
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
void PlatformOGCDisplay::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)color;
}

void PlatformOGCDisplay::setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h)
{
	(void)x;
	(void)y;
	(void)w;
	(void)h;
}

void PlatformOGCDisplay::writePixels(const uint16_t* data, int32_t length, bool swap)
{
	(void)data;
	(void)length;
	(void)swap;
}

void PlatformOGCDisplay::writeColor(uint16_t color, uint32_t length)
{
	(void)color;
	(void)length;
}

void PlatformOGCGFX::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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
size_t PlatformOGCGFX::drawChar(uint16_t c, int32_t x, int32_t y)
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
bool PlatformOGCBuffer::createSprite(int32_t w, int32_t h)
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

void PlatformOGCBuffer::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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

//Two neighbouring pixels as the word the picture keeps them in: a brightness for each and the
//colour of the two of them, which is the mean of theirs
static inline uint32_t PixelPair(uint16_t left, uint16_t right)
{
	const uint32_t a = yuvOf[left];
	if (left == right)
		return a;
	const uint32_t b = yuvOf[right];
	const uint32_t cb = (((a >> 16) & 0xFF) + ((b >> 16) & 0xFF)) >> 1;
	const uint32_t cr = ((a & 0xFF) + (b & 0xFF)) >> 1;
	return (a & 0xFF000000u) | (cb << 16) | (b & 0x0000FF00u) | cr;
}

//Writes the frame the game drew to the picture that is not shown, shows it from the next vertical
//blank on and waits for that blank, which holds the game to the television's 60 (or 50) frames a
//second at most
void Platform_PresentFrame(void)
{
	const uint8_t* src = (const uint8_t*)SCREENBUFFER_PIXELS();
	if (!src || !pictures[0] || !yuvOf)
		return;
	uint32_t* picture = pictures[pictureNext];
	const int words = SCREEN_OGC_WIDTH / 2;
	//the black of the picture, Y 16 and no colour
	const uint32_t black = yuvOf[0];
	//one row of the picture, made once for every game row and copied to the rows that show it
	static uint32_t line[SCREEN_OGC_WIDTH / 2];
	static uint16_t pixels[SCREEN_OGC_WIDTH];
	int lastRow = -1;
	for (int row = 0; row < pictureHeight; row++)
	{
		uint32_t* d = &picture[row * words];
		if ((row < frameY) || (row >= frameY + frameHeight))
		{
			for (int i = 0; i < words; i++)
				d[i] = black;
			continue;
		}
		const int gameRow = frameRow[row - frameY];
		if (gameRow != lastRow)
		{
			const uint8_t* bufferRow = &src[gameRow * BUFFER_ROW_BYTES];
			for (int column = 0; column < frameWidth; column++)
				pixels[column] = BufferPixel(bufferRow, frameColumn[column]);
			//an odd width leaves the last pixel of a pair to the border
			if (frameWidth & 1)
				pixels[frameWidth] = 0;
			for (int i = 0; i < words; i++)
				line[i] = black;
			for (int column = 0; column < frameWidth; column += 2)
				line[(frameX + column) / 2] = PixelPair(pixels[column], pixels[column + 1]);
			lastRow = gameRow;
		}
		memcpy(d, line, sizeof(line));
	}
	//the picture is written through the cache, the video interface reads memory
	DCFlushRange(picture, (u32)SCREEN_OGC_WIDTH * 2 * pictureHeight);
	VIDEO_SetNextFramebuffer(picture);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	pictureNext ^= 1;
}

static void DisplayInit(void)
{
	VIDEO_Init();
	videoMode = VIDEO_GetPreferredMode(NULL);
	if (!videoMode)
		return;
	VIDEO_Configure(videoMode);
	pictureHeight = videoMode->xfbHeight;
	if (pictureHeight > SCREEN_OGC_MAX_HEIGHT)
		pictureHeight = SCREEN_OGC_MAX_HEIGHT;
	for (int i = 0; i < 2; i++)
		pictures[i] = (uint32_t*)SYS_AllocateFramebuffer(videoMode);
	if (!pictures[0] || !pictures[1])
	{
		pictures[0] = NULL;
		return;
	}

	//RGB565 to the video interface's YUV, BT.601 with the brightness from 16 to 235
	yuvOf = (uint32_t*)malloc(65536 * sizeof(uint32_t));
	if (yuvOf)
	{
		for (uint32_t c = 0; c < 65536; c++)
		{
			const int r = (int)(((c >> 11) & 31) << 3), g = (int)(((c >> 5) & 63) << 2), b = (int)((c & 31) << 3);
			const uint32_t y = (uint32_t)(16 + ((66 * r + 129 * g + 25 * b + 128) >> 8));
			const uint32_t cb = (uint32_t)(128 + ((-38 * r - 74 * g + 112 * b + 128) >> 8));
			const uint32_t cr = (uint32_t)(128 + ((112 * r - 94 * g - 18 * b + 128) >> 8));
			yuvOf[c] = (y << 24) | (cb << 16) | (y << 8) | cr;
		}
		const uint32_t black = yuvOf[0];
		for (int i = 0; i < 2; i++)
		{
			for (int w = 0; w < (SCREEN_OGC_WIDTH / 2) * pictureHeight; w++)
				pictures[i][w] = black;
			DCFlushRange(pictures[i], (u32)SCREEN_OGC_WIDTH * 2 * pictureHeight);
		}
	}
	VIDEO_SetNextFramebuffer(pictures[0]);
	VIDEO_SetBlack(false);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	if (videoMode->viTVMode & VI_NON_INTERLACE)
		VIDEO_WaitVSync();
	pictureNext = 1;

	//how big the frame is in the picture and which game pixel every picture pixel of it comes from
#if SCALESCREEN
	frameHeight = pictureHeight;
#else
	frameHeight = WINDOW_HEIGHT;
#endif
	frameWidth = frameHeight;
	//640 pixels across a 4:3 picture are square on a 480 line one. On a PAL picture they are a
	//little wider than they are high, and on a Wii set to 16:9 a third wider still, so fewer of
	//them make the frame square
	if (pictureHeight > 480)
		frameWidth = frameWidth * 480 / pictureHeight;
#ifdef HW_RVL
	if (CONF_GetAspectRatio() == CONF_ASPECT_16_9)
		frameWidth = frameWidth * 3 / 4;
#endif
	if (frameWidth > SCREEN_OGC_WIDTH)
		frameWidth = SCREEN_OGC_WIDTH;
	frameX = ((SCREEN_OGC_WIDTH - frameWidth) / 2) & ~1;
	frameY = (pictureHeight - frameHeight) / 2;
	for (int i = 0; i < frameWidth; i++)
		frameColumn[i] = (uint16_t)((i * WINDOW_WIDTH) / frameWidth);
	for (int i = 0; i < frameHeight; i++)
		frameRow[i] = (uint16_t)((i * WINDOW_HEIGHT) / frameHeight);
}

// ===========================================================================
// Buttons
// ===========================================================================

//how far a GameCube stick has to be pushed to count as the d-pad
#define STICK_DEADZONE 48

uint8_t Platform_GetButtons(void)
{
	uint8_t buttons = 0;

	PAD_ScanPads();
	const uint16_t pad = PAD_ButtonsHeld(0);
	const int stickX = PAD_StickX(0), stickY = PAD_StickY(0);
	if ((pad & PAD_BUTTON_LEFT) || (stickX < -STICK_DEADZONE))
		buttons |= BUTTON_LEFT;
	if ((pad & PAD_BUTTON_RIGHT) || (stickX > STICK_DEADZONE))
		buttons |= BUTTON_RIGHT;
	if ((pad & PAD_BUTTON_UP) || (stickY > STICK_DEADZONE))
		buttons |= BUTTON_UP;
	if ((pad & PAD_BUTTON_DOWN) || (stickY < -STICK_DEADZONE))
		buttons |= BUTTON_DOWN;
	if (pad & PAD_BUTTON_A)
		buttons |= BUTTON_A;
	if (pad & PAD_BUTTON_B)
		buttons |= BUTTON_B;
	if (pad & PAD_TRIGGER_L)
		buttons |= BUTTON_L;
	if (pad & (PAD_TRIGGER_R | PAD_TRIGGER_Z))
		buttons |= BUTTON_R;
	if (pad & PAD_BUTTON_START)
		Platform_Exit();

#ifdef HW_RVL
	WPAD_ScanPads();
	const uint32_t wpad = WPAD_ButtonsHeld(0);
	//How the Wii Remote is held, from its accelerometer: turned on its side the d-pad is rotated,
	//upright it is not. It changes over only well past 45 degrees either way, so a remote held at
	//an angle does not flip between the two
	static bool sideways = true;
	const WPADData* data = WPAD_Data(0);
	if (data)
	{
		const float roll = (data->orient.roll < 0) ? -data->orient.roll : data->orient.roll;
		if (sideways && (roll < 30.0f))
			sideways = false;
		else if (!sideways && (roll > 60.0f) && (roll < 120.0f))
			sideways = true;
	}
	//sideways with the d-pad on the left, what points up on it points left
	const uint32_t remoteLeft = sideways ? WPAD_BUTTON_UP : WPAD_BUTTON_LEFT;
	const uint32_t remoteRight = sideways ? WPAD_BUTTON_DOWN : WPAD_BUTTON_RIGHT;
	const uint32_t remoteUp = sideways ? WPAD_BUTTON_RIGHT : WPAD_BUTTON_UP;
	const uint32_t remoteDown = sideways ? WPAD_BUTTON_LEFT : WPAD_BUTTON_DOWN;
	if (wpad & (remoteLeft | WPAD_CLASSIC_BUTTON_LEFT))
		buttons |= BUTTON_LEFT;
	if (wpad & (remoteRight | WPAD_CLASSIC_BUTTON_RIGHT))
		buttons |= BUTTON_RIGHT;
	if (wpad & (remoteUp | WPAD_CLASSIC_BUTTON_UP))
		buttons |= BUTTON_UP;
	if (wpad & (remoteDown | WPAD_CLASSIC_BUTTON_DOWN))
		buttons |= BUTTON_DOWN;
	if (wpad & (WPAD_BUTTON_2 | WPAD_BUTTON_A | WPAD_CLASSIC_BUTTON_A))
		buttons |= BUTTON_A;
	if (wpad & (WPAD_BUTTON_1 | WPAD_BUTTON_B | WPAD_CLASSIC_BUTTON_B))
		buttons |= BUTTON_B;
	if (wpad & (WPAD_BUTTON_MINUS | WPAD_CLASSIC_BUTTON_FULL_L | WPAD_CLASSIC_BUTTON_ZL))
		buttons |= BUTTON_L;
	if (wpad & (WPAD_BUTTON_PLUS | WPAD_CLASSIC_BUTTON_FULL_R | WPAD_CLASSIC_BUTTON_ZR))
		buttons |= BUTTON_R;
	if (wpad & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME))
		Platform_Exit();
#endif
	return buttons;
}

static void ButtonsInit(void)
{
	PAD_Init();
#ifdef HW_RVL
	WPAD_Init();
	//the accelerometer as well as the buttons, for which way up the Wii Remote is held
	WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC);
#endif
}

// ===========================================================================
// Time, sound and memory
// ===========================================================================

//the time base the game started at, so the microseconds start near zero and wrap where the game
//expects
static uint64_t startTime = 0;

uint32_t Platform_Micros(void)
{
	return (uint32_t)ticks_to_microsecs(gettime() - startTime);
}

//One cycle of a square wave, 8 samples high and 8 low, played on a voice of its own that loops it.
//The note's pitch is how fast the voice plays the cycle: 16 samples a cycle at 16 times its
//frequency. ASND plays a voice at up to 144 kHz, so notes above 9 kHz play at 9 kHz. It reads the
//samples itself, so they are 32 byte aligned and out of the cache
#define TONE_SAMPLES 16
#define TONE_AMPLITUDE 8000
#define TONE_VOICE 0
static int16_t toneWave[TONE_SAMPLES] __attribute__((aligned(32)));

static void ToneOff(void)
{
	if (soundReady)
		ASND_StopVoice(TONE_VOICE);
	toneEnd = 0;
}

static void SoundInit(void)
{
	ASND_Init();
	ASND_Pause(0);
	for (int i = 0; i < TONE_SAMPLES; i++)
		toneWave[i] = (i < TONE_SAMPLES / 2) ? TONE_AMPLITUDE : -TONE_AMPLITUDE;
	DCFlushRange(toneWave, sizeof(toneWave));
	soundReady = true;
}

void Platform_PlayTone(uint16_t freq, uint16_t duration)
{
	if (!soundReady)
		return;
	ASND_StopVoice(TONE_VOICE);
	//a frequency of 0 is a rest
	if (freq == 0)
	{
		toneEnd = 0;
		return;
	}
	int32_t pitch = (int32_t)freq * TONE_SAMPLES;
	if (pitch > MAX_PITCH)
		pitch = MAX_PITCH;
	const int32_t volume = SOUNDVOLUME * MAX_VOLUME / 100;
	ASND_SetInfiniteVoice(TONE_VOICE, VOICE_MONO_16BIT, pitch, 0, toneWave, sizeof(toneWave), volume, volume);
	//0 keeps playing until the next tone, the others end in Platform_Micros' own time
	if (duration)
	{
		toneEnd = Platform_Micros() + (uint32_t)duration * 1000u;
		//a tone that ends exactly at 0 microseconds would be taken for one that plays on
		if (toneEnd == 0)
			toneEnd = 1;
	}
	else
		toneEnd = 0;
}

uint32_t Platform_FreeHeap(void)
{
	//what is left of the memory the program was loaded into, plus what malloc was given back. The
	//Wii's second bank of memory, which malloc also takes from, counts as well
	uint32_t free = (uint32_t)((uint8_t*)SYS_GetArena1Hi() - (uint8_t*)SYS_GetArena1Lo());
#ifdef HW_RVL
	free += (uint32_t)((uint8_t*)SYS_GetArena2Hi() - (uint8_t*)SYS_GetArena2Lo());
#endif
	return free + (uint32_t)mallinfo().fordblks;
}

//The start up code gives the main thread its stack and nothing says how big it is, so it is taken
//as 64 KB and what is left counted from where the stack stood when the game started
static char* stackStart = NULL;
#define OGC_MAIN_STACK (64 * 1024)

uint32_t Platform_FreeStack(void)
{
	if (!stackStart)
		return OGC_MAIN_STACK;
	const uint32_t used = (uint32_t)(stackStart - (char*)__builtin_frame_address(0));
	return (used < OGC_MAIN_STACK) ? (OGC_MAIN_STACK - used) : 0;
}

uint32_t Platform_RandomSeed(void)
{
	return (uint32_t)gettime();
}

void Platform_Log(const char* format, ...)
{
	//goes to a USB Gecko or the log of an emulator, the picture is the game's
	char message[128];
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	SYS_Report("%s", message);
}

// ===========================================================================
// Saved data
//
// The whole storage block is kept in memory and in a file on the card, which is written at the end
// of a frame it changed in.
// ===========================================================================

static uint8_t storage[PLATFORM_STORAGE_SIZE];
static char storagePath[96];
static bool storageOnCard = false;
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
	if (!fatInitDefault())
		return;
	//the first card or drive libfat found: the Wii's SD slot and USB, the GameCube's memory card
	//slots and SD2SP2
	static const char* const roots[] = { "sd:", "usb:", "carda:", "cardb:", "sd2:" };
	const char* root = NULL;
	for (size_t i = 0; (i < sizeof(roots) / sizeof(roots[0])) && !root; i++)
	{
		char folder[16];
		snprintf(folder, sizeof(folder), "%s/", roots[i]);
		DIR* dir = opendir(folder);
		if (dir)
		{
			closedir(dir);
			root = roots[i];
		}
	}
	if (!root)
		return;
	//beside the .dol when the loader said where it is, which libfat has mounted under the same name
	if (launchFolder[0])
	{
		DIR* dir = opendir(launchFolder);
		if (dir)
		{
			closedir(dir);
			snprintf(storagePath, sizeof(storagePath), "%s/%s.sav", launchFolder, name);
			storageOnCard = true;
			FILE* file = fopen(storagePath, "rb");
			if (file)
			{
				fread(storage, 1, sizeof(storage), file);
				fclose(file);
			}
			return;
		}
	}
	char folder[64];
	snprintf(folder, sizeof(folder), "%s/apps", root);
	mkdir(folder, 0777);
	snprintf(folder, sizeof(folder), "%s/apps/%s", root, name);
	mkdir(folder, 0777);
	snprintf(storagePath, sizeof(storagePath), "%s/%s.sav", folder, name);
	storageOnCard = true;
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
	if (!storageOnCard)
		return;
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
	startTime = gettime();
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

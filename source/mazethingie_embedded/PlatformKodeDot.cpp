//Platform.h for the Kode Dot. The game is a kodeOS app built on kode-sdk, nothing here touches the
//panel or a register:
//  display  the game's 128x128 frame is a picture the P4's pixel accelerator scales three times to
//           384x384 in the middle of the 410x502 glass, one pass a frame whatever changed in it.
//           kode-sdk's kscreen, driven by an Active Object of its own: PlatformKodeDotScreen.c
//  buttons  kode_button_read_all: the d-pad, the top (blue) button is A, the bottom (red) one B.
//           It has no side buttons: L and R are two pads drawn under the game, touched on the glass
//  sound    a square wave written to kode.h's audio stream by a task of its own
//  saves    a file of PLATFORM_STORAGE_SIZE bytes in kodeOS's flash storage, in a folder named
//           after the game
//
//Back to kodeOS: the bottom button and left held together for a second, the board's own reset
//circuit, as for every kodeOS app. The game needs no way out of its own for that.

#include "Platform.h"
//every platform's source sits in the sketch folder, only the one being built compiles
#ifdef PLATFORM_KODEDOT

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "PlatformGamebuinoFont.h"
#include "PlatformKodeDotScreen.h"
#include "kode.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"

//What the game says about itself in its image, for kodeOS's launcher: the name it shows (31
//characters at most) and the shelves it files the game on, a comma separated list of at most four
//of 15 characters. platforms/kodedot/CMakeLists.txt sets both from the game's name and genre; the
//version kodeOS shows beside them is ESP-IDF's, PROJECT_VER there
#ifndef KODEDOT_APP_NAME
#define KODEDOT_APP_NAME "Game"
#endif
#ifndef KODEDOT_APP_CATEGORIES
#define KODEDOT_APP_CATEGORIES "game"
#endif
KODE_APP_MANIFEST(KODEDOT_APP_NAME, KODEDOT_APP_CATEGORIES);

//How many times the frame is shown its size: three, 384x384, is the most that fits the glass's 410
//pixels of width with every game pixel the same size. Only a frame from a screen buffer is
//scaled, drawn straight to the display (SCREENBUFFER 0) the game is shown 1:1
#if SCALESCREEN && SCREENBUFFER
#define KODEDOT_SCALE (KODEDOT_GLASS_W / WINDOW_WIDTH)
#else
#define KODEDOT_SCALE 1
#endif

//The L and R pads under the game, touched on the glass: the Kode Dot has no side buttons, and a
//shift on the bottom button would sit too close to the reset (bottom and left held for a second).
//KODEDOT_TOUCH_LR 0 leaves them out, for a game that has no use for L and R
#ifndef KODEDOT_TOUCH_LR
#define KODEDOT_TOUCH_LR 1
#endif

//0, or every how many frames the console says what Platform_PresentFrame cost on average, so
//where a frame's time goes is known rather than guessed
#ifndef KODEDOT_TIMING
#define KODEDOT_TIMING 0
#endif

//how long a frame waits for the renderer to be done with the last one before it is dropped
#define PRESENT_WAIT_MS 200

//the stream takes 48 kHz 16 bit mono, written a few ms ahead of what is being heard: enough
//that the speaker never runs dry between two writes, little enough that a tone starts at once
#define AUDIO_RATE 48000
#define AUDIO_CHUNK 240
#define AUDIO_LEAD_US 30000
//the square wave the game's tones are played as, at a fixed level
#define TONE_AMPLITUDE 5000

static PlatformKodeDotDisplay display;
PlatformDisplay& platformDisplay = display;
#if SCREENBUFFER
PlatformBuffer screenBuffer;
#endif

//the name Platform_Init was given, the save file sits in a folder of that name
static char saveFolder[64] = "flash/game";
static char savePath[KODE_FILE_PATH_MAX] = "flash/game/save.bin";
//where a new save is written whole before it takes save.bin's place, see WriteSave
static char saveNewPath[KODE_FILE_PATH_MAX] = "flash/game/save.new";

//clips x, y, w, h to the game's screen, false when nothing of it is left
static bool ClipRect(int32_t& x, int32_t& y, int32_t& w, int32_t& h)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > WINDOW_WIDTH) w = WINDOW_WIDTH - x;
	if (y + h > WINDOW_HEIGHT) h = WINDOW_HEIGHT - y;
	return (w > 0) && (h > 0);
}

// ===========================================================================
// Display
//
// The display is the renderer's picture of the game's screen itself, plain RGB565 in the chip's
// byte order: drawing straight to it (SCREENBUFFER 0) is writing pixels into memory, and the
// next Platform_PresentFrame shows them
// ===========================================================================

//a rectangle of the picture in one colour
static void FillPicture(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	uint16_t* const pixels = KodeDotScreen_Pixels();
	if (!pixels || !ClipRect(x, y, w, h))
		return;
	for (int32_t row = y; row < y + h; row++)
	{
		uint16_t* out = pixels + (size_t)row * WINDOW_WIDTH + x;
		for (int32_t i = 0; i < w; i++)
			out[i] = color;
	}
}

void PlatformKodeDotDisplay::init(void)
{
	FillPicture(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, 0x0000);
}

void PlatformKodeDotDisplay::setAddrWindow(int32_t x, int32_t y, int32_t w, int32_t h)
{
	windowX = x;
	windowY = y;
	windowW = w;
	windowH = h;
	windowPos = 0;
}

//the next pixel of the window opened last, wrapping the way a display's own window does
void PlatformKodeDotDisplay::putNext(uint16_t color)
{
	if ((windowW <= 0) || (windowH <= 0))
		return;
	const int32_t x = windowX + (windowPos % windowW);
	const int32_t y = windowY + (windowPos / windowW);
	if (++windowPos >= windowW * windowH)
		windowPos = 0;
	FillPicture(x, y, 1, 1, color);
}

void PlatformKodeDotDisplay::writePixels(const uint16_t* data, int32_t length, bool swap)
{
	for (int32_t i = 0; i < length; i++)
	{
		const uint16_t value = data[i];
		putNext(swap ? value : (uint16_t)((value >> 8) | (value << 8)));
	}
}

void PlatformKodeDotDisplay::writeColor(uint16_t color, uint32_t length)
{
	while (length--)
		putNext(color);
}

void PlatformKodeDotDisplay::writeBytes(const uint8_t* data, uint32_t length)
{
	for (uint32_t i = 0; i + 1 < length; i += 2)
		putNext((uint16_t)((data[i] << 8) | data[i + 1]));
}

void PlatformKodeDotDisplay::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	FillPicture(x, y, w, h, color);
}

// ===========================================================================
// The screen buffer
// ===========================================================================

#if SCREENBUFFER
bool PlatformKodeDotBuffer::createSprite(int32_t w, int32_t h)
{
	free(pixels);
	size_t bytes;
	if (depth == 16)
		bytes = (size_t)w * h * 2;
	else if (depth == 8)
		bytes = (size_t)w * h;
	else
		bytes = (size_t)((w + 7) / 8) * h;
	//the buffer is read once a frame and written all over, SRAM is worth it over PSRAM
	pixels = (uint8_t*)heap_caps_malloc(bytes, MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
	if (!pixels)
		pixels = (uint8_t*)malloc(bytes);
	if (pixels)
		memset(pixels, 0, bytes);
	return pixels != nullptr;
}

void PlatformKodeDotBuffer::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
	if (!pixels || !ClipRect(x, y, w, h))
		return;
	for (int32_t row = y; row < y + h; row++)
		for (int32_t col = x; col < x + w; col++)
			SetBufferPixel(pixels, (int16_t)col, (int16_t)row, color);
}
#endif

// ===========================================================================
// What the display and the buffer share
// ===========================================================================

void PlatformKodeDotGFX::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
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

//Draws the character the way LovyanGFX draws its default font: a 6x8 cell times the text size,
//the 5 columns of the glyph and a column of background, the background only when it differs
//from the text colour
size_t PlatformKodeDotGFX::drawChar(uint16_t c, int32_t x, int32_t y)
{
	if (c > 255)
		c = '?';
	for (uint8_t col = 0; col < 6; col++)
	{
		const uint8_t bits = (col < 5) ? PLATFORM_READ_BYTE(&platformFont[c * 5 + col]) : 0x00;
		for (uint8_t row = 0; row < 8; row++)
		{
			const bool set = (bits >> row) & 1;
			if (!set && (textBackground == textColor))
				continue;
			fillRect(x + col * textSize, y + row * textSize, textSize, textSize,
			         set ? textColor : textBackground);
		}
	}
	return (size_t)(6 * textSize);
}

// ===========================================================================
// The frame
// ===========================================================================

#if SCREENBUFFER == 1
static uint16_t presentSetColor = 0xFFFF, presentClearColor = 0x0000;
#endif

void Platform_SetBufferColors(uint16_t setColor, uint16_t clearColor)
{
#if SCREENBUFFER == 1
	presentSetColor = setColor;
	presentClearColor = clearColor;
#else
	(void)setColor;
	(void)clearColor;
#endif
}

#if KODEDOT_TIMING
//what a frame costs, said on the console every KODEDOT_TIMING frames: the time the game's task
//spends here, and how much of it is waiting for the renderer to be done with the last frame
static uint32_t timingFrames = 0, timingDropped = 0;
static int64_t timingUs = 0, timingWaitUs = 0;
#endif

void Platform_PresentFrame(void)
{
#if KODEDOT_TIMING
	const int64_t start = esp_timer_get_time();
#endif
	//the renderer may still be scaling the last frame out of the picture: wait for it, and drop
	//this frame if it does not come (the panel not up yet, or asleep)
	const bool free = KodeDotScreen_Begin(PRESENT_WAIT_MS);
#if KODEDOT_TIMING
	const int64_t waited = esp_timer_get_time();
	timingWaitUs += waited - start;
	if (!free)
		timingDropped++;
#endif
	if (free)
	{
#if SCREENBUFFER
		//the buffer into the picture, in the picture's plain RGB565: one pass over 16384 pixels
		const uint8_t* src = (const uint8_t*)SCREENBUFFER_PIXELS();
		uint16_t* dst = KodeDotScreen_Pixels();
		if (src && dst)
		{
  #if SCREENBUFFER == 16
			//byte swapped in the buffer, the way a LovyanGFX sprite keeps it
			const uint16_t* in = (const uint16_t*)src;
			for (int32_t i = 0; i < WINDOW_WIDTH * WINDOW_HEIGHT; i++)
				dst[i] = (uint16_t)((in[i] >> 8) | (in[i] << 8));
  #elif SCREENBUFFER == 8
			for (int32_t i = 0; i < WINDOW_WIDTH * WINDOW_HEIGHT; i++)
			{
				const uint8_t v = src[i];
				dst[i] = (uint16_t)(((v & 0xE0) << 8) | ((v & 0x1C) << 6) | ((v & 0x03) << 3));
			}
  #else
			for (int32_t y = 0; y < WINDOW_HEIGHT; y++)
			{
				const uint8_t* row = src + (size_t)y * ((WINDOW_WIDTH + 7) / 8);
				for (int32_t x = 0; x < WINDOW_WIDTH; x++)
					dst[y * WINDOW_WIDTH + x] = (row[x >> 3] & (0x80 >> (x & 7))) ? presentSetColor : presentClearColor;
			}
  #endif
		}
#endif
		KodeDotScreen_Present();
	}
#if KODEDOT_TIMING
	timingUs += esp_timer_get_time() - start;
	if (++timingFrames >= KODEDOT_TIMING)
	{
		Platform_Log("present: %lu us a frame, %lu of it waiting for the renderer, %lu dropped",
		             (unsigned long)(timingUs / timingFrames), (unsigned long)(timingWaitUs / timingFrames),
		             (unsigned long)timingDropped);
		timingFrames = 0;
		timingDropped = 0;
		timingUs = 0;
		timingWaitUs = 0;
	}
#endif
}

// ===========================================================================
// Buttons
// ===========================================================================

uint8_t Platform_GetButtons(void)
{
	const kode_buttons_t keys = kode_button_read_all();
	uint8_t buttons = 0;
	if (keys.left)   buttons |= BUTTON_LEFT;
	if (keys.right)  buttons |= BUTTON_RIGHT;
	if (keys.up)     buttons |= BUTTON_UP;
	if (keys.down)   buttons |= BUTTON_DOWN;
	if (keys.top)    buttons |= BUTTON_A;
	if (keys.bottom) buttons |= BUTTON_B;
#if KODEDOT_TOUCH_LR
	//a finger on a pad holds its button down for as long as it stays there
	const uint8_t pad = KodeDotScreen_Pad();
	if (pad == 1) buttons |= BUTTON_L;
	if (pad == 2) buttons |= BUTTON_R;
#endif
	return buttons;
}

// ===========================================================================
// Sound
//
// kode_audio_tone plays a tone and waits until it has been heard, which would stop the game for
// as long as every note. So the game's tones are a square wave a task of its own writes to the
// audio stream, a few ms ahead of the speaker, and Platform_PlayTone only tells it what to play
// ===========================================================================

//what the task plays: the frequency, 0 for silence, and until when, 0 for until it is stopped
static volatile uint16_t toneFreq = 0;
static volatile int64_t toneEndUs = 0;

static void AudioTask(void*)
{
	static int16_t chunk[AUDIO_CHUNK];
	//where the square wave is within its period, carried from one chunk to the next so a tone
	//longer than a chunk has no seams
	uint32_t phase = 0;
	for (;;)
	{
		if (!kode_audio_stream_open(1))
		{
			//the speaker is someone else's for now, try again shortly
			vTaskDelay(pdMS_TO_TICKS(100));
			continue;
		}
		//the samples written since the stream opened, against the time since: the task stays
		//AUDIO_LEAD_US ahead of the speaker and sleeps the rest
		const int64_t startUs = esp_timer_get_time();
		int64_t written = 0;
		for (;;)
		{
			const int64_t now = esp_timer_get_time();
			const int64_t due = ((now - startUs + AUDIO_LEAD_US) * AUDIO_RATE) / 1000000;
			if (written >= due)
			{
				vTaskDelay(1);
				continue;
			}
			uint16_t freq = toneFreq;
			const int64_t end = toneEndUs;
			if (freq && end && (now >= end))
			{
				toneFreq = 0;
				freq = 0;
			}
			if (freq)
			{
				//half a period high, half low, in samples times two so odd ones come out right
				const uint32_t period2 = (uint32_t)(2 * AUDIO_RATE) / freq;
				for (int i = 0; i < AUDIO_CHUNK; i++)
				{
					chunk[i] = (phase < period2 / 2) ? TONE_AMPLITUDE : -TONE_AMPLITUDE;
					phase += 2;
					if (phase >= period2)
						phase -= period2;
				}
			}
			else
			{
				memset(chunk, 0, sizeof(chunk));
				phase = 0;
			}
			if (!kode_audio_stream_write(chunk, AUDIO_CHUNK, 100, nullptr))
				break;
			written += AUDIO_CHUNK;
		}
		//the stream went away under it, open it again
		kode_audio_stream_close();
	}
}

void Platform_PlayTone(uint16_t freq, uint16_t duration)
{
	//a frequency of 0 is a rest, as on every other platform: it silences the tone
	if (!freq)
	{
		toneFreq = 0;
		return;
	}
	//a duration of 0 means "until it is stopped": the next tone or Platform_StopTone ends it
	toneEndUs = duration ? esp_timer_get_time() + (int64_t)duration * 1000 : 0;
	toneFreq = freq;
}

void Platform_StopTone(void)
{
	toneFreq = 0;
}

// ===========================================================================
// Time and memory
// ===========================================================================

uint32_t Platform_Micros(void)
{
	return (uint32_t)esp_timer_get_time();
}

uint32_t Platform_FreeHeap(void)
{
	return (uint32_t)esp_get_free_heap_size();
}

uint32_t Platform_FreeStack(void)
{
	//ESP-IDF counts a FreeRTOS stack in bytes
	return (uint32_t)uxTaskGetStackHighWaterMark(nullptr);
}

uint32_t Platform_RandomSeed(void)
{
	return esp_random();
}

void Platform_Log(const char* format, ...)
{
	//kode_print puts it on kodeOS's console with the app's other lines, one line a call
	char line[KODE_PRINT_MAX];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	//the game ends its messages with a newline, kode_print adds its own
	size_t n = strlen(line);
	while (n && ((line[n - 1] == '\n') || (line[n - 1] == '\r')))
		line[--n] = '\0';
	kode_print("%s", line);
}

// ===========================================================================
// Saving
//
// In kodeOS's own flash storage rather than on the microSD: a Kode Dot without a card still keeps
// the game's progress. The whole block is one file, kept in memory once it has been read: the game
// is the only one that writes it.
//
// A write never leaves the save cut short. kode_file_write_bytes writes in parts, and a power cut
// in the middle of one would leave a file that is neither the old save nor the new one. So the
// new block goes to save.new first, whole, and only then takes save.bin's place: save.bin is
// deleted and save.new renamed to it (a rename onto a file that is there is refused). A cut before
// the delete leaves the old save.bin, a cut between the delete and the rename leaves a complete
// save.new, which LoadSave reads when there is no save.bin
// ===========================================================================

static uint8_t saveBlock[PLATFORM_STORAGE_SIZE];
static bool saveLoaded = false;

//true when path holds a whole block, read into saveBlock
static bool ReadSaveFile(const char* path)
{
	uint32_t got = 0;
	return kode_file_read_at(path, 0, saveBlock, sizeof(saveBlock), &got) && (got == sizeof(saveBlock));
}

//the save into saveBlock, the first time it is needed: save.bin, or the save.new a cut left whole
static void LoadSave(void)
{
	if (saveLoaded)
		return;
	if (!ReadSaveFile(savePath) && !ReadSaveFile(saveNewPath))
		memset(saveBlock, 0, sizeof(saveBlock));
	saveLoaded = true;
}

//saveBlock onto the flash, through save.new as said above
static void WriteSave(void)
{
	//the folder has to be there before a file can be written in it, and is the first time
	if (!kode_file_exists(saveFolder) && !kode_file_create_folder(saveFolder))
	{
		Platform_Log("cannot make %s: %s", saveFolder, kode_error());
		return;
	}
	if (!kode_file_write_bytes(saveNewPath, saveBlock, sizeof(saveBlock)))
	{
		Platform_Log("cannot write %s: %s", saveNewPath, kode_error());
		return;
	}
	if (kode_file_exists(savePath) && !kode_file_delete(savePath))
	{
		Platform_Log("cannot replace %s: %s", savePath, kode_error());
		return;
	}
	if (!kode_file_rename(saveNewPath, "save.bin"))
		Platform_Log("cannot rename %s: %s", saveNewPath, kode_error());
}

void Platform_StorageRead(uint16_t offset, uint8_t* data, uint16_t length)
{
	if (offset + length > PLATFORM_STORAGE_SIZE)
	{
		memset(data, 0, length);
		return;
	}
	LoadSave();
	memcpy(data, saveBlock + offset, length);
}

void Platform_StorageWrite(uint16_t offset, const uint8_t* data, uint16_t length)
{
	if (offset + length > PLATFORM_STORAGE_SIZE)
		return;
	LoadSave();
	//bytes that are stored already cost nothing, as Platform.h promises
	if (memcmp(saveBlock + offset, data, length) == 0)
		return;
	memcpy(saveBlock + offset, data, length);
	WriteSave();
}

// ===========================================================================
// Starting up
// ===========================================================================

void Platform_Init(const char* appName)
{
	//the renderer, which brings the panel up in its own time: until it has, frames are dropped
	KodeDotScreen_Start(WINDOW_WIDTH, WINDOW_HEIGHT, KODEDOT_SCALE, KODEDOT_TOUCH_LR != 0, BACKLIGHT);
	//the game's first frames are worth waiting a moment for, rather than dropping them
	for (int i = 0; (i < 200) && !KodeDotScreen_Pixels(); i++)
		vTaskDelay(pdMS_TO_TICKS(10));

	display.init();

#if SCREENBUFFER
	screenBuffer.setColorDepth(SCREENBUFFER);
	screenBuffer.createSprite(WINDOW_WIDTH, WINDOW_HEIGHT);
#endif

	//kode.h's calls are for tasks, and want a stack in internal RAM, which xTaskCreate gives
	xTaskCreatePinnedToCore(AudioTask, "gameAudio", 4096, nullptr, 5, nullptr, 1);

	if (appName && *appName)
	{
		//The folder the game's files sit in, named the way the Gamebuino META and AKA builds name
		//theirs: the first word of the game's name and _embedded, so "Mazethingie v1.0" saves in
		//flash/Mazethingie_embedded. The first word only, because appName carries the version and a
		//save written by one version is meant to be read by the next
		size_t n = 0;
		while (appName[n] && (appName[n] != ' ') && (n < 16))
			n++;
		if (n)
		{
			snprintf(saveFolder, sizeof(saveFolder), "flash/%.*s_embedded", (int)n, appName);
			snprintf(savePath, sizeof(savePath), "%s/save.bin", saveFolder);
			snprintf(saveNewPath, sizeof(saveNewPath), "%s/save.new", saveFolder);
		}
	}
}

extern "C" void app_main(void)
{
	//kodeOS's layer first, always: every kode.h call after it asks the system's tasks, and the
	//renderer's first act asks AO_Display
	kode_init();
	Game_Setup();
	for (;;)
	{
		Game_Loop();
		//the game's own pace, the frame went out in Platform_PresentFrame
		vTaskDelay(1);
	}
}

#endif

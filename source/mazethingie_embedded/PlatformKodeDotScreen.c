//The Kode Dot's screen: kode-sdk's kscreen, LVGL on the glass, driven by an Active Object of its
//own, as kode-sdk's examples/display_lvgl does it. See PlatformKodeDotScreen.h.
//
//Why not kode.h's canvas: its calls draw one shape each, and a frame where everything changed (a
//level scrolling) is some fifteen thousand rectangles of a game pixel each. Here the game's frame
//is one picture, and a frame is one pass of the P4's pixel accelerator (PPA) that scales it three
//times into a second picture, which kscreen's frame object copies onto the glass, the accelerator
//again. Where the accelerator says no, the scaling is done by the CPU instead: still one loop
//over the pixels, not a call a rectangle.
//
//The game runs in its own task (app_main) and only touches the small picture. The handoff is a
//semaphore: KodeDotScreen_Begin takes it, KodeDotScreen_Present posts FRAME_SIG to this Active
//Object, which scales the picture, has LVGL show it and gives the semaphore back. Every lv_* call
//is made from this Active Object's thread, the only one LVGL may be called from.
//
//kode.h's touch calls are not used: their first call starts kode.h's own Active Object at the
//level this one runs at (KODE_PRIO_USER_GUI), and only one can have it. kscreen hears the touch
//panel anyway, so the pads are hit-tested here.
//
//Every device's sources sit in one folder, only the one being built compiles: the Kode Dot build
//defines PLATFORM_KODEDOT (platforms/kodedot/main/CMakeLists.txt)
#ifdef PLATFORM_KODEDOT

#include "PlatformKodeDotScreen.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "kode_sys.h"
#include "kscreen.h"

#define TAG "game.screen"

//the accelerator scales in sixteenths: three times is 48
#define SCALE_SIXTEENTHS(scale) ((uint16_t)((scale) * KSCREEN_SCALE_ONE))

enum GameScreenSignals
{
	GS_TICK_SIG = MAX_SIG,  //the render pass, kscreen's one-shot
	GS_FRAME_SIG            //the game's task has a frame ready in the small picture
};

typedef struct
{
	QActive super;
	kscreen_t screen;
	//the game's screen at its own size, and scaled for the glass (NULL when scale is 1)
	kscreen_pic_t* small;
	kscreen_pic_t* big;
	//the LVGL object that shows the picture on the glass
	lv_obj_t* frame;
	uint16_t w, h;
	uint8_t scale;
	bool pads;
	uint8_t brightness;
	//the accelerator refused a pass: the CPU scales from then on, said once in the log
	bool cpuScale;
} GameScreen;

//the queue and the stack, sized as kode_sys.h's one queue rule and the example say: one frame at
//a time from the game (the semaphore sees to that), the tick, and touch samples
static QEvtPtr l_queue[KQP_AO_QUEUE_LEN];
static StackType_t l_stack[KQP_AO_STACK_BYTES / sizeof(StackType_t)];

static GameScreen l_ao;
static QActive* const AO_GameScreen = &l_ao.super;

static QEvt const l_frameEvt = QEVT_INITIALIZER(GS_FRAME_SIG);

//the game's task waits on it for the renderer to be done with the last frame
static SemaphoreHandle_t l_free;
//the small picture's pixels, set once the panel is up
static uint16_t* volatile l_pixels;
//which pad a finger is on, 0 none, 1 L, 2 R
static volatile uint8_t l_pad;

static QState GameScreen_initial(GameScreen* const me, void const* const par);
static QState GameScreen_waiting(GameScreen* const me, QEvt const* const e);
static QState GameScreen_drawing(GameScreen* const me, QEvt const* const e);

// ===========================================================================
// What is on the glass
// ===========================================================================

//where the game's screen's top left corner is on the glass
static int32_t FrameX(GameScreen const* const me) { return (KODEDOT_GLASS_W - me->w * me->scale) / 2; }
static int32_t FrameY(GameScreen const* const me) { return (KODEDOT_GLASS_H - me->h * me->scale) / 2; }

//the top row of the pads: the middle of the bar under the game's screen
static int32_t PadY(GameScreen const* const me)
{
	const int32_t bottom = FrameY(me) + me->h * me->scale;
	return bottom + (KODEDOT_GLASS_H - bottom - KODEDOT_PAD_H) / 2;
}

static void PadCreate(lv_obj_t* parent, int32_t x, int32_t y, const char* text)
{
	lv_obj_t* const pad = lv_obj_create(parent);
	lv_obj_remove_style_all(pad);
	lv_obj_set_pos(pad, x, y);
	lv_obj_set_size(pad, KODEDOT_PAD_W, KODEDOT_PAD_H);
	lv_obj_set_style_bg_color(pad, lv_color_hex(0x484C48), 0);
	lv_obj_set_style_bg_opa(pad, LV_OPA_COVER, 0);
	lv_obj_set_style_radius(pad, 6, 0);
	lv_obj_remove_flag(pad, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_t* const label = lv_label_create(pad);
	lv_label_set_text(label, text);
	lv_obj_set_style_text_color(label, lv_color_white(), 0);
	lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
	lv_obj_center(label);
}

//the screen: black, the game's frame in the middle and the pads under it. Nothing here draws,
//LVGL marks what changed and the next render pass draws it
static bool UiBuild(GameScreen* const me)
{
	lv_obj_t* const scr = lv_screen_active();
	lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
	lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

	me->small = kscreen_pic_create(me->w, me->h);
	if (!me->small)
		return false;
	if (me->scale > 1)
	{
		me->big = kscreen_pic_create((uint16_t)(me->w * me->scale), (uint16_t)(me->h * me->scale));
		if (!me->big)
			return false;
	}
	me->frame = kscreen_frame_create(scr, me->big ? me->big : me->small);
	if (!me->frame)
		return false;
	lv_obj_set_pos(me->frame, FrameX(me), FrameY(me));

	if (me->pads)
	{
		PadCreate(scr, KODEDOT_PAD_MARGIN, PadY(me), "L");
		PadCreate(scr, KODEDOT_GLASS_W - KODEDOT_PAD_MARGIN - KODEDOT_PAD_W, PadY(me), "R");
	}
	l_pixels = (uint16_t*)me->small->buf.data;
	return true;
}

//The small picture scaled into the big one by the CPU, for when the accelerator will not: each
//game pixel scale x scale glass pixels, a row made once and copied for the rows under it
static void CpuScale(GameScreen* const me)
{
	const uint16_t* src = (const uint16_t*)me->small->buf.data;
	uint16_t* dst = (uint16_t*)me->big->buf.data;
	const uint32_t bigW = (uint32_t)me->w * me->scale;
	for (uint32_t y = 0; y < me->h; y++)
	{
		uint16_t* row = dst + (size_t)y * me->scale * bigW;
		uint16_t* out = row;
		for (uint32_t x = 0; x < me->w; x++)
		{
			const uint16_t c = src[y * me->w + x];
			for (uint8_t i = 0; i < me->scale; i++)
				*out++ = c;
		}
		for (uint8_t i = 1; i < me->scale; i++)
			memcpy(row + (size_t)i * bigW, row, bigW * sizeof(uint16_t));
	}
}

//the frame the game's task finished: onto the glass at the next render pass
static void FrameShow(GameScreen* const me)
{
	if (me->big)
	{
		kode_status_t rc = KODE_DENIED;
		if (!me->cpuScale)
			rc = kscreen_pic_scale(me->big, 0, 0, me->small, NULL, SCALE_SIXTEENTHS(me->scale));
		if (rc != KODE_OK)
		{
			if (!me->cpuScale)
				KLOG_W(TAG, "the accelerator did not scale the frame (%d): the CPU does from now on", (int)rc);
			me->cpuScale = true;
			CpuScale(me);
		}
	}
	lv_obj_invalidate(me->frame);
}

//a touch sample: which pad, if any, the finger is on
static void PadTouch(GameScreen const* const me, TouchEvt const* const t)
{
	uint8_t pad = 0;
	const int32_t y = PadY(me);
	if (me->pads && t->pressed && (t->y >= y) && (t->y < y + KODEDOT_PAD_H))
	{
		if ((t->x >= KODEDOT_PAD_MARGIN) && (t->x < KODEDOT_PAD_MARGIN + KODEDOT_PAD_W))
			pad = 1;
		else if ((t->x >= KODEDOT_GLASS_W - KODEDOT_PAD_MARGIN - KODEDOT_PAD_W) &&
		         (t->x < KODEDOT_GLASS_W - KODEDOT_PAD_MARGIN))
			pad = 2;
	}
	l_pad = pad;
}

// ===========================================================================
// The Active Object
// ===========================================================================

static QState GameScreen_initial(GameScreen* const me, void const* const par)
{
	(void)par;
	//subscribes to the panel's announcement, the repaint, the park, the critical battery and
	//the touch samples, then asks AO_Display whether the panel is there
	kscreen_start(&me->screen);
	return Q_TRAN(&GameScreen_waiting);
}

//what both states share: the battery notice, and the game's frames, which are only shown once
//the panel is up but always handed back, so the game's task never waits on a frame for nothing
static QState GameScreen_running(GameScreen* const me, QEvt const* const e)
{
	switch (e->sig)
	{
		case GS_FRAME_SIG:
			xSemaphoreGive(l_free);
			return Q_HANDLED();
		case POWER_CRITICAL_SIG:
			kscreen_critical(&me->screen, (PowerCriticalEvt const*)e);
			return Q_HANDLED();
		default:
			return Q_SUPER(&QHsm_top);
	}
}

//waiting for AO_Display's answer: LVGL is not started yet
static QState GameScreen_waiting(GameScreen* const me, QEvt const* const e)
{
	switch (e->sig)
	{
		case DISPLAY_STATE_SIG:
			if (kscreen_open(&me->screen, (DisplayStateEvt const*)e) != KODE_OK)
				return Q_HANDLED();
			if (!UiBuild(me))
			{
				KLOG_E(TAG, "no memory for the game's screen");
				return Q_HANDLED();
			}
			kode_sys_screen_brightness(me->brightness);
			return Q_TRAN(&GameScreen_drawing);
		default:
			return Q_SUPER(&GameScreen_running);
	}
}

//drawing: the render pass ticks and the game's frames are shown
static QState GameScreen_drawing(GameScreen* const me, QEvt const* const e)
{
	switch (e->sig)
	{
		//always to kscreen_tick, which arms the next one: a periodic tick would fill the queue
		//behind a slow frame, and a full queue asserts
		case GS_TICK_SIG:
			kscreen_tick(&me->screen);
			return Q_HANDLED();
		case GS_FRAME_SIG:
			FrameShow(me);
			xSemaphoreGive(l_free);
			return Q_HANDLED();
		case TOUCH_EVT_SIG:
			kscreen_touch(&me->screen, (TouchEvt const*)e);
			PadTouch(me, (TouchEvt const*)e);
			return Q_HANDLED();
		case DISPLAY_REPAINT_SIG:
			kscreen_repaint(&me->screen);
			return Q_HANDLED();
		case DISPLAY_PARK_SIG:
			kscreen_park(&me->screen, ((DisplayParkEvt const*)e)->seq);
			return Q_HANDLED();
		default:
			return Q_SUPER(&GameScreen_running);
	}
}

// ===========================================================================
// For the game's task
// ===========================================================================

void KodeDotScreen_Start(uint16_t w, uint16_t h, uint8_t scale, bool pads, uint8_t brightness)
{
	GameScreen* const me = &l_ao;
	memset(me, 0, sizeof(*me));
	me->w = w;
	me->h = h;
	me->scale = scale ? scale : 1;
	me->pads = pads;
	me->brightness = brightness;
	l_free = xSemaphoreCreateBinary();
	xSemaphoreGive(l_free);

	QActive_ctor(&me->super, Q_STATE_CAST(&GameScreen_initial));
	kscreen_ctor(&me->screen, &me->super, (enum_t)GS_TICK_SIG);
	QActive_setAttr(AO_GameScreen, TASK_NAME_ATTR, "game_screen");
	//the level the SDK keeps for a renderer: under every owner, above nothing that matters
	QACTIVE_START(AO_GameScreen, KODE_PRIO_USER_GUI, l_queue, Q_DIM(l_queue),
	              l_stack, sizeof(l_stack), (void*)0);
}

uint16_t* KodeDotScreen_Pixels(void)
{
	return l_pixels;
}

bool KodeDotScreen_Begin(uint32_t timeoutMs)
{
	if (!l_pixels)
		return false;
	return xSemaphoreTake(l_free, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

void KodeDotScreen_Present(void)
{
	//one frame at a time is ever in the queue, the semaphore sees to it; should the post still
	//not go in, the frame is dropped and the semaphore given back so the next one can go
	if (!QACTIVE_POST_X(AO_GameScreen, &l_frameEvt, 1U, (void*)0))
		xSemaphoreGive(l_free);
}

uint8_t KodeDotScreen_Pad(void)
{
	return l_pad;
}

#endif

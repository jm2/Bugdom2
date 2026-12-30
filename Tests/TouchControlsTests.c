//
// TouchControlsTests.c
// Unit tests for TouchControls.c: direct-touch device filtering, reveal/hide
// rules, menu pointer taps, gameplay buttons and stick, camera swipes, level
// feature sets, ghost-finger pruning, and layout safety across aspect ratios.
//

#include "touch_controls.h"
#include "sobjtypes.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)																\
	do {																		\
		if (!(cond)) {															\
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);	\
			exit(1);															\
		}																		\
	} while (0)

#define TOUCHSCREEN		((SDL_TouchID) 77)
#define LW				853.333f		// 16:9 logical width (480 tall)
#define LH				480.0f

static const TouchConfig kDefaultConfig =
{
	.overlayMode = kTouchOverlayMode_Auto,
	.stickMode = kTouchStick_Fixed,
	.opacity = kTouchOpacity_Medium,
	.scale = kTouchScale_Medium,
};

static const TouchButtonSpec* FindButton(const TouchLayout* layout, TouchControlId ctrl)
{
	for (int i = 0; i < layout->numButtons; i++)
	{
		if (layout->buttons[i].control == ctrl)
			return &layout->buttons[i];
	}
	return NULL;
}

static float NormX(const TouchLayout* layout, float lx) { return lx / layout->logicalWidth + 0.5f; }
static float NormY(const TouchLayout* layout, float ly) { return ly / layout->logicalHeight + 0.5f; }

static bool Down(TouchControllerState* st, const TouchConfig* cfg, const TouchLayout* layout, SDL_FingerID id, float lx, float ly)
{
	return TouchControls_HandleFingerDown(st, cfg, layout, TOUCHSCREEN, SDL_TOUCH_DEVICE_DIRECT, "Goodix Capacitive TouchScreen",
										  id, NormX(layout, lx), NormY(layout, ly));
}

static void Move(TouchControllerState* st, const TouchLayout* layout, SDL_FingerID id, float lx, float ly)
{
	TouchControls_HandleFingerMotion(st, layout, TOUCHSCREEN, SDL_TOUCH_DEVICE_DIRECT, "Goodix Capacitive TouchScreen",
									 id, NormX(layout, lx), NormY(layout, ly));
}

static void Up(TouchControllerState* st, const TouchLayout* layout, SDL_FingerID id)
{
	TouchControls_HandleFingerUp(st, layout, TOUCHSCREEN, id);
}

static void GameplayLayout(TouchLayout* layout, uint32_t features, const TouchConfig* cfg)
{
	TouchSafeInsets insets = {0};
	TouchControls_ComputeLayout(LW, LH, &insets, kTouchContext_Gameplay, features, cfg, layout);
}

static void MenuLayout(TouchLayout* layout, uint32_t features)
{
	TouchSafeInsets insets = {0};
	TouchControls_ComputeLayout(LW, LH, &insets, kTouchContext_Menu, features, &kDefaultConfig, layout);
}

/****************************/

static void TestDeviceFiltering(void)
{
	// Real touchscreens: phones, tablets, touchscreen laptops, Wayland, Wacom finger digitizers
	CHECK(TouchControls_IsDirectTouchDeviceAllowed(1, SDL_TOUCH_DEVICE_DIRECT, ""));
	CHECK(TouchControls_IsDirectTouchDeviceAllowed(2, SDL_TOUCH_DEVICE_DIRECT, NULL));
	CHECK(TouchControls_IsDirectTouchDeviceAllowed(3, SDL_TOUCH_DEVICE_DIRECT, "ELAN Touchscreen"));
	CHECK(TouchControls_IsDirectTouchDeviceAllowed(4, SDL_TOUCH_DEVICE_DIRECT, "Virtual core touch (seat0)"));
	CHECK(TouchControls_IsDirectTouchDeviceAllowed(5, SDL_TOUCH_DEVICE_DIRECT, "Wacom HID 5266 Finger"));
	CHECK(TouchControls_IsDirectTouchDeviceAllowed(6, SDL_TOUCH_DEVICE_DIRECT, "Wacom Pen and multitouch sensor Finger"));
	CHECK(TouchControls_IsDirectTouchDeviceAllowed(7, SDL_TOUCH_DEVICE_DIRECT, "Atmel maXTouch Controller"));

	// Synthetic and invalid IDs
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(0, SDL_TOUCH_DEVICE_DIRECT, ""));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(SDL_MOUSE_TOUCHID, SDL_TOUCH_DEVICE_DIRECT, "mouse_input"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(SDL_PEN_TOUCHID, SDL_TOUCH_DEVICE_DIRECT, "pen_input"));

	// Indirect surfaces: trackpads and controller touchpads
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(8, SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE, "Apple Trackpad"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(9, SDL_TOUCH_DEVICE_INDIRECT_RELATIVE, "Synaptics"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(10, SDL_TOUCH_DEVICE_INVALID, "Unknown"));

	// Misreported direct devices
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(11, SDL_TOUCH_DEVICE_DIRECT, "Elan Touchpad"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(12, SDL_TOUCH_DEVICE_DIRECT, "Sony DualSense Wireless Controller Touchpad"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(13, SDL_TOUCH_DEVICE_DIRECT, "Steam Deck Controller"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(14, SDL_TOUCH_DEVICE_DIRECT, "Wacom HID 5266 Pen"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(15, SDL_TOUCH_DEVICE_DIRECT, "Wacom Intuos BT M Pad"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(16, SDL_TOUCH_DEVICE_DIRECT, "pen"));
	CHECK(!TouchControls_IsDirectTouchDeviceAllowed(17, SDL_TOUCH_DEVICE_DIRECT, "Xbox Wireless Controller"));
}

static void TestRevealAndHide(void)
{
	TouchControllerState st;
	TouchLayout layout;
	GameplayLayout(&layout, kTouchFeatures_OnFoot, &kDefaultConfig);
	TouchControls_Reset(&st);

	const TouchButtonSpec* jump = FindButton(&layout, kTouchControl_Jump);
	CHECK(jump);

	// Rejected devices never reveal the overlay
	CHECK(!TouchControls_HandleFingerDown(&st, &kDefaultConfig, &layout, 9, SDL_TOUCH_DEVICE_INDIRECT_RELATIVE, "Synaptics",
										  1, NormX(&layout, jump->cx), NormY(&layout, jump->cy)));
	CHECK(!st.visible);

	// Motion never reveals
	Move(&st, &layout, 1, jump->cx, jump->cy);
	CHECK(!st.visible);

	// First tap on a hidden gameplay overlay only reveals it: no accidental jump
	CHECK(Down(&st, &kDefaultConfig, &layout, 1, jump->cx, jump->cy));
	CHECK(st.visible);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.jump);
	Up(&st, &layout, 1);

	// Now buttons work
	CHECK(Down(&st, &kDefaultConfig, &layout, 2, jump->cx, jump->cy));
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.jump);
	Up(&st, &layout, 2);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.jump);

	// Keyboard/gamepad input hides it at once
	TouchControls_HandleOtherDeviceInput(&st);
	CHECK(!st.visible);

	// Small mouse jitter doesn't hide; deliberate motion does
	CHECK(Down(&st, &kDefaultConfig, &layout, 3, 0, 0));
	Up(&st, &layout, 3);
	TouchControls_HandleMouseMotion(&st, 2, 1);
	CHECK(st.visible);
	TouchControls_HandleMouseMotion(&st, 8, 4);
	CHECK(!st.visible);

	// Overlay Off: gameplay touches are ignored...
	TouchConfig off = kDefaultConfig;
	off.overlayMode = kTouchOverlayMode_Off;
	TouchControls_Reset(&st);
	CHECK(!Down(&st, &off, &layout, 4, jump->cx, jump->cy));
	CHECK(!st.visible);

	// ...but menus still take taps so touch-only players can turn it back on
	TouchLayout menu;
	MenuLayout(&menu, 0);
	CHECK(Down(&st, &off, &menu, 5, 10, 10));
	Up(&st, &menu, 5);
	TouchControls_Evaluate(&st, &off, &menu);
	CHECK(st.output.pointerClick);
}

static void TestMenuPointer(void)
{
	TouchControllerState st;
	TouchLayout layout;
	MenuLayout(&layout, kTouchFeature_MenuBack);
	TouchControls_Reset(&st);

	// Taps work immediately in menus (nothing hidden to press by accident)
	CHECK(Down(&st, &kDefaultConfig, &layout, 1, -40, 25));
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.pointerActive);
	CHECK(st.output.pointerMoved);
	CHECK(!st.output.pointerClick);
	CHECK(fabsf(st.output.pointerX - -40) < 0.5f && fabsf(st.output.pointerY - 25) < 0.5f);

	// Holding still reports no motion
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.pointerMoved);

	// Release without travel = one click, exactly once
	Up(&st, &layout, 1);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.pointerClick);
	CHECK(!st.output.pointerActive);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.pointerClick);

	// Down and up within one frame still clicks, with the pointer moved there
	CHECK(Down(&st, &kDefaultConfig, &layout, 2, 100, -60));
	Up(&st, &layout, 2);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.pointerMoved && st.output.pointerClick);
	CHECK(fabsf(st.output.pointerX - 100) < 0.5f);

	// A tap followed by a new touch in the same frame clicks where the tap lifted,
	// then reports the new finger's position on the next evaluation
	CHECK(Down(&st, &kDefaultConfig, &layout, 5, -120, 40));
	Up(&st, &layout, 5);
	CHECK(Down(&st, &kDefaultConfig, &layout, 6, 150, -30));
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.pointerClick);
	CHECK(fabsf(st.output.pointerX - -120) < 0.5f && fabsf(st.output.pointerY - 40) < 0.5f);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.pointerClick && st.output.pointerMoved);
	CHECK(fabsf(st.output.pointerX - 150) < 0.5f && fabsf(st.output.pointerY - -30) < 0.5f);
	Move(&st, &layout, 6, 600, 600);				// drag away so lifting doesn't click
	Up(&st, &layout, 6);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.pointerClick);

	// Dragging hovers, but releasing after a long drag doesn't click
	CHECK(Down(&st, &kDefaultConfig, &layout, 3, 0, 0));
	Move(&st, &layout, 3, 0, 60);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.pointerMoved);
	CHECK(fabsf(st.output.pointerY - 60) < 0.5f);
	Up(&st, &layout, 3);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.pointerClick);

	// Back leaf
	const TouchButtonSpec* back = FindButton(&layout, kTouchControl_Back);
	CHECK(back);
	CHECK(back->spriteId == TOUCH_SObjType_Back);
	CHECK(back->cx < 0 && back->cy > 0);			// bottom-left
	CHECK(Down(&st, &kDefaultConfig, &layout, 4, back->cx, back->cy));
	Up(&st, &layout, 4);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.back);
	CHECK(!st.output.pointerClick);					// a button press is not also a click

	// No Back leaf when the menu can't go back, and never a stick in menus
	TouchLayout root;
	MenuLayout(&root, 0);
	CHECK(!FindButton(&root, kTouchControl_Back));
	CHECK(!root.stick.enabled);
}

static void TestGameplayButtonsAndStick(void)
{
	TouchControllerState st;
	TouchLayout layout;
	GameplayLayout(&layout, kTouchFeatures_OnFoot, &kDefaultConfig);
	TouchControls_Reset(&st);
	st.visible = true;

	struct { TouchControlId ctrl; int sprite; } expect[] =
	{
		{kTouchControl_Jump,	TOUCH_SObjType_Jump},
		{kTouchControl_Kick,	TOUCH_SObjType_Kick},
		{kTouchControl_Pickup,	TOUCH_SObjType_Pickup},
		{kTouchControl_Buddy,	TOUCH_SObjType_Buddy},
		{kTouchControl_Camera,	TOUCH_SObjType_Camera},
		{kTouchControl_Pause,	TOUCH_SObjType_Pause},
	};

	for (size_t i = 0; i < sizeof(expect) / sizeof(expect[0]); i++)
	{
		const TouchButtonSpec* b = FindButton(&layout, expect[i].ctrl);
		CHECK(b);
		CHECK(b->spriteId == expect[i].sprite);

		// Each button's center hits that button and nothing else
		SDL_FingerID id = 10 + (SDL_FingerID) i;
		CHECK(Down(&st, &kDefaultConfig, &layout, id, b->cx, b->cy));
		TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
		for (int c = kTouchControl_None + 1; c < NUM_TOUCH_CONTROLS; c++)
			CHECK(st.controlPressed[c] == (c == (int) expect[i].ctrl));
		Up(&st, &layout, id);
		TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	}

	// Jump is the biggest, bottom-right
	const TouchButtonSpec* jump = FindButton(&layout, kTouchControl_Jump);
	for (int i = 0; i < layout.numButtons; i++)
		CHECK(layout.buttons[i].diameter <= jump->diameter);
	CHECK(jump->cx > 0 && jump->cy > 0);

	// Same-frame tap is latched
	CHECK(Down(&st, &kDefaultConfig, &layout, 30, jump->cx, jump->cy));
	Up(&st, &layout, 30);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.jump);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(!st.output.jump);

	// Fixed stick: full deflection forward (screen up = negative Y)
	const TouchStickSpec* stick = &layout.stick;
	CHECK(stick->enabled && !stick->floating);
	CHECK(stick->restX < 0 && stick->restY > 0);
	CHECK(Down(&st, &kDefaultConfig, &layout, 40, stick->restX, stick->restY));
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.moveX == 0 && st.output.moveY == 0);
	Move(&st, &layout, 40, stick->restX, stick->restY - stick->inputTravel * 2);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.moveY < -0.99f);
	CHECK(fabsf(st.output.moveX) < 0.01f);

	// Small wobble stays in the dead zone
	Move(&st, &layout, 40, stick->restX + stick->inputTravel * 0.08f, stick->restY);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.moveX == 0);

	// Stick + jump at once (walk and jump)
	CHECK(Down(&st, &kDefaultConfig, &layout, 41, jump->cx, jump->cy));
	Move(&st, &layout, 40, stick->restX + stick->inputTravel, stick->restY);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.jump);
	CHECK(st.output.moveX > 0.99f);
	Up(&st, &layout, 41);

	// Releasing the stick recenters it
	Up(&st, &layout, 40);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.moveX == 0 && st.output.moveY == 0);
	CHECK(!st.stickFingerActive);
}

static void TestFloatingStick(void)
{
	TouchConfig cfg = kDefaultConfig;
	cfg.stickMode = kTouchStick_Floating;

	TouchControllerState st;
	TouchLayout layout;
	GameplayLayout(&layout, kTouchFeatures_OnFoot, &cfg);
	TouchControls_Reset(&st);
	st.visible = true;
	CHECK(layout.stick.floating);

	// The stick appears under the thumb, anywhere on the lower left
	float ax = layout.stick.zoneMinX + 30;
	float ay = layout.stick.zoneMaxY - 40;
	CHECK(Down(&st, &cfg, &layout, 1, ax, ay));
	CHECK(st.stickFingerActive);
	CHECK(fabsf(st.stickAnchorX - ax) < 0.5f && fabsf(st.stickAnchorY - ay) < 0.5f);
	Move(&st, &layout, 1, ax - layout.stick.inputTravel, ay);
	TouchControls_Evaluate(&st, &cfg, &layout);
	CHECK(st.output.moveX < -0.99f);
	Up(&st, &layout, 1);

	// The right half is never claimed by the stick
	CHECK(Down(&st, &cfg, &layout, 2, 60, 100));
	CHECK(!st.stickFingerActive);
	Up(&st, &layout, 2);

	// On a hidden overlay, the revealing touch already walks
	TouchControls_Reset(&st);
	CHECK(Down(&st, &cfg, &layout, 3, ax, ay));
	CHECK(st.visible && st.stickFingerActive);
	Move(&st, &layout, 3, ax, ay + layout.stick.inputTravel);
	TouchControls_Evaluate(&st, &cfg, &layout);
	CHECK(st.output.moveY > 0.99f);
}

static void TestCameraSwipe(void)
{
	TouchControllerState st;
	TouchLayout layout;
	GameplayLayout(&layout, kTouchFeatures_OnFoot, &kDefaultConfig);
	TouchControls_Reset(&st);
	st.visible = true;

	// Drag on open ground to the right of center
	CHECK(Down(&st, &kDefaultConfig, &layout, 1, 60, 20));
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.cameraSwipeDX == 0);
	Move(&st, &layout, 1, 90, 25);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(fabsf(st.output.cameraSwipeDX - 30) < 0.5f);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.cameraSwipeDX == 0);				// deltas, not absolute positions
	Move(&st, &layout, 1, 70, 25);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(fabsf(st.output.cameraSwipeDX + 20) < 0.5f);
	Up(&st, &layout, 1);

	// Disabled: the same drag does nothing
	GameplayLayout(&layout, kTouchFeatures_OnFoot & ~kTouchFeature_CameraSwipe, &kDefaultConfig);
	CHECK(Down(&st, &kDefaultConfig, &layout, 2, 60, 20));
	Move(&st, &layout, 2, 120, 20);
	TouchControls_Evaluate(&st, &kDefaultConfig, &layout);
	CHECK(st.output.cameraSwipeDX == 0);
	Up(&st, &layout, 2);
}

static void TestLevelFeatureSets(void)
{
	TouchLayout layout;

	// Tunnels: steer and pause, nothing else
	GameplayLayout(&layout, kTouchFeatures_Tunnel, &kDefaultConfig);
	CHECK(layout.stick.enabled);
	CHECK(layout.numButtons == 1);
	CHECK(FindButton(&layout, kTouchControl_Pause));

	// Balsa plane: fire and bomb sprites on the kick/pickup needs, fire in the thumb spot
	GameplayLayout(&layout, kTouchFeatures_Plane, &kDefaultConfig);
	const TouchButtonSpec* fire = FindButton(&layout, kTouchControl_Kick);
	const TouchButtonSpec* bomb = FindButton(&layout, kTouchControl_Pickup);
	CHECK(fire && fire->spriteId == TOUCH_SObjType_Fire);
	CHECK(bomb && bomb->spriteId == TOUCH_SObjType_Bomb);
	CHECK(!FindButton(&layout, kTouchControl_Jump));
	CHECK(!FindButton(&layout, kTouchControl_Buddy));
	CHECK(!FindButton(&layout, kTouchControl_Camera));
	CHECK(fire->cx > bomb->cx);

	// No buddy bug yet: no buddy button
	GameplayLayout(&layout, kTouchFeatures_OnFoot & ~kTouchFeature_Buddy, &kDefaultConfig);
	CHECK(!FindButton(&layout, kTouchControl_Buddy));
	CHECK(FindButton(&layout, kTouchControl_Jump));
}

static void TestContextSwitchAndPruning(void)
{
	TouchControllerState st;
	TouchLayout game, menu;
	GameplayLayout(&game, kTouchFeatures_OnFoot, &kDefaultConfig);
	MenuLayout(&menu, kTouchFeature_MenuBack);
	TouchControls_Reset(&st);
	st.visible = true;
	st.lastContext = kTouchContext_Gameplay;

	// Pausing while holding the stick drops it; nothing leaks into the menu
	CHECK(Down(&st, &kDefaultConfig, &game, 1, game.stick.restX, game.stick.restY));
	TouchControls_Evaluate(&st, &kDefaultConfig, &game);
	CHECK(st.stickFingerActive);
	TouchControls_Evaluate(&st, &kDefaultConfig, &menu);
	CHECK(!st.stickFingerActive);
	Up(&st, &menu, 1);
	TouchControls_Evaluate(&st, &kDefaultConfig, &menu);
	CHECK(!st.output.pointerClick);

	// The frame that opens the pause menu: syncing the context before the frame's
	// touches drops the held gameplay Pause finger but keeps a tap in the new menu
	TouchControls_Evaluate(&st, &kDefaultConfig, &game);
	const TouchButtonSpec* pause = FindButton(&game, kTouchControl_Pause);
	CHECK(pause);
	CHECK(Down(&st, &kDefaultConfig, &game, 3, pause->cx, pause->cy));
	TouchControls_Evaluate(&st, &kDefaultConfig, &game);
	CHECK(st.output.pause);
	TouchControls_SyncContext(&st, &menu);
	CHECK(Down(&st, &kDefaultConfig, &menu, 4, 80, -20));
	Up(&st, &menu, 4);
	TouchControls_Evaluate(&st, &kDefaultConfig, &menu);
	CHECK(st.output.pointerClick);
	CHECK(fabsf(st.output.pointerX - 80) < 0.5f && fabsf(st.output.pointerY - -20) < 0.5f);
	Up(&st, &menu, 3);								// the dropped Pause finger lifts: no click
	TouchControls_Evaluate(&st, &kDefaultConfig, &menu);
	CHECK(!st.output.pointerClick && !st.output.back);

	// A finger the OS stops reporting is pruned after the grace period, without a click
	CHECK(Down(&st, &kDefaultConfig, &menu, 2, 0, 0));
	TouchLiveFinger live = { TOUCHSCREEN, 2 };
	TouchControls_PruneMissingFingers(&st, &live, 1, 3);
	CHECK(st.fingers[0].active || st.fingers[1].active);
	for (int i = 0; i < 4; i++)
		TouchControls_PruneMissingFingers(&st, NULL, 0, 3);
	for (int i = 0; i < TOUCH_MAX_FINGERS; i++)
		CHECK(!st.fingers[i].active);
	TouchControls_Evaluate(&st, &kDefaultConfig, &menu);
	CHECK(!st.output.pointerClick);
	CHECK(!st.output.pointerActive);

	// ClearFingers (focus loss, backgrounding) keeps visibility but releases everything
	CHECK(Down(&st, &kDefaultConfig, &game, 3, game.stick.restX, game.stick.restY));
	TouchControls_ClearFingers(&st);
	CHECK(st.visible);
	CHECK(!st.stickFingerActive);
}

static void TestLayoutSafety(void)
{
	const float aspects[] = { 4.0f / 3.0f, 16.0f / 10.0f, 16.0f / 9.0f, 19.5f / 9.0f, 21.0f / 9.0f };
	const TouchSafeInsets notch = { 0.06f, 0.06f, 0.0f, 0.04f };
	const uint32_t featureSets[] = { kTouchFeatures_OnFoot, kTouchFeatures_Plane, kTouchFeatures_Tunnel };

	for (size_t a = 0; a < sizeof(aspects) / sizeof(aspects[0]); a++)
	for (int scale = 0; scale < NUM_TOUCH_SCALE_LEVELS; scale++)
	for (int withNotch = 0; withNotch < 2; withNotch++)
	for (size_t f = 0; f < sizeof(featureSets) / sizeof(featureSets[0]); f++)
	{
		TouchConfig cfg = kDefaultConfig;
		cfg.scale = (uint8_t) scale;

		float lw = 480.0f * aspects[a];
		TouchLayout layout;
		TouchControls_ComputeLayout(lw, 480.0f, withNotch ? &notch : NULL, kTouchContext_Gameplay, featureSets[f], &cfg, &layout);

		float halfW = lw * 0.5f;
		float notchL = withNotch ? lw * notch.left : 0;
		float notchR = withNotch ? lw * notch.right : 0;

		for (int i = 0; i < layout.numButtons; i++)
		{
			const TouchButtonSpec* b = &layout.buttons[i];
			float r = b->diameter * 0.5f;

			// On screen and out of the notch
			CHECK(b->cx - r >= -halfW + notchL - 0.5f);
			CHECK(b->cx + r <= halfW - notchR + 0.5f);
			CHECK(b->cy - r >= -240.0f - 0.5f);
			CHECK(b->cy + r <= 240.0f + 0.5f);

			// Hit area at least as big as the art
			CHECK(b->hitRadius >= r);

			// No two buttons overlap
			for (int j = i + 1; j < layout.numButtons; j++)
			{
				const TouchButtonSpec* o = &layout.buttons[j];
				float dx = b->cx - o->cx;
				float dy = b->cy - o->cy;
				CHECK(sqrtf(dx * dx + dy * dy) >= r + o->diameter * 0.5f - 0.5f);
			}

			// No button overlaps the stick
			float sr = layout.stick.ringDiameter * 0.5f;
			float dx = b->cx - layout.stick.restX;
			float dy = b->cy - layout.stick.restY;
			CHECK(sqrtf(dx * dx + dy * dy) >= r + sr);
		}

		// Stick on screen, out of the notch
		float sr = layout.stick.ringDiameter * 0.5f;
		CHECK(layout.stick.restX - sr >= -halfW + notchL - 0.5f);
		CHECK(layout.stick.restY + sr <= 240.0f + 0.5f);
		CHECK(layout.stick.inputTravel >= layout.stick.maxTravel);
	}
}

static void TestAppearance(void)
{
	for (int level = 0; level < NUM_TOUCH_OPACITY_LEVELS; level++)
	{
		float idle = TouchControls_GetOpacityAlpha((uint8_t) level, false);
		float pressed = TouchControls_GetOpacityAlpha((uint8_t) level, true);
		CHECK(idle > 0.2f && idle <= 1.0f);
		CHECK(pressed > idle && pressed <= 1.0f);
	}
	CHECK(TouchControls_GetOpacityAlpha(kTouchOpacity_Low, false) < TouchControls_GetOpacityAlpha(kTouchOpacity_High, false));

	CHECK(TouchControls_GetScaleMultiplier(kTouchScale_Small) < TouchControls_GetScaleMultiplier(kTouchScale_Medium));
	CHECK(TouchControls_GetScaleMultiplier(kTouchScale_Medium) < TouchControls_GetScaleMultiplier(kTouchScale_Large));

	// Phones default to large buttons; tablets and computers to medium
	CHECK(TouchControls_ResolveDefaultScale(true, false) == kTouchScale_Large);
	CHECK(TouchControls_ResolveDefaultScale(true, true) == kTouchScale_Medium);
	CHECK(TouchControls_ResolveDefaultScale(false, true) == kTouchScale_Medium);
}

int main(void)
{
	TestDeviceFiltering();
	TestRevealAndHide();
	TestMenuPointer();
	TestGameplayButtonsAndStick();
	TestFloatingStick();
	TestCameraSwipe();
	TestLevelFeatureSets();
	TestContextSwitchAndPruning();
	TestLayoutSafety();
	TestAppearance();
	printf("TouchControlsTests: all passed\n");
	return 0;
}

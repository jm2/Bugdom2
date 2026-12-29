//
// TouchControls.c
// Layout, direct-touch filtering, and finger state machine for Bugdom 2's
// touch overlay. See touch_controls.h.
//

#include "touch_controls.h"
#include "sobjtypes.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

static float ClampFloat(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static bool ContainsCaseInsensitive(const char* haystack, const char* needle)
{
	if (!haystack || !needle || !needle[0])
		return false;
	for (const char* h = haystack; *h; h++)
	{
		const char* p = h;
		const char* q = needle;
		while (*p && *q && tolower((unsigned char) *p) == tolower((unsigned char) *q))
		{
			p++;
			q++;
		}
		if (*q == '\0')
			return true;
	}
	return false;
}

static bool EqualsCaseInsensitive(const char* a, const char* b)
{
	if (!a || !b)
		return false;
	while (*a && *b)
	{
		if (tolower((unsigned char) *a) != tolower((unsigned char) *b))
			return false;
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

static bool ContainsWordCaseInsensitive(const char* haystack, const char* word)
{
	if (!haystack || !word || !word[0])
		return false;
	size_t wlen = strlen(word);
	for (const char* h = haystack; *h; h++)
	{
		bool startBoundary = (h == haystack) || !isalnum((unsigned char) h[-1]);
		if (!startBoundary)
			continue;
		size_t i = 0;
		while (i < wlen && h[i] && tolower((unsigned char) h[i]) == tolower((unsigned char) word[i]))
			i++;
		if (i == wlen && (!h[i] || !isalnum((unsigned char) h[i])))
			return true;
	}
	return false;
}

/****************************/
/*    STATE MANAGEMENT      */
/****************************/

void TouchControls_Reset(TouchControllerState* state)
{
	if (!state)
		return;
	memset(state, 0, sizeof(*state));
}

void TouchControls_ClearFingers(TouchControllerState* state)
{
	if (!state)
		return;
	state->stickFingerActive = false;
	state->stickTouchId = 0;
	state->stickFingerId = 0;
	state->stickX = 0.0f;
	state->stickY = 0.0f;
	state->pointerMovedPending = false;
	state->pointerClickPending = false;
	memset(state->fingers, 0, sizeof(state->fingers));
	memset(state->controlPressed, 0, sizeof(state->controlPressed));
	memset(state->latchedControlPressed, 0, sizeof(state->latchedControlPressed));
	memset(&state->output, 0, sizeof(state->output));
}

void TouchControls_Hide(TouchControllerState* state)
{
	if (!state)
		return;
	state->visible = false;
	state->mouseMotionAccum = 0.0f;
	TouchControls_ClearFingers(state);
}

/****************************/
/*    DEVICE FILTERING      */
/****************************/

bool TouchControls_IsDirectTouchDeviceAllowed(SDL_TouchID touchID, SDL_TouchDeviceType deviceType, const char* deviceName)
{
	if (touchID == 0 || touchID == SDL_MOUSE_TOUCHID || touchID == SDL_PEN_TOUCHID)
		return false;

	// Reject trackpads (laptops, Chromebooks, iPad keyboards) and indirect
	// controller surfaces (Steam Controller, DualSense touchpads).
	if (deviceType != SDL_TOUCH_DEVICE_DIRECT)
		return false;

	// Guard against controllers, trackpads, and pens whose drivers misreport
	// themselves as direct touch. Don't block "virtual" (SDL's Wayland touch is
	// named "Virtual core touch") or "wacom" (2-in-1 laptops use Wacom finger
	// digitizers named like "Wacom HID ... Finger").
	if (deviceName && deviceName[0] != '\0')
	{
		if (EqualsCaseInsensitive(deviceName, "pen") || EqualsCaseInsensitive(deviceName, "pen_input"))
			return false;

		static const char* const kBlockedSubstrings[] =
		{
			"touchpad", "trackpad", "clickpad",
			"steam", "valve", "dualsense",
			"dualshock", "playstation", "wireless controller",
			"game controller", "pro controller", "xbox",
			"gamepad", "joystick", "stylus",
			"eraser", "mouse", "intuos",
			"bamboo",
		};

		for (size_t i = 0; i < sizeof(kBlockedSubstrings) / sizeof(kBlockedSubstrings[0]); i++)
		{
			if (ContainsCaseInsensitive(deviceName, kBlockedSubstrings[i]))
				return false;
		}

		// Reject standalone pen nodes ("Wacom HID 5266 Pen") but allow combo
		// digitizers whose finger node is named "... Pen and multitouch sensor Finger".
		if (ContainsWordCaseInsensitive(deviceName, "pen") && !ContainsWordCaseInsensitive(deviceName, "finger"))
			return false;
	}

	return true;
}

/****************************/
/*    APPEARANCE            */
/****************************/

float TouchControls_GetOpacityAlpha(uint8_t opacityLevel, bool pressed)
{
	switch (opacityLevel)
	{
		case kTouchOpacity_Low:		return pressed ? 0.85f : 0.40f;
		case kTouchOpacity_High:	return pressed ? 1.00f : 0.85f;
		case kTouchOpacity_Medium:
		default:					return pressed ? 0.95f : 0.62f;
	}
}

float TouchControls_GetScaleMultiplier(uint8_t scaleLevel)
{
	switch (scaleLevel)
	{
		case kTouchScale_Small:		return 0.85f;
		case kTouchScale_Large:		return 1.15f;
		case kTouchScale_Medium:
		default:					return 1.00f;
	}
}

uint8_t TouchControls_ResolveDefaultScale(bool isMobilePlatform, bool isTabletOrDesktopFormFactor)
{
	if (isMobilePlatform && !isTabletOrDesktopFormFactor)
		return kTouchScale_Large;
	return kTouchScale_Medium;
}

uint8_t TouchControls_GetDefaultScale(void)
{
#if defined(__ANDROID__)
	bool largeScreen = SDL_IsTablet() || SDL_IsChromebook() || SDL_IsDeXMode();
	return TouchControls_ResolveDefaultScale(true, largeScreen);
#elif defined(__IOS__)
	return TouchControls_ResolveDefaultScale(true, SDL_IsTablet());
#else
	return TouchControls_ResolveDefaultScale(false, true);
#endif
}

/****************************/
/*    LAYOUT                */
/****************************/

static void AddButton(TouchLayout* layout, TouchControlId control, int spriteId,
					  float cx, float cy, float diameter, float hitScale)
{
	if (layout->numButtons >= TOUCH_MAX_LAYOUT_BUTTONS)
		return;
	TouchButtonSpec* b = &layout->buttons[layout->numButtons++];
	b->control = control;
	b->spriteId = spriteId;
	b->cx = cx;
	b->cy = cy;
	b->diameter = diameter;
	b->hitRadius = diameter * 0.5f * hitScale;
}

void TouchControls_ComputeLayout(float logicalWidth, float logicalHeight,
								 const TouchSafeInsets* insets,
								 TouchContext context, uint32_t features,
								 const TouchConfig* config,
								 TouchLayout* outLayout)
{
	if (!outLayout)
		return;
	memset(outLayout, 0, sizeof(*outLayout));

	float lw = logicalWidth > 1.0f ? logicalWidth : 640.0f;
	float lh = logicalHeight > 1.0f ? logicalHeight : 480.0f;

	float inLeft	= insets ? ClampFloat(insets->left, 0.0f, 0.40f) : 0.0f;
	float inRight	= insets ? ClampFloat(insets->right, 0.0f, 0.40f) : 0.0f;
	float inTop		= insets ? ClampFloat(insets->top, 0.0f, 0.40f) : 0.0f;
	float inBottom	= insets ? ClampFloat(insets->bottom, 0.0f, 0.40f) : 0.0f;

	// Safe rectangle in centered logical coordinates. The OS insets (notches,
	// rounded corners, home indicator) are applied first, then a small margin.
	const float padX = 8.0f;
	const float padTop = 8.0f;
	const float padBottom = 12.0f;
	float safeLeft		= -lw * 0.5f + lw * inLeft + padX;
	float safeRight		=  lw * 0.5f - lw * inRight - padX;
	float safeTop		= -lh * 0.5f + lh * inTop + padTop;
	float safeBottom	=  lh * 0.5f - lh * inBottom - padBottom;

	if (safeRight <= safeLeft + 100.0f)
	{
		safeLeft = -lw * 0.5f + 8.0f;
		safeRight = lw * 0.5f - 8.0f;
	}
	if (safeBottom <= safeTop + 100.0f)
	{
		safeTop = -lh * 0.5f + 8.0f;
		safeBottom = lh * 0.5f - 8.0f;
	}

	float s = TouchControls_GetScaleMultiplier(config ? config->scale : kTouchScale_Medium);

	// Keep stick and action cluster from colliding on narrow 4:3 screens.
	float maxScaleForWidth = (safeRight - safeLeft) / 520.0f;
	if (maxScaleForWidth < s)
		s = ClampFloat(maxScaleForWidth, 0.65f, s);

	outLayout->context		= context;
	outLayout->features		= features;
	outLayout->logicalWidth	= lw;
	outLayout->logicalHeight= lh;
	outLayout->safeLeft		= safeLeft;
	outLayout->safeRight	= safeRight;
	outLayout->safeTop		= safeTop;
	outLayout->safeBottom	= safeBottom;

	if (context == kTouchContext_Menu)
	{
		// Bugdom 2's menus already follow the mouse, so taps drive a virtual
		// pointer. Only a Back leaf is needed, tucked into the bottom-left corner.
		if (features & kTouchFeature_MenuBack)
		{
			AddButton(outLayout, kTouchControl_Back, TOUCH_SObjType_Back,
					  safeLeft + 34.0f * s, safeBottom - 32.0f * s, 60.0f * s, 1.15f);
		}
		return;
	}

			/* MOVEMENT STICK (LEFT) */

	TouchStickSpec* st = &outLayout->stick;
	st->enabled			= true;
	st->floating		= config && config->stickMode == kTouchStick_Floating;
	st->ringDiameter	= 128.0f * s;
	st->nubDiameter		= 64.0f * s;
	st->maxTravel		= 44.0f * s;
	st->inputTravel		= 56.0f * s;			// Skip walks; full speed shouldn't need a long thumb throw
	st->restX			= safeLeft + st->ringDiameter * 0.5f + 22.0f * s;
	st->restY			= safeBottom - st->ringDiameter * 0.5f - 10.0f * s;
	st->claimRadius		= 100.0f * s;
	st->zoneMinX		= safeLeft + st->ringDiameter * 0.45f;
	st->zoneMaxX		= -lw * 0.06f;
	if (st->zoneMaxX < st->zoneMinX + 40.0f)
		st->zoneMaxX = st->zoneMinX + 40.0f;
	st->zoneMinY		= safeTop + 120.0f * s;		// leave the health/lives HUD alone
	st->zoneMaxY		= safeBottom - st->ringDiameter * 0.45f;
	if (st->zoneMaxY < st->zoneMinY + 20.0f)
		st->zoneMinY = st->zoneMaxY - 20.0f;

			/* ACTION CLUSTER (BOTTOM RIGHT) */

	const bool plane = (features & kTouchFeature_PlaneWeapons) != 0;

	if (features & kTouchFeature_Jump)
	{
		AddButton(outLayout, kTouchControl_Jump, TOUCH_SObjType_Jump,
				  safeRight - 48.0f * s, safeBottom - 48.0f * s, 92.0f * s, 1.12f);
	}

	if (features & kTouchFeature_Kick)
	{
		if (plane)		// Fire takes the prime thumb spot when flying
			AddButton(outLayout, kTouchControl_Kick, TOUCH_SObjType_Fire,
					  safeRight - 48.0f * s, safeBottom - 48.0f * s, 92.0f * s, 1.12f);
		else
			AddButton(outLayout, kTouchControl_Kick, TOUCH_SObjType_Kick,
					  safeRight - 146.0f * s, safeBottom - 38.0f * s, 74.0f * s, 1.12f);
	}

	if (features & kTouchFeature_Pickup)
	{
		if (plane)
			AddButton(outLayout, kTouchControl_Pickup, TOUCH_SObjType_Bomb,
					  safeRight - 146.0f * s, safeBottom - 38.0f * s, 74.0f * s, 1.12f);
		else
			AddButton(outLayout, kTouchControl_Pickup, TOUCH_SObjType_Pickup,
					  safeRight - 120.0f * s, safeBottom - 124.0f * s, 66.0f * s, 1.12f);
	}

	if (features & kTouchFeature_Buddy)
	{
		AddButton(outLayout, kTouchControl_Buddy, TOUCH_SObjType_Buddy,
				  safeRight - 36.0f * s, safeBottom - 146.0f * s, 60.0f * s, 1.12f);
	}

			/* UTILITIES */

	// The HUD occupies the top-left and top-right corners, so Pause sits at the
	// top center and the camera toggle on the right edge above the cluster.
	AddButton(outLayout, kTouchControl_Pause, TOUCH_SObjType_Pause,
			  0.0f, safeTop + 26.0f * s, 50.0f * s, 1.2f);

	if (features & kTouchFeature_Camera)
	{
		AddButton(outLayout, kTouchControl_Camera, TOUCH_SObjType_Camera,
				  safeRight - 30.0f * s, safeBottom - 226.0f * s, 52.0f * s, 1.15f);
	}
}

/****************************/
/*    FINGER TRACKING       */
/****************************/

static void NormToLogical(const TouchLayout* layout, float normX, float normY, float* outLx, float* outLy)
{
	*outLx = (normX - 0.5f) * layout->logicalWidth;
	*outLy = (normY - 0.5f) * layout->logicalHeight;
}

static TouchControlId HitTestButton(const TouchLayout* layout, float lx, float ly)
{
	int bestBtn = -1;
	float bestDistSq = 1e30f;
	for (int b = 0; b < layout->numButtons; b++)
	{
		const TouchButtonSpec* btn = &layout->buttons[b];
		float dx = lx - btn->cx;
		float dy = ly - btn->cy;
		float distSq = dx * dx + dy * dy;
		if (distSq <= btn->hitRadius * btn->hitRadius && distSq < bestDistSq)
		{
			bestDistSq = distSq;
			bestBtn = b;
		}
	}
	if (bestBtn >= 0)
	{
		TouchControlId ctrl = layout->buttons[bestBtn].control;
		if (ctrl > kTouchControl_None && ctrl < NUM_TOUCH_CONTROLS)
			return ctrl;
	}
	return kTouchControl_None;
}

static bool TryClaimStick(TouchControllerState* state, const TouchLayout* layout,
						  SDL_TouchID touchID, SDL_FingerID fingerID, float lx, float ly)
{
	if (!layout || !layout->stick.enabled || state->stickFingerActive)
		return false;

	const TouchStickSpec* st = &layout->stick;
	bool claim;

	if (st->floating)
		claim = lx <= st->zoneMaxX && ly >= st->zoneMinY - 30.0f;
	else
		claim = (lx - st->restX) * (lx - st->restX) + (ly - st->restY) * (ly - st->restY) <= st->claimRadius * st->claimRadius;

	if (!claim)
		return false;

	state->stickFingerActive = true;
	state->stickTouchId = touchID;
	state->stickFingerId = fingerID;
	state->stickAnchorX = st->floating ? ClampFloat(lx, st->zoneMinX, st->zoneMaxX) : st->restX;
	state->stickAnchorY = st->floating ? ClampFloat(ly, st->zoneMinY, st->zoneMaxY) : st->restY;
	return true;
}

static TouchFingerSlot* FindFinger(TouchControllerState* state, SDL_TouchID touchID, SDL_FingerID fingerID)
{
	for (int i = 0; i < TOUCH_MAX_FINGERS; i++)
	{
		TouchFingerSlot* f = &state->fingers[i];
		if (f->active && f->touchId == touchID && f->id == fingerID)
			return f;
	}
	return NULL;
}

static bool IsCameraSwipeSpot(const TouchLayout* layout, float lx, float ly)
{
	// Open ground on the right two thirds of the screen, below the HUD strip.
	return (layout->features & kTouchFeature_CameraSwipe)
		&& lx > -layout->logicalWidth * 0.12f
		&& ly > layout->safeTop + 70.0f;
}

static TouchFingerRole AssignRole(TouchControllerState* state, const TouchLayout* layout,
								  SDL_TouchID touchID, SDL_FingerID fingerID, float lx, float ly)
{
	if (!layout)
		return kFingerRole_None;

	TouchControlId ctrl = HitTestButton(layout, lx, ly);
	if (ctrl != kTouchControl_None)
	{
		// Latch so that a FINGER_DOWN and FINGER_UP in the same frame still register.
		state->latchedControlPressed[ctrl] = true;
		return kFingerRole_Button;
	}

	if (layout->context == kTouchContext_Menu)
	{
		// A finger already pointing keeps the pointer; extra fingers are ignored.
		for (int i = 0; i < TOUCH_MAX_FINGERS; i++)
		{
			if (state->fingers[i].active && state->fingers[i].role == kFingerRole_Pointer)
				return kFingerRole_None;
		}
		state->pointerX = lx;
		state->pointerY = ly;
		state->pointerMovedPending = true;
		return kFingerRole_Pointer;
	}

	if (TryClaimStick(state, layout, touchID, fingerID, lx, ly))
		return kFingerRole_Stick;

	if (IsCameraSwipeSpot(layout, lx, ly))
		return kFingerRole_CameraSwipe;

	return kFingerRole_None;
}

bool TouchControls_HandleFingerDown(TouchControllerState* state, const TouchConfig* config, const TouchLayout* layout,
									SDL_TouchID touchID, SDL_TouchDeviceType deviceType, const char* deviceName,
									SDL_FingerID fingerID, float normX, float normY)
{
	if (!state)
		return false;

	// With the overlay off, gameplay ignores touches, but menus still accept taps
	// so that touch-only devices can always get back to the settings.
	if (config && config->overlayMode == kTouchOverlayMode_Off && (!layout || layout->context != kTouchContext_Menu))
		return false;

	if (!TouchControls_IsDirectTouchDeviceAllowed(touchID, deviceType, deviceName))
		return false;

	bool wasVisible = state->visible;
	state->visible = true;
	state->mouseMotionAccum = 0.0f;

	// Fingers from the previous context (e.g. gameplay before a pause) go away
	// before this one is tracked, so Evaluate won't purge the new touch.
	if (layout && state->lastContext != layout->context)
	{
		if (wasVisible)
			TouchControls_ClearFingers(state);
		state->lastContext = layout->context;
	}

	TouchFingerSlot* slot = FindFinger(state, touchID, fingerID);
	if (!slot)
	{
		for (int i = 0; i < TOUCH_MAX_FINGERS; i++)
		{
			if (!state->fingers[i].active)
			{
				slot = &state->fingers[i];
				break;
			}
		}
	}
	if (!slot)
		return true;

	memset(slot, 0, sizeof(*slot));
	slot->touchId = touchID;
	slot->id = fingerID;
	slot->normX = normX;
	slot->normY = normY;
	slot->active = true;

	if (!layout)
	{
		slot->role = kFingerRole_RevealOnly;
		return true;
	}

	float lx = 0, ly = 0;
	NormToLogical(layout, normX, normY, &lx, &ly);
	slot->downX = slot->lastX = lx;
	slot->downY = slot->lastY = ly;

	// The first touch on a hidden gameplay overlay only reveals it, so that
	// buttons the player couldn't see aren't pressed by accident. The stick is
	// the exception: walking right away on the revealing touch feels natural.
	// Menus have no hidden buttons in the way, so taps work immediately.
	if (!wasVisible && layout->context == kTouchContext_Gameplay)
	{
		slot->role = TryClaimStick(state, layout, touchID, fingerID, lx, ly)
				   ? kFingerRole_Stick : kFingerRole_RevealOnly;
		return true;
	}

	slot->role = AssignRole(state, layout, touchID, fingerID, lx, ly);
	return true;
}

void TouchControls_HandleFingerMotion(TouchControllerState* state, const TouchLayout* layout,
									  SDL_TouchID touchID, SDL_TouchDeviceType deviceType, const char* deviceName,
									  SDL_FingerID fingerID, float normX, float normY)
{
	if (!state || !state->visible)		// motion never reveals the overlay
		return;
	if (!TouchControls_IsDirectTouchDeviceAllowed(touchID, deviceType, deviceName))
		return;

	TouchFingerSlot* f = FindFinger(state, touchID, fingerID);
	if (!f)
		return;

	f->normX = normX;
	f->normY = normY;
	f->ghostFrames = 0;

	if (!layout)
		return;

	float lx = 0, ly = 0;
	NormToLogical(layout, normX, normY, &lx, &ly);
	float tx = lx - f->downX;
	float ty = ly - f->downY;
	if (tx * tx + ty * ty > TOUCH_TAP_MAX_TRAVEL * TOUCH_TAP_MAX_TRAVEL)
		f->movedFar = true;

	switch (f->role)
	{
		case kFingerRole_Pointer:
			state->pointerX = lx;
			state->pointerY = ly;
			state->pointerMovedPending = true;
			break;

		case kFingerRole_None:
			// A finger that landed on nothing can slide onto the fixed stick.
			if (layout->context == kTouchContext_Gameplay && !layout->stick.floating
				&& TryClaimStick(state, layout, touchID, fingerID, lx, ly))
			{
				f->role = kFingerRole_Stick;
			}
			break;

		default:
			break;
	}
}

void TouchControls_HandleFingerUp(TouchControllerState* state, const TouchLayout* layout,
								  SDL_TouchID touchID, SDL_FingerID fingerID)
{
	(void) layout;

	if (!state)
		return;

	TouchFingerSlot* f = FindFinger(state, touchID, fingerID);
	if (f)
	{
		if (f->role == kFingerRole_Pointer && !f->movedFar)
		{
			// A tap: click where this finger lifted, even if another finger
			// takes over the pointer before the next evaluation.
			state->pointerClickPending = true;
			state->pointerClickX = state->pointerX;
			state->pointerClickY = state->pointerY;
			state->pointerMovedPending = false;
		}
		memset(f, 0, sizeof(*f));
	}

	if (state->stickFingerActive && state->stickTouchId == touchID && state->stickFingerId == fingerID)
	{
		state->stickFingerActive = false;
		state->stickTouchId = 0;
		state->stickFingerId = 0;
	}
}

void TouchControls_HandleOtherDeviceInput(TouchControllerState* state)
{
	TouchControls_Hide(state);
}

void TouchControls_HandleMouseMotion(TouchControllerState* state, float dx, float dy)
{
	if (!state || !state->visible)
		return;
	state->mouseMotionAccum += fabsf(dx) + fabsf(dy);
	if (state->mouseMotionAccum >= 10.0f)
		TouchControls_Hide(state);
}

void TouchControls_PruneMissingFingers(TouchControllerState* state, const TouchLiveFinger* liveFingers,
									   int numLiveFingers, int maxGhostFrames)
{
	if (!state)
		return;

	for (int i = 0; i < TOUCH_MAX_FINGERS; i++)
	{
		TouchFingerSlot* f = &state->fingers[i];
		if (!f->active)
			continue;

		bool found = false;
		for (int j = 0; j < numLiveFingers; j++)
		{
			if (liveFingers[j].touchId == f->touchId && liveFingers[j].fingerId == f->id)
			{
				found = true;
				break;
			}
		}

		if (found)
		{
			f->ghostFrames = 0;
			continue;
		}

		if (++f->ghostFrames > maxGhostFrames)
		{
			SDL_TouchID deadTouchId = f->touchId;
			SDL_FingerID deadId = f->id;
			memset(f, 0, sizeof(*f));		// a lost finger never produces a click
			if (state->stickFingerActive && state->stickTouchId == deadTouchId && state->stickFingerId == deadId)
			{
				state->stickFingerActive = false;
				state->stickTouchId = 0;
				state->stickFingerId = 0;
			}
		}
	}
}

/****************************/
/*    EVALUATION            */
/****************************/

static float ApplyStickCurve(float magnitude)
{
	const float kDeadzone = 0.12f;
	if (magnitude <= kDeadzone)
		return 0.0f;
	float scaled = (magnitude - kDeadzone) / (1.0f - kDeadzone);
	if (scaled > 1.0f)
		scaled = 1.0f;
	// Gentle near the center for careful steps around ledges, full speed at the rim.
	return scaled * (0.55f + 0.45f * scaled);
}

void TouchControls_SyncContext(TouchControllerState* state, const TouchLayout* layout)
{
	if (!state || !layout)
		return;

	// Switching between menus and gameplay while visible drops held fingers, so
	// a gameplay button held down can't confirm something in a newly opened menu.
	if (state->lastContext != layout->context)
	{
		if (state->visible)
			TouchControls_ClearFingers(state);
		state->lastContext = layout->context;
	}
}

void TouchControls_Evaluate(TouchControllerState* state, const TouchConfig* config, const TouchLayout* layout)
{
	if (!state || !layout)
		return;

	if (config && config->overlayMode == kTouchOverlayMode_Off && layout->context != kTouchContext_Menu)
	{
		TouchControls_Hide(state);
		state->lastContext = layout->context;
		return;
	}

	// Usually already synced at the start of the frame, before this frame's touches
	// arrived; this catches a context switch in the middle of a frame.
	TouchControls_SyncContext(state, layout);

	memset(state->controlPressed, 0, sizeof(state->controlPressed));
	memset(&state->output, 0, sizeof(state->output));

	if (!state->visible)
	{
		memset(state->latchedControlPressed, 0, sizeof(state->latchedControlPressed));
		state->pointerMovedPending = false;
		state->pointerClickPending = false;
		state->stickX = 0.0f;
		state->stickY = 0.0f;
		return;
	}

	// Make sure the stick finger still exists
	if (state->stickFingerActive)
	{
		TouchFingerSlot* f = FindFinger(state, state->stickTouchId, state->stickFingerId);
		if (!f || !layout->stick.enabled)
		{
			state->stickFingerActive = false;
			state->stickTouchId = 0;
			state->stickFingerId = 0;
		}
	}

	float rawStickX = 0.0f;
	float rawStickY = 0.0f;
	float swipeDX = 0.0f;
	bool pointerDown = false;

	for (int i = 0; i < TOUCH_MAX_FINGERS; i++)
	{
		TouchFingerSlot* f = &state->fingers[i];
		if (!f->active)
			continue;

		float lx = 0, ly = 0;
		NormToLogical(layout, f->normX, f->normY, &lx, &ly);

		if (state->stickFingerActive && f->touchId == state->stickTouchId && f->id == state->stickFingerId)
		{
			const TouchStickSpec* st = &layout->stick;
			float travel = st->inputTravel > 1.0f ? st->inputTravel : 56.0f;
			if (st->floating)
			{
				state->stickAnchorX = ClampFloat(state->stickAnchorX, st->zoneMinX, st->zoneMaxX);
				state->stickAnchorY = ClampFloat(state->stickAnchorY, st->zoneMinY, st->zoneMaxY);
			}
			else
			{
				state->stickAnchorX = st->restX;
				state->stickAnchorY = st->restY;
			}
			float dx = (lx - state->stickAnchorX) / travel;
			float dy = (ly - state->stickAnchorY) / travel;
			float len = sqrtf(dx * dx + dy * dy);
			if (len > 1.0f)
			{
				dx /= len;
				dy /= len;
			}
			rawStickX = dx;
			rawStickY = dy;
			f->role = kFingerRole_Stick;
		}
		else switch (f->role)
		{
			case kFingerRole_Button:
			{
				// Thumbs may slide from one button onto its neighbor.
				TouchControlId ctrl = HitTestButton(layout, lx, ly);
				if (ctrl != kTouchControl_None)
					state->controlPressed[ctrl] = true;
				break;
			}

			case kFingerRole_CameraSwipe:
				swipeDX += lx - f->lastX;
				break;

			case kFingerRole_Pointer:
				pointerDown = true;
				break;

			default:
				break;
		}

		f->lastX = lx;
		f->lastY = ly;
	}

	// Apply taps that started and ended since the last evaluation.
	for (int c = 0; c < NUM_TOUCH_CONTROLS; c++)
	{
		if (state->latchedControlPressed[c])
		{
			state->controlPressed[c] = true;
			state->latchedControlPressed[c] = false;
		}
	}

	if (state->stickFingerActive)
	{
		state->stickX = rawStickX;
		state->stickY = rawStickY;
	}
	else
	{
		state->stickX = 0.0f;
		state->stickY = 0.0f;
	}

	TouchOutputState* out = &state->output;

	out->back = state->controlPressed[kTouchControl_Back];
	out->pause = state->controlPressed[kTouchControl_Pause];

	if (layout->context == kTouchContext_Menu)
	{
		out->pointerActive = pointerDown;
		if (state->pointerClickPending)
		{
			// Report the tap first; a newer pointer position waits for the next evaluation.
			out->pointerMoved = true;
			out->pointerClick = true;
			out->pointerX = state->pointerClickX;
			out->pointerY = state->pointerClickY;
			state->pointerClickPending = false;
		}
		else
		{
			out->pointerMoved = state->pointerMovedPending;
			out->pointerClick = false;
			out->pointerX = state->pointerX;
			out->pointerY = state->pointerY;
			state->pointerMovedPending = false;
		}
		return;
	}

	state->pointerMovedPending = false;
	state->pointerClickPending = false;

	float mag = sqrtf(state->stickX * state->stickX + state->stickY * state->stickY);
	if (mag > 0.0f)
	{
		float curved = ApplyStickCurve(mag);
		out->moveX = state->stickX / mag * curved;
		out->moveY = state->stickY / mag * curved;
	}

	out->cameraSwipeDX	= swipeDX;
	out->jump			= state->controlPressed[kTouchControl_Jump];
	out->kick			= state->controlPressed[kTouchControl_Kick];
	out->pickup			= state->controlPressed[kTouchControl_Pickup];
	out->buddy			= state->controlPressed[kTouchControl_Buddy];
	out->cameraMode		= state->controlPressed[kTouchControl_Camera];
}

//
// touch_controls.h
// Bugdom 2's context-aware touch overlay: layout, direct-touch device filtering,
// and the finger state machine. Kept free of GL and window calls so the unit
// tests in Tests/TouchControlsTests.c can exercise every path.
//
// Coordinates: layouts are expressed in the game's 2D logical space, centered
// on the screen (x right, y down, origin at the center of the 640x480-based
// logical rect). Fingers arrive as SDL's normalized [0,1] window coordinates.
//

#pragma once

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TOUCH_MAX_FINGERS			10
#define TOUCH_MAX_LAYOUT_BUTTONS	8
#define TOUCH_TAP_MAX_TRAVEL		14.0f		// logical units a finger may wander and still count as a tap

typedef enum
{
	kTouchOverlayMode_Auto = 0,		// hidden until a direct touchscreen is touched; hides again on keyboard/mouse/gamepad input
	kTouchOverlayMode_Off = 1,		// gameplay overlay disabled; taps still work as a pointer in menus so touch-only devices can't get stuck
	NUM_TOUCH_OVERLAY_MODES
} TouchOverlayMode;

typedef enum
{
	kTouchStick_Fixed = 0,			// stick sits in the bottom-left corner
	kTouchStick_Floating = 1,		// stick appears wherever the left thumb lands
	NUM_TOUCH_STICK_MODES
} TouchStickMode;

typedef enum
{
	kTouchOpacity_Low = 0,
	kTouchOpacity_Medium = 1,
	kTouchOpacity_High = 2,
	NUM_TOUCH_OPACITY_LEVELS
} TouchOpacityLevel;

typedef enum
{
	kTouchScale_Small = 0,
	kTouchScale_Medium = 1,
	kTouchScale_Large = 2,
	NUM_TOUCH_SCALE_LEVELS
} TouchScaleLevel;

typedef enum
{
	kTouchContext_Menu = 0,			// menus, title screens, pause: taps act as a pointer
	kTouchContext_Gameplay = 1,		// Skip on foot, riding, flying, or in a tunnel
} TouchContext;

// Which gameplay actions the current level offers (OR these together).
enum
{
	kTouchFeature_Jump			= 1 << 0,
	kTouchFeature_Kick			= 1 << 1,
	kTouchFeature_Pickup		= 1 << 2,
	kTouchFeature_Buddy			= 1 << 3,
	kTouchFeature_Camera		= 1 << 4,
	kTouchFeature_CameraSwipe	= 1 << 5,		// drag on open space to orbit the camera
	kTouchFeature_PlaneWeapons	= 1 << 6,		// show Kick/Pickup as Fire/Bomb (balsa plane)
	kTouchFeature_MenuBack		= 1 << 7,		// menu context: the current menu can go back

	kTouchFeatures_OnFoot = kTouchFeature_Jump | kTouchFeature_Kick | kTouchFeature_Pickup
						  | kTouchFeature_Buddy | kTouchFeature_Camera | kTouchFeature_CameraSwipe,
	kTouchFeatures_Plane  = kTouchFeature_Kick | kTouchFeature_Pickup | kTouchFeature_PlaneWeapons,
	kTouchFeatures_Tunnel = 0,
};

typedef enum
{
	kTouchControl_None = 0,
	kTouchControl_Jump,
	kTouchControl_Kick,
	kTouchControl_Pickup,
	kTouchControl_Buddy,
	kTouchControl_Camera,
	kTouchControl_Pause,
	kTouchControl_Back,
	NUM_TOUCH_CONTROLS
} TouchControlId;

typedef struct
{
	uint8_t		overlayMode;		// TouchOverlayMode
	uint8_t		stickMode;			// TouchStickMode
	uint8_t		opacity;			// TouchOpacityLevel
	uint8_t		scale;				// TouchScaleLevel
} TouchConfig;

// Safe-area insets as normalized fractions of the window size.
typedef struct
{
	float left;
	float right;
	float top;
	float bottom;
} TouchSafeInsets;

typedef struct
{
	TouchControlId	control;
	int				spriteId;			// TOUCH_SObjType_*
	float			cx;
	float			cy;
	float			diameter;
	float			hitRadius;
} TouchButtonSpec;

typedef struct
{
	bool	enabled;
	bool	floating;
	float	restX;
	float	restY;
	float	ringDiameter;
	float	nubDiameter;
	float	maxTravel;			// visual nub travel radius inside the ring
	float	inputTravel;		// thumb travel for full deflection (>= maxTravel)
	float	claimRadius;		// fixed stick: how close a new finger must land to grab it
	float	zoneMinX;			// floating stick: where its anchor may sit
	float	zoneMaxX;
	float	zoneMinY;
	float	zoneMaxY;
} TouchStickSpec;

typedef struct
{
	TouchContext	context;
	uint32_t		features;
	float			logicalWidth;
	float			logicalHeight;
	float			safeLeft;
	float			safeRight;
	float			safeTop;
	float			safeBottom;
	TouchStickSpec	stick;
	int				numButtons;
	TouchButtonSpec	buttons[TOUCH_MAX_LAYOUT_BUTTONS];
} TouchLayout;

typedef struct
{
	SDL_TouchID		touchId;
	SDL_FingerID	fingerId;
} TouchLiveFinger;

typedef enum
{
	kFingerRole_None = 0,
	kFingerRole_RevealOnly,			// this touch revealed a hidden overlay; it does nothing else until lifted
	kFingerRole_Stick,
	kFingerRole_Button,
	kFingerRole_Pointer,			// menu context: drives the virtual mouse cursor
	kFingerRole_CameraSwipe,		// gameplay context: drag to orbit the camera
} TouchFingerRole;

typedef struct
{
	SDL_TouchID		touchId;
	SDL_FingerID	id;
	float			normX;
	float			normY;
	float			downX;				// logical coords where the finger landed
	float			downY;
	float			lastX;				// logical coords at the last evaluation
	float			lastY;
	bool			active;
	bool			movedFar;			// traveled beyond TOUCH_TAP_MAX_TRAVEL
	uint8_t			role;				// TouchFingerRole
	int				ghostFrames;
} TouchFingerSlot;

typedef struct
{
	float	moveX;				// [-1, +1] stick deflection, right positive
	float	moveY;				// [-1, +1] stick deflection, down (backward) positive
	float	cameraSwipeDX;		// logical units dragged this frame on the camera swipe area
	bool	jump;
	bool	kick;
	bool	pickup;
	bool	buddy;
	bool	cameraMode;
	bool	pause;
	bool	back;
	bool	pointerActive;		// a pointer finger is down (menu context)
	bool	pointerMoved;		// the pointer moved (or appeared) this frame
	bool	pointerClick;		// a pointer tap was released since the last evaluation
	float	pointerX;			// centered logical coords
	float	pointerY;
} TouchOutputState;

typedef struct
{
	bool				visible;
	bool				stickFingerActive;
	SDL_TouchID			stickTouchId;
	SDL_FingerID		stickFingerId;
	float				stickAnchorX;
	float				stickAnchorY;
	float				stickX;					// raw deflection [-1, +1]
	float				stickY;
	float				mouseMotionAccum;
	float				pointerX;
	float				pointerY;
	bool				pointerMovedPending;
	bool				pointerClickPending;
	float				pointerClickX;			// where the tapping finger lifted
	float				pointerClickY;
	TouchContext		lastContext;
	TouchFingerSlot		fingers[TOUCH_MAX_FINGERS];
	bool				controlPressed[NUM_TOUCH_CONTROLS];
	bool				latchedControlPressed[NUM_TOUCH_CONTROLS];
	TouchOutputState	output;
} TouchControllerState;

void TouchControls_Reset(TouchControllerState* state);
void TouchControls_ClearFingers(TouchControllerState* state);
void TouchControls_Hide(TouchControllerState* state);

// True only for genuine direct touchscreens (rejects mouse/pen-synthesized touches,
// trackpads, and controller touchpads such as the DualSense's).
bool TouchControls_IsDirectTouchDeviceAllowed(SDL_TouchID touchID, SDL_TouchDeviceType deviceType, const char* deviceName);

float TouchControls_GetOpacityAlpha(uint8_t opacityLevel, bool pressed);
float TouchControls_GetScaleMultiplier(uint8_t scaleLevel);

// Default overlay scale: Large on phones, Medium on tablets and computers.
uint8_t TouchControls_ResolveDefaultScale(bool isMobilePlatform, bool isTabletOrDesktopFormFactor);
uint8_t TouchControls_GetDefaultScale(void);

// Compute where every control sits for this context. Rendering and hit-testing
// both consume this exact layout, so they can never drift apart.
void TouchControls_ComputeLayout(float logicalWidth, float logicalHeight,
								 const TouchSafeInsets* insets,
								 TouchContext context, uint32_t features,
								 const TouchConfig* config,
								 TouchLayout* outLayout);

// Finger down on a direct touchscreen. Reveals the overlay (Auto mode) and
// assigns the finger a role. Returns true if the touch was accepted.
bool TouchControls_HandleFingerDown(TouchControllerState* state, const TouchConfig* config, const TouchLayout* layout,
									SDL_TouchID touchID, SDL_TouchDeviceType deviceType, const char* deviceName,
									SDL_FingerID fingerID, float normX, float normY);

// Motion for fingers that are already tracked. Never reveals the overlay.
void TouchControls_HandleFingerMotion(TouchControllerState* state, const TouchLayout* layout,
									  SDL_TouchID touchID, SDL_TouchDeviceType deviceType, const char* deviceName,
									  SDL_FingerID fingerID, float normX, float normY);

void TouchControls_HandleFingerUp(TouchControllerState* state, const TouchLayout* layout,
								  SDL_TouchID touchID, SDL_FingerID fingerID);

// Hide at once on keyboard, gamepad, or real mouse click/wheel input.
void TouchControls_HandleOtherDeviceInput(TouchControllerState* state);

// Accumulate real (non-touch) mouse motion and hide once it looks intentional.
void TouchControls_HandleMouseMotion(TouchControllerState* state, float dx, float dy);

// Drop ghost fingers missing from SDL's live finger list for more than maxGhostFrames.
void TouchControls_PruneMissingFingers(TouchControllerState* state, const TouchLiveFinger* liveFingers,
									   int numLiveFingers, int maxGhostFrames);

// Evaluate the fingers against the layout and fill state->output for this frame.
// Drop held fingers if the layout's context (menu/gameplay) changed. Call at the start
// of a frame, before its touch events, so a touch in a newly opened menu survives.
void TouchControls_SyncContext(TouchControllerState* state, const TouchLayout* layout);
void TouchControls_Evaluate(TouchControllerState* state, const TouchConfig* config, const TouchLayout* layout);

#ifdef __cplusplus
}
#endif

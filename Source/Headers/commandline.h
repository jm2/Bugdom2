//
// commandline.h
// Bugdom 2
//
// Command-line options and the headless smoke-test harness used by CI and
// renderer A/B comparisons:
//
//   Bugdom2 --level N --smoke-test-frames F [--smoke-seed S] [--smoke-fixed-fps R]
//
// boots straight into level N (1-based, skipping the legal/title/menu screens
// and the level intro), runs F gameplay frames with a fixed timestep and a
// fixed random seed, then exits with status 0 after logging "SMOKE: PASS".
//
// Environment:
//   B2_SMOKE_FRAME_DUMP=path.ppm     dump the back buffer of one gameplay frame
//   B2_SMOKE_FRAME_DUMP_INDEX=n      frame to dump (default: the last one)
//   B2_SMOKE_TOUCH_PREVIEW=1         force the touch overlay visible
//

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SMOKE_TEST_MAX_FRAMES		100000
#define SMOKE_DEFAULT_FIXED_FPS		60

typedef struct
{
	int			bootToLevel;			// 1-based; 0 = normal boot
	int			smokeTestFrames;		// 0 = not a smoke run
	int			smokeFixedFPS;			// 0 = real time
	bool		hasSmokeSeed;
	uint32_t	smokeSeed;
	bool		touchPreview;			// force the touch overlay on (screenshots/testing)
} CommandLineOptions;

#ifdef __cplusplus
extern "C" {
#endif

extern CommandLineOptions	gCommandLine;
extern bool					gSmokeTestPassed;

void SmokeTest_OnFrameDrawn(void);		// call right before presenting a frame

#ifdef __cplusplus
}
#endif

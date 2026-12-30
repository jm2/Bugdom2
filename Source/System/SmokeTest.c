//
// SmokeTest.c
// Bugdom 2
//
// Headless smoke-test harness; see commandline.h.
//

#include "game.h"
#include "commandline.h"

CommandLineOptions	gCommandLine;
bool				gSmokeTestPassed = false;

static int			gSmokeFramesDrawn = 0;

static void DumpBackBuffer(const char* path)
{
	int w = 0, h = 0;
	SDL_GetWindowSizeInPixels(gSDLWindow, &w, &h);
	if (w <= 0 || h <= 0)
		return;

	// Zero-filled: glReadPixels leaves pixels outside the drawable undefined.
	size_t rowBytes = (size_t) w * 4;
	uint8_t* pixels = SDL_calloc((size_t) h, rowBytes);
	if (!pixels)
		return;

	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

	SDL_IOStream* f = SDL_IOFromFile(path, "wb");
	if (f)
	{
		char header[64];
		int headerLen = SDL_snprintf(header, sizeof(header), "P6\n%d %d\n255\n", w, h);
		SDL_WriteIO(f, header, (size_t) headerLen);

		uint8_t* rgb = SDL_malloc((size_t) w * 3);
		if (!rgb)
		{
			SDL_CloseIO(f);
			SDL_free(pixels);
			return;
		}
		for (int y = h - 1; y >= 0; y--)			// GL rows are bottom-up
		{
			const uint8_t* src = pixels + rowBytes * (size_t) y;
			for (int x = 0; x < w; x++)
			{
				rgb[x*3+0] = src[x*4+0];
				rgb[x*3+1] = src[x*4+1];
				rgb[x*3+2] = src[x*4+2];
			}
			SDL_WriteIO(f, rgb, (size_t) w * 3);
		}
		SDL_free(rgb);
		SDL_CloseIO(f);
		SDL_Log("SMOKE: dumped frame %d (%dx%d) to %s", gSmokeFramesDrawn, w, h, path);
	}
	else
	{
		SDL_Log("SMOKE: couldn't write frame dump to %s", path);
	}

	SDL_free(pixels);
}

void SmokeTest_OnFrameDrawn(void)
{
	if (gCommandLine.smokeTestFrames <= 0 || !gInGameNow)
		return;

	gSmokeFramesDrawn++;

	const char* dumpPath = SDL_getenv("B2_SMOKE_FRAME_DUMP");
	if (dumpPath && dumpPath[0])
	{
		int dumpIndex = gCommandLine.smokeTestFrames;
		const char* indexText = SDL_getenv("B2_SMOKE_FRAME_DUMP_INDEX");
		if (indexText && indexText[0])
			dumpIndex = SDL_atoi(indexText);
		if (dumpIndex == gSmokeFramesDrawn)
			DumpBackBuffer(dumpPath);
	}

	if (gSmokeFramesDrawn >= gCommandLine.smokeTestFrames)
	{
		GLenum err = glGetError();
		if (err != GL_NO_ERROR)
		{
			SDL_Log("SMOKE: FAIL (GL error 0x%x)", err);
			ExitToShell();
		}

		SDL_Log("SMOKE: PASS (%d frames on level %d, %s)",
				gSmokeFramesDrawn, gLevelNum + 1, (const char*) glGetString(GL_VERSION));
		gSmokeTestPassed = true;
		ExitToShell();
	}
}

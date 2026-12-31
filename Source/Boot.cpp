// BUGDOM 2 ENTRY POINT
// (C) 2025 Iliyas Jorio
// This file is part of Bugdom 2. https://github.com/jorio/bugdom2

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "assetextract.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include <charconv>
#include <climits>
#include <sstream>
#include <stdexcept>
#include <string>

extern "C"
{
	#include "game.h"

	SDL_Window* gSDLWindow = nullptr;
	FSSpec gDataSpec;
	int gCurrentAntialiasingLevel;
}

static fs::path FindGameData(const char* executablePath)
{
	fs::path dataPath;

	int attemptNum = 0;

#if defined(__ANDROID__)
	// APK assets are extracted to internal storage at boot (see ExtractAndroidAssets)
	char* prefPath = SDL_GetPrefPath("Pangea Software", GAME_NAME);
	if (prefPath)
	{
		dataPath = AndroidAssetExtractionRoot(fs::path(prefPath)) / "Data";
		SDL_free(prefPath);
		goto verify;
	}
#endif

#if !(__APPLE__)
	attemptNum++;		// skip macOS special case #0
#endif

	if (!executablePath)
		attemptNum = 2;

tryAgain:
	switch (attemptNum)
	{
		case 0:			// special case for Apple app bundles
			dataPath = executablePath;
#if defined(__IOS__) || defined(__TVOS__)
			dataPath = dataPath.parent_path() / "Data";		// iOS/tvOS bundles are flat
#else
			dataPath = dataPath.parent_path().parent_path() / "Resources";
#endif
			break;

		case 1:
			dataPath = executablePath;
			dataPath = dataPath.parent_path() / "Data";
			break;

		case 2:
			dataPath = "Data";
			break;

		default:
			throw std::runtime_error("Couldn't find the Data folder.");
	}

#if defined(__ANDROID__)
verify:
#endif
	attemptNum++;

	dataPath = dataPath.lexically_normal();

	// Set data spec -- Lets the game know where to find its asset files
	gDataSpec = Pomme::Files::HostPathToFSSpec(dataPath / "System");

	FSSpec someDataFileSpec;
	OSErr iErr = FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":System:gamecontrollerdb.txt", &someDataFileSpec);
	if (iErr)
	{
		goto tryAgain;
	}

	return dataPath;
}

static int ParseIntegerArgument(const char* option, int argc, char** argv, int* argumentIndex, int minimum, int maximum)
{
	if (*argumentIndex + 1 >= argc)
	{
		throw std::invalid_argument(std::string(option) + " requires a value");
	}

	const char* text = argv[++*argumentIndex];
	const char* textEnd = text + SDL_strlen(text);
	int value = 0;
	auto [parseEnd, error] = std::from_chars(text, textEnd, value);
	if (error != std::errc() || parseEnd != textEnd || value < minimum || value > maximum)
	{
		std::ostringstream message;
		message << "Invalid " << option << " value '" << text << "' (expected " << minimum << ".." << maximum << ")";
		throw std::invalid_argument(message.str());
	}

	return value;
}

static void ParseCommandLine(int argc, char** argv)
{
	SDL_memset(&gCommandLine, 0, sizeof(gCommandLine));

	for (int i = 1; i < argc; i++)
	{
		std::string argument = argv[i];

		if (argument == "--level")
			gCommandLine.bootToLevel = ParseIntegerArgument("--level", argc, argv, &i, 1, NUM_LEVELS);
		else if (argument == "--smoke-test-frames")
			gCommandLine.smokeTestFrames = ParseIntegerArgument("--smoke-test-frames", argc, argv, &i, 1, SMOKE_TEST_MAX_FRAMES);
		else if (argument == "--smoke-fixed-fps")
			gCommandLine.smokeFixedFPS = ParseIntegerArgument("--smoke-fixed-fps", argc, argv, &i, 10, 1000);
		else if (argument == "--smoke-seed")
		{
			gCommandLine.smokeSeed = (uint32_t) ParseIntegerArgument("--smoke-seed", argc, argv, &i, 0, INT_MAX);
			gCommandLine.hasSmokeSeed = true;
		}
		else if (argument == "--touch-preview")
			gCommandLine.touchPreview = true;
		// Unknown arguments are ignored (macOS may pass -psn_..., Xcode may pass -NS... flags)
	}

	if (gCommandLine.smokeTestFrames && !gCommandLine.bootToLevel)
	{
		throw std::invalid_argument("--smoke-test-frames requires --level");
	}

	if ((gCommandLine.smokeFixedFPS || gCommandLine.hasSmokeSeed) && !gCommandLine.smokeTestFrames)
	{
		throw std::invalid_argument("--smoke-fixed-fps and --smoke-seed require --smoke-test-frames");
	}

	if (gCommandLine.smokeTestFrames && !gCommandLine.smokeFixedFPS)
	{
		gCommandLine.smokeFixedFPS = SMOKE_DEFAULT_FIXED_FPS;
	}

	if (gCommandLine.smokeTestFrames && !gCommandLine.hasSmokeSeed)
	{
		gCommandLine.smokeSeed = 1;
		gCommandLine.hasSmokeSeed = true;
	}

	const char* touchPreview = SDL_getenv("B2_SMOKE_TOUCH_PREVIEW");
	if (touchPreview && touchPreview[0] && touchPreview[0] != '0')
	{
		gCommandLine.touchPreview = true;
	}
}

#if !defined(B2_IOS_ANGLE)	// ANGLE creates its own EGL context in OGL_Boot
static void SetGLContextAttributes(void)
{
#if B2_LEGACY_GL
	// Developer A/B option: the original fixed-function renderer
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif B2_GLES
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);			// avoid Z-fighting on mobile GPUs
#elif defined(__APPLE__)
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
#else
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
#endif
}
#endif

static void Boot(int argc, char** argv)
{
	SDL_SetAppMetadata(GAME_FULL_NAME, GAME_VERSION, GAME_IDENTIFIER);
#if _DEBUG
	SDL_SetLogPriorities(SDL_LOG_PRIORITY_VERBOSE);
#else
	SDL_SetLogPriorities(SDL_LOG_PRIORITY_INFO);
#endif

	ParseCommandLine(argc, argv);

	// Start our "machine"
	Pomme::Init();

	// Find path to game data folder
	const char* executablePath = argc > 0 ? argv[0] : NULL;

#if defined(__ANDROID__)
	char* prefPath = SDL_GetPrefPath("Pangea Software", GAME_NAME);
	if (!prefPath)
		throw std::runtime_error("Couldn't locate Android asset storage.");
	const fs::path androidPrefPath(prefPath);
	SDL_free(prefPath);

	// Early test builds extracted straight into the pref path, where SDL finds those
	// copies before the APK's: remove them so they can't shadow the packaged assets.
	for (const char* legacy : {"Data", "Data.new", "Data.old"})
	{
		std::error_code error;
		fs::remove_all(androidPrefPath / legacy, error);
		if (error)
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Boot: couldn't remove legacy %s: %s", legacy, error.message().c_str());
	}

	ExtractAndroidAssets(AndroidAssetExtractionRoot(androidPrefPath));
#endif

	fs::path dataPath = FindGameData(executablePath);
	auto dataPath8 = dataPath.u8string();
	SDL_Log("Boot: Data path: %s", reinterpret_cast<const char*>(dataPath8.c_str()));

	// Load game prefs before starting
	LoadPrefs();

	// Keep touch and mouse/pen input streams strictly separated so desktop mice,
	// pens, trackpads, and synthetic touch-to-mouse events never spuriously
	// activate or dismiss the touch overlay.
	SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
	SDL_SetHint(SDL_HINT_PEN_TOUCH_EVENTS, "0");
	SDL_SetHint(SDL_HINT_PEN_MOUSE_EVENTS, "0");
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");

#if !defined(B2_IOS_ANGLE)
retryVideo:
#endif
	// Initialize SDL video subsystem
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		SDL_Log("Boot: SDL_Init(VIDEO) failed: %s", SDL_GetError());
		throw std::runtime_error("Couldn't initialize SDL video subsystem.");
	}

	gCurrentAntialiasingLevel = gGamePrefs.antialiasingLevel;

#if defined(B2_IOS_ANGLE)
	// ANGLE renders through Metal; the EGL context is created in OGL_Boot.
	gSDLWindow = SDL_CreateWindow(
		GAME_FULL_NAME, 640, 480,
		SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);

	if (!gSDLWindow)
	{
		SDL_Log("Boot: Window creation failed: %s", SDL_GetError());
		throw std::runtime_error("Couldn't create SDL window.");
	}
#else
	// Create window
	SetGLContextAttributes();

	if (gCurrentAntialiasingLevel != 0)
	{
		SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
		SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 1 << gCurrentAntialiasingLevel);
	}

	gSDLWindow = SDL_CreateWindow(
		GAME_FULL_NAME " (" GAME_VERSION ")", 640, 480,
		SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);

	if (!gSDLWindow)
	{
		SDL_Log("Boot: Window creation failed: %s", SDL_GetError());
		if (gCurrentAntialiasingLevel != 0)
		{
			SDL_Log("Couldn't create SDL window with the requested MSAA level. Retrying without MSAA...");

			// retry without MSAA
			gGamePrefs.antialiasingLevel = 0;
			SDL_QuitSubSystem(SDL_INIT_VIDEO);
			goto retryVideo;
		}
		else
		{
			throw std::runtime_error("Couldn't create SDL window.");
		}
	}
#endif

	// Log display mode for frame pacing diagnostics
	SDL_DisplayID displayID = SDL_GetDisplayForWindow(gSDLWindow);
	if (displayID != 0)
	{
		const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(displayID);
		if (mode)
		{
			SDL_Log("Boot: Desktop mode: %dx%d @ %.2fHz", mode->w, mode->h, mode->refresh_rate);
		}
	}

	// Init gamepad subsystem
	SDL_Init(SDL_INIT_GAMEPAD);
	auto gamecontrollerdbPath8 = (dataPath / "System" / "gamecontrollerdb.txt").u8string();
	if (-1 == SDL_AddGamepadMappingsFromFile((const char*)gamecontrollerdbPath8.c_str()))
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, GAME_FULL_NAME, "Couldn't load gamecontrollerdb.txt!", gSDLWindow);
	}
}

static void Shutdown()
{
	// Always restore the user's mouse acceleration before exiting.
	SetMacLinearMouse(false);

	Pomme::Shutdown();

	if (gSDLWindow)
	{
		SDL_DestroyWindow(gSDLWindow);
		gSDLWindow = NULL;
	}

	SDL_Quit();
}

int main(int argc, char** argv)
{
	bool success = true;
	std::string uncaught = "";

	try
	{
		Boot(argc, argv);
		GameMain();
	}
	catch (Pomme::QuitRequest&)
	{
		// no-op, the game may throw this exception to shut us down cleanly
	}
#if !(_DEBUG)
	// In release builds, catch anything that might be thrown by GameMain
	// so we can show an error dialog to the user.
	catch (std::exception& ex)		// Last-resort catch
	{
		success = false;
		uncaught = ex.what();
	}
	catch (...)						// Last-resort catch
	{
		success = false;
		uncaught = "unknown";
	}
#endif

	Shutdown();

	// A smoke run that quit early must not look like a pass to scripts.
	if (success && gCommandLine.smokeTestFrames && !gSmokeTestPassed)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Smoke test ended before reaching its completion marker");
		return 1;
	}

	if (!success)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Uncaught exception: %s", uncaught.c_str());
		SDL_ShowSimpleMessageBox(0, GAME_FULL_NAME, uncaught.c_str(), nullptr);
	}

	return success ? 0 : 1;
}

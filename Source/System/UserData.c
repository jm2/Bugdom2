//
// UserData.c
// Bugdom 2
//
// Save/load chokepoint for everything the player owns: preferences, the save
// slots, and the high scores. Desktop and mobile write the same raw files as
// before, but atomically (write a temp file, then swap it in), so a crash or a
// mobile OS killing the app mid-save can't leave a truncated file. tvOS keeps
// them in NSUserDefaults because its only writable folder is purgeable.
//

#include "game.h"
#if defined(B2_USE_TVOS_STORAGE)
#include "TVOSStorage.h"
#endif

#if defined(B2_USE_TVOS_STORAGE)
static const char kTVOSMagic[] = "Bugdom2";		// tags each defaults blob (not written to desktop files)
#endif

#if !defined(B2_USE_TVOS_STORAGE)
static OSErr MakeUserDataSpec(const char* path, FSSpec* spec)
{
	return FSMakeFSSpec(gPrefsFolderVRefNum, gPrefsFolderDirID, path, spec);
}
#endif

/********************** LOAD USER DATA FILE ************************/
//
// Reads exactly payloadLength bytes. A file of any other size is reported as
// corrupt (badFileFormat) so callers can fall back to defaults.
//

OSErr LoadUserDataFile(const char* path, Ptr payload, long payloadLength)
{
	if (!path || !payload || payloadLength <= 0)
		return paramErr;

#if defined(B2_USE_TVOS_STORAGE)
	switch (TVOS_LoadUserData(path, kTVOSMagic, sizeof(kTVOSMagic), payload, payloadLength))
	{
		case kTVOSStorage_OK:			return noErr;
		case kTVOSStorage_NotFound:		return fnfErr;		// first launch (no tvOS release ever used files)
		case kTVOSStorage_Corrupt:		return badFileFormat;
		default:						return ioErr;
	}
#else
	OSErr iErr = CheckPrefsFolder(false);
	if (iErr != noErr)
		return iErr;

	FSSpec spec;
	iErr = MakeUserDataSpec(path, &spec);
	if (iErr != noErr)
		return iErr;

	short refNum = 0;
	iErr = FSpOpenDF(&spec, fsRdPerm, &refNum);
	if (iErr != noErr)
		return iErr;

	long eof = 0;
	iErr = GetEOF(refNum, &eof);
	if (iErr == noErr && eof != payloadLength)
		iErr = badFileFormat;

	if (iErr == noErr)
	{
		long count = payloadLength;
		iErr = FSRead(refNum, &count, payload);
		if (iErr == noErr && count != payloadLength)
			iErr = badFileFormat;
	}

	FSClose(refNum);

	if (iErr != noErr)
	{
		SDL_Log("User data file '%s' is unreadable (error %d)", path, iErr);
		return iErr;
	}

	return noErr;
#endif
}

/********************** SAVE USER DATA FILE ************************/

OSErr SaveUserDataFile(const char* path, OSType fileType, Ptr payload, long payloadLength)
{
	if (!path || !payload || payloadLength <= 0)
		return paramErr;

#if defined(B2_USE_TVOS_STORAGE)
	(void) fileType;
	return TVOS_SaveUserData(path, kTVOSMagic, sizeof(kTVOSMagic), payload, payloadLength) == kTVOSStorage_OK
		? noErr : ioErr;
#else
	OSErr iErr = CheckPrefsFolder(true);
	if (iErr != noErr)
		return iErr;

	char tempPath[256];
	int n = SDL_snprintf(tempPath, sizeof(tempPath), "%s.tmp", path);
	if (n < 0 || n >= (int) sizeof(tempPath))
		return bdNamErr;

	FSSpec spec;
	FSSpec tempSpec;
	MakeUserDataSpec(path, &spec);
	MakeUserDataSpec(tempPath, &tempSpec);

			/* WRITE A TEMP FILE BESIDE THE DESTINATION */

	FSpDelete(&tempSpec);								// stale temp file from an interrupted save
	iErr = FSpCreate(&tempSpec, kGameID, fileType, smSystemScript);
	if (iErr != noErr)
		return iErr;

	short refNum = 0;
	iErr = FSpOpenDF(&tempSpec, fsRdWrPerm, &refNum);
	if (iErr != noErr)
	{
		FSpDelete(&tempSpec);
		return iErr;
	}

	long count = payloadLength;
	iErr = FSWrite(refNum, &count, payload);
	if (iErr == noErr && count != payloadLength)
		iErr = ioErr;

	OSErr closeErr = FSClose(refNum);
	if (iErr == noErr)
		iErr = closeErr;

	if (iErr != noErr)
	{
		FSpDelete(&tempSpec);
		return iErr;
	}

			/* SWAP IT IN */

	iErr = FSpAtomicReplace(&tempSpec, &spec);
	if (iErr != noErr)
	{
		FSpDelete(&tempSpec);
		return iErr;
	}

	return noErr;
#endif
}

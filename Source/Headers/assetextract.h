#pragma once

#include "CompilerSupport/filesystem.h"

#include <functional>
#include <string>

// Reads a packaged (APK) asset by its relative path, e.g. "Data/files.txt".
using PackagedAssetReader = std::function<std::string(const char* relativePath)>;

// Where Android assets are extracted. Not the pref path itself: SDL resolves a
// relative path against internal storage (which is also the pref path) before the
// APK, so a Data folder extracted there would shadow the packaged files that
// extraction reads, and an app update would re-extract the old bytes.
fs::path AndroidAssetExtractionRoot(const fs::path& prefPath);

// Read APK assets through SDL and atomically replace the extracted Data directory
// when the generated content identity differs from the last successful extraction.
void ExtractAndroidAssets(const fs::path& destinationRoot);

// Same, with the packaged files read by readPackaged (the installed marker is
// always read from the filesystem).
void ExtractAndroidAssets(const fs::path& destinationRoot, const PackagedAssetReader& readPackaged);

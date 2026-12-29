#include "assetextract.h"

#include <iterator>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

static void Check(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

static void Write(const fs::path& path, const std::string& bytes)
{
    fs::create_directories(path.parent_path());
    std::ofstream file(path.c_str(), std::ios::binary);
    file << bytes;
    Check(file.good(), "fixture write failed");
}

static std::string Read(const fs::path& path)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

int main(int argc, char** argv)
{
    try
    {
        Check(argc == 2, "scratch directory required");
        fs::current_path(argv[1]);
        const auto destination = fs::current_path() / "installed";
        Write("Data/System/gamecontrollerdb.txt", "controllers");
        Write("Data/asset.bin", "old bytes");
        Write("Data/files.txt", "Data/System/gamecontrollerdb.txt\nData/asset.bin\n");
        Write("Data/content.sha256", std::string(64, 'a'));
        ExtractAndroidAssets(destination);
        Check(Read(destination / "Data/asset.bin") == "old bytes", "initial extraction failed");
        Write(destination / "Data/retained", "same content ID");
        ExtractAndroidAssets(destination);
        Check(fs::exists(destination / "Data/retained"), "same-content launch unnecessarily extracted");

        // A damaged installed marker must be repaired even without an APK update.
        fs::remove(destination / "Data/.asset-content");
        fs::create_directory(destination / "Data/.asset-content");
        Write(destination / "Data/asset.bin", "damaged bytes");
        ExtractAndroidAssets(destination);
        Check(Read(destination / "Data/asset.bin") == "old bytes", "unreadable marker prevented repair");
        Check(Read(destination / "Data/.asset-content") == std::string(64, 'a'), "marker was not repaired");

        // Marketing version never changes: only the packaged bytes/content ID do.
        Write("Data/asset.bin", "new bytes");
        Write("Data/content.sha256", std::string(64, 'b'));
        fs::remove("Data/System/gamecontrollerdb.txt");
        bool failed = false;
        try { ExtractAndroidAssets(destination); } catch (const std::exception&) { failed = true; }
        Check(failed, "incomplete extraction unexpectedly succeeded");
        Check(Read(destination / "Data/asset.bin") == "old bytes", "failure lost old installation");
        Check(Read(destination / "Data/.asset-content") == std::string(64, 'a'), "failure marked new assets current");
        Write("Data/System/gamecontrollerdb.txt", "controllers");
        ExtractAndroidAssets(destination);
        Check(Read(destination / "Data/asset.bin") == "new bytes", "same-version update left stale bytes");
        Check(!fs::exists(destination / "Data/retained"), "update retained deleted assets");

        fs::rename(destination / "Data", destination / "Data.old");
        ExtractAndroidAssets(destination);
        Check(Read(destination / "Data/asset.bin") == "new bytes", "interrupted swap not recovered");

        Write(destination / "Data.old/asset.bin", "stale backup");
        Write(destination / "Data.new/asset.bin", "abandoned staging");
        ExtractAndroidAssets(destination);
        Check(!fs::exists(destination / "Data.old"), "completed swap retained old backup");
        Check(!fs::exists(destination / "Data.new"), "current assets retained abandoned staging");

        Write("Data/content.sha256", std::string(64, 'c'));
        Write("Data/files.txt", "Data/../../outside\n");
        failed = false;
        try { ExtractAndroidAssets(destination); }
        catch (const std::exception& error)
        {
            // Must be the path check itself, not a read failure on the missing file.
            failed = std::string(error.what()).find("Unsafe asset path") != std::string::npos;
        }
        Check(failed, "unsafe manifest not rejected by the path check");
        Check(Read(destination / "Data/asset.bin") == "new bytes", "unsafe manifest lost installed data");
        // Android: SDL resolves a relative path against internal storage (which is also the
        // pref path) before the APK. Model that reader; extraction under the pref path must
        // still pick up an updated APK's bytes.
        const fs::path internal = fs::current_path() / "internal";
        const fs::path apk = fs::current_path() / "apk";
        const PackagedAssetReader androidReader = [&](const char* relativePath)
        {
            const fs::path shadow = internal / relativePath;
            Check(!fs::is_directory(shadow), "reader asked for a directory");
            if (fs::exists(shadow))
                return Read(shadow);
            Check(fs::exists(apk / relativePath), "asset missing from the APK");
            return Read(apk / relativePath);
        };
        const auto installApk = [&](const std::string& bytes, char contentId)
        {
            Write(apk / "Data/System/gamecontrollerdb.txt", "controllers");
            Write(apk / "Data/asset.bin", bytes);
            Write(apk / "Data/files.txt", "Data/System/gamecontrollerdb.txt\nData/asset.bin\n");
            Write(apk / "Data/content.sha256", std::string(64, contentId));
        };

        installApk("v1 bytes", 'c');
        ExtractAndroidAssets(AndroidAssetExtractionRoot(internal), androidReader);
        installApk("v2 bytes", 'd');
        ExtractAndroidAssets(AndroidAssetExtractionRoot(internal), androidReader);
        Check(Read(AndroidAssetExtractionRoot(internal) / "Data/asset.bin") == "v2 bytes", "app update kept stale assets");
        Check(!fs::exists(internal / "Data"), "assets were extracted where they shadow the APK");

        // Control: extracting straight into internal storage reproduces the stale copy,
        // so the reader above really models the shadowing.
        fs::remove_all(internal);
        installApk("v1 bytes", 'e');
        ExtractAndroidAssets(internal, androidReader);
        installApk("v2 bytes", 'f');
        ExtractAndroidAssets(internal, androidReader);
        Check(Read(internal / "Data/asset.bin") == "v1 bytes", "shadowing model no longer reproduces the stale copy");

        std::cout << "Asset extraction tests passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

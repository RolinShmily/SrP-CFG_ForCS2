#include "core/detection.h"
#include "core/media_config.h"
#include "core/packages.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
    std::cout << "PASS: " << message << '\n';
}

void put(const fs::path& path, const std::string& content) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
    if (!out) throw std::runtime_error("Cannot write test fixture");
}

std::string vdfEscape(const std::string& raw) {
    std::string out;
    out.reserve(raw.size() + 8);
    for (char c : raw) {
        if (c == '\\') out += "\\\\";
        else out += c;
    }
    return out;
}

bool pathsMatch(const std::optional<std::string>& actual, const fs::path& expected) {
    if (!actual) return false;
    std::error_code ec;
    return fs::equivalent(fs::u8path(*actual), expected, ec);
}

std::string makeManifest(const std::string& installDir, const std::string& buildId, const std::string& stateFlags = "4") {
    return "\"AppState\"\n{\n"
           "\t\"appid\"\t\t\"730\"\n"
           "\t\"installdir\"\t\t\"" + installDir + "\"\n"
           "\t\"StateFlags\"\t\t\"" + stateFlags + "\"\n"
           "\t\"buildid\"\t\t\"" + buildId + "\"\n"
           "}\n";
}

} // namespace

int main(int argc, char** argv) {
    const fs::path root = fs::temp_directory_path()
        / ("srp-detection-test-" + std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count()));
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{root};

    try {
        const fs::path bundle = argc > 1 ? fs::u8path(argv[1]) : fs::absolute("content");

        // 1. libraryfolders.vdf parsing & config/ fallback
        {
            const auto parsed = srp::core::parseLibraryPaths(
                "\"libraryfolders\"\n{\n"
                "\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Program Files (x86)\\\\Steam\"\n\t}\n"
                "\t\"1\"\n\t{\n\t\t\"path\"\t\t\"D:\\\\SteamLibrary\"\n\t}\n"
                "}\n");
            require(parsed.size() == 2 && parsed[0] == "C:\\Program Files (x86)\\Steam" && parsed[1] == "D:\\SteamLibrary",
                "parseLibraryPaths normalizes escaped multi-library VDF paths");

            const fs::path steamCfgFallback = root / "steam-config-fallback";
            const fs::path extraLib = root / "extra-lib";
            fs::create_directories(steamCfgFallback);
            fs::create_directories(extraLib);
            put(steamCfgFallback / "steamapps" / "libraryfolders.vdf", "\"libraryfolders\"\n{\n}\n");
            put(steamCfgFallback / "config" / "libraryfolders.vdf",
                "\"libraryfolders\"\n{\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + vdfEscape(extraLib.u8string()) + "\"\n\t}\n}\n");
            const auto libs = srp::core::readLibraryPaths(steamCfgFallback.u8string());
            require(libs.size() == 2 && pathsMatch(libs[0], steamCfgFallback) && pathsMatch(libs[1], extraLib),
                "readLibraryPaths falls back to config/libraryfolders.vdf and keeps steamRoot first");
        }

        // 2. Multi-library setup (Steam on lib0 without CS2, CS2 on lib1) + 4-guide deployment
        {
            const fs::path lib0 = root / "multi" / "steam-c";
            const fs::path lib1 = root / "multi" / "library-d";
            const fs::path cs2Dir = lib1 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER;
            fs::create_directories(lib0 / "steamapps");
            fs::create_directories(cs2Dir / "game" / "csgo" / "cfg");
            put(lib0 / "steamapps" / "libraryfolders.vdf",
                "\"libraryfolders\"\n{\n"
                "\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + vdfEscape(lib0.u8string()) + "\"\n\t}\n"
                "\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + vdfEscape(lib1.u8string()) + "\"\n\t}\n"
                "}\n");
            put(lib1 / "steamapps" / "appmanifest_730.acf", makeManifest(srp::core::DEFAULT_CS2_FOLDER, "27215354"));
            put(cs2Dir / "game" / "csgo" / "steam.inf", "PatchVersion=1.41.8.5\n");
            put(lib0 / "config" / "loginusers.vdf",
                "\"users\"\n{\n\t\"76561198000000123\"\n\t{\n\t\t\"PersonaName\"\t\t\"Player\"\n\t\t\"mostrecent\"\t\t\"1\"\n\t}\n}\n");

            const auto res = srp::core::detectAll(lib0.u8string());
            const fs::path expectedLocal = cs2Dir / "game" / "csgo" / "annotations" / "local";
            require(res.steamPath && pathsMatch(res.steamPath, lib0), "detectAll honors explicit Steam path override");
            require(res.cs2InstallState == srp::core::Cs2InstallState::Installed && pathsMatch(res.cs2InstallDir, cs2Dir),
                "detectAll locates CS2 on secondary Steam library");
            require(pathsMatch(res.cs2CfgPath, cs2Dir / "game" / "csgo" / "cfg"),
                "detectAll resolves CFG path on secondary Steam library");
            require(pathsMatch(res.annotationsPath, expectedLocal) && fs::is_directory(expectedLocal),
                "detectAll resolves and creates annotations/local inside verified secondary CS2 install");
            require(!fs::exists(lib0 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER),
                "detectAnnotationsPath never fabricates CS2 directories inside non-CS2 Steam root");
            require(res.cs2Version && *res.cs2Version == "v1.41.8.5 (Build 27215354)",
                "detectAll combines secondary library PatchVersion and buildid");
            require(res.currentUser && res.currentUser->accountId == "39734395" && res.userCfgPath.has_value(),
                "detectAll resolves active Steam user and userCfgPath from overridden Steam root");

            const auto libs = srp::core::readLibraryPaths(lib0.u8string());
            require(pathsMatch(srp::core::detectAnnotationsPath(libs), expectedLocal),
                "1-arg detectAnnotationsPath resolves secondary library without polluting lib0");

            srp::core::setBundledConfigDir(bundle.u8string());
            srp::core::setPackageStoreRoot((root / "store").u8string());
            require(srp::core::initializePackages().success, "initialize bundled packages for multi-library annotation deployment");
            const auto guides = srp::core::annotationGuides();
            require(guides.size() >= 4, "all bundled map guides loaded from catalog");
            std::vector<std::string> allIds;
            for (const auto& g : guides) allIds.push_back(g.id);
            const auto deployed = srp::core::operateAnnotationGuides(allIds, *res.annotationsPath, false);
            require(deployed.success && deployed.changed, "operateAnnotationGuides deploys all four guides to detected secondary library");
            for (const auto& g : guides) {
                const fs::path expectedFile = expectedLocal / fs::u8path(g.relativeFile());
                const auto state = srp::core::inspectAnnotation(g.id, *res.annotationsPath);
                require(fs::is_regular_file(expectedFile) && state.installed && state.matches,
                    "each deployed guide exists under local/<Guide>/<Guide>.txt and matches staged content");
            }
            require(!fs::exists(lib0 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER),
                "deploying all four guides leaves primary Steam library completely untouched");
        }

        // 3. Stale remnants & stale appmanifest on lib0 must not shadow real CS2 on lib1
        {
            const fs::path lib0 = root / "stale" / "steam-c";
            const fs::path lib1 = root / "stale" / "library-d";
            const fs::path staleDir = lib0 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER;
            const fs::path realDir = lib1 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER;
            fs::create_directories(staleDir / "game" / "csgo" / "cfg");
            fs::create_directories(staleDir / "game" / "csgo" / "annotations" / "local");
            fs::create_directories(realDir / "game" / "csgo" / "cfg");
            put(lib1 / "steamapps" / "appmanifest_730.acf", makeManifest(srp::core::DEFAULT_CS2_FOLDER, "22222222"));
            put(realDir / "game" / "csgo" / "steam.inf", "PatchVersion=1.41.9.0\n");

            const std::vector<std::string> libs = {lib0.u8string(), lib1.u8string()};
            const auto [state, installDir] = srp::core::detectCs2InstallState(libs);
            require(state == srp::core::Cs2InstallState::Installed && pathsMatch(installDir, realDir),
                "detectCs2InstallState prefers library with valid manifest over stale lib0 folders");
            require(pathsMatch(srp::core::detectCs2CfgPath(libs, installDir), realDir / "game" / "csgo" / "cfg"),
                "detectCs2CfgPath prefers manifest installDir over stale lib0 cfg remnant");
            require(pathsMatch(srp::core::detectAnnotationsPath(libs, installDir), realDir / "game" / "csgo" / "annotations" / "local"),
                "detectAnnotationsPath prefers manifest installDir over stale lib0 annotations remnant");

            // Also test stale manifest (no game/csgo) on lib0 paired with real CS2 + manifest on lib1
            const fs::path staleAcfLib0 = root / "stale-acf" / "steam-c";
            const fs::path realAcfLib1 = root / "stale-acf" / "library-d";
            const fs::path realAcfDir = realAcfLib1 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER;
            fs::create_directories(realAcfDir / "game" / "csgo" / "cfg");
            put(staleAcfLib0 / "steamapps" / "appmanifest_730.acf", makeManifest(srp::core::DEFAULT_CS2_FOLDER, "11111111"));
            put(realAcfLib1 / "steamapps" / "appmanifest_730.acf", makeManifest(srp::core::DEFAULT_CS2_FOLDER, "22222222"));
            put(realAcfDir / "game" / "csgo" / "steam.inf", "PatchVersion=1.41.9.1\n");
            const std::vector<std::string> acfLibs = {staleAcfLib0.u8string(), realAcfLib1.u8string()};
            const auto [acfState, acfDir] = srp::core::detectCs2InstallState(acfLibs);
            require(acfState == srp::core::Cs2InstallState::Installed && pathsMatch(acfDir, realAcfDir),
                "stale manifest without game/csgo does not shadow verified secondary CS2 installation");
            const auto version = srp::core::detectCs2Version(acfLibs, acfDir);
            require(version && *version == "v1.41.9.1 (Build 22222222)",
                "detectCs2Version reads buildid from verified installDir manifest rather than stale lib0 manifest");
        }

        // 4. Confirmed installDir failures must not fall through to stale remnants in another library
        {
            const fs::path lib0 = root / "no-fallthrough" / "steam-c";
            const fs::path lib1 = root / "no-fallthrough" / "library-d";
            const fs::path staleDir = lib0 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER;
            const fs::path realDir = lib1 / "steamapps" / "common" / srp::core::DEFAULT_CS2_FOLDER;
            fs::create_directories(staleDir / "game" / "csgo" / "cfg");
            fs::create_directories(realDir / "game" / "csgo");
            put(realDir / "game" / "csgo" / "annotations" / "local", "not a directory");
            put(lib1 / "steamapps" / "appmanifest_730.acf", makeManifest(srp::core::DEFAULT_CS2_FOLDER, "33333333"));

            const std::vector<std::string> libs = {lib0.u8string(), lib1.u8string()};
            const auto [state, installDir] = srp::core::detectCs2InstallState(libs);
            require(state == srp::core::Cs2InstallState::Installed && pathsMatch(installDir, realDir),
                "confirmed installDir resolved for no-fallthrough fixture");
            require(!srp::core::detectAnnotationsPath(libs, installDir).has_value()
                    && !fs::exists(staleDir / "game" / "csgo" / "annotations" / "local"),
                "blocked annotations/local on real install does not fall through or create dirs on stale lib0");
            require(!srp::core::detectCs2CfgPath(libs, installDir).has_value(),
                "missing cfg dir on confirmed real install does not fall through to stale lib0 cfg");
        }

        // 5. Custom UTF-8 installdir & uninstalled CS2 safety
        {
            const fs::path utf8Lib = root / fs::u8path("utf8-库");
            const std::string customFolder = "CS2-自定义目录";
            const fs::path customDir = utf8Lib / "steamapps" / "common" / fs::u8path(customFolder);
            fs::create_directories(customDir / "game" / "csgo" / "cfg");
            put(utf8Lib / "steamapps" / "appmanifest_730.acf", makeManifest(customFolder, "44444444"));

            const std::vector<std::string> libs = {utf8Lib.u8string()};
            const auto [state, installDir] = srp::core::detectCs2InstallState(libs);
            require(state == srp::core::Cs2InstallState::Installed && pathsMatch(installDir, customDir),
                "custom UTF-8 installdir in appmanifest_730.acf resolves cleanly");
            require(pathsMatch(srp::core::detectCs2CfgPath(libs, installDir), customDir / "game" / "csgo" / "cfg"),
                "detectCs2CfgPath resolves custom UTF-8 installdir");
            require(pathsMatch(srp::core::detectAnnotationsPath(libs, installDir), customDir / "game" / "csgo" / "annotations" / "local"),
                "detectAnnotationsPath resolves custom UTF-8 installdir");

            const fs::path emptyLib = root / "empty-steam";
            fs::create_directories(emptyLib / "steamapps");
            const std::vector<std::string> emptyLibs = {emptyLib.u8string()};
            require(srp::core::detectCs2InstallState(emptyLibs).first == srp::core::Cs2InstallState::NotInstalled
                    && !srp::core::detectAnnotationsPath(emptyLibs).has_value()
                    && !fs::exists(emptyLib / "steamapps" / "common"),
                "uninstalled CS2 returns NotInstalled/nullopt and creates zero directories");
        }

        std::cout << "ALL DETECTION CHECKS PASSED\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}

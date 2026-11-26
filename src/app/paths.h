// paths.h - where the app keeps its data. The database lives in the
// user's data directory, not next to the executable, so rebuilding or
// deleting the build folder never wipes your history.
//
//   Linux:   $XDG_DATA_HOME/communication-coach  (default ~/.local/share/communication-coach)
//   Windows: %APPDATA%\CommunicationCoach
//   macOS:   ~/Library/Application Support/CommunicationCoach
//
// Override with the COACH_DATA_DIR environment variable.

#ifndef COACH_APP_PATHS_H
#define COACH_APP_PATHS_H

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace coach::app {

inline std::string DataDir() {
    namespace fs = std::filesystem;
    fs::path dir;
    if (const char* override_dir = std::getenv("COACH_DATA_DIR"); override_dir && *override_dir) {
        dir = override_dir;
    } else {
#if defined(_WIN32)
        if (const char* appdata = std::getenv("APPDATA")) dir = fs::path(appdata) / "CommunicationCoach";
#elif defined(__APPLE__)
        if (const char* home = std::getenv("HOME")) dir = fs::path(home) / "Library/Application Support/CommunicationCoach";
#else
        if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) dir = fs::path(xdg) / "communication-coach";
        else if (const char* home = std::getenv("HOME")) dir = fs::path(home) / ".local/share/communication-coach";
#endif
    }
    if (dir.empty()) return ".";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) return ".";
    return dir.string();
}

}  // namespace coach::app

#endif  // COACH_APP_PATHS_H

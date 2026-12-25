// The Xbox app's entry: libuwp makes the app's window and calls back; the game then runs its usual main loop in it.
#include "libuwp.h"

#include "platform.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <windows.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Foundation.h>

int refallMain(int argc, char** argv); // main.cpp

// The game's arguments for this start alone: <data>/start.txt, sent by portal.py (`start -- ...`) for tests: one
// argument per line, or NAME=VALUE for a variable. Read once, then gone: a start from the console is a plain one.
static std::vector<std::string> arguments() {
    std::vector<std::string> args{"refall"};
    const std::filesystem::path p = platform::appDataDir() / "start.txt";
    {
        std::ifstream f(p);
        for (std::string line; std::getline(f, line);) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (line.empty()) continue;
            const size_t eq = line.find('=');
            if (line[0] != '-' && eq != std::string::npos && line.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == eq)
                xboxSetenv(line.substr(0, eq), line.substr(eq + 1));
            else args.push_back(line);
        }
    }
    std::error_code ec;
    std::filesystem::remove(p, ec);
    return args;
}

// Now and then, started right after a long game was closed, the app is refused its own DLLs ("cross-partition private
// file/section access"), all of them and for as long as it runs; the next start is fine. So it asks for one.
static bool refused() {
    if (LoadPackagedLibrary(L"z-1.dll", 0)) return false;
    std::printf("[xbox] the DLLs are refused (error %lu): starting again\n", GetLastError());
    std::fflush(stdout);
    Sleep(1500);
    winrt::Windows::ApplicationModel::Core::CoreApplication::RequestRestartAsync(L"");
    for (int i = 0; i < 40; i++) { uwp_ProcessEvents(); Sleep(100); }
    return true;
}

static int game() {
    try {
        platform::standaloneStart(); // (the log)
        if (refused()) return 1;
        static std::vector<std::string> args = arguments(); // (after: a new start still finds them)
        int w = 1920, h = 1080;
        uwp_GetScreenSize(&w, &h);
        args.insert(args.begin() + 1, {"--size", std::to_string(w) + "x" + std::to_string(h)});
        static std::vector<char*> argv;
        for (std::string& a : args) argv.push_back(a.data());
        argv.push_back(nullptr);
        return refallMain((int)args.size(), argv.data());
    } catch (const winrt::hresult_error& e) {
        std::printf("[xbox] stopped: %s\n", winrt::to_string(e.message()).c_str());
    } catch (const std::exception& e) {
        std::printf("[xbox] stopped: %s\n", e.what());
    }
    std::fflush(stdout);
    return 1;
}

int CALLBACK WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return uwp_main(game); }

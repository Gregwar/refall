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

void xboxRestart() {
    const std::filesystem::path mark = platform::appCacheDir() / "restarted";
    std::error_code ec;
    if (std::filesystem::exists(mark, ec)) { std::filesystem::remove(mark, ec); return; }
    std::ofstream(mark) << "1";
    std::printf("[xbox] starting again\n");
    std::fflush(stdout);
    winrt::Windows::ApplicationModel::Core::CoreApplication::RequestRestartAsync(L"");
    for (int i = 0; i < 50; i++) { uwp_ProcessEvents(); Sleep(100); }
}

static int game() {
    try {
        static std::vector<std::string> args = arguments();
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

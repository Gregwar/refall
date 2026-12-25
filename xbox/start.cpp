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

// The OpenGL driver's DLLs, opened before GLFW does. Now and then the system refuses to open one from the package for a
// while ("cross-partition private file/section access"), in this process and the next ones alike: a copy in the app's
// own folder is opened instead (what needs a DLL by its name takes the one already there).
extern "C" __declspec(dllimport) HMODULE WINAPI LoadLibraryExW(LPCWSTR, HANDLE, DWORD);
static void openDriver() {
    const std::filesystem::path from = platform::executableDir(), copies = platform::appCacheDir() / "driver";
    std::error_code ec;
    for (const wchar_t* name : {L"z-1.dll", L"dxil.dll", L"libgallium_wgl.dll", L"opengl32.dll"}) {
        if (LoadPackagedLibrary(name, 0)) continue;
        const DWORD why = GetLastError();
        std::filesystem::create_directories(copies, ec);
        std::filesystem::copy_file(from / name, copies / name, std::filesystem::copy_options::overwrite_existing, ec);
        const bool ok = !ec && LoadLibraryExW((copies / name).c_str(), nullptr, 0x00000008); // (LOAD_WITH_ALTERED_SEARCH_PATH)
        std::printf("[xbox] %ls refused (error %lu); its copy: %s (%lu)\n", name, why, ok ? "opened" : ec ? ec.message().c_str() : "refused", ok ? 0 : GetLastError());
    }
}

static int game() {
    try {
        static std::vector<std::string> args = arguments();
        int w = 1920, h = 1080;
        uwp_GetScreenSize(&w, &h);
        platform::standaloneStart(); // (the log)
        openDriver();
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

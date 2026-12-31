// The Xbox app's entry: libuwp makes the app's window and calls back; the game then runs its usual main loop in it.
#include "libuwp.h"

#include "platform.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include <windows.h>
#include <dxgi1_4.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Display.Core.h>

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

// ---- The screen at 120 Hz (OPTIONS > GRAPHICS > FRAME RATE)
namespace hz {
using namespace winrt::Windows::Graphics::Display::Core;
using winrt::Windows::Foundation::AsyncStatus;
constexpr double EACH = 1000.0 / 119.88; // ms
static bool on = false;
static std::atomic<double> g_blank{0}; // the last blank told, ms

static double ms() {
    static const double f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return (double)q.QuadPart; }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return 1000.0 * t.QuadPart / f;
}
// (this thread is the window's: its events go on while the console answers)
template <class Op> static bool wait(const Op& op) {
    for (int i = 0; i < 500 && op.Status() == AsyncStatus::Started; i++) { uwp_ProcessEvents(); Sleep(20); }
    return op.Status() == AsyncStatus::Completed;
}
static void settle() { for (int i = 0; i < 50; i++) { uwp_ProcessEvents(); Sleep(20); } }
static void now(const char* what, const HdmiDisplayInformation& info) {
    const auto m = info.GetCurrentDisplayMode();
    std::printf("[screen] %s: %ux%u at %.2f Hz\n", what, m.ResolutionWidthInRawPixels(), m.ResolutionHeightInRawPixels(), m.RefreshRate());
    std::fflush(stdout);
}
static winrt::com_ptr<IDXGIAdapter1> adapter() {
    winrt::com_ptr<IDXGIFactory4> f;
    winrt::com_ptr<IDXGIAdapter1> a;
    if (SUCCEEDED(CreateDXGIFactory2(0, IID_PPV_ARGS(f.put())))) f->EnumAdapters1(0, a.put());
    return a;
}
static bool set(bool to) {
    if (to == on) return true;
    try {
        const auto info = HdmiDisplayInformation::GetForCurrentView();
        if (!info) return !to;
        if (!to) {
            on = false;
            wait(info.SetDefaultDisplayModeAsync());
            settle();
            now("back in the console's mode", info);
            return true;
        }
        // (the mode that changes nothing but the rate)
        const HdmiDisplayMode is = info.GetCurrentDisplayMode();
        HdmiDisplayMode best{nullptr};
        int most = -1;
        for (const auto& m : info.GetSupportedDisplayModes()) {
            if (m.ResolutionWidthInRawPixels() != is.ResolutionWidthInRawPixels() || m.ResolutionHeightInRawPixels() != is.ResolutionHeightInRawPixels() ||
                m.StereoEnabled() || std::abs(m.RefreshRate() - 120.0) > 1.0) continue;
            const int alike = 4 * (m.ColorSpace() == is.ColorSpace()) + 2 * (m.PixelEncoding() == is.PixelEncoding()) + (m.BitsPerPixel() == is.BitsPerPixel());
            if (alike > most) { most = alike; best = m; }
        }
        if (!best) { now("no 120 Hz beside", info); return false; }
        const auto op = info.RequestSetCurrentDisplayModeAsync(best);
        on = wait(op) && op.GetResults();
        settle();
        now(on ? "asked for 120 Hz" : "120 Hz refused", info);
    } catch (const winrt::hresult_error& e) {
        std::printf("[screen] failed: 0x%08X %s\n", (unsigned)(int32_t)e.code(), winrt::to_string(e.message()).c_str());
        return !to;
    }
    return on == to;
}
// The console tells an app of one blank in two: a thread notes them, the other falls halfway. A frame is given just before
// the next of the two (REFALL_XBOX_LEAD=MS: how long before).
static void half() {
    static const bool told = [] {
        std::thread([] {
            winrt::com_ptr<IDXGIOutput> out;
            if (const auto a = adapter()) a->EnumOutputs(0, out.put());
            while (out && SUCCEEDED(out->WaitForVBlank())) g_blank = ms();
        }).detach();
        return true;
    }();
    static const double lead = std::getenv("REFALL_XBOX_LEAD") ? std::atof(std::getenv("REFALL_XBOX_LEAD")) : 0.35;
    static double last = 0;
    if (!told || g_blank == 0) return;
    const double t = ms(), base = g_blank - lead;
    double at = base + std::ceil((t - base) / EACH) * EACH;
    if (at - last < 0.5 * EACH) at += EACH;
    while (ms() < at - 1.8) Sleep(1);
    while (ms() < at) YieldProcessor();
    last = at;
}
static double scan() {
    struct Open { LUID luid; UINT adapter; };
    struct Line { UINT adapter, source; BOOLEAN blank; UINT line; };
    static LONG(WINAPI* line)(Line*) = nullptr;
    static Open o{};
    static const bool ok = [] {
        MEMORY_BASIC_INFORMATION m{};
        VirtualQuery((const void*)&GetProcAddress, &m, sizeof m);
        using Load = HMODULE(WINAPI*)(LPCWSTR, HANDLE, DWORD); // (not given to apps by name)
        const auto load = (Load)GetProcAddress((HMODULE)m.AllocationBase, "LoadLibraryExW");
        const HMODULE gdi = load ? load(L"gdi32.dll", nullptr, 0x800) : nullptr;
        const auto open = gdi ? (LONG(WINAPI*)(Open*))GetProcAddress(gdi, "D3DKMTOpenAdapterFromLuid") : nullptr;
        line = gdi ? (decltype(line))GetProcAddress(gdi, "D3DKMTGetScanLine") : nullptr;
        DXGI_ADAPTER_DESC1 d{};
        const auto a = adapter();
        if (!open || !line || !a || FAILED(a->GetDesc1(&d))) return false;
        o.luid = d.AdapterLuid;
        return open(&o) == 0;
    }();
    Line l{o.adapter, 0};
    return ok && !line(&l) && !l.blank ? (std::min)(1.0, l.line / 1080.0) : -1.0;
}
} // namespace hz
bool xboxScreen120(bool on) { return hz::set(on); }
void xboxHalfBlank() { hz::half(); }
double xboxScanLine() { return hz::scan(); }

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

#pragma once
// Small portability layer (Linux, macOS, Windows): paths, finding and running external tools.
#include <cstdio>
#include <filesystem>
#include <string>

namespace platform {

std::filesystem::path executableDir();  // folder of the running binary
std::filesystem::path homeDir();
std::filesystem::path cacheDir();       // per-user cache root (XDG / ~/Library/Caches / %LOCALAPPDATA%)
std::filesystem::path dataDir();        // per-user data root (XDG / ~/Library/Application Support / %APPDATA%)
// The game's own folders in them: <cache>/refall and <data>/refall (a "zentris" folder left by the game's former
// name is moved there on first use).
std::filesystem::path appCacheDir();
std::filesystem::path appDataDir();

// Full path of an executable found in PATH, or "" (".exe" is implied on Windows).
std::string findExecutable(const std::string& name);

// Quotes one argument for the platform shell used by run()/openRead().
std::string quoteArg(const std::string& arg);

// Runs a command line with stdout/stderr discarded; returns the exit code.
int run(const std::string& cmd);
// Runs a command line and returns a stream on its stdout (stderr discarded); close with closeRead().
FILE* openRead(const std::string& cmd);
int closeRead(FILE* f);
// Runs a command line and returns a stream on its stdin (binary); close with closeRead().
FILE* openWrite(const std::string& cmd);

// Makes stdout line-buffered where supported (safe on every platform).
void lineBufferStdout();

// The standalone build (REFALL_STANDALONE: the releases' single files that need no Python: the Windows .exe, the Linux
// AppImage, the macOS app). standaloneStart (nothing in other builds): stdout and stderr to
// <cache>/refall/refall.log (on Windows always, with a hidden console the tools it runs share; elsewhere when not
// started from a terminal). ensureTools: yt-dlp, ffmpeg and deno fetched into <cache>/refall/tools when missing, that
// folder put first in PATH (once; the first caller waits while they download, a few minutes at most). In other builds it only updates the game's own yt-dlp (below), when there is one.
void standaloneStart();
void ensureTools();

// The game's own yt-dlp (<cache>/refall/tools), in every build but the web's: it comes before the system's, which
// may be too old for YouTube, and is updated once a week. ownYtdlp: its path, "" when there is none.
// renewYtdlp, after yt-dlp failed: downloads it, or updates it (once per run; other callers wait for it).
// ytdlpGeneration changes when that brought another version, so when trying again is worth it.
std::string ownYtdlp();
void renewYtdlp();
int ytdlpGeneration();

} // namespace platform

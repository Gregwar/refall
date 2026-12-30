#pragma once
// YouTube playlists / videos as a song source, through the external yt-dlp tool (personal use: downloading
// from YouTube is against its terms of service). Songs are fetched on demand and cached as MP3.
#include <string>
#include <vector>

// Songs played when none are given (refall and refall-scope).
inline constexpr const char* DEFAULT_PLAYLIST = "https://www.youtube.com/playlist?list=PLPWC9IDC1n_Q";
// Free play's built-in playlists, offered first (they can't be removed): the chillout one, its default, then the electro one.
inline constexpr const char* CHILL_PLAYLIST = "https://www.youtube.com/playlist?list=PLfkTMEJBC-QloNdxNaWDZ4YtJwdknSm2C";
inline constexpr const char* CHILL_PLAYLIST_TITLE = "Chillout 2026";
inline constexpr const char* ELECTRO_PLAYLIST = "https://www.youtube.com/playlist?list=PLa1E0oX0lRB9N1s0k6wK3oVI2WYYJu5HQ";
inline constexpr const char* ELECTRO_PLAYLIST_TITLE = "Electro House 2026";

// True for http(s) URLs.
// The yt-dlp to run, quoted for the shell with its options for this system ("" when there is none).
std::string ytdlpCommand();
bool isUrl(const std::string& s);

// Library entries for remote songs look like "ytdl:<id>\t<title>".
bool isYoutubeEntry(const std::string& entry);
std::string youtubeEntryTitle(const std::string& entry);

// Expands a playlist / video URL into library entries (empty on failure; prints why). Listings are
// cached: a known URL starts at once from its cached list, refreshed in the background for the next run.
// needDurations: a cached list whose videos' lengths aren't known (cached by an older version) is listed again first.
std::vector<std::string> resolveYoutube(const std::string& url, bool needDurations = false);

// A video's length in seconds, as its playlist's listing gave it (an entry or a video id), -1 if unknown.
int youtubeDuration(const std::string& entry);

// The library entry of a video id, with its title when a cached listing knows it (no network).
std::string youtubeEntryForId(const std::string& id);

// True if the entry's audio is already in the cache.
bool isYoutubeCached(const std::string& entry);
// Whether songs can be downloaded here at all: not on the Xbox (no program can be run there: it plays those copied to it).
// REFALL_TEST_NO_DOWNLOADS=1: as there.
bool canDownloadSongs();

// Downloads (or reuses from cache) the audio of an entry now; returns a local file path, or "" on failure.
// Never waits behind background downloads (only for the same song if it is already being downloaded).
std::string fetchYoutubeAudio(const std::string& entry);

// Queues songs for background download (one at a time, never blocking the caller).
void prefetchYoutubeAudio(const std::vector<std::string>& entries);

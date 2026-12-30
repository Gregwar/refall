#include "youtube.hpp"

#include "platform.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#ifdef __EMSCRIPTEN__
#include <emscripten/fetch.h>
#endif

namespace fs = std::filesystem;

namespace {

std::string shellQuote(const std::string& s) { return platform::quoteArg(s); }

// yt-dlp: the game's own copy when there is one (fetched once another failed, see renewed), else the one installed
// alongside the pip/pipx/uvx package, else from PATH, else the usual pipx/pip user location. YouTube extraction needs a JavaScript runtime: yt-dlp uses deno by
// default; if only node is installed, tell it to use node.
std::string ytdlp() {
    platform::ensureTools(); // (the standalone build fetches it on first use; the game's own copy is kept up to date)
    std::string tool;
    const char* bundled = std::getenv("REFALL_YTDLP");
    std::error_code ec;
    if (std::string own = platform::ownYtdlp(); !own.empty()) tool = shellQuote(own);
    else if (bundled && *bundled && fs::exists(bundled, ec)) tool = shellQuote(bundled);
    else if (std::string p = platform::findExecutable("yt-dlp"); !p.empty()) tool = shellQuote(p);
    else if (fs::path p = platform::homeDir() / ".local" / "bin" / "yt-dlp"; fs::exists(p, ec)) tool = shellQuote(p.string());
    if (tool.empty()) return "";
    if (platform::findExecutable("deno").empty() && !platform::findExecutable("node").empty()) tool += " --js-runtimes node";
    return tool;
}

// yt-dlp failed, or is missing: it may be too old for YouTube, which changes often. Gets the latest one; true when
// that is another version than the failed one (`gen`: platform::ytdlpGeneration() before it ran).
[[maybe_unused]] bool renewed(int gen) {
    if (platform::ytdlpGeneration() == gen) {
        std::printf("[youtube] yt-dlp failed: it may be out of date, looking for a newer one ...\n");
        std::fflush(stdout);
        platform::renewYtdlp();
    }
    return platform::ytdlpGeneration() != gen;
}

std::string cacheDir() {
    fs::path dir = platform::appCacheDir() / "youtube";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir.string();
}

bool safeId(const std::string& id) {
    if (id.empty() || id.size() > 64) return false;
    for (char c : id)
        if (!(isalnum((unsigned char)c) || c == '-' || c == '_')) return false;
    return true;
}

} // namespace

std::string ytdlpCommand() { return ytdlp(); }

bool isUrl(const std::string& s) { return s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0; }

bool isYoutubeEntry(const std::string& entry) { return entry.rfind("ytdl:", 0) == 0; }

std::string youtubeEntryTitle(const std::string& entry) {
    size_t tab = entry.find('\t');
    return tab == std::string::npos ? entry.substr(5) : entry.substr(tab + 1);
}

// A link with a list= parameter (e.g. watch?v=...&list=...) means the whole playlist.
static std::string playlistUrl(const std::string& url) {
    size_t p = url.find("list=");
    if (p == std::string::npos || (p > 0 && url[p - 1] != '?' && url[p - 1] != '&')) return url;
    std::string id;
    for (size_t i = p + 5; i < url.size() && url[i] != '&' && url[i] != '#'; i++) id += url[i];
    if (!safeId(id)) return url;
    return "https://www.youtube.com/playlist?list=" + id;
}

// The videos' lengths, as the listings give them: <cache>/refall/youtube/durations.tsv, one "id<TAB>seconds" per line.
static std::mutex durMutex;
static std::map<std::string, int> durations;
static bool durLoaded = false;

static fs::path durationsFile() { return fs::path(cacheDir()) / "durations.tsv"; }

static void loadDurations() { // (under durMutex)
    if (durLoaded) return;
    durLoaded = true;
    FILE* f = std::fopen(durationsFile().string().c_str(), "rb");
    if (!f) return;
    char line[256];
    while (std::fgets(line, sizeof(line), f)) {
        std::string s(line);
        const size_t tab = s.find('\t');
        if (tab == std::string::npos) continue;
        const std::string id = s.substr(0, tab);
        if (safeId(id)) durations[id] = std::atoi(s.c_str() + tab + 1);
    }
    std::fclose(f);
}

static void addDurations(const std::map<std::string, int>& got) {
    if (got.empty()) return;
    std::lock_guard<std::mutex> lock(durMutex);
    loadDurations();
    for (const auto& [id, d] : got) durations[id] = d;
    // written to a temporary file then renamed (see writeList)
    fs::path tmp = durationsFile();
    tmp += ".tmp";
    FILE* f = std::fopen(tmp.string().c_str(), "wb");
    if (!f) return;
    for (const auto& [id, d] : durations) std::fprintf(f, "%s\t%d\n", id.c_str(), d);
    std::fclose(f);
    std::error_code ec;
    fs::rename(tmp, durationsFile(), ec);
}

int youtubeDuration(const std::string& entry) {
    const size_t tab = entry.find('\t');
    const std::string id = entry.rfind("ytdl:", 0) == 0 ? entry.substr(5, tab == std::string::npos ? std::string::npos : tab - 5) : entry;
    std::lock_guard<std::mutex> lock(durMutex);
    loadDurations();
    const auto it = durations.find(id);
    return it == durations.end() ? -1 : it->second;
}

// Runs yt-dlp to list a playlist / video; ok is false when yt-dlp is missing or fails. (The videos' lengths come with
// the listing, at no cost: kept for youtubeDuration.)
static std::vector<std::string> listYoutubeOnce(const std::string& url, bool quiet, bool& ok) {
    std::vector<std::string> out;
    ok = false;
#ifdef __EMSCRIPTEN__
    // (the web build plays the campaign's songs only, served with the page: no yt-dlp)
    if (!quiet) std::fprintf(stderr, "[youtube] the web version plays the campaign's songs only (%s)\n", url.c_str());
    return out;
#endif
    std::string tool = ytdlp();
    if (tool.empty()) {
        if (!quiet)
            std::fprintf(stderr, "[youtube] yt-dlp not found: install it (e.g. `pipx install yt-dlp`) to play %s\n",
                         url.c_str());
        return out;
    }
    std::string cmd = tool + " --flat-playlist --yes-playlist --no-warnings --print " + shellQuote("%(id)s\t%(duration)s\t%(title)s") +
                      " " + shellQuote(url);
    if (!quiet) std::printf("[youtube] listing %s ...\n", url.c_str());
    FILE* p = platform::openRead(cmd);
    if (!p) return out;
    char line[2048];
    std::map<std::string, int> got;
    while (std::fgets(line, sizeof(line), p)) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        size_t tab = s.find('\t');
        std::string id = s.substr(0, tab);
        if (!safeId(id)) continue;
        // the length ("NA" when the listing doesn't know it), then the title
        std::string rest = tab == std::string::npos ? id : s.substr(tab + 1);
        const size_t tab2 = rest.find('\t');
        if (tab2 != std::string::npos) {
            const std::string d = rest.substr(0, tab2);
            if (!d.empty() && d[0] >= '0' && d[0] <= '9') got[id] = (int)std::atof(d.c_str());
            rest = rest.substr(tab2 + 1);
        }
        const std::string& title = rest;
        if (title == "[Private video]" || title == "[Deleted video]") continue;
        out.push_back("ytdl:" + id + "\t" + title);
    }
    ok = platform::closeRead(p) == 0 && !out.empty();
    addDurations(got);
    return out;
}

// The same, tried again with the latest yt-dlp when it fails (not for a quiet listing, a refresh in the background).
static std::vector<std::string> listYoutube(const std::string& url, bool quiet, bool& ok) {
    const int gen = platform::ytdlpGeneration();
    std::vector<std::string> out = listYoutubeOnce(url, quiet, ok);
#ifndef __EMSCRIPTEN__
    if (!ok && !quiet) {
        if (renewed(gen)) out = listYoutubeOnce(url, quiet, ok);
        if (!ok) std::fprintf(stderr, "[youtube] could not list %s%s\n", url.c_str(), out.empty() ? "" : " entirely");
    }
#endif
    return out;
}

// Cached listings: <cache>/refall/youtube/lists/<key>.tsv, one "id<TAB>title" per line.
static fs::path listsDir() {
    fs::path dir = fs::path(cacheDir()) / "lists";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}

// The value of a URL parameter (list=, v=), "" if absent or unsafe.
static std::string urlParam(const std::string& url, const std::string& name) {
    size_t p = url.find(name + "=");
    while (p != std::string::npos && p > 0 && url[p - 1] != '?' && url[p - 1] != '&') p = url.find(name + "=", p + 1);
    if (p == std::string::npos) return "";
    std::string v;
    for (size_t i = p + name.size() + 1; i < url.size() && url[i] != '&' && url[i] != '#'; i++) v += url[i];
    return safeId(v) ? v : "";
}

static fs::path listCacheFile(const std::string& url) {
    std::string key;
    if (std::string l = urlParam(url, "list"); !l.empty()) key = "list-" + l;
    else if (std::string v = urlParam(url, "v"); !v.empty()) key = "video-" + v;
    else {
        char b[32];
        std::snprintf(b, sizeof(b), "url-%016llx", (unsigned long long)std::hash<std::string>{}(url));
        key = b;
    }
    return listsDir() / (key + ".tsv");
}

static std::vector<std::string> readList(const fs::path& file) {
    std::vector<std::string> out;
    FILE* f = std::fopen(file.string().c_str(), "rb");
    if (!f) return out;
    char line[2048];
    while (std::fgets(line, sizeof(line), f)) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (safeId(s.substr(0, s.find('\t')))) out.push_back("ytdl:" + s);
    }
    std::fclose(f);
    return out;
}

// Written to a temporary file then renamed, so an exit mid-write never leaves a truncated list.
static void writeList(const fs::path& file, const std::vector<std::string>& entries) {
    fs::path tmp = file;
    tmp += ".tmp";
    FILE* f = std::fopen(tmp.string().c_str(), "wb");
    if (!f) return;
    for (const auto& e : entries) std::fprintf(f, "%s\n", e.substr(5).c_str());
    std::fclose(f);
    std::error_code ec;
    fs::rename(tmp, file, ec);
}

std::vector<std::string> resolveYoutube(const std::string& rawUrl, bool needDurations) {
    const std::string url = playlistUrl(rawUrl);
    const fs::path cached = listCacheFile(url);
    std::vector<std::string> out = readList(cached);
    bool ok = false;
    if (needDurations && !out.empty()) { // a list cached before the lengths were kept: listed again now, for them
        int known = 0;
        for (const auto& e : out) known += youtubeDuration(e) >= 0;
        if (known * 2 < (int)out.size()) out.clear();
    }
    if (!out.empty()) {
        // Start at once from the cached listing; refresh it in the background for the next run.
        std::printf("[youtube] %zu songs (cached list of %s, refreshing it for next time)\n", out.size(), url.c_str());
        std::thread([url, cached] {
            bool fresh = false;
            auto list = listYoutube(url, true, fresh);
            if (fresh) writeList(cached, list);
        }).detach();
        return out;
    }
    out = listYoutube(url, false, ok);
    if (ok) writeList(cached, out);
    std::printf("[youtube] %zu songs\n", out.size());
    if (out.size() == 1 && url.find("list=") == std::string::npos)
        std::printf("[youtube] tip: this link is a single video. For a playlist, pass its list= link and put the URL\n"
                    "          in quotes: an unquoted '&' cuts the URL in the shell.\n");
    return out;
}

std::string youtubeEntryForId(const std::string& id) {
    if (!safeId(id)) return "";
    std::error_code ec;
    for (auto& f : fs::directory_iterator(listsDir(), ec))
        if (f.path().extension() == ".tsv")
            for (auto& e : readList(f.path()))
                if (e.compare(5, id.size() + 1, id + "\t") == 0) return e;
    return "ytdl:" + id + "\t" + id;
}

static std::string entryId(const std::string& entry) {
    size_t tab = entry.find('\t');
    return entry.substr(5, tab == std::string::npos ? std::string::npos : tab - 5);
}

bool canDownloadSongs() {
#ifdef REFALL_XBOX
    return false;
#else
    static const bool off = std::getenv("REFALL_TEST_NO_DOWNLOADS") != nullptr;
    return !off;
#endif
}

bool isYoutubeCached(const std::string& entry) {
    std::string id = entryId(entry);
    if (!safeId(id)) return false;
    std::error_code ec;
    fs::path file = fs::path(cacheDir()) / (id + ".mp3");
    return fs::exists(file, ec) && fs::file_size(file, ec) > 0;
}

namespace {
// Download bookkeeping: songs being downloaded right now, and the background queue.
std::mutex dlMutex;
std::condition_variable dlDone;
std::set<std::string> inProgress;
std::deque<std::string> backgroundQueue;
bool workerRunning = false;

#ifdef __EMSCRIPTEN__
// The web build: the song comes from the page's own server, songs/<id>.mp3 next to it (tools/web.sh puts the
// campaign's songs there), fetched synchronously (only ever on a loader thread, never the browser's main thread).
bool download(const std::string& id, const std::string& title) {
    std::printf("[web] fetching %s ...\n", title.c_str());
    std::fflush(stdout);
    const std::string url = "songs/" + id + ".mp3";
    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    std::strcpy(attr.requestMethod, "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY | EMSCRIPTEN_FETCH_SYNCHRONOUS;
    for (int attempt = 0; attempt < 2; attempt++) {
        emscripten_fetch_t* f = emscripten_fetch(&attr, url.c_str());
        const bool ok = f && f->status == 200 && f->numBytes > 0;
        if (ok) {
            const fs::path file = fs::path(cacheDir()) / (id + ".mp3"), tmp = fs::path(cacheDir()) / (id + ".part");
            FILE* out = std::fopen(tmp.string().c_str(), "wb");
            bool written = out && std::fwrite(f->data, 1, (size_t)f->numBytes, out) == (size_t)f->numBytes;
            if (out) std::fclose(out);
            emscripten_fetch_close(f);
            std::error_code ec;
            if (written) fs::rename(tmp, file, ec);
            if (written && !ec) return true;
        } else {
            std::fprintf(stderr, "[web] %s: HTTP %d%s\n", url.c_str(), f ? (int)f->status : -1, attempt == 0 ? ", trying again" : "");
            if (f) emscripten_fetch_close(f);
        }
    }
    std::fprintf(stderr, "[web] could not fetch %s (%s)\n", title.c_str(), id.c_str());
    return false;
}
#else
bool download(const std::string& id, const std::string& title) {
    if (!canDownloadSongs()) return false;
    std::printf("[youtube] downloading %s ...\n", title.c_str());
    std::fflush(stdout);
    const std::string out = (fs::path(cacheDir()) / "%(id)s.%(ext)s").string();
    // The song counts as there when its file is (yt-dlp may report a passing error after it), and a failed
    // download is tried once more (YouTube refuses a first request now and then),
    // then once more if a newer yt-dlp can be had.
    const fs::path file = fs::path(cacheDir()) / (id + ".mp3");
    auto there = [&] {
        std::error_code ec;
        return fs::exists(file, ec) && fs::file_size(file, ec) > 0;
    };
    auto attempt = [&] {
        const std::string tool = ytdlp();
        if (tool.empty()) return false;
        std::string cmd = tool + " -q --no-warnings --no-playlist -f bestaudio -x --audio-format mp3 --audio-quality 2 -o " +
                          shellQuote(out);
        // ffmpeg converts the audio: the launcher points to a bundled one when the system has none.
        if (const char* ff = std::getenv("REFALL_FFMPEG"); ff && *ff) cmd += " --ffmpeg-location " + shellQuote(ff);
        cmd += " -- " + id;
        const int rc = platform::run(cmd);
        if (there()) return true;
        std::fprintf(stderr, "[youtube] %s: yt-dlp failed (%d)\n", id.c_str(), rc);
        return false;
    };
    const int gen = platform::ytdlpGeneration();
    if (attempt() || attempt() || (renewed(gen) && attempt())) return true;
    std::fprintf(stderr, "[youtube] could not download %s (%s)\n", title.c_str(), id.c_str());
    return false;
}
#endif
} // namespace

std::string fetchYoutubeAudio(const std::string& entry) {
    const std::string id = entryId(entry);
    if (!safeId(id)) return "";
    const std::string file = (fs::path(cacheDir()) / (id + ".mp3")).string();
    {
        std::unique_lock<std::mutex> lock(dlMutex);
        dlDone.wait(lock, [&] { return !inProgress.count(id); }); // same song already downloading
        if (isYoutubeCached(entry)) return file;
        inProgress.insert(id);
        backgroundQueue.erase(std::remove(backgroundQueue.begin(), backgroundQueue.end(), entry), backgroundQueue.end());
    }
    bool ok = download(id, youtubeEntryTitle(entry));
    {
        std::lock_guard<std::mutex> lock(dlMutex);
        inProgress.erase(id);
    }
    dlDone.notify_all();
    return ok ? file : "";
}

void prefetchYoutubeAudio(const std::vector<std::string>& entries) {
    std::lock_guard<std::mutex> lock(dlMutex);
    for (const auto& e : entries) {
        if (!safeId(entryId(e)) || isYoutubeCached(e) || inProgress.count(entryId(e))) continue;
        if (std::find(backgroundQueue.begin(), backgroundQueue.end(), e) == backgroundQueue.end())
            backgroundQueue.push_back(e);
    }
    if (workerRunning || backgroundQueue.empty()) return;
    workerRunning = true;
    std::thread([] {
        for (;;) {
            std::string e, id;
            {
                std::lock_guard<std::mutex> lock(dlMutex);
                while (!backgroundQueue.empty() &&
                       (isYoutubeCached(backgroundQueue.front()) || inProgress.count(entryId(backgroundQueue.front()))))
                    backgroundQueue.pop_front();
                if (backgroundQueue.empty()) { workerRunning = false; return; }
                e = backgroundQueue.front();
                backgroundQueue.pop_front();
                id = entryId(e);
                inProgress.insert(id);
            }
            download(id, youtubeEntryTitle(e));
            {
                std::lock_guard<std::mutex> lock(dlMutex);
                inProgress.erase(id);
            }
            dlDone.notify_all();
        }
    }).detach();
}

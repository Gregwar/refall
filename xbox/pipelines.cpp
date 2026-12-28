// The console's driver compiles every program again at each launch, at its first draw: up to 20 s for a level (a single sky:
// 13 s), and Mesa has no cache on disk in this build. Direct3D gives a compiled pipeline back as a blob, though, and takes it
// again: they are kept in the app's cache folder, one file each, and handed over the next time the same one is asked for.
//
// Mesa makes its pipelines itself, so its calls are met on the way: Direct3D 12 has one device a process, whose table of
// methods is changed for a copy with ours in it. Also told in the log: the calls that take long, once a level is on.
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

namespace {

double msSince(std::chrono::steady_clock::time_point t0) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }

// (REFALL_PIPELINES: a mask of what is met, to look for a fault: 1 pipelines, 2 streams, 4 roots, 8 resources, 16 had back,
// 32 put away; 64: the pipelines passed on as they are, 128: each step told the first times; 256: no blob asked for,
// 512: none written)
int g_mask = 63;
void step(const char* what, double n, int& told) {
    if (told > 12 || !(g_mask & 128)) return;
    told++;
    std::printf("[d3d] %d %s %.0f\n", told, what, n);
    std::fflush(stdout);
}
#define STEP(what, n) do { static int told = 0; step(what, (double)(n), told); } while (0)
#define FIRST(what) STEP(what, 0)

// What a pipeline is made of, as a name: field by field (the structures' padding may hold anything).
struct Hash {
    uint64_t a = 1469598103934665603ull, b = 0x9E3779B97F4A7C15ull;
    void bytes(const void* p, size_t n) {
        const unsigned char* c = (const unsigned char*)p;
        for (; n >= 8; n -= 8, c += 8) {
            uint64_t v;
            std::memcpy(&v, c, 8);
            word(v);
        }
        uint64_t v = 0;
        std::memcpy(&v, c, n);
        word(v ^ ((uint64_t)n << 56));
    }
    void word(uint64_t v) {
        a = (a ^ v) * 1099511628211ull;
        a ^= a >> 29;
        b = (b + v) * 0xD6E8FEB86659FD93ull;
        b ^= b >> 32;
    }
    template <class T> void of(const T& v) {
        uint64_t w = 0;
        static_assert(sizeof(T) <= 8);
        std::memcpy(&w, &v, sizeof(T));
        word(w);
    }
    std::string name() const {
        char s[40];
        std::snprintf(s, sizeof(s), "%016llx%016llx", (unsigned long long)a, (unsigned long long)b);
        return s;
    }
};

std::mutex g_lock;
std::map<void*, uint64_t> g_roots; // the root signatures, by what they were made of

void add(Hash& h, const D3D12_SHADER_BYTECODE& s) {
    h.of(s.BytecodeLength);
    if (s.pShaderBytecode) h.bytes(s.pShaderBytecode, s.BytecodeLength);
}
void add(Hash& h, ID3D12RootSignature* r) {
    std::lock_guard<std::mutex> l(g_lock);
    const auto it = g_roots.find(r);
    h.word(it == g_roots.end() ? 0 : it->second);
}
void add(Hash& h, const D3D12_STREAM_OUTPUT_DESC& s) {
    h.of(s.NumEntries);
    for (UINT i = 0; i < s.NumEntries; i++) {
        const D3D12_SO_DECLARATION_ENTRY& e = s.pSODeclaration[i];
        h.of(e.Stream);
        if (e.SemanticName) h.bytes(e.SemanticName, std::strlen(e.SemanticName));
        h.of(e.SemanticIndex);
        h.of(e.StartComponent);
        h.of(e.ComponentCount);
        h.of(e.OutputSlot);
    }
    h.of(s.NumStrides);
    for (UINT i = 0; i < s.NumStrides; i++) h.of(s.pBufferStrides[i]);
    h.of(s.RasterizedStream);
}
void add(Hash& h, const D3D12_BLEND_DESC& b) {
    h.of(b.AlphaToCoverageEnable);
    h.of(b.IndependentBlendEnable);
    for (const D3D12_RENDER_TARGET_BLEND_DESC& t : b.RenderTarget) {
        h.of(t.BlendEnable); h.of(t.LogicOpEnable); h.of(t.SrcBlend); h.of(t.DestBlend); h.of(t.BlendOp);
        h.of(t.SrcBlendAlpha); h.of(t.DestBlendAlpha); h.of(t.BlendOpAlpha); h.of(t.LogicOp); h.of(t.RenderTargetWriteMask);
    }
}
void add(Hash& h, const D3D12_RASTERIZER_DESC& r) { h.bytes(&r, sizeof(r)); } // (no padding)
void add(Hash& h, const D3D12_DEPTH_STENCIL_DESC& d) {
    h.of(d.DepthEnable); h.of(d.DepthWriteMask); h.of(d.DepthFunc); h.of(d.StencilEnable); h.of(d.StencilReadMask); h.of(d.StencilWriteMask);
    for (const D3D12_DEPTH_STENCILOP_DESC* o : {&d.FrontFace, &d.BackFace}) h.bytes(o, sizeof(*o));
}
void add(Hash& h, const D3D12_INPUT_LAYOUT_DESC& in) {
    h.of(in.NumElements);
    for (UINT i = 0; i < in.NumElements; i++) {
        const D3D12_INPUT_ELEMENT_DESC& e = in.pInputElementDescs[i];
        if (e.SemanticName) h.bytes(e.SemanticName, std::strlen(e.SemanticName));
        h.of(e.SemanticIndex); h.of(e.Format); h.of(e.InputSlot); h.of(e.AlignedByteOffset); h.of(e.InputSlotClass); h.of(e.InstanceDataStepRate);
    }
}

fs::path g_dir;
struct Count { int kept = 0, made = 0, refused = 0; double keptMs = 0, madeMs = 0, bytes = 0; } g_count;

ID3D12PipelineLibrary* g_library = nullptr;

// The blobs, written by a thread of their own.
struct Writer {
    std::mutex m;
    std::condition_variable cv;
    std::deque<std::pair<std::string, ComPtr<ID3DBlob>>> q;
    std::thread t;
    void add(const std::string& name, ComPtr<ID3DBlob> b) {
        std::lock_guard<std::mutex> l(m);
        q.push_back({name, std::move(b)});
        if (!t.joinable()) { t = std::thread([this] { run(); }); t.detach(); }
        cv.notify_one();
    }
    void run() {
        for (;;) {
            std::pair<std::string, ComPtr<ID3DBlob>> one;
            {
                std::unique_lock<std::mutex> l(m);
                cv.wait(l, [&] { return !q.empty(); });
                one = std::move(q.front());
                q.pop_front();
            }
            STEP("writer: has", one.second->GetBufferSize());
            // (under another name until it is whole)
            std::error_code ec;
            const fs::path to = g_dir / one.first, part = g_dir / (one.first + ".part");
            bool ok = false;
            {
                std::ofstream f(part, std::ios::binary);
                f.write((const char*)one.second->GetBufferPointer(), (std::streamsize)one.second->GetBufferSize());
                f.close();
                ok = !f.fail();
            }
            STEP("writer: wrote", ok);
            if (ok) fs::rename(part, to, ec);
            else fs::remove(part, ec);
            STEP("writer: done", ec.value());
        }
    }
};
Writer& writer() { static Writer* w = new Writer; return *w; }

std::vector<char> read(const std::string& name) {
    std::ifstream f(g_dir / name, std::ios::binary | std::ios::ate);
    if (!f) return {};
    std::vector<char> v((size_t)f.tellg());
    f.seekg(0);
    f.read(v.data(), (std::streamsize)v.size());
    return f ? v : std::vector<char>{};
}

// create: makes it, from a blob or from nothing.
template <class F> HRESULT make(const std::string& name, void** out, F&& create) {
    const auto t0 = std::chrono::steady_clock::now();
    FIRST("make");
    const std::vector<char> had = read(name);
    FIRST("make: read");
    if (!had.empty()) {
        D3D12_CACHED_PIPELINE_STATE c = {had.data(), had.size()};
        if (SUCCEEDED(create(c))) {
            std::lock_guard<std::mutex> l(g_lock);
            g_count.kept++;
            g_count.keptMs += msSince(t0);
            return S_OK;
        }
    }
    const HRESULT hr = create(D3D12_CACHED_PIPELINE_STATE{nullptr, 0});
    FIRST("make: made");
    if ((g_mask & 1024) && SUCCEEDED(hr) && out && *out && g_library) { // (the other way: a library of them)
        static int n = 0;
        if (n++ < 6) {
            wchar_t w[40] = {};
            for (size_t i = 0; i < name.size() && i < 39; i++) w[i] = (wchar_t)name[i];
            STEP("library: stored", g_library->StorePipeline(w, (ID3D12PipelineState*)*out));
            STEP("library: bytes", g_library->GetSerializedSize());
        }
    }
    const double ms = msSince(t0);
    double bytes = 0;
    if (SUCCEEDED(hr) && out && *out && !(g_mask & 256)) {
        ComPtr<ID3DBlob> b;
        if (SUCCEEDED(((ID3D12PipelineState*)*out)->GetCachedBlob(&b)) && b && b->GetBufferSize()) {
            bytes = (double)b->GetBufferSize();
            STEP("make: a blob of", bytes);
            if (!(g_mask & 512)) writer().add(name, b);
        }
        FIRST("make: kept");
    }
    std::lock_guard<std::mutex> l(g_lock);
    g_count.made++;
    g_count.refused += !had.empty();
    g_count.madeMs += ms;
    g_count.bytes += bytes;
    return hr;
}

// ---------------------------------------------------------------- the device's methods
using MakePipeline = HRESULT(STDMETHODCALLTYPE*)(ID3D12Device*, const D3D12_GRAPHICS_PIPELINE_STATE_DESC*, REFIID, void**);
using MakeStream = HRESULT(STDMETHODCALLTYPE*)(ID3D12Device2*, const D3D12_PIPELINE_STATE_STREAM_DESC*, REFIID, void**);
using MakeRoot = HRESULT(STDMETHODCALLTYPE*)(ID3D12Device*, UINT, const void*, SIZE_T, REFIID, void**);
using MakeResource = HRESULT(STDMETHODCALLTYPE*)(ID3D12Device*, const D3D12_HEAP_PROPERTIES*, D3D12_HEAP_FLAGS, const D3D12_RESOURCE_DESC*,
                                                D3D12_RESOURCE_STATES, const D3D12_CLEAR_VALUE*, REFIID, void**);
using Pages = HRESULT(STDMETHODCALLTYPE*)(ID3D12Device*, UINT, ID3D12Pageable* const*);
MakePipeline o_pipeline;
MakeStream o_stream;
MakeRoot o_root;
MakeResource o_resource;
Pages o_resident, o_evict;

void slow(const char* what, unsigned n, double ms) {
    if (ms > 4.0) std::printf("[d3d] %s (%u): %.0f ms\n", what, n, ms);
}

HRESULT STDMETHODCALLTYPE pipeline(ID3D12Device* d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC* p, REFIID id, void** out) {
    FIRST("pipeline");
    if (g_mask & 64) return o_pipeline(d, p, id, out);
    Hash h;
    add(h, p->pRootSignature);
    for (const D3D12_SHADER_BYTECODE* s : {&p->VS, &p->PS, &p->DS, &p->HS, &p->GS}) add(h, *s);
    add(h, p->StreamOutput);
    add(h, p->BlendState);
    h.of(p->SampleMask);
    add(h, p->RasterizerState);
    add(h, p->DepthStencilState);
    add(h, p->InputLayout);
    h.of(p->IBStripCutValue);
    h.of(p->PrimitiveTopologyType);
    h.of(p->NumRenderTargets);
    for (const DXGI_FORMAT f : p->RTVFormats) h.of(f);
    h.of(p->DSVFormat);
    h.of(p->SampleDesc.Count);
    h.of(p->SampleDesc.Quality);
    h.of(p->NodeMask);
    h.of(p->Flags);
    return make(h.name(), out, [&](const D3D12_CACHED_PIPELINE_STATE& c) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC q = *p;
        q.CachedPSO = c;
        return o_pipeline(d, &q, id, out);
    });
}

// The same as a stream of its parts, each its kind then its data, on 8 bytes. One of a kind not known here: made as asked.
HRESULT STDMETHODCALLTYPE stream(ID3D12Device2* d, const D3D12_PIPELINE_STATE_STREAM_DESC* s, REFIID id, void** out) {
    FIRST("stream");
    if (g_mask & 64) return o_stream(d, s, id, out);
    Hash h;
    std::vector<char> copy((const char*)s->pPipelineStateSubobjectStream, (const char*)s->pPipelineStateSubobjectStream + s->SizeInBytes);
    size_t at = 0, cached = 0;
    bool known = true;
    while (known && at + 4 <= copy.size()) {
        const int kind = *(const int*)&copy[at];
        size_t size = 0, align = 4;
        const auto part = [&](size_t n, size_t a) -> const char* {
            size = n;
            align = a;
            return copy.data() + at + (a > 4 ? 8 : 4);
        };
        h.of(kind);
        switch (kind) {
        case 0: add(h, *(ID3D12RootSignature* const*)part(8, 8)); break;
        case 1: case 2: case 3: case 4: case 5: case 6: case 24: case 25: add(h, *(const D3D12_SHADER_BYTECODE*)part(sizeof(D3D12_SHADER_BYTECODE), 8)); break;
        case 7: add(h, *(const D3D12_STREAM_OUTPUT_DESC*)part(sizeof(D3D12_STREAM_OUTPUT_DESC), 8)); break;
        case 8: add(h, *(const D3D12_BLEND_DESC*)part(sizeof(D3D12_BLEND_DESC), 4)); break;
        case 10: add(h, *(const D3D12_RASTERIZER_DESC*)part(sizeof(D3D12_RASTERIZER_DESC), 4)); break;
        case 11: add(h, *(const D3D12_DEPTH_STENCIL_DESC*)part(sizeof(D3D12_DEPTH_STENCIL_DESC), 4)); break;
        case 12: add(h, *(const D3D12_INPUT_LAYOUT_DESC*)part(sizeof(D3D12_INPUT_LAYOUT_DESC), 8)); break;
        case 9: case 13: case 14: case 16: case 18: case 20: h.bytes(part(4, 4), 4); break;
        case 15: h.bytes(part(36, 4), 36); break; // (the targets' formats)
        case 17: h.bytes(part(8, 4), 8); break;   // (the samples)
        case 19: part(sizeof(D3D12_CACHED_PIPELINE_STATE), 8); cached = at + 8; break;
        case 21: h.bytes(part(56, 4), 56); break; // (the depth and the stencil, with a depth's bounds; padding: at worst made anew)
        case 22: { // (several views at once: none, or not kept)
            const char* v = part(24, 8);
            known = *(const UINT*)v == 0;
            break;
        }
        case 26: h.bytes(part(60, 4), 60); break; // (the same, a face's masks each)
        case 27: h.bytes(part(44, 4), 44); break; // (the rasterizer's later forms)
        case 28: h.bytes(part(40, 4), 40); break;
        default: known = false;
        }
        at += ((align > 4 ? 8 : 4) + size + 7) & ~(size_t)7;
    }
    if (!known || !cached) {
        static bool told = false;
        if (!told) std::printf("[d3d] pipelines of a form not known here: not kept\n");
        told = true;
        return o_stream(d, s, id, out);
    }
    return make(h.name(), out, [&](const D3D12_CACHED_PIPELINE_STATE& c) {
        std::memcpy(&copy[cached], &c, sizeof(c));
        const D3D12_PIPELINE_STATE_STREAM_DESC q = {s->SizeInBytes, copy.data()};
        return o_stream(d, &q, id, out);
    });
}

HRESULT STDMETHODCALLTYPE root(ID3D12Device* d, UINT node, const void* blob, SIZE_T n, REFIID id, void** out) {
    FIRST("root");
    const HRESULT hr = o_root(d, node, blob, n, id, out);
    if (SUCCEEDED(hr) && out && *out) {
        Hash h;
        h.bytes(blob, n);
        std::lock_guard<std::mutex> l(g_lock);
        g_roots[*out] = h.a;
    }
    return hr;
}
HRESULT STDMETHODCALLTYPE resource(ID3D12Device* d, const D3D12_HEAP_PROPERTIES* p, D3D12_HEAP_FLAGS f, const D3D12_RESOURCE_DESC* r, D3D12_RESOURCE_STATES s,
                                   const D3D12_CLEAR_VALUE* c, REFIID id, void** out) {
    FIRST("resource");
    const auto t0 = std::chrono::steady_clock::now();
    const HRESULT hr = o_resource(d, p, f, r, s, c, id, out);
    slow("a resource made", (unsigned)(r->Width * r->Height / 1024), msSince(t0));
    return hr;
}
HRESULT STDMETHODCALLTYPE resident(ID3D12Device* d, UINT n, ID3D12Pageable* const* o) {
    FIRST("had back");
    const auto t0 = std::chrono::steady_clock::now();
    const HRESULT hr = o_resident(d, n, o);
    slow("had back", n, msSince(t0));
    return hr;
}
HRESULT STDMETHODCALLTYPE evict(ID3D12Device* d, UINT n, ID3D12Pageable* const* o) {
    FIRST("put away");
    const auto t0 = std::chrono::steady_clock::now();
    const HRESULT hr = o_evict(d, n, o);
    slow("put away", n, msSince(t0));
    return hr;
}

template <class T> T swap(void** table, int at, T ours) {
    const T old = (T)table[at];
    table[at] = (void*)ours;
    return old;
}
} // namespace

void xboxPipelines(const std::string& folder) {
    if (const char* v = getenv("REFALL_PIPELINES")) g_mask = std::atoi(v);
    if (!g_mask) return;
    ID3D12Device* d = nullptr; // (kept)
    if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&d)))) { std::printf("[d3d] no device\n"); return; }
    std::error_code ec;
    g_dir = fs::path(folder) / "pipelines";
    fs::create_directories(g_dir, ec);
    int files = 0;
    double bytes = 0;
    for (const auto& e : fs::directory_iterator(g_dir, ec)) {
        files++;
        bytes += (double)e.file_size(ec);
    }
    if (bytes > 1e9) { // (what older versions left: all anew)
        fs::remove_all(g_dir, ec);
        fs::create_directories(g_dir, ec);
    }
    std::printf("[d3d] %d pipelines kept, %.1f MB\n", files, bytes / 1e6);
    ID3D12Device2* d2 = nullptr;
    d->QueryInterface(IID_PPV_ARGS(&d2));
    if (g_mask & 128) {
        D3D12_FEATURE_DATA_SHADER_CACHE c = {};
        const HRESULT hr = d->CheckFeatureSupport(D3D12_FEATURE_SHADER_CACHE, &c, sizeof(c));
        std::printf("[d3d] its shader cache: %08lx, flags %x\n", (unsigned long)hr, (unsigned)c.SupportFlags);
        std::fflush(stdout);
    }
    if (g_mask & 1024) {
        ComPtr<ID3D12Device1> d1;
        d->QueryInterface(IID_PPV_ARGS(&d1));
        const HRESULT hr = d1 ? d1->CreatePipelineLibrary(nullptr, 0, IID_PPV_ARGS(&g_library)) : E_NOINTERFACE;
        std::printf("[d3d] a library: %08lx\n", (unsigned long)hr);
        std::fflush(stdout);
    }
    // (the methods' places: d3d12.h's order, IUnknown's three and ID3D12Object's four before the device's)
    const auto table = [](void* object, int count) {
        void*** at = (void***)object;
        void** ours = new void*[count];
        std::memcpy(ours, *at, count * sizeof(void*));
        *at = ours;
        return ours;
    };
    void** t = table(d, d2 ? 48 + 60 : 44); // (the interfaces after ID3D12Device2, up to those of today, are in the same table)
    if (g_mask & 128) std::printf("[d3d] the device %p, its second %p, tables %p %p\n", (void*)d, (void*)d2, (void*)t, d2 ? *(void**)d2 : nullptr);
    if (g_mask & 1) o_pipeline = swap(t, 10, (MakePipeline)pipeline);
    if (g_mask & 4) o_root = swap(t, 16, (MakeRoot)root);
    if (g_mask & 8) o_resource = swap(t, 27, (MakeResource)resource);
    if (g_mask & 16) o_resident = swap(t, 34, (Pages)resident);
    if (g_mask & 32) o_evict = swap(t, 35, (Pages)evict);
    if (d2 && (g_mask & 2)) o_stream = swap((void*)d2 == (void*)d ? t : table(d2, 48 + 60), 47, (MakeStream)stream);
}

void xboxPipelinesTell(const char* when) {
    std::lock_guard<std::mutex> l(g_lock);
    if (g_count.kept + g_count.made)
        std::printf("[d3d] %s: %d pipelines had back in %.0f ms, %d made in %.0f ms (%d of them refused), %.1f MB\n", when, g_count.kept, g_count.keptMs, g_count.made,
                    g_count.madeMs, g_count.refused, g_count.bytes / 1e6);
    g_count = Count{};
}

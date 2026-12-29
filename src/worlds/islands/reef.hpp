#pragma once
// ISLANDS' reef: the ground under the water along the route (reef.cpp), made ahead of the flight whether it dives or not,
// a stretch at a time, on a worker thread. A ribbon following the route: a channel under it, the reef rising on one side,
// falling away into the deep on the other, turn about; the shelves of the islands it passes; what grows on it.
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include "worlds/islands/archipelago.hpp"

namespace isl {

// What stands and swims there (each a mesh, and a kind in LIFE_VS and LIFE_FS, in that order).
enum Life { R_BRAIN, R_TABLE, R_STAG, R_FAN, R_TUBE, R_WHIP, R_BOULDER, R_FISH, R_TURTLE, R_RAY, R_HULL, R_COUNT };
std::vector<float> buildLife(int kind); // (as buildMesh: pos, normal, aux)

struct ReefVert { float x, y, z; unsigned char n[4], m[4]; };

constexpr float REEF_LEN = 24.f;               // a stretch's length along the route
constexpr int REEF_ROWS = 18, REEF_COLS = 65;  // its grid (along, across: closer together near the route)
constexpr int REEF_SLOTS = 12;                 // the stretches kept
float reefLat(int col);                        // a column's distance to the route (m, > 0 on its left)

class Reef {
public:
    struct Seg {
        long long k = 0;                       // its number along the route
        bool ready = false, fresh = false;     // made; not in its buffer yet
        int slot = -1;                         // its buffer
        vec3 o;                                // its origin (its middle, on the route, at the surface)
        std::vector<ReefVert> v;
        std::vector<Part> life;                // (from its origin)
    };
    Reef();
    ~Reef();
    void reset(uint64_t seed);
    // Keeps the stretches from `behind` to `ahead` of s; those made come in.
    void update(const Archipelago& w, double s, float behind, float ahead);
    void rebase(float dx, float dz);
    // The ground's height at s along the route, lat beside it (-100: not made yet).
    float height(double s, float lat) const;
    std::vector<std::shared_ptr<Seg>> segs;

private:
    struct Job {
        std::shared_ptr<Seg> seg;
        uint32_t seed;
        struct Row { float x, z, head; } rows[REEF_ROWS + 2]; // (one more on each side: the normals)
        double ox, oz;                         // where the local origin is
        struct Near { std::shared_ptr<Island> isl; float x, z; };
        std::vector<Near> near;
    };
    static void build(const Job& j, Seg& out);
    uint32_t seed_ = 1;
    std::thread worker_;
    std::mutex mu_;
    std::condition_variable cv_;
    std::deque<Job> jobs_;
    std::vector<std::shared_ptr<Seg>> done_;
    bool quit_ = false;
};

} // namespace isl

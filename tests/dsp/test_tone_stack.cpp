#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <new>
#include <random>
#include <span>
#include <vector>

#include "SignalHelpers.h"
#include "dsp/ToneStackProcessor.h"

using namespace potlab;
using circuit::RecordingParams;
using circuit::UserParams;
using dsp::ToneStackProcessor;
using test::maxAbsDelta;

// Counts heap allocations while g_countAllocs is set (global operator new
// replacement for this test executable).
namespace {
std::atomic<bool> g_countAllocs { false };
std::atomic<int> g_allocs { 0 };
}  // namespace

void* operator new(std::size_t n) {
    if (g_countAllocs.load()) ++g_allocs;
    if (void* p = std::malloc(n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

namespace {

constexpr double kFs = 48000.0;
constexpr int kSettle = 9600, kSteadyLen = 4800;

using Channels = std::vector<std::vector<float>>;
using Hook = std::function<void(ToneStackProcessor&, int start)>;

// Processes chans in place in blocks of blockSize; a block also ends at every
// index in splits. hook runs before each block with the block's start index.
void render(ToneStackProcessor& p, Channels& chans, int blockSize, const Hook& hook, std::span<const int> splits = {}) {
    const int total = static_cast<int>(chans[0].size());
    const int numCh = static_cast<int>(chans.size());
    std::vector<float*> ptrs(chans.size());
    for (int start = 0; start < total;) {
        int end = std::min(start + blockSize, total);
        for (int s : splits)
            if (s > start && s < end) end = s;
        for (int c = 0; c < numCh; ++c) ptrs[static_cast<std::size_t>(c)] = chans[static_cast<std::size_t>(c)].data() + start;
        hook(p, start);
        p.process(ptrs.data(), numCh, end - start);
        start = end;
    }
}

std::span<const float> window(const std::vector<float>& v, int from, int to) {
    return std::span<const float>(v).subspan(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from));
}

// maxAbsDelta over kSteadyLen samples after kSettle samples, constant params.
float steadyDelta(const UserParams& u, double hz) {
    ToneStackProcessor p;
    p.prepare(kFs, 64, 1);
    Channels ch { test::sine(hz, 0.125f, kFs, kSettle + kSteadyLen) };
    render(p, ch, 64, [&](ToneStackProcessor& q, int) { q.setParams(u, {}); });
    return maxAbsDelta(window(ch[0], kSettle, kSettle + kSteadyLen));
}

bool allFinite(const Channels& ch, float limit) {
    for (const auto& c : ch)
        for (float y : c)
            if (!std::isfinite(y) || !(std::fabs(y) < limit)) return false;
    return true;
}

float maxError(const std::vector<float>& y, const std::vector<float>& x) {
    float worst = 0.0f;
    for (std::size_t i = 0; i < x.size(); ++i) worst = std::fmax(worst, std::fabs(y[i] - x[i]));
    return worst;
}

const float kMinus18dBFS = static_cast<float>(std::pow(10.0, -18.0 / 20.0));

// Non-default knobs so that positions 3 and 4 give different ratios (at the
// defaults H_virt == H_rec in every position and the switch would be identity
// to identity).
UserParams knobs(int position) {
    UserParams u;
    u.position = position;
    u.volume = 7.0f;
    u.tone1 = 3.0f;
    u.tone2 = 5.0f;
    return u;
}

}  // namespace

TEST_CASE("default parameters are an exact identity") {
    ToneStackProcessor p;
    p.prepare(kFs, 512, 2);
    const auto x0 = test::noise(kMinus18dBFS, 48000, 1), x1 = test::noise(kMinus18dBFS, 48000, 2);
    Channels ch { x0, x1 };
    render(p, ch, 512, [](ToneStackProcessor& q, int) { q.setParams({}, {}); });
    REQUIRE(maxError(ch[0], x0) < 1e-5f);
    REQUIRE(maxError(ch[1], x1) < 1e-5f);
}

TEST_CASE("volume sweep has no zipper noise") {
    const float steady = steadyDelta({}, 1000.0);
    constexpr int kSweep = 2400, kTail = 4800;
    ToneStackProcessor p;
    p.prepare(kFs, 64, 1);
    Channels ch { test::sine(1000.0, 0.125f, kFs, kSettle + kSweep + kTail) };
    render(p, ch, 64, [&](ToneStackProcessor& q, int start) {
        UserParams u;
        const int t = std::clamp(start - kSettle, 0, kSweep);
        u.volume = 10.0f * (1.0f - static_cast<float>(t) / kSweep);
        q.setParams(u, {});
    });
    const float sweep = maxAbsDelta(window(ch[0], kSettle, kSettle + kSweep + kTail));
    INFO("sweep " << sweep << " steady " << steady);
    REQUIRE(sweep <= 1.5f * steady);
}

TEST_CASE("position switch does not click") {
    const UserParams before = knobs(3), after = knobs(4);
    const float steady = std::max(steadyDelta(before, 200.0), steadyDelta(after, 200.0));
    ToneStackProcessor p;
    p.prepare(kFs, 64, 1);
    Channels ch { test::sine(200.0, 0.125f, kFs, kSettle + kSteadyLen) };
    render(p, ch, 64, [&](ToneStackProcessor& q, int start) { q.setParams(start < kSettle ? before : after, {}); });
    const float sw = maxAbsDelta(window(ch[0], kSettle - 1200, kSettle + 1200));
    INFO("switch " << sw << " steady " << steady);
    REQUIRE(sw <= 1.5f * steady);
}

TEST_CASE("A/B crossfade does not click") {
    UserParams a, b;
    b.volume = 3.0f;
    b.cap1Value = 0;
    const float steady = std::max(steadyDelta(a, 200.0), steadyDelta(b, 200.0));
    ToneStackProcessor p;
    p.prepare(kFs, 64, 1);
    Channels ch { test::sine(200.0, 0.125f, kFs, kSettle + kSteadyLen) };
    render(p, ch, 64, [&](ToneStackProcessor& q, int start) {
        if (start == kSettle) q.requestCrossfade();
        q.setParams(start < kSettle ? a : b, {});
    });
    const float sw = maxAbsDelta(window(ch[0], kSettle - 1200, kSettle + 1200));
    INFO("A/B " << sw << " steady " << steady);
    REQUIRE(sw <= 1.5f * steady);
}

TEST_CASE("random parameters never produce NaN or blow up") {
    std::mt19937 rng(1234);
    auto uni = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto pick = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    ToneStackProcessor p;
    p.prepare(kFs, 512, 2);
    std::vector<float> l(512), r(512);
    float* ptrs[2] = { l.data(), r.data() };
    std::normal_distribution<float> nd(0.0f, kMinus18dBFS);
    RecordingParams rec;
    bool ok = true;
    for (int block = 0; block < 2000 && ok; ++block) {
        UserParams u;
        u.volume = uni(0, 10);
        u.tone1 = uni(0, 10);
        u.tone2 = uni(0, 10);
        u.cap1Dev = uni(-1, 1);
        u.cap2Dev = uni(-1, 1);
        u.tbCap = uni(470e-12f, 2.2e-9f);
        u.tbRes = uni(100e3f, 330e3f);
        u.cableLen = uni(0.5f, 10.0f);
        u.position = pick(1, 5);
        u.toneWiring = pick(0, 1);
        u.volPot = pick(0, 2);
        u.tonePot = pick(0, 2);
        u.volTaper = pick(0, 1);
        u.toneTaper = pick(0, 1);
        u.cap1Value = pick(0, 6);
        u.cap2Value = pick(0, 6);
        u.cap1Type = pick(0, 3);
        u.cap2Type = pick(0, 3);
        u.tbType = pick(0, 3);
        if (block % 100 == 0) {
            rec.recVolPot = pick(0, 2);
            rec.recTonePot = pick(0, 2);
            rec.recToneCap = pick(0, 6);
            rec.recCableLen = uni(0.5f, 10.0f);
            rec.recInputZ = pick(0, 3);
            rec.recInputZCustom = uni(100e3f, 10e6f);
        }
        if (pick(0, 9) == 0) p.requestCrossfade();
        const int n = pick(1, 512);
        for (int i = 0; i < n; ++i) {
            l[static_cast<std::size_t>(i)] = nd(rng);
            r[static_cast<std::size_t>(i)] = nd(rng);
        }
        p.setParams(u, rec);
        p.process(ptrs, 2, n);
        for (int i = 0; i < n; ++i)
            for (float y : { l[static_cast<std::size_t>(i)], r[static_cast<std::size_t>(i)] })
                if (!std::isfinite(y) || !(std::fabs(y) < 100.0f)) ok = false;
        INFO("block " << block);
        REQUIRE(ok);
    }
}

// Volume ramp at sample index 0: the first setParams after prepare snaps the
// smoothers (vol 10) and the second, still before any process call, sets the
// target (vol 4), so every variant starts the same ramp at index 0. Later blocks
// repeat the target, which changes nothing.
TEST_CASE("output is block-size invariant") {
    UserParams start, target;
    start.position = target.position = 2;
    start.tone1 = target.tone1 = 6.0f;
    start.tone2 = target.tone2 = 4.0f;
    start.tbType = target.tbType = 2;
    start.cableLen = target.cableLen = 5.0f;
    target.volume = 4.0f;
    const auto x0 = test::noise(kMinus18dBFS, 48000, 7), x1 = test::sine(440.0, 0.125f, kFs, 48000);

    auto run = [&](int blockSize, std::span<const int> splits, const UserParams& late, int lateAt) {
        ToneStackProcessor p;
        p.prepare(kFs, blockSize, 2);
        p.setParams(start, {});
        p.setParams(target, {});
        Channels ch { x0, x1 };
        render(p, ch, blockSize, [&](ToneStackProcessor& q, int s) { q.setParams(s >= lateAt ? late : target, {}); },
               splits);
        return ch;
    };

    SECTION("ramp at index 0 vs a single 48000-sample block") {
        const Channels ref = run(48000, {}, target, 48000);
        for (int bs : { 1, 7, 31, 32, 33, 4096 }) {
            const Channels out = run(bs, {}, target, 48000);
            INFO("block size " << bs);
            REQUIRE(out[0] == ref[0]);
            REQUIRE(out[1] == ref[1]);
        }
    }
    SECTION("mid-run discrete change at index 24576") {
        // 24576 = 6 * 4096; the other sizes get a forced block boundary there, so
        // every variant calls setParams with the change at the same sample index.
        constexpr int kAt = 24576;
        const int splits[] = { kAt };
        UserParams late = target;
        late.position = 4;
        late.cap1Value = 5;
        late.tone1 = 2.0f;
        const Channels ref = run(48000, splits, late, kAt);
        for (int bs : { 1, 7, 31, 32, 33, 4096 }) {
            const Channels out = run(bs, splits, late, kAt);
            INFO("block size " << bs);
            REQUIRE(out[0] == ref[0]);
            REQUIRE(out[1] == ref[1]);
        }
    }
}

TEST_CASE("rapid topology toggling") {
    const UserParams p3 = knobs(3), p4 = knobs(4);
    const float steady = std::max(steadyDelta(p3, 200.0), steadyDelta(p4, 200.0));
    ToneStackProcessor p;
    p.prepare(kFs, 240, 1);
    Channels ch { test::sine(200.0, 0.125f, kFs, kSettle + 48000) };
    render(p, ch, 240, [&](ToneStackProcessor& q, int start) {
        const bool four = start >= kSettle && ((start - kSettle) / 240) % 2 == 0;
        q.setParams(four ? p4 : p3, {});
    });
    REQUIRE(allFinite(ch, 100.0f));
    const float toggling = maxAbsDelta(window(ch[0], kSettle, kSettle + 48000));
    INFO("toggling " << toggling << " steady " << steady);
    REQUIRE(toggling <= 1.5f * steady);
}

TEST_CASE("prepare twice at different rates") {
    ToneStackProcessor p;
    UserParams u;
    u.volume = 5.0f;
    u.position = 2;
    u.tbType = 1;

    p.prepare(44100.0, 256, 2);
    Channels a { test::noise(kMinus18dBFS, 44100, 3), test::noise(kMinus18dBFS, 44100, 4) };
    render(p, a, 256, [&](ToneStackProcessor& q, int) { q.setParams(u, {}); });
    REQUIRE(allFinite(a, 100.0f));

    p.prepare(192000.0, 256, 2);
    const auto x0 = test::noise(kMinus18dBFS, 192000, 5), x1 = test::noise(kMinus18dBFS, 192000, 6);
    Channels b { x0, x1 };
    render(p, b, 256, [](ToneStackProcessor& q, int) { q.setParams({}, {}); });
    REQUIRE(maxError(b[0], x0) < 1e-5f);
    REQUIRE(maxError(b[1], x1) < 1e-5f);

    Channels c { test::noise(kMinus18dBFS, 19200, 8), test::noise(kMinus18dBFS, 19200, 9) };
    render(p, c, 256, [&](ToneStackProcessor& q, int) { q.setParams(u, {}); });
    REQUIRE(allFinite(c, 100.0f));
}

TEST_CASE("process and setParams do not allocate") {
    ToneStackProcessor p;
    p.prepare(kFs, 256, 2);
    std::vector<float> l(256, 0.1f), r(256, -0.1f);
    float* ptrs[2] = { l.data(), r.data() };
    UserParams u;
    g_allocs = 0;
    g_countAllocs = true;
    for (int block = 0; block < 200; ++block) {
        u.volume = static_cast<float>(block % 11);
        u.position = 1 + block % 5;
        if (block % 7 == 0) p.requestCrossfade();
        p.setParams(u, {});
        p.process(ptrs, 2, 256);
    }
    g_countAllocs = false;
    REQUIRE(g_allocs.load() == 0);
}

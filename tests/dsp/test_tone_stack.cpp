#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <new>
#include <random>
#include <span>
#include <vector>

#include "SignalHelpers.h"
#include "circuit/ParamMapping.h"
#include "dsp/ToneStackProcessor.h"

using namespace potlab;
using circuit::SourceParams;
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
// GCC (Release) inlines the library's operator new at call sites while the
// replaced operator delete is visible, and flags the malloc/free pairing.
// The pairing is correct (our operator new above uses malloc), so silence it.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace {

constexpr double kFs = 48000.0;
constexpr int kSettle = 9600, kSteadyLen = 4800;
// Switch index for the click tests: 64-aligned and near a peak of the 200 Hz
// input (period 240 samples, phase 96 deg), so a hard switch makes a large step.
// kSettle itself is a zero crossing, where a hard switch barely steps.
constexpr int kSwitch = kSettle + 64;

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
    return u;
}

}  // namespace

TEST_CASE("default parameters give the analog gain of ten and ten") {
    ToneStackProcessor p;
    p.prepare(kFs, 512, 1);
    Channels ch { test::sine(1000.0, 0.125f, kFs, 48000) };
    const auto x = ch[0];
    render(p, ch, 512, [](ToneStackProcessor& q, int) { q.setParams({}, {}); });
    const double want = std::abs(circuit::evalRatio(circuit::makeRatio(circuit::makeVirtual({}, {})), 1000.0));
    float peak = 0.0f;
    for (std::size_t i = 24000; i < ch[0].size(); ++i) peak = std::fmax(peak, std::fabs(ch[0][i]));
    REQUIRE(peak == Catch::Approx(0.125 * want).epsilon(0.01));
    REQUIRE(want < 1.0);   // ten and ten is not an identity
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

float rms(std::span<const float> x) {
    double sum = 0.0;
    for (float v : x) sum += static_cast<double>(v) * v;
    return static_cast<float>(std::sqrt(sum / static_cast<double>(x.size())));
}

// Volume steps 10 -> 0 in one setParams at kSettle; 1 kHz input (48-sample
// period, RMS windows of 3 periods). The 30 ms ramp keeps the output above the
// volume-0 level at 25 ms, after a 20 ms crossfade alone would have finished.
// Settling: the ramp ends at 30 ms, but the structure changes on the way
// (identity at volume 10 -> 3 sections -> 4 sections), and a structure change
// that arrives during a crossfade is queued, so the last crossfade can end up
// to one fade length (20 ms) after the ramp. Measured: settled at ~41.7 ms;
// at 30 ms + two update intervals the RMS is still 0.0217 (vol-0 level 3.5e-7).
TEST_CASE("volume step is smoothed over 30 ms") {
    constexpr int kWin = 144, kLen = kSettle + 4800;
    auto level = [&](float volume) {   // steady output RMS at a fixed volume
        UserParams u;
        u.volume = volume;
        ToneStackProcessor p;
        p.prepare(kFs, 64, 1);
        Channels ch { test::sine(1000.0, 0.125f, kFs, kLen) };
        render(p, ch, 64, [&](ToneStackProcessor& q, int) { q.setParams(u, {}); });
        return rms(window(ch[0], kLen - kWin, kLen));
    };
    const float rms10 = level(10.0f), rms0 = level(0.0f);
    REQUIRE(rms0 < 0.01f * rms10);

    ToneStackProcessor p;
    p.prepare(kFs, 64, 1);
    Channels ch { test::sine(1000.0, 0.125f, kFs, kLen) };
    render(p, ch, 64, [&](ToneStackProcessor& q, int start) {
        UserParams u;
        u.volume = start < kSettle ? 10.0f : 0.0f;
        q.setParams(u, {});
    });
    auto rmsAt = [&](int offset) { return rms(window(ch[0], kSettle + offset - kWin / 2, kSettle + offset + kWin / 2)); };
    const float at10ms = rmsAt(480), at25ms = rmsAt(1200);
    constexpr int kSettled = 1440 + 960 + 64;   // ramp + one queued crossfade + two update intervals
    const float settled = rms(window(ch[0], kSettle + kSettled, kSettle + kSettled + kWin));
    INFO("rms10 " << rms10 << " rms0 " << rms0 << " 10ms " << at10ms << " 25ms " << at25ms << " settled " << settled);
    REQUIRE(at10ms < 0.9f * rms10);
    REQUIRE(at10ms > 2.0f * rms0);
    REQUIRE(at25ms > 2.0f * rms0);
    REQUIRE(settled == Catch::Approx(rms0).epsilon(0.02));
}

TEST_CASE("smoother ramps linearly and reaches the target exactly") {
    dsp::Smoother s;
    s.prepare(1000.0, 0.1);   // 100 samples
    s.snap(2.0f);
    s.setTarget(4.0f);
    REQUIRE(s.advance(25) == Catch::Approx(2.5f));
    REQUIRE(s.advance(25) == Catch::Approx(3.0f));
    REQUIRE(s.advance(49) < 4.0f);
    REQUIRE(s.next() == 4.0f);
    REQUIRE(s.advance(10) == 4.0f);
    s.setTarget(4.0f);   // same target: no new ramp
    REQUIRE(s.next() == 4.0f);

    dsp::Smoother a, b;
    a.prepare(48000.0, 0.03);
    b.prepare(48000.0, 0.03);
    a.snap(0.3f);
    b.snap(0.3f);
    a.setTarget(9.7f);
    b.setTarget(9.7f);
    for (int n : { 1, 7, 31, 32, 33, 100, 500 }) b.advance(n);   // 704 samples in pieces
    REQUIRE(a.advance(704) == b.current());
    REQUIRE(a.advance(1000) == 9.7f);
}

// a NaN pickup value makes discretize fail: the processor keeps its current
// coefficients (output identical to never having seen the bad params), and a
// later valid change is applied again.
TEST_CASE("failed discretize keeps the current filter") {
    const UserParams u = knobs(3);
    SourceParams bad, other;
    bad.pickups[1].L = std::numeric_limits<double>::quiet_NaN();   // the default position (3) plays the middle pickup
    other.pickups[1].R = 9000.0;
    constexpr int kBad = 9600, kGood = 14400, kOther = 19200, kLen = 28800;
    const auto x = test::noise(kMinus18dBFS, kLen, 11);

    ToneStackProcessor ref, p;
    ref.prepare(kFs, 64, 1);
    p.prepare(kFs, 64, 1);
    Channels r { x }, y { x };
    render(ref, r, 64, [&](ToneStackProcessor& q, int start) { q.setParams(u, start < kOther ? SourceParams {} : other); });
    render(p, y, 64, [&](ToneStackProcessor& q, int start) {
        const bool isBad = start >= kBad && start < kGood;
        q.setParams(u, isBad ? bad : start < kOther ? SourceParams {} : other);
    });
    REQUIRE(y[0] == r[0]);
    REQUIRE(maxError(y[0], x) > 1e-3f);   // non-trivial filter
}

TEST_CASE("position switch does not click") {
    const UserParams before = knobs(3), after = knobs(4);
    const float steady = std::max(steadyDelta(before, 200.0), steadyDelta(after, 200.0));
    ToneStackProcessor p;
    p.prepare(kFs, 64, 1);
    Channels ch { test::sine(200.0, 0.125f, kFs, kSettle + kSteadyLen) };
    render(p, ch, 64, [&](ToneStackProcessor& q, int start) { q.setParams(start < kSwitch ? before : after, {}); });
    const float sw = maxAbsDelta(window(ch[0], kSwitch - 1200, kSwitch + 1200));
    INFO("switch " << sw << " steady " << steady);
    REQUIRE(sw <= 1.5f * steady);
}

TEST_CASE("Gretsch toneSwitch change updates DSP output without clicking") {
    UserParams thru, dark;
    thru.layout = 2;   // Gretsch twoPickupOneTone
    thru.toneSwitch = 1;
    dark = thru;
    dark.toneSwitch = 2;   // heaviest preset cap

    const float steady = std::max(steadyDelta(thru, 3000.0), steadyDelta(dark, 3000.0));
    ToneStackProcessor p;
    p.prepare(kFs, 64, 1);
    Channels ch { test::sine(3000.0, 0.125f, kFs, kSettle + kSteadyLen) };
    render(p, ch, 64, [&](ToneStackProcessor& q, int start) { q.setParams(start < kSwitch ? thru : dark, {}); });

    const float sw = maxAbsDelta(window(ch[0], kSwitch - 1200, kSwitch + 1200));
    REQUIRE(sw <= 1.5f * steady);

    // Steady-state level after switching to the dark preset must drop significantly at 3 kHz.
    float rmsBefore = 0.0f, rmsAfter = 0.0f;
    const auto beforeWin = window(ch[0], kSwitch - 2048, kSwitch);
    const auto afterWin = window(ch[0], kSettle + kSteadyLen - 2048, kSettle + kSteadyLen);
    for (float s : beforeWin) rmsBefore += s * s;
    for (float s : afterWin) rmsAfter += s * s;
    REQUIRE(rmsAfter < 0.5f * rmsBefore);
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
        if (start == kSwitch) q.requestCrossfade();
        q.setParams(start < kSwitch ? a : b, {});
    });
    const float sw = maxAbsDelta(window(ch[0], kSwitch - 1200, kSwitch + 1200));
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
    SourceParams rec;
    bool ok = true;
    for (int block = 0; block < 2000 && ok; ++block) {
        UserParams u;
        u.volume = uni(0, 10);
        u.tone1 = uni(0, 10);
        u.cap1Dev = uni(-1, 1);
        u.tbCap = uni(470e-12f, 2.2e-9f);
        u.tbRes = uni(100e3f, 330e3f);
        u.cableLen = uni(0.5f, 10.0f);
        u.position = pick(1, 5);
        u.volPot = pick(0, 2);
        u.tonePot = pick(0, 2);
        u.volTaper = pick(0, 1);
        u.toneTaper = pick(0, 1);
        u.cap1Value = pick(0, 6);
        u.cap1Type = pick(0, 3);
        u.tbType = pick(0, 3);
        if (block % 100 == 0) {
            for (auto& pk : rec.pickups) {
                pk.L = uni(1.0f, 10.0f);
                pk.R = uni(2e3f, 20e3f);
                pk.Cp = uni(50e-12f, 500e-12f);
            }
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
        const bool four = start >= kSwitch && ((start - kSwitch) / 240) % 2 == 0;
        q.setParams(four ? p4 : p3, {});
    });
    REQUIRE(allFinite(ch, 100.0f));
    const float toggling = maxAbsDelta(window(ch[0], kSwitch, kSettle + 48000));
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
    REQUIRE(allFinite(b, 100.0f));
    (void)x0; (void)x1;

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

TEST_CASE("a non-finite input sample does not latch the filter") {
    const UserParams u = knobs(3);
    constexpr int kPre = 4800, kPost = 48000, kBlock = 64;
    for (float bad : { std::nanf(""), std::numeric_limits<float>::infinity() }) {
        ToneStackProcessor p, fresh;
        p.prepare(kFs, kBlock, 1);
        fresh.prepare(kFs, kBlock, 1);
        const auto pre = test::noise(0.25f, kPre, 11), post = test::noise(0.25f, kPost, 12);
        Channels ch { pre };
        ch[0].insert(ch[0].end(), post.begin(), post.end());
        ch[0][kPre - 1] = bad;   // last sample of the pre segment
        render(p, ch, kBlock, [&](ToneStackProcessor& q, int) { q.setParams(u, {}); });
        REQUIRE(allFinite(ch, 10.0f));
        CHECK(ch[0][kPre - 1] == 0.0f);

        Channels ref { post };
        render(fresh, ref, kBlock, [&](ToneStackProcessor& q, int) { q.setParams(u, {}); });
        constexpr int kSettleSamples = 24000;
        float worst = 0.0f;
        for (int i = kSettleSamples; i < kPost; ++i)
            worst = std::fmax(worst, std::fabs(ch[0][static_cast<std::size_t>(kPre + i)] - ref[0][static_cast<std::size_t>(i)]));
        CHECK(worst < 1e-5f);
    }
}

TEST_CASE("reset keeps a pending crossfade request, applied via snap") {
    UserParams a = knobs(3), b = knobs(3);
    b.volume = 2.0f;
    constexpr int kLen = 2400, kBlock = 64;
    auto run = [&](bool requestAndReset) {
        ToneStackProcessor p;
        p.prepare(kFs, kBlock, 1);
        Channels warm { test::noise(0.25f, 960, 5) };
        render(p, warm, kBlock, [&](ToneStackProcessor& q, int) { q.setParams(a, {}); });
        if (requestAndReset) {
            p.requestCrossfade();
            p.reset();
        } else {
            p.reset();
        }
        Channels ch { test::noise(0.25f, kLen, 6) };
        render(p, ch, kBlock, [&](ToneStackProcessor& q, int) { q.setParams(b, {}); });
        return ch;
    };
    ToneStackProcessor direct;   // reference: B from the start (snapped, no ramp)
    direct.prepare(kFs, kBlock, 1);
    Channels ref { test::noise(0.25f, kLen, 6) };
    render(direct, ref, kBlock, [&](ToneStackProcessor& q, int) { q.setParams(b, {}); });

    const auto withRequest = run(true), without = run(false);
    CHECK(maxError(withRequest[0], ref[0]) < 1e-6f);
    CHECK(maxError(without[0], ref[0]) > 1e-3f);   // sanity: without the request B ramps in over 30 ms
}

// AnalysisTap, WaveformRing and SpscQueue behaviour.
#include "../support/Check.h"
#include "../support/Signals.h"
#include "cohesion/Meters.h"
#include "cohesion/WaveformRing.h"

#include <cstring>
#include <limits>
#include <thread>

using namespace cohesion;

namespace
{
std::vector<Frame> collect (const std::vector<float>& l, const std::vector<float>& r, std::vector<int> blocks)
{
    AnalysisTap tap (1 << 16);
    tap.reset (2);
    std::vector<Frame> out;
    sig::runTap (tap, l, r, blocks, [&] (const Frame& f) { out.push_back (f); });
    return out;
}
// Field-by-field (memcmp would also compare struct padding, which is unspecified).
bool sameFrame (const Frame& a, const Frame& b)
{
    bool same = a.index == b.index && a.numSamples == b.numSamples && a.numChannels == b.numChannels
                && a.sumCross == b.sumCross && a.pairedSamples == b.pairedSamples;
    for (int c = 0; c < kMaxChannels; ++c)
    {
        const auto& x = a.ch[c]; const auto& y = b.ch[c];
        same = same && x.minimum == y.minimum && x.maximum == y.maximum && x.peak == y.peak
               && x.sumSquares == y.sumSquares && x.overs == y.overs && x.nonFinite == y.nonFinite;
    }
    return same;
}
} // namespace

TEST_CASE ("Tap: frames are identical for any host block partition")
{
    auto l = sig::noise (11, 0.9, 20000), r = sig::noise (12, 0.9, 20000);
    const auto reference = collect (l, r, { 20000 });
    for (auto blocks : std::vector<std::vector<int>> { { 1 }, { 17 }, { 64 }, { 511 }, { 1024 }, { 3, 128, 7, 2048 } })
    {
        const auto got = collect (l, r, blocks);
        bool same = got.size() == reference.size();
        for (std::size_t i = 0; same && i < got.size(); ++i) same = sameFrame (got[i], reference[i]);
        EXPECT (same);
    }
    EXPECT (reference.size() == 20000 / kFrameLength);
}

TEST_CASE ("Tap: frame statistics equal direct computation")
{
    auto l = sig::noise (3, 1.2, 640), r = sig::noise (4, 0.4, 640);
    const auto frames = collect (l, r, { 640 });
    bool ok = frames.size() == 10;
    for (std::size_t f = 0; ok && f < frames.size(); ++f)
    {
        float mn = 1e9f, mx = -1e9f, pk = 0; double ss = 0, cross = 0; unsigned overs = 0;
        for (int i = 0; i < kFrameLength; ++i)
        {
            const float x = l[f * kFrameLength + i];
            mn = std::min (mn, x); mx = std::max (mx, x); pk = std::max (pk, std::abs (x));
            ss += double (x) * x; cross += double (x) * r[f * kFrameLength + i]; overs += std::abs (x) > 1.0f;
        }
        const auto& s = frames[f].ch[0];
        ok = s.minimum == mn && s.maximum == mx && s.peak == pk && s.sumSquares == ss
             && frames[f].sumCross == cross && s.overs == overs && frames[f].index == f;
    }
    EXPECT (ok);
}

TEST_CASE ("Tap: NaN/Inf counted and excluded; statistics stay finite")
{
    std::vector<float> l (128, 0.25f), r (128, 0.25f);
    l[5] = std::numeric_limits<float>::quiet_NaN();
    l[6] = std::numeric_limits<float>::infinity();
    r[7] = -std::numeric_limits<float>::infinity();
    const auto frames = collect (l, r, { 128 });
    EXPECT (frames.size() == 2);
    EXPECT (frames[0].ch[0].nonFinite == 2 && frames[0].ch[1].nonFinite == 1);
    EXPECT (std::isfinite (frames[0].ch[0].sumSquares) && std::isfinite (frames[0].sumCross));
    EXPECT (frames[0].pairedSamples == kFrameLength - 3);
    EXPECT (frames[0].ch[0].peak == 0.25f);
}

TEST_CASE ("Tap: denormal input does not disturb statistics")
{
    std::vector<float> l (256, 1.0e-40f), r (256, -1.0e-40f);
    const auto frames = collect (l, r, { 256 });
    EXPECT (frames.size() == 4 && frames[0].ch[0].nonFinite == 0);
    FrameWindow w; w.prepare (48000.0, 1.0);
    for (auto& f : frames) w.push (f);
    EXPECT (readCorrelation (w, 2).status == CorrelationStatus::silent);
}

TEST_CASE ("WaveformRing: columns hold the true min/max of their samples")
{
    std::vector<float> l (64 * 40), r (64 * 40, 0.0f);
    for (std::size_t i = 0; i < l.size(); ++i) l[i] = float (std::sin (static_cast<double> (i) * 0.05)) * 0.5f;
    l[1000] = 0.99f;  // inside column 1000 / (64*4) = 3
    l[2100] = -1.5f;  // column 8, over
    WaveformRing ring; ring.prepare (16, 4);
    AnalysisTap tap (4096); tap.reset (2);
    sig::runTap (tap, l, r, { 333 }, [&] (const Frame& f) { ring.push (f); });
    EXPECT (ring.columnsWritten() == 10 && ring.samplesPerColumn() == 256);

    std::vector<WaveColumn> cols (16);
    ring.copyLatest (cols.data(), cols.size());
    // 16 slots, 10 written: first 6 are never-written.
    EXPECT (! cols[5].valid && cols[6].valid);
    bool exact = true;
    for (int c = 0; c < 10; ++c)
    {
        float mn = 1e9f, mx = -1e9f;
        for (int i = c * 256; i < (c + 1) * 256; ++i) { mn = std::min (mn, l[i]); mx = std::max (mx, l[i]); }
        exact = exact && cols[6 + c].minimum[0] == mn && cols[6 + c].maximum[0] == mx;
    }
    EXPECT (exact);
    EXPECT (cols[6 + 3].maximum[0] == 0.99f && ! cols[6 + 3].over[0]);
    EXPECT (cols[6 + 8].minimum[0] == -1.5f && cols[6 + 8].over[0]);
}

TEST_CASE ("WaveformRing: wraps in order and flags dropped frames as gaps")
{
    WaveformRing ring; ring.prepare (4, 1);
    for (std::uint64_t i = 0; i < 6; ++i)
    {
        Frame f; f.numChannels = 1; f.numSamples = kFrameLength; f.index = i == 5 ? 9 : i;
        f.ch[0].minimum = f.ch[0].maximum = float (i);
        ring.push (f);
    }
    WaveColumn cols[4];
    ring.copyLatest (cols, 4);
    EXPECT (cols[0].maximum[0] == 2 && cols[1].maximum[0] == 3 && cols[2].maximum[0] == 4 && cols[3].maximum[0] == 5);
    EXPECT (! cols[2].gap && cols[3].gap);
}

TEST_CASE ("SpscQueue: bounded, ordered, counts overflow")
{
    SpscQueue<int> q (3);
    for (int i = 0; i < 5; ++i) q.push (i);
    EXPECT (q.overflows() == 2);
    int v = -1, expected = 0; bool ordered = true;
    while (q.pop (v)) ordered = ordered && v == expected++;
    EXPECT (ordered && expected == 3);
}

TEST_CASE ("SpscQueue: two-thread stress keeps sequence integrity")
{
    SpscQueue<std::uint64_t> q (1024);
    constexpr std::uint64_t total = 2'000'000;
    std::thread producer ([&] { for (std::uint64_t i = 0; i < total; ++i) while (! q.push (i)) std::this_thread::yield(); });
    std::uint64_t expected = 0, v = 0; bool ok = true;
    while (expected < total)
        if (q.pop (v)) { ok = ok && v == expected; ++expected; }
    producer.join();
    EXPECT (ok && expected == total);
}

int main() { return check::runAll ("tap_waveform_queue"); }

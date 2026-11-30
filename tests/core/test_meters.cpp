// M1 meter acceptance vectors (handoff §06, Issue #1 measurement contract).
#include "../support/Check.h"
#include "../support/Signals.h"
#include "cohesion/Meters.h"

using namespace cohesion;

namespace
{
struct Bench
{
    AnalysisTap tap { 1 << 16 };
    FrameWindow window;
    PeakMeter peak;
    int channels = 2;

    Bench (double sr, double windowSeconds, int ch = 2) : channels (ch)
    {
        tap.reset (ch);
        window.prepare (sr, 3.0);
        window.setWindowSeconds (windowSeconds);
        peak.prepare (sr);
    }
    void feed (const std::vector<float>& l, const std::vector<float>& r, std::vector<int> blocks = { 512 })
    {
        sig::runTap (tap, l, r, blocks, [this] (const Frame& f) { window.push (f); peak.push (f); });
    }
};
} // namespace

TEST_CASE ("RMS: -20 dBFS peak sine reads -23.0103 dBFS (peak-normalized)")
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        // The window is quantized to whole 64-sample frames, so pick the test
        // frequency (~1 kHz) that fits an integer number of periods in the
        // effective window; the reading is then exact up to float input quantization.
        Bench b (sr, 1.0);
        const double t = b.window.effectiveSeconds();
        const double freq = std::round (1000.0 * t) / t;
        auto s = sig::sine (freq, 0.1, sr, static_cast<std::size_t> (sr * 2));
        b.feed (s, s);
        const auto r = readRms (b.window, 2);
        EXPECT (r.valid && r.windowFull);
        EXPECT_NEAR (r.dbfs[0], -23.0103, 0.0005, ("L @" + std::to_string ((int) sr)).c_str());
        EXPECT_NEAR (r.dbfs[1], -23.0103, 0.0005, ("R @" + std::to_string ((int) sr)).c_str());
    }
}

TEST_CASE ("RMS: full-scale sine -3.0103 dBFS, window quantization reported")
{
    Bench b (48000.0, 0.3);
    auto s = sig::sine (997.0, 1.0, 48000.0, 96000);
    b.feed (s, s, { 1, 17, 64, 511, 1024 });
    const auto r = readRms (b.window, 2);
    EXPECT_NEAR (r.dbfs[0], -3.0103, 0.01, "997 Hz full-scale, 300 ms window");
    EXPECT_NEAR (r.windowSeconds, 0.3, 64.0 / 48000.0, "effective window within one frame");
}

TEST_CASE ("RMS: white noise matches direct double computation")
{
    Bench b (48000.0, 1.0);
    auto n = sig::noise (42, 0.5, 48000);
    b.feed (n, n);
    double ss = 0;
    for (float v : n) ss += double (v) * double (v);
    const double expected = 10.0 * std::log10 (ss / static_cast<double> (n.size()));
    EXPECT_NEAR (readRms (b.window, 2).dbfs[0], expected, 1e-9, "noise RMS vs reference");
}

TEST_CASE ("RMS: silence reads -inf, not a number")
{
    Bench b (48000.0, 0.3);
    std::vector<float> z (48000, 0.0f);
    b.feed (z, z);
    const auto r = readRms (b.window, 2);
    EXPECT (std::isinf (r.dbfs[0]) && r.dbfs[0] < 0);
}

TEST_CASE ("Correlation: identical +1, inverted -1, quadrature ~0")
{
    const double sr = 48000.0;
    auto s = sig::sine (1000.0, 0.5, sr, 48000);
    auto c = sig::sine (1000.0, 0.5, sr, 48000, sig::kPi / 2);
    {
        Bench b (sr, 0.3); b.feed (s, s);
        auto r = readCorrelation (b.window, 2);
        EXPECT (r.status == CorrelationStatus::valid);
        EXPECT_NEAR (r.correlation, 1.0, 1e-9, "identical");
        EXPECT_NEAR (r.monoFoldDownDb, 0.0, 1e-9, "identical: mono fold-down 0 dB");
        EXPECT_NEAR (r.sideToTotal, 0.0, 1e-9, "identical: no side energy");
    }
    {
        Bench b (sr, 0.3); b.feed (s, sig::scaled (s, -1.0f));
        auto r = readCorrelation (b.window, 2);
        EXPECT (r.status == CorrelationStatus::valid);
        EXPECT_NEAR (r.correlation, -1.0, 1e-9, "inverted");
        EXPECT (std::isinf (r.monoFoldDownDb) && r.monoFoldDownDb < 0);
        EXPECT_NEAR (r.sideToTotal, 1.0, 1e-9, "inverted: all side energy");
    }
    {
        Bench b (sr, 0.3); b.feed (s, c);
        EXPECT_NEAR (readCorrelation (b.window, 2).correlation, 0.0, 1e-6, "quadrature (integer periods)");
    }
}

TEST_CASE ("Correlation: silence and one-sided input are undefined, not zero")
{
    const double sr = 48000.0;
    std::vector<float> z (48000, 0.0f);
    auto s = sig::sine (440.0, 0.5, sr, 48000);
    {
        Bench b (sr, 0.3); b.feed (z, z);
        EXPECT (readCorrelation (b.window, 2).status == CorrelationStatus::silent);
    }
    {
        Bench b (sr, 0.3); b.feed (s, z);
        auto r = readCorrelation (b.window, 2);
        EXPECT (r.status == CorrelationStatus::oneChannelSilent);
        EXPECT_NEAR (r.monoFoldDownDb, -3.0103, 0.001, "hard-panned mono fold-down (L+R)/2");
    }
    {
        // Below the -90 dBFS floor counts as silence (dither-level hiss is not a signal).
        Bench b (sr, 0.3);
        auto hiss = sig::noise (7, 1e-5, 48000);
        b.feed (hiss, hiss);
        EXPECT (readCorrelation (b.window, 2).status == CorrelationStatus::silent);
    }
    {
        Bench b (sr, 0.3, 1);
        b.feed (s, {});
        EXPECT (readCorrelation (b.window, 1).status == CorrelationStatus::monoInput);
    }
}

TEST_CASE ("Correlation: partial correlation matches closed form")
{
    // R = a*L + b*N with independent unit-variance-ish noise: r = a / sqrt(a^2 + b^2 * var ratio).
    // Computed directly from the samples instead of assuming ideal statistics.
    const double sr = 48000.0;
    auto l = sig::noise (1, 0.3, 96000);
    auto n = sig::noise (2, 0.3, 96000);
    std::vector<float> r (l.size());
    for (std::size_t i = 0; i < l.size(); ++i) r[i] = 0.6f * l[i] + 0.8f * n[i];
    Bench b (sr, 2.0); b.feed (l, r);
    double ll = 0, rr = 0, lr = 0;
    for (std::size_t i = 0; i < l.size(); ++i) { ll += double (l[i]) * l[i]; rr += double (r[i]) * r[i]; lr += double (l[i]) * r[i]; }
    EXPECT_NEAR (readCorrelation (b.window, 2).correlation, lr / std::sqrt (ll * rr), 1e-9, "noise mix vs direct");
}

TEST_CASE ("Peak: exact max hold, overs counted above 0 dBFS only, release ballistics")
{
    const double sr = 48000.0;
    std::vector<float> l (48000, 0.0f), r (48000, 0.0f);
    l[1000] = 1.0f;    // exactly full scale: not an over
    l[2000] = -1.25f;  // over
    r[3000] = 0.5f;
    Bench b (sr, 0.3); b.feed (l, r, { 37, 4096, 1 });
    EXPECT_NEAR (b.peak.channel (0).maxHold, 1.25, 0.0, "L latched max |x|");
    EXPECT_NEAR (b.peak.channel (1).maxHold, 0.5, 0.0, "R latched max |x|");
    EXPECT (b.peak.channel (0).overs == 1 && b.peak.channel (1).overs == 0);

    // Release: 20 dB per 1.7 s after the last peak. 1 s of silence after a 0 dBFS impulse.
    Bench d (sr, 0.3);
    std::vector<float> imp (48000 + 64, 0.0f);
    imp[63] = 1.0f; // last sample of the first frame
    d.feed (imp, imp);
    EXPECT_NEAR (d.peak.channel (0).displayDb, -20.0 / 1.7 * (48000.0 / sr), 1e-9, "display after 1.000 s of release");
    d.peak.resetHold();
    EXPECT (d.peak.channel (0).maxHold == 0.0f && d.peak.channel (0).overs == 0);
}

TEST_CASE ("Window: a huge transient leaves no residue once it exits the window")
{
    // Regression: a running-sum implementation lost all precision after one
    // 1e26 sample (catastrophic cancellation). Readings must recover exactly.
    const double sr = 48000.0;
    Bench b (sr, 0.3);
    std::vector<float> spike (64, 0.0f);
    spike[10] = 1.0e26f;
    b.feed (spike, spike);
    const double t = b.window.effectiveSeconds();
    const double freq = std::round (1000.0 * t) / t;
    auto s = sig::sine (freq, 0.1, sr, static_cast<std::size_t> (sr));
    b.feed (s, s);
    EXPECT_NEAR (readRms (b.window, 2).dbfs[0], -23.0103, 0.0005, "RMS after 1e26 transient left window");
    EXPECT_NEAR (readCorrelation (b.window, 2).correlation, 1.0, 1e-9, "correlation after transient");
}

int main() { return check::runAll ("meters"); }

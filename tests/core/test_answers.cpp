// Answer Bar measurements and rules: crest factor, per-column correlation,
// stereo-field sample points, verdict thresholds.
#include "../support/Check.h"
#include "../support/Signals.h"
#include "cohesion/Verdicts.h"
#include "cohesion/WaveformRing.h"

#include <limits>
#include <string>
#include <tuple>

using namespace cohesion;
namespace v = cohesion::verdict;

namespace
{
struct Run
{
    FrameWindow window;
    WaveformRing ring;
    std::vector<Frame> frames;
    Run (double sr, double win, const std::vector<float>& l, const std::vector<float>& r, int framesPerColumn = 4)
    {
        window.prepare (sr, 3.0);
        window.setWindowSeconds (win);
        ring.prepare (64, framesPerColumn);
        AnalysisTap tap (1 << 16);
        tap.reset (r.empty() ? 1 : 2);
        sig::runTap (tap, l, r, { 333 }, [&] (const Frame& f) { window.push (f); ring.push (f); frames.push_back (f); });
    }
};
} // namespace

TEST_CASE ("Crest factor: sine 3.0103 dB, uniform noise ~4.77 dB, silence undefined")
{
    const double sr = 48000.0;
    auto s = sig::sine (1000.0, 0.5, sr, 48000);
    Run a (sr, 0.3, s, s);
    auto r = readRms (a.window, 2);
    EXPECT (r.crestValid);
    EXPECT_NEAR (r.crestDb, 3.0103, 0.001, "sine crest (peak/RMS = sqrt 2)");
    EXPECT (std::string (v::punch (r).word) == "Very dense");

    auto n = sig::noise (3, 0.9, 96000);
    Run b (sr, 1.0, n, n);
    // Uniform distribution: peak/RMS -> sqrt(3) = 4.771 dB (finite-sample peak slightly below amp)
    EXPECT_NEAR (readRms (b.window, 2).crestDb, 4.7712, 0.02, "uniform noise crest");

    std::vector<float> z (48000, 0.0f);
    Run c (sr, 0.3, z, z);
    EXPECT (! readRms (c.window, 2).crestValid);
    EXPECT (std::string (v::punch (readRms (c.window, 2)).word) == "Silence");

    // One impulse in 300 ms of quiet sine: crest reflects the window peak.
    auto q = sig::sine (1000.0, 0.01, sr, 48000);
    q[40000] = 0.9f;
    Run d (sr, 0.3, q, q);
    const auto rd = readRms (d.window, 2);
    EXPECT (rd.crestDb > 14.0 && std::string (v::punch (rd).word) == "Very dynamic");
}

TEST_CASE ("Stereo-field points are the actual samples at every 16th position")
{
    std::vector<float> l (128), r (128);
    for (int i = 0; i < 128; ++i) { l[(size_t) i] = 0.001f * (float) i; r[(size_t) i] = -0.002f * (float) i; }
    l[16] = std::numeric_limits<float>::quiet_NaN();
    Run a (48000.0, 0.3, l, r);
    bool ok = a.frames.size() == 2;
    for (size_t f = 0; ok && f < a.frames.size(); ++f)
        for (int k = 0; k < kPointsPerFrame; ++k)
        {
            const size_t i = f * kFrameLength + (size_t) k * 16;
            const float expectL = std::isfinite (l[i]) ? l[i] : 0.0f;
            ok = ok && a.frames[f].points[k][0] == expectL && a.frames[f].points[k][1] == r[i];
        }
    EXPECT (ok);
}

TEST_CASE ("Phase lane: per-column correlation +1 / -1 / undefined on silence")
{
    const double sr = 48000.0;
    auto s = sig::sine (750.0, 0.5, sr, 256 * 8);
    std::vector<float> z (256 * 8, 0.0f);
    for (auto [rr, expect, name] : { std::tuple { s, 1.0, "identical" }, std::tuple { sig::scaled (s, -1.0f), -1.0, "inverted" } })
    {
        Run a (sr, 0.3, s, rr);
        WaveColumn cols[8];
        a.ring.copyLatest (cols, 8);
        double worst = 0.0; bool all = true;
        for (auto& c : cols) { double r = 0; all = all && columnCorrelation (c, r); worst = std::max (worst, std::abs (r - expect)); }
        EXPECT (all);
        EXPECT_NEAR (worst, 0.0, 1e-9, name);
    }
    Run q (sr, 0.3, z, z);
    WaveColumn cols[8];
    q.ring.copyLatest (cols, 8);
    double r = 0;
    EXPECT (! columnCorrelation (cols[7], r));
}

TEST_CASE ("Answers: clipping is exact, mono and width follow measured readings")
{
    EXPECT (v::clipping (1, 1.01f).level == v::Level::overload);
    EXPECT (v::clipping (0, 1.0f).level == v::Level::notice);   // exactly full scale is not an over
    EXPECT (v::clipping (0, 0.5f).level == v::Level::good);
    EXPECT (v::clipping (0, 0.0f).level == v::Level::none);

    CorrelationReading c;
    c.status = CorrelationStatus::valid; c.correlation = 0.9; c.monoFoldDownDb = -0.2; c.sideToTotal = 0.05;
    EXPECT (v::mono (c).level == v::Level::good);
    c.correlation = 0.2;
    EXPECT (v::mono (c).level == v::Level::notice);
    c.correlation = 0.8; c.monoFoldDownDb = -3.5;
    EXPECT (v::mono (c).level == v::Level::notice);
    c.correlation = -0.1;
    EXPECT (v::mono (c).level == v::Level::risk);
    c.status = CorrelationStatus::silent;
    EXPECT (v::mono (c).level == v::Level::none);

    CorrelationReading w; w.status = CorrelationStatus::valid;
    w.sideToTotal = 0.01; EXPECT (std::string (v::width (w).word) == "Narrow");
    w.sideToTotal = 0.30; EXPECT (std::string (v::width (w).word) == "Wide");
    EXPECT (v::width (w).level == v::Level::info);
}

int main() { return check::runAll ("answers"); }

// Ideal inverting summer reference (Issue #1): superposition, gain, cancellation,
// permutation invariance, polarity, calibration.
#include "../support/Check.h"
#include "../support/Signals.h"
#include "cohesion/circuit/IdealInvertingSummer.h"

#include <algorithm>
#include <random>

using cohesion::circuit::IdealInvertingSummer;
namespace cal = cohesion::circuit::calibration;

TEST_CASE ("Gain: Vout = -Rf/Ri * Vi, polarity restoration flips sign")
{
    IdealInvertingSummer inv ({ 10e3, 20e3 }, 10e3, false), rest ({ 10e3, 20e3 }, 10e3, true);
    const double a[] = { 1.0, 0.0 }, b[] = { 0.0, 1.0 };
    EXPECT_NEAR (inv.process (a), -1.0, 0.0, "10k/10k inverting");
    EXPECT_NEAR (inv.process (b), -0.5, 0.0, "10k/20k inverting");
    EXPECT_NEAR (rest.process (a), 1.0, 0.0, "restored polarity");
    EXPECT_NEAR (rest.gainOf (1), 0.5, 0.0, "gainOf input 1");
}

TEST_CASE ("Superposition: output of a sum equals the sum of outputs")
{
    std::mt19937_64 rng (1234);
    std::uniform_real_distribution<double> v (-10.0, 10.0), r (1e3, 100e3);
    std::vector<double> res (32);
    for (auto& x : res) x = r (rng);
    IdealInvertingSummer s (res, 10e3, true);
    double worst = 0;
    for (int trial = 0; trial < 1000; ++trial)
    {
        std::vector<double> x (32), y (32), xy (32);
        for (int i = 0; i < 32; ++i) { x[i] = v (rng); y[i] = v (rng); xy[i] = x[i] + y[i]; }
        worst = std::max (worst, std::abs (s.process (xy.data()) - (s.process (x.data()) + s.process (y.data()))));
    }
    EXPECT_NEAR (worst, 0.0, 1e-11, "max |S(x+y) - S(x) - S(y)| over 1000 trials (V)");
}

TEST_CASE ("Cancellation: equal and opposite inputs sum to zero")
{
    IdealInvertingSummer s ({ 10e3, 10e3 }, 10e3, true);
    auto sine = sig::sine (1000.0, 1.7364, 48000.0, 4800);
    double worst = 0;
    for (float x : sine) { const double in[] = { x, -double (x) }; worst = std::max (worst, std::abs (s.process (in))); }
    EXPECT_NEAR (worst, 0.0, 0.0, "exact null of +x and -x");
}

TEST_CASE ("Permutation invariance: input order does not change the sum")
{
    std::mt19937_64 rng (99);
    std::uniform_real_distribution<double> v (-1.0, 1.0);
    std::vector<double> res (64, 10e3), x (64);
    for (auto& e : x) e = v (rng) * std::pow (10.0, v (rng) * 6.0); // 12 decades of dynamic range
    IdealInvertingSummer s (res, 10e3, true);
    const double reference = s.process (x.data());
    auto naive = [&] { double acc = 0; for (double e : x) acc += e * (1.0 / 10e3); return 10e3 * acc; };
    const double naiveReference = naive();
    double worst = 0, naiveWorst = 0;
    for (int k = 0; k < 2000; ++k)
    {
        std::shuffle (x.begin(), x.end(), rng);
        worst = std::max (worst, std::abs (s.process (x.data()) - reference));
        naiveWorst = std::max (naiveWorst, std::abs (naive() - naiveReference));
    }
    EXPECT_NEAR (worst / std::max (1e-300, std::abs (reference)), 0.0, 1e-15, "relative spread over 2000 permutations");
    // Control: plain summation on the same data must show a spread, otherwise this
    // test would not be able to detect an order-dependent implementation.
    std::printf ("    info naive-summation relative spread = %.3g\n", naiveWorst / std::abs (naiveReference));
    EXPECT (naiveWorst > 0.0);
}

TEST_CASE ("Calibration: -18 dBFS RMS = +4 dBu = 1.228 Vrms; sine peak = sqrt(2) * RMS")
{
    EXPECT_NEAR (cal::sineRmsVolts (-18.0), 1.2277, 0.0001, "Vrms at -18 dBFS RMS");
    EXPECT_NEAR (cal::sinePeakVolts (-18.0), 1.2277 * std::sqrt (2.0), 0.0002, "Vpeak at -18 dBFS RMS");
    EXPECT_NEAR (cal::sineRmsVolts (-14.0) / cal::sineRmsVolts (-18.0), std::pow (10.0, 4.0 / 20.0), 1e-12, "4 dB step");
}

TEST_CASE ("Rejects non-physical component values")
{
    bool threw = false;
    try { IdealInvertingSummer s ({ 10e3, 0.0 }, 10e3, true); } catch (const std::invalid_argument&) { threw = true; }
    EXPECT (threw);
}

int main() { return check::runAll ("ideal_summer"); }

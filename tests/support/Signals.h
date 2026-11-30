// Deterministic test signals. All generated in double, converted to float once.
#pragma once

#include "cohesion/AnalysisTap.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace sig
{
inline constexpr double kPi = 3.14159265358979323846;

inline std::vector<float> sine (double freq, double peak, double sampleRate, std::size_t n, double phase = 0.0)
{
    std::vector<float> out (n);
    for (std::size_t i = 0; i < n; ++i)
        out[i] = static_cast<float> (peak * std::sin (2.0 * kPi * freq * static_cast<double> (i) / sampleRate + phase));
    return out;
}

inline std::vector<float> scaled (const std::vector<float>& x, float k)
{
    std::vector<float> y (x.size());
    for (std::size_t i = 0; i < x.size(); ++i) y[i] = x[i] * k;
    return y;
}

// xorshift64*: reproducible white noise in [-amp, amp].
inline std::vector<float> noise (std::uint64_t seed, double amp, std::size_t n)
{
    std::vector<float> out (n);
    std::uint64_t s = seed ? seed : 0x9E3779B97F4A7C15ull;
    for (auto& v : out)
    {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        const double u = static_cast<double> ((s * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0;
        v = static_cast<float> (amp * (2.0 * u - 1.0));
    }
    return out;
}

// Feeds a stereo signal through a tap using the given block sizes (cycled).
template <typename Consume>
void runTap (cohesion::AnalysisTap& tap, const std::vector<float>& l, const std::vector<float>& r,
             const std::vector<int>& blocks, Consume&& consume)
{
    std::size_t pos = 0, b = 0;
    const int channels = r.empty() ? 1 : 2;
    while (pos < l.size())
    {
        const auto n = std::min<std::size_t> (static_cast<std::size_t> (blocks[b++ % blocks.size()]), l.size() - pos);
        const float* ptrs[2] = { l.data() + pos, channels == 2 ? r.data() + pos : nullptr };
        tap.process (ptrs, channels, static_cast<int> (n));
        pos += n;
        cohesion::Frame f;
        while (tap.frames().pop (f)) consume (f);
    }
}
} // namespace sig

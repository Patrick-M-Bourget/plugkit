#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace plugkit
{

// Two cascaded averaging stages on the full-wave rectified signal. A steady
// sine reads its peak amplitude, so the display can choose any 0 VU reference.
// This is an average-responding indicator, independent of true peak and LUFS.
class VuDetector
{
public:
    void prepare (double sampleRate)
    {
        // For a two-pole step, (1+x) exp(-x) = 0.01 at x = 6.63835.
        alpha = -std::expm1 (-6.63835206799 / (0.300 * std::max (1.0, sampleRate)));
        reset();
    }

    void reset() { stages = {}; }

    void process (const float* const* audio, int channels, int samples)
    {
        if (channels <= 0 || audio == nullptr)
        {
            reset();
            return;
        }
        for (int ch = 0; ch < std::min (channels, 2); ++ch)
        {
            auto& stage = stages[static_cast<std::size_t> (ch)];
            for (int i = 0; i < samples; ++i)
            {
                const double sample = audio[ch][i];
                const double level = std::isfinite (sample) ? std::abs (sample) : 0.0;
                stage.first += alpha * (level - stage.first);
                stage.second += alpha * (stage.first - stage.second);
            }
        }
        if (channels == 1) stages[1] = stages[0];
    }

    std::array<float, 2> levels() const
    {
        constexpr double toSinePeak = std::numbers::pi / 2;
        return { static_cast<float> (stages[0].second * toSinePeak), static_cast<float> (stages[1].second * toSinePeak) };
    }

private:
    struct Stages { double first = 0.0, second = 0.0; };
    std::array<Stages, 2> stages {};
    double alpha = 0.0;
};

} // namespace plugkit

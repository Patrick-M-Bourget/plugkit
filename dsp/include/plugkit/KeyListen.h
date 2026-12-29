#pragma once

#include "Smoother.h"
#include <initializer_list>
#include <cmath>

namespace plugkit
{
// Monitor the key after wet/dry summing, outside the feedback path. Source
// pointers refer to the original key buses, independent of the output.
class KeyListen
{
public:
    void prepare (double sampleRate) noexcept
    {
        for (auto* glide : { &mix, &source })
            glide->configure (glideTimeConstantSeconds * sampleRate, 0.001);
        reset();
    }

    void reset() noexcept { mix.reset (0); source.reset (0); }
    bool active() const noexcept { return mix.value() != 0 || ! mix.isSettled(); }

    void process (float* const* output, int channels, int samples, const float* const* input, int inputChannels,
                  const float* const* sidechain, int sidechainChannels, bool external, bool held) noexcept
    {
        if (! active()) source.reset (external ? 1 : 0);
        // Finish a release against the last key even if the preset changes.
        if (held) source.setTarget (external ? 1 : 0);
        mix.setTarget (held ? 1 : 0);
        if (! active()) return;

        // Advance both fades once per frame, even on a stereo bus.
        for (int i = 0; i < samples && active(); ++i)
        {
            const double sc = source.next(), amount = mix.next();
            for (int ch = 0; ch < channels; ++ch)
            {
                const auto read = [ch, i, channels] (const float* const* bus, int count) {
                    const auto at = [=] (int index) {
                        const float value = bus && index < count && bus[index] ? bus[index][i] : 0.0f;
                        return std::isfinite (value) ? value : 0.0f;
                    };
                    if (channels == 1 && count == 2) return 0.5f * at (0) + 0.5f * at (1);
                    return at (count == 1 ? 0 : ch);
                };
                const double key = (1 - sc) * read (input, inputChannels) + sc * read (sidechain, sidechainChannels);
                auto& sample = output[ch][i];
                sample = static_cast<float> (amount == 1 ? key : (1 - amount) * sample + amount * key);
            }
        }
    }

private:
    Smoother mix, source;
};
} // namespace plugkit

#pragma once

// How the tests of a sample-by-sample stage that works on double audio in place (Inflate, Clipper) play it: in blocks,
// with a callback between blocks; and oversampled around plugkit's Oversampler, for its aliasing.

#include "plugkit/Oversampler.h"
#include "plugkit/Oversampling.h"
#include "plugkit/test/Signals.h"
#include "plugkit/test/Spectrum.h"

#include <algorithm>
#include <functional>
#include <vector>

namespace stageHarness
{

using Doubles = std::vector<std::vector<double>>;

// comp1's dyn-lab's 4x ceiling for the worst alias below the passband edge (AliasingTest's passbandCeilingDb).
inline constexpr double aliasCeilingAt4xDb = -60.0;

inline Doubles toDouble (const plugkit::test::Channels& audio)
{
    Doubles out;
    for (const auto& channel : audio)
        out.emplace_back (channel.begin(), channel.end());
    return out;
}

inline plugkit::test::Channels toFloat (const Doubles& audio)
{
    plugkit::test::Channels out;
    for (const auto& channel : audio)
    {
        out.emplace_back();
        for (const double sample : channel)
            out.back().push_back (static_cast<float> (sample));
    }
    return out;
}

// Plays audio through stage in place, blockSize at a time, calling between (block index) before each block.
template <typename Stage>
void run (Stage& stage, Doubles& audio, int blockSize = 512, const std::function<void (int)>& between = {})
{
    const auto length = static_cast<int> (audio.front().size());
    std::vector<double*> channels (audio.size());
    int block = 0;
    for (int start = 0; start < length; start += blockSize, ++block)
    {
        if (between)
            between (block);
        for (std::size_t ch = 0; ch < audio.size(); ++ch)
            channels[ch] = audio[ch].data() + start;
        stage.process (channels.data(), static_cast<int> (audio.size()), std::min (blockSize, length - start));
    }
}

// The worst alias, in dB under the fundamental, of a bin-centred tone near frequency at levelDb through stage run 4x
// oversampled (prepared here at the oversampled rate) in blocks of 512, below the passband edge (0.8 of Nyquist),
// where the oversampler's filters keep the band flat, as AliasingTest measures Saturation's.
template <typename Stage>
double worstAliasAt4x (Stage& stage, double sampleRate, double frequency, double levelDb)
{
    using namespace plugkit;
    const int bin = test::toneBin (frequency, sampleRate);
    const auto tone = test::binCentredTone (bin, levelDb);
    constexpr int block = 512;
    oversampling::Oversampler oversampler;
    oversampler.prepare (Oversampling::x4, block);
    oversampler.setOversampling (Oversampling::x4);
    stage.prepare (sampleRate * 4.0, 1);
    std::vector<double> in (block), up (block * 4), out (block);
    std::vector<float> result (tone.size());
    for (std::size_t start = 0; start < tone.size(); start += block)
    {
        std::copy (tone.begin() + static_cast<long> (start), tone.begin() + static_cast<long> (start + block), in.begin());
        oversampler.up (in.data(), block, up.data());
        double* channels[] { up.data() };
        stage.process (channels, 1, block * 4);
        oversampler.down (up.data(), block, out.data());
        for (int i = 0; i < block; ++i)
            result[start + static_cast<std::size_t> (i)] = static_cast<float> (out[static_cast<std::size_t> (i)]);
    }
    const auto spectrum = test::amplitudes (result);
    const auto edge = static_cast<std::size_t> (0.8 * static_cast<double> (spectrum.size()));
    const std::vector<double> passband (spectrum.begin(), spectrum.begin() + static_cast<long> (edge));
    return test::worstAliasDb (passband, bin);
}

} // namespace stageHarness

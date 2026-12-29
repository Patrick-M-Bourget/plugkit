#include "@NAME@/Engine.h"

#include "plugkit/NonFinite.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <array>
#include <limits>

namespace @NAME@
{

void Engine::prepare (double sampleRate, int maximumBlockSize, int numChannels)
{
    blockSize = std::max (1, maximumBlockSize);
    input.prepare (sampleRate, numChannels);
    blend.prepare (sampleRate, numChannels, blockSize, 0);
    compensation.prepare (sampleRate, numChannels, numChannels);
    output.prepare (sampleRate, numChannels);
    apply (true);
}

void Engine::setSettings (const Settings& settings)
{
    current = settings;
    if (blockSize > 0)
        apply (false);
}

void Engine::apply (bool snap)
{
    input.setSettings (current.globalBypass ? plugkit::InputSettings {} : plugkit::InputSettings { current.inputGainDb, current.inputPan }, snap);
    const double mix = current.globalBypass ? 0.0 : std::clamp (current.mix, 0.0, 1.0);
    const auto db = [] (double gain) { return gain > 0.0 ? plugkit::gainToDecibels (gain) : -std::numeric_limits<double>::infinity(); };
    blend.setLevels (db (1.0 - mix), db (mix), snap);
    applyOutput (snap);
}

void Engine::applyOutput (bool snap)
{
    const double correction = current.autoGain && ! current.globalBypass ? compensation.correctionDb() : 0.0;
    correctionDb.store (correction, std::memory_order_relaxed);
    output.setSettings (current.globalBypass ? plugkit::OutputSettings {} : current.output, correction, snap);
}

double Engine::tailSecondsFor (const Settings&) { return 0.0; }

int Engine::latencySamplesFor (const Settings&, double) { return 0; }

void Engine::process (float* const* channels, int numChannels, int numSamples)
{
    // The host can exceed its nominal block size. Keep all scratch storage bounded by prepare().
    if (blockSize <= 0 || numChannels < 1 || numChannels > 2)
        return;
    for (int start = 0; start < numSamples;)
    {
        const int count = std::min (blockSize, numSamples - start);
        std::array<float*, 2> pointers { channels[0] + start, numChannels == 2 ? channels[1] + start : nullptr };
        const plugkit::AudioBlock audio { pointers.data(), numChannels, count };
        const plugkit::ConstAudioBlock view { pointers.data(), numChannels, count };
        plugkit::silenceNonFinite (audio);
        input.process (audio);
        if (! current.globalBypass)
            compensation.measureInput (view);
        blend.split (view, false);

        // Insert the product's wet processing here. The starter passes the input through.

        blend.sum (audio);
        if (! current.globalBypass)
            compensation.measureOutput (view);
        applyOutput (false);
        output.process (audio);
        start += count;
    }
}

} // namespace @NAME@

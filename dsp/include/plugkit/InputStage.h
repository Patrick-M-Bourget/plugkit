#pragma once

// New in plugkit, for reverb1's Input (Pro-R 2's Input level and pan): the input's first stage, before anything else a
// plugin does. Input Gain, -24 to +24 dB, and Input Pan, a balance of Left against Right as Output Pan's (the centre
// leaves both sides alone; towards one side the other turns down, to silence at the end), each gliding as plugkit's
// OutputStage does, on which it runs. Settled at 0 dB and centred it leaves the audio untouched, bit for bit, with no
// work. On mono only the gain applies. The plugin owns the two host parameters (OutputPopoverOptions::input shows them).

#include "plugkit/AudioBlock.h"
#include "plugkit/OutputStage.h"

#include <algorithm>

namespace plugkit
{

// Input Gain's range in dB, and Input Pan's in percent (-100 Left to 100 Right), for the plugin's host parameters.
inline constexpr double inputGainLowDb = -24.0, inputGainHighDb = 24.0;
inline constexpr double inputPanLowPercent = -100.0, inputPanHighPercent = 100.0;

struct InputSettings
{
    double gainDb = 0.0;
    // -1 (Left) to 1 (Right).
    double pan = 0.0;
};

class InputStage
{
public:
    // For numChannels channels at sampleRate: one is mono, two or more stereo (the first two balanced). Allocates
    // nothing. Starts at 0 dB and centred until the first setSettings().
    void prepare (double sampleRate, int numChannels) { stage.prepare (sampleRate, numChannels); }

    // With snap, the new settings take effect at once instead of gliding (at prepare(), or a restored session).
    void setSettings (const InputSettings& settings, bool snap)
    {
        OutputSettings output;
        output.gainDb = std::clamp (settings.gainDb, inputGainLowDb, inputGainHighDb);
        output.pan = settings.pan;
        stage.setSettings (output, 0.0, snap);
    }

    // In place.
    void process (AudioBlock audio) { stage.process (audio); }

    // Whether it leaves the audio untouched: settled at 0 dB and centred.
    bool isAtIdentity() const { return stage.isAtIdentity(); }

private:
    OutputStage stage;
};

} // namespace plugkit

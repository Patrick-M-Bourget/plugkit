#pragma once

// What the Engine plays with: the settings the Plugin Shell reads from its host parameters once per block and hands to
// the audio thread. Plain C++, as the whole Engine is.

#include "plugkit/OutputStage.h"

namespace @NAME@
{

// A parameter's range, in its own unit: the one place it is written, which the Plugin Shell's parameters and the
// Engine's tests read.
struct ParameterRange
{
    double low, high;
};

namespace parameterRanges
{
// Output Gain, in dB.
inline constexpr ParameterRange outputGain { -24.0, 24.0 };
} // namespace parameterRanges

struct Settings
{
    double inputGainDb = 0.0;
    double inputPan = 0.0;
    double mix = 1.0;
    plugkit::OutputSettings output;
    bool autoGain = false;
    // Global Bypass, or the host's bypass: the input plays as it is, Output Gain gliding back to 0 dB.
    bool globalBypass = false;

#if defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wfloat-equal" // exactly equal: settings that changed nothing are skipped
#endif
    bool operator== (const Settings&) const = default;
#if defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
};

} // namespace @NAME@

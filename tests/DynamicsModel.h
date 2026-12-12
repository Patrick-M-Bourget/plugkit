#pragma once

// A model of a feedforward compressor, the one the dynamics tests share: plugkit's Transfer Curve and Detector put
// together as comp1's Clean Character puts them in its Engine at Zero Latency (comp1 at 754016a: engine/src/Character.h,
// CharacterDetector::process, and engine/src/Compressor.h), so the tests ported from comp1's TransferCurveTest,
// StepResponseTest and AutoReleaseTest read the same times off the same detector without comp1's Engine.
//
// Modelled: the Detection Level as each sample's peak in dB, the Gain Reduction the Transfer Curve asks for there, and
// the Detector smoothing it, its Auto Release moved on at the start of each run of the grid, which starts with the
// first sample after construction. Left out: everything in comp1 around it (Characters, Detection EQ, Placement,
// Lookahead, glides and the gain applied to the audio), so a test reads the Gain Reduction in dB directly.

#include "plugkit/Detector.h"
#include "plugkit/RunGrid.h"
#include "plugkit/TransferCurve.h"
#include "plugkit/Units.h"

#include <cmath>
#include <vector>

namespace plugkit::test
{

// The settings the model reads, with comp1's defaults: what dyn-lab's commands run with unless an option changes one.
struct CompressorSettings
{
    double thresholdDb = -18.0;
    double ratio = 4.0;
    double kneeDb = 6.0;
    double attackMs = 10.0;
    double releaseMs = 100.0;
    double holdMs = 0.0;
    double rangeDb = 60.0;
    bool autoRelease = false;
};

class Compressor
{
public:
    Compressor (const CompressorSettings& newSettings, double sampleRate)
        : settings (newSettings),
          curve { .thresholdDb = settings.thresholdDb, .inverseRatio = 1.0 / settings.ratio, .kneeDb = settings.kneeDb, .rangeDb = settings.rangeDb },
          timing (dynamics::timing (settings.attackMs, settings.releaseMs, settings.holdMs, sampleRate))
    {
        detector.prepare (sampleRate);
    }

    // The Gain Reduction in dB to apply to sample.
    double process (float sample)
    {
        if (gridPosition == 0)
            detector.startRun (settings.releaseMs, settings.autoRelease);
        gridPosition = (gridPosition + 1) % runSamples;
        const double levelDb = gainToDecibels (std::abs (static_cast<double> (sample)));
        return detector.process (dynamics::gainReduction (levelDb, curve), timing);
    }

    // The Gain Reduction in dB for each sample of input, in order.
    std::vector<double> process (const std::vector<float>& input)
    {
        std::vector<double> reduction;
        reduction.reserve (input.size());
        for (const float sample : input)
            reduction.push_back (process (sample));
        return reduction;
    }

private:
    CompressorSettings settings;
    dynamics::Curve curve;
    dynamics::Timing timing;
    dynamics::Detector detector;
    int gridPosition = 0;
};

} // namespace plugkit::test

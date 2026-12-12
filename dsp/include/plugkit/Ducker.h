#pragma once

// New in plugkit, for delay1 (#156): the Ducker, which lowers a wet signal (a delay's repeats, a reverb's tail) while a
// key is loud and lets it back up in the gaps, so the repeats sit under a part and bloom after it.
//
// It follows the key's level with plugkit's own pieces: the loudest key channel's peak in dB, held over a short level
// hold (the Gate's LevelHold, plugkit/Gate.h) so a low tone doesn't ripple it, then mapped to a share of Depth: none at
// or under Duck Floor, all of it at Duck Full and over, a straight line in dB between. The Detector (plugkit/Detector.h)
// smooths that share, rising at Duck Attack and falling at Duck Release, and Depth times it is the Gain Reduction, one
// gain on every wet channel. Unlike Gate Mode Duck, which asks for exactly Gate Range or none, it ducks further the
// louder the key is.
//
// What it listens to is the key it is handed: the dry input or a sidechain, as Key Source picks (plugkit/KeySource.h).
// With no key (Sidechain with nothing connected) it hears silence, so it lets go at Duck Release and, from prepare(),
// ducks nothing. Depth glides with plugkit's Smoother, so moving it, Host Automation included, makes no click; the
// share's attack and release make none either. At Depth 0, settled, it leaves the wet signal as it is, bit for bit, while
// it keeps listening, so turning Depth up mid-phrase ducks at once by what it hears.
//
// It is fed the pieces of each run in order, and no piece crosses a run's end; the caller calls startRun() before each
// run's first piece. It allocates only in prepare().

#include "plugkit/AudioBlock.h"
#include "plugkit/Detector.h"
#include "plugkit/Gate.h"
#include "plugkit/Glide.h"
#include "plugkit/RunGrid.h"
#include "plugkit/Smoother.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <cmath>

namespace plugkit::dynamics
{

// The Ducker's settings. The defaults are delay1's: no Depth, and a key ducking from −50 dBFS to all of Duck Depth at −20
// dBFS, coming in over 10 ms and going over 250 ms.
struct DuckerSettings
{
    double depthDb = 0.0;      // Duck Depth: the most it lowers the wet signal, with the key at Duck Full and over
    double floorDb = -50.0;    // Duck Floor: a key at or under it ducks nothing
    double fullDb = -20.0;     // Duck Full: a key at or over it ducks by all of Depth
    double attackMs = 10.0;    // how fast the ducking comes in, one pole
    double releaseMs = 250.0;  // how fast it goes, one pole
    double levelHoldMs = 10.0; // the key's level held over this long, up to the most given at prepare()
};

class Ducker
{
public:
    // GateStage's settled level: a Gain Reduction under it is none.
    static constexpr double settledDb = GateStage::settledDb;

    // Allocates for a level hold of up to maxLevelHoldMs.
    void prepare (double newSampleRate, double maxLevelHoldMs = DuckerSettings {}.levelHoldMs)
    {
        sampleRate = newSampleRate;
        detector.prepare (sampleRate);
        levelHold.prepare (samplesOf (maxLevelHoldMs));
        depth.configure (plugkit::glideTimeConstantSeconds * sampleRate, arrivalTolerance);
        reset();
    }

    // Forgets what it heard: no ducking, Depth where it was headed.
    void reset()
    {
        detector.reset();
        levelHold.reset();
        depth.reset (targetDepthDb);
        gainReductionDb = 0.0;
    }

    // With snap, Depth takes its value at once instead of gliding. The rest take theirs at once: they only move the
    // share the Detector smooths, so they make no click.
    void setSettings (const DuckerSettings& settings, bool snap)
    {
        targetDepthDb = std::max (settings.depthDb, 0.0);
        glideTo (depth, targetDepthDb, snap);
        floorDb = settings.floorDb;
        spanDb = std::max (settings.fullDb - settings.floorDb, 1.0e-6);
        releaseMs = std::max (settings.releaseMs, 1.0e-3);
        timing = dynamics::timing (std::max (settings.attackMs, 1.0e-3), releaseMs, 0.0, sampleRate);
        levelHold.setHoldSamples (samplesOf (settings.levelHoldMs));
    }

    // At the start of each run.
    void startRun() { detector.startRun (releaseMs, false); }

    // Ducks wet, a piece of at most a run, in place, by what key (the same length, any channels, or none) says. It hands
    // noteGain the gain it applies at each sample it lowers.
    template <typename NoteGain>
    void process (AudioBlock wet, const ConstAudioBlock* key, NoteGain&& noteGain)
    {
        for (int i = 0; i < wet.numSamples; ++i)
        {
            double louder = 0.0;
            if (key != nullptr && i < key->numSamples)
                for (int ch = 0; ch < key->numChannels; ++ch)
                    louder = std::max (louder, std::abs (static_cast<double> (key->channels[ch][i])));
            const double heldDb = levelHold.next (plugkit::gainToDecibels (louder));
            const double wanted = std::clamp ((heldDb - floorDb) / spanDb, 0.0, 1.0);
            const double share = detector.process (wanted, timing);
            const double depthDb = depth.isSettled() ? depth.value() : depth.next();
            gainReductionDb = share * depthDb;
            if (gainReductionDb < settledDb)
            {
                gainReductionDb = 0.0;
                continue;
            }
            const double gain = plugkit::decibelsToGain (-gainReductionDb);
            noteGain (gain);
            for (int ch = 0; ch < wet.numChannels; ++ch)
                wet.channels[ch][i] = static_cast<float> (gain * wet.channels[ch][i]);
        }
    }

    void process (AudioBlock wet, const ConstAudioBlock* key)
    {
        process (wet, key, [] (double) {});
    }

    // The Gain Reduction in dB at the last sample processed: for a meter.
    double lastGainReductionDb() const { return gainReductionDb; }

private:
    int samplesOf (double ms) const { return static_cast<int> (std::lround (std::max (ms, 0.0) * sampleRate / 1000.0)); }

    double sampleRate = 44100.0;
    Detector detector; // smooths the share of Depth, 0 to 1
    LevelHold levelHold;
    plugkit::Smoother depth;
    double targetDepthDb = 0.0;
    double floorDb = DuckerSettings {}.floorDb;
    double spanDb = DuckerSettings {}.fullDb - DuckerSettings {}.floorDb;
    double releaseMs = DuckerSettings {}.releaseMs;
    Timing timing;
    double gainReductionDb = 0.0;
};

} // namespace plugkit::dynamics

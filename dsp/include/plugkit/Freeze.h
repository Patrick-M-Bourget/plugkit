#pragma once

// New in plugkit, lifted from delay1's engine/src/Engine.cpp (delay1 at 923bc0d): Freeze's audio part, the two glides
// delay1's Engine kept beside its loop (its inputShare and freezeShare), as one helper a delay or a reverb reads a
// sample at a time. Settings are its caller's; Freeze is never saved in a Preset, which is the Plugin Shell's rule.
//
// Two shares, each gliding with plugkit's Smoother at the glide time constant and settling exactly on 0 or 1:
// - The input share: how much of the input goes into the loop. 1 normally, 0 while Freeze holds or under Global
//   Bypass (docs/adr/0005-global-bypass-lets-a-tail-ring-out.md: the tail's input fades out, the tail rings on).
// - The hold share: how much of what goes back round the loop is the loop's content as it is, at 100% and lossless,
//   instead of what the loop's own Feedback and stage make of it. 1 while Freeze holds, 0 otherwise; Global Bypass
//   leaves it alone, so a frozen tail stays frozen under it.
//
// A loop reads both once a sample, before it writes:
//
//     const auto share = freeze.next();
//     const double back = share.hold == 0.0 ? feedback * staged
//                       : share.hold == 1.0 ? held
//                                           : (1.0 - share.hold) * feedback * staged + share.hold * held;
//     line.write (ch, static_cast<float> ((share.input == 0.0 ? 0.0 : share.input * input) + back));
//
// Both settle exactly, so a caller's tests for 0 and 1 skip the work on the side not heard. Nothing allocates.

#include "plugkit/Smoother.h"

namespace plugkit
{

class Freeze
{
public:
    // How close a share counts as arrived: a millionth, so a fade settles about 17 time constants in (about 0.12 s).
    static constexpr double arrivalTolerance = 1.0e-6;

    // The two shares for one sample.
    struct Shares
    {
        double input = 1.0; // of the input into the loop
        double hold = 0.0;  // of the loop's content going back as it is
    };

    // Before the first sample, and whenever the sample rate changes: both glides at plugkit's time constant, at their
    // targets at once.
    void prepare (double sampleRate)
    {
        const double timeConstant = glideTimeConstantSeconds * sampleRate;
        inputShare.configure (timeConstant, arrivalTolerance);
        holdShare.configure (timeConstant, arrivalTolerance);
        snap();
    }

    // Freeze on or off: both shares glide to their new targets.
    void setFrozen (bool on)
    {
        frozen = on;
        retarget();
    }

    // Global Bypass on or off: the input share glides to its new target; the hold share stays as Freeze sets it.
    void setBypassed (bool on)
    {
        bypassed = on;
        retarget();
    }

    // Both shares at their targets at once, as at prepare(): for settings restored with a session, or a loop cleared.
    void snap()
    {
        inputShare.reset (inputTarget());
        holdShare.reset (holdTarget());
    }

    // Moves both shares on by a sample and returns them.
    Shares next()
    {
        const double input = inputShare.next();
        return { input, holdShare.next() };
    }

    // Both shares as they stand, without moving them on.
    Shares shares() const { return { inputShare.value(), holdShare.value() }; }

    bool isFrozen() const { return frozen; }
    bool isBypassed() const { return bypassed; }

    // Both shares at rest on their targets.
    bool isSettled() const { return inputShare.isSettled() && holdShare.isSettled(); }

private:
    double inputTarget() const { return frozen || bypassed ? 0.0 : 1.0; }
    double holdTarget() const { return frozen ? 1.0 : 0.0; }

    void retarget()
    {
        inputShare.setTarget (inputTarget());
        holdShare.setTarget (holdTarget());
    }

    bool frozen = false, bypassed = false;
    Smoother inputShare, holdShare;
};

} // namespace plugkit

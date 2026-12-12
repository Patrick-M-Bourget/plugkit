#pragma once

// New in plugkit, for a plugin whose Engine syncs to the host's beat; no eq1 or comp1 piece reads the play head.
//
// Fills plugkit-dsp's Transport from JUCE's play head, so the Engine stays free of JUCE. The Plugin Shell calls
// hostTransport (getPlayHead()) once a block on the audio thread and hands the result to its Engine with its Settings.
// It allocates nothing: a Transport is a plain struct of optionals.

#include <juce_audio_processors/juce_audio_processors.h>

#include <plugkit/Transport.h>

namespace plugkit::ui
{

// Every field the position gives, and none it doesn't. JUCE always gives whether the transport is playing (or
// recording) and whether it loops, so those are always set.
inline Transport hostTransport (const juce::AudioPlayHead::PositionInfo& position)
{
    Transport transport;
    if (const auto bpm = position.getBpm())
        transport.bpm = *bpm;
    if (const auto ppq = position.getPpqPosition())
        transport.ppqPosition = *ppq;
    if (const auto barStart = position.getPpqPositionOfLastBarStart())
        transport.ppqBarStart = *barStart;
    if (const auto signature = position.getTimeSignature())
        transport.timeSignature = TimeSignature { signature->numerator, signature->denominator };
    if (const auto samples = position.getTimeInSamples())
        transport.timeInSamples = static_cast<std::int64_t> (*samples);
    if (const auto loop = position.getLoopPoints())
        transport.loop = LoopRange { loop->ppqStart, loop->ppqEnd };
    transport.playing = position.getIsPlaying() || position.getIsRecording();
    transport.looping = position.getIsLooping();
    return transport;
}

// The play head's position now, or an empty Transport when there is no play head (a standalone app's tests) or it
// gives no position.
inline Transport hostTransport (juce::AudioPlayHead* playHead)
{
    if (playHead == nullptr)
        return {};
    if (const auto position = playHead->getPosition())
        return hostTransport (*position);
    return {};
}

} // namespace plugkit::ui

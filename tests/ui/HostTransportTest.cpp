// What hostTransport reads from JUCE's play head: every field the position gives, none it doesn't, recording counted
// as playing, and an empty Transport (so 120 BPM) with no play head or no position.

#include "plugkit/ui/HostTransport.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using plugkit::Transport;
using plugkit::ui::hostTransport;

namespace
{
// A play head that gives a set position, or none.
struct FixedPlayHead final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> position;
    juce::Optional<PositionInfo> getPosition() const override { return position; }
};
} // namespace

TEST_CASE ("HostTransport: every field the play head gives")
{
    juce::AudioPlayHead::PositionInfo position;
    position.setBpm (174.0);
    position.setPpqPosition (33.25);
    position.setPpqPositionOfLastBarStart (32.0);
    position.setTimeSignature (juce::AudioPlayHead::TimeSignature { 7, 8 });
    position.setTimeInSamples (int64_t { 5000000000 });
    position.setLoopPoints (juce::AudioPlayHead::LoopPoints { 16.0, 48.0 });
    position.setIsPlaying (true);
    position.setIsLooping (true);

    const Transport transport = hostTransport (position);
    CHECK (transport.bpm == 174.0);
    CHECK (transport.ppqPosition == 33.25);
    CHECK (transport.ppqBarStart == 32.0);
    CHECK (transport.timeSignature == plugkit::TimeSignature { 7, 8 });
    CHECK (transport.timeInSamples == std::int64_t { 5000000000 });
    CHECK (transport.loop == plugkit::LoopRange { 16.0, 48.0 });
    CHECK (transport.playing == true);
    CHECK (transport.looping == true);
    CHECK_FALSE (transport.usesFallbackTempo());
    CHECK (transport.tempo() == 174.0);
}

TEST_CASE ("HostTransport: what the play head leaves out stays empty")
{
    juce::AudioPlayHead::PositionInfo position;
    position.setPpqPosition (4.0);

    const Transport transport = hostTransport (position);
    CHECK (transport.ppqPosition == 4.0);
    CHECK_FALSE (transport.bpm.has_value());
    CHECK_FALSE (transport.ppqBarStart.has_value());
    CHECK_FALSE (transport.timeSignature.has_value());
    CHECK_FALSE (transport.timeInSamples.has_value());
    CHECK_FALSE (transport.loop.has_value());
    // JUCE always says whether it plays and loops.
    CHECK (transport.playing == false);
    CHECK (transport.looping == false);
    CHECK (transport.usesFallbackTempo());
    CHECK (transport.tempo() == 120.0);
}

TEST_CASE ("HostTransport: recording counts as playing")
{
    juce::AudioPlayHead::PositionInfo position;
    position.setIsRecording (true);
    CHECK (hostTransport (position).isPlaying());
}

TEST_CASE ("HostTransport: no play head, or no position, gives an empty Transport")
{
    CHECK (hostTransport (static_cast<juce::AudioPlayHead*> (nullptr)) == Transport {});

    FixedPlayHead playHead;
    CHECK (hostTransport (&playHead) == Transport {});
    CHECK (hostTransport (&playHead).tempo() == 120.0);

    juce::AudioPlayHead::PositionInfo position;
    position.setBpm (90.0);
    playHead.position = position;
    CHECK (hostTransport (&playHead).tempo() == 90.0);
}

TEST_CASE ("HostTransport: a Transport is a plain value, copied without allocating")
{
    // The helper builds a Transport from the position's values alone; a Transport holds no pointer or container, so
    // making and copying one on the audio thread allocates nothing.
    STATIC_CHECK (std::is_trivially_copyable_v<Transport>);
    STATIC_CHECK (std::is_trivially_destructible_v<Transport>);
    STATIC_CHECK (std::is_trivially_copyable_v<juce::AudioPlayHead::PositionInfo>);
}

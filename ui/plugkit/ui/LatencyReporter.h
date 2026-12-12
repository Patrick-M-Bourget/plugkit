#pragma once

// New in plugkit, for a plugin whose latency changes with its settings while audio plays; eq1 and comp1 set theirs
// once, at prepareToPlay().
//
// Tells the host a latency that changes while audio plays. The audio thread can't tell the host itself:
// setLatencySamples() calls the host's listeners there and then, and they take locks and post messages. So the audio
// thread posts the latency of the settings it plays, lock-free, and a timer on the message thread hands it to
// setLatencySamples() whenever it differs from what the host has. prepareToPlay() reports its latency at once.
//
// The host learns a new latency a timer tick after the audio thread posts it, so for that tick it may still compensate
// by the old one. The Plugin Shell owns one, made with the processor on the message thread.

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace plugkit::ui
{

class LatencyReporter : private juce::Timer
{
public:
    // How often the message thread looks for a new latency.
    static constexpr int intervalMs = 30;

    explicit LatencyReporter (juce::AudioProcessor& processorToReport) : processor (processorToReport) { startTimer (intervalMs); }
    ~LatencyReporter() override { stopTimer(); }

    // The latency, in samples, of the settings the audio thread now plays. Audio thread; lock-free, allocates nothing.
    void post (int samples) noexcept { posted.store (samples, std::memory_order_relaxed); }

    // Posts samples and tells the host at once: for prepareToPlay(), where JUCE expects the latency set.
    void reportNow (int samples)
    {
        post (samples);
        report();
    }

    // Hands the latency last posted to the host, if it differs from what the host has. Message thread: the timer calls
    // it every intervalMs, and a test calls it as the timer would.
    void report()
    {
        const int samples = posted.load (std::memory_order_relaxed);
        if (samples != processor.getLatencySamples())
            processor.setLatencySamples (samples);
    }

    // The latency last posted.
    int postedSamples() const noexcept { return posted.load (std::memory_order_relaxed); }

private:
    void timerCallback() override { report(); }

    static_assert (std::atomic<int>::is_always_lock_free);

    juce::AudioProcessor& processor;
    std::atomic<int> posted { 0 };
};

} // namespace plugkit::ui

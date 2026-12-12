// LatencyReporter: prepareToPlay()'s latency reaches the host at once, a latency the audio thread posts reaches it
// on the message thread's next report, the reporter's own timer doing the reporting, and an unchanged latency
// doesn't trouble the host again.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/LatencyReporter.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

using plugkit::test::TestProcessor;
using plugkit::ui::LatencyReporter;

namespace
{
// Counts the host's latency notifications.
struct LatencyLog final : juce::AudioProcessorListener
{
    int changes = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
    {
        if (details.latencyChanged)
            ++changes;
    }
};

struct ListenerGuard
{
    juce::AudioProcessor& processor;
    LatencyLog& log;
    ListenerGuard (juce::AudioProcessor& p, LatencyLog& l) : processor (p), log (l) { processor.addListener (&log); }
    ~ListenerGuard() { processor.removeListener (&log); }
    ListenerGuard (const ListenerGuard&) = delete;
    ListenerGuard& operator= (const ListenerGuard&) = delete;
};
} // namespace

TEST_CASE ("LatencyReporter: prepareToPlay's latency reaches the host at once")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    LatencyLog log;
    const ListenerGuard guard (processor, log);
    LatencyReporter reporter (processor);

    reporter.reportNow (480);
    CHECK (processor.getLatencySamples() == 480);
    CHECK (reporter.postedSamples() == 480);
    CHECK (log.changes == 1);
}

TEST_CASE ("LatencyReporter: a latency posted from the audio thread reaches the host on the next report, and only then")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    LatencyLog log;
    const ListenerGuard guard (processor, log);
    LatencyReporter reporter (processor);
    reporter.reportNow (64);

    // The audio thread moves to a setting with more latency, then to one with more still.
    std::thread audio ([&reporter] {
        reporter.post (2048);
        reporter.post (4410);
    });
    audio.join();
    CHECK (processor.getLatencySamples() == 64);

    reporter.report();
    CHECK (processor.getLatencySamples() == 4410);
    CHECK (log.changes == 2);

    // Back down to none.
    reporter.post (0);
    reporter.report();
    CHECK (processor.getLatencySamples() == 0);
    CHECK (log.changes == 3);
}

TEST_CASE ("LatencyReporter: an unchanged latency doesn't tell the host again")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    LatencyLog log;
    const ListenerGuard guard (processor, log);
    LatencyReporter reporter (processor);
    reporter.reportNow (128);

    for (int block = 0; block < 10; ++block)
    {
        reporter.post (128);
        reporter.report();
    }
    CHECK (processor.getLatencySamples() == 128);
    CHECK (log.changes == 1);
}

// The reporter's own timer, not the test, hands a posted latency to the host: the test posts and waits, and never
// calls report() itself.
TEST_CASE ("LatencyReporter: its own timer hands a posted latency to the host, again and again")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    LatencyLog log;
    const ListenerGuard guard (processor, log);
    LatencyReporter reporter (processor);
    reporter.reportNow (64);

    // The audio thread posts, and the timer does the rest: not the test.
    reporter.post (512);
    CHECK (harness::settleUntil ([&] { return processor.getLatencySamples() == 512; }));
    CHECK (log.changes == 2);

    // The timer keeps firing, not only once.
    reporter.post (1024);
    CHECK (harness::settleUntil ([&] { return processor.getLatencySamples() == 1024; }));
    CHECK (log.changes == 3);
}

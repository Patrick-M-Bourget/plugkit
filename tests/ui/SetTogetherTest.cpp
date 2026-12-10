// What setTogether does on its own: every gesture begins before the first value changes and ends after the last,
// so the host sees one begin and one end per parameter, with one value message per parameter, in the order the
// values are given.

#include "TestProcessor.h"
#include "plugkit/ui/SetTogether.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;

namespace
{

// What a host sees, one entry per event: a gesture's begin or end, or a value message, each with the parameter's
// index; the value entry carries the normalised value the host was told.
struct LogEntry
{
    enum class Kind { begin, value, end };
    Kind kind { Kind::begin };
    int index { 0 };
    float value { 0.0f };
};

bool operator== (const LogEntry& a, const LogEntry& b)
{
    return a.kind == b.kind && a.index == b.index && a.value == b.value;
}

bool operator!= (const LogEntry& a, const LogEntry& b) { return !(a == b); }

// One event per call to a gesture or a host notification, appended as it arrives.
struct Log final : juce::AudioProcessorListener
{
    std::vector<LogEntry> entries;

    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float newValue) override
    {
        entries.push_back ({ LogEntry::Kind::value, index, newValue });
    }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override
    {
        entries.push_back ({ LogEntry::Kind::begin, index, 0.0f });
    }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override
    {
        entries.push_back ({ LogEntry::Kind::end, index, 0.0f });
    }
};

// Removes the listener when the scope closes, so a failed CHECK can't leak it.
struct ListenerGuard
{
    juce::AudioProcessor& processor;
    Log& log;

    ListenerGuard (juce::AudioProcessor& p, Log& l) : processor (p), log (l) { processor.addListener (&log); }
    ~ListenerGuard() { processor.removeListener (&log); }

    ListenerGuard (const ListenerGuard&) = delete;
    ListenerGuard& operator= (const ListenerGuard&) = delete;
};

LogEntry begin (int index) { return { LogEntry::Kind::begin, index, 0.0f }; }
LogEntry end (int index) { return { LogEntry::Kind::end, index, 0.0f }; }
LogEntry value (int index, float v) { return { LogEntry::Kind::value, index, v }; }

} // namespace

TEST_CASE ("setTogether: gestures begin before the first value changes and end after the last, in order")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    auto& gain = *processor.parameterState().getParameter (TestProcessor::gainId);
    auto& frequency = *processor.parameterState().getParameter (TestProcessor::frequencyId);
    auto& shape = *processor.parameterState().getParameter (TestProcessor::shapeId);

    const float gainValue = gain.convertTo0to1 (6.0f);
    const float frequencyValue = frequency.convertTo0to1 (5000.0f);
    const float shapeValue = shape.convertTo0to1 (5.0f);

    Log log;
    ListenerGuard guard (processor, log);

    plugkit::ui::setTogether ({ { &gain, gainValue }, { &frequency, frequencyValue }, { &shape, shapeValue } });

    const int gainIndex = gain.getParameterIndex();
    const int frequencyIndex = frequency.getParameterIndex();
    const int shapeIndex = shape.getParameterIndex();
    CHECK (log.entries == std::vector<LogEntry> {
        begin (gainIndex), begin (frequencyIndex), begin (shapeIndex),
        value (gainIndex, gainValue), value (frequencyIndex, frequencyValue), value (shapeIndex, shapeValue),
        end (gainIndex), end (frequencyIndex), end (shapeIndex),
    });
}

TEST_CASE ("setTogether: each parameter gets its value, and the host is told exactly those values")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    auto& gain = *processor.parameterState().getParameter (TestProcessor::gainId);
    auto& frequency = *processor.parameterState().getParameter (TestProcessor::frequencyId);
    auto& shape = *processor.parameterState().getParameter (TestProcessor::shapeId);

    const float gainValue = gain.convertTo0to1 (6.0f);
    const float frequencyValue = frequency.convertTo0to1 (5000.0f);
    const float shapeValue = shape.convertTo0to1 (5.0f);

    Log log;
    ListenerGuard guard (processor, log);

    plugkit::ui::setTogether ({ { &gain, gainValue }, { &frequency, frequencyValue }, { &shape, shapeValue } });

    CHECK_THAT (gain.getValue(), WithinAbs (gainValue, 1.0e-6f));
    CHECK_THAT (frequency.getValue(), WithinAbs (frequencyValue, 1.0e-6f));
    CHECK_THAT (shape.getValue(), WithinAbs (shapeValue, 1.0e-6f));

    std::vector<LogEntry> values;
    for (const auto& entry : log.entries)
        if (entry.kind == LogEntry::Kind::value)
            values.push_back (entry);
    REQUIRE (values.size() == 3);
    CHECK (values[0].index == gain.getParameterIndex());
    CHECK (values[0].value == gainValue);
    CHECK (values[1].index == frequency.getParameterIndex());
    CHECK (values[1].value == frequencyValue);
    CHECK (values[2].index == shape.getParameterIndex());
    CHECK (values[2].value == shapeValue);
}

TEST_CASE ("setTogether: one parameter is begun, set and ended")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    auto& gain = *processor.parameterState().getParameter (TestProcessor::gainId);

    const float gainValue = gain.convertTo0to1 (6.0f);

    Log log;
    ListenerGuard guard (processor, log);

    plugkit::ui::setTogether ({ { &gain, gainValue } });

    const int gainIndex = gain.getParameterIndex();
    CHECK (log.entries == std::vector<LogEntry> {
        begin (gainIndex), value (gainIndex, gainValue), end (gainIndex),
    });
}

TEST_CASE ("setTogether: an empty vector does nothing at all")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    auto& gain = *processor.parameterState().getParameter (TestProcessor::gainId);
    auto& frequency = *processor.parameterState().getParameter (TestProcessor::frequencyId);
    auto& shape = *processor.parameterState().getParameter (TestProcessor::shapeId);

    const float gainBefore = gain.getValue();
    const float frequencyBefore = frequency.getValue();
    const float shapeBefore = shape.getValue();

    Log log;
    ListenerGuard guard (processor, log);

    plugkit::ui::setTogether ({});

    CHECK (log.entries.empty());
    CHECK (gain.getValue() == gainBefore);
    CHECK (frequency.getValue() == frequencyBefore);
    CHECK (shape.getValue() == shapeBefore);
}

TEST_CASE ("setTogether: a same-value edit is still begun, set and ended")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TestProcessor processor;
    auto& gain = *processor.parameterState().getParameter (TestProcessor::gainId);

    const float gainValue = gain.convertTo0to1 (0.0f); // the current value, 0 dB

    Log log;
    ListenerGuard guard (processor, log);

    plugkit::ui::setTogether ({ { &gain, gainValue } });

    const int gainIndex = gain.getParameterIndex();
    CHECK (log.entries == std::vector<LogEntry> {
        begin (gainIndex), value (gainIndex, gainValue), end (gainIndex),
    });
}

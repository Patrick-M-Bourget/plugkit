// staple::LinkedDrag against plugkit's test editor (TestProcessor.h): Gain leads, Threshold follows (limiter1's Gain
// and Ceiling).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/controls/LinkedDrag.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;

namespace
{
struct Linked
{
    explicit Linked (harness::OpenEditor<TestProcessor>& h)
        : host (h), gain (h.parameter (TestProcessor::gainId)), threshold (h.parameter (TestProcessor::thresholdId)),
          leadAttachment (gain, lead), followAttachment (threshold, follow), linked (lead, follow, threshold)
    {
    }

    // A drag on lead from its value to to, with Alt held or not: the press, lead moving inside its gesture, the release.
    void drag (double to, bool alt)
    {
        const auto mods = alt ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier)
                              : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        gain.beginChangeGesture();
        linked.mouseDown (harness::mouseEvent (lead, {}, mods));
        lead.setValue (to, juce::sendNotificationSync);
        gain.endChangeGesture();
        linked.mouseUp (harness::mouseEvent (lead, {}));
        host.settle();
    }

    harness::OpenEditor<TestProcessor>& host;
    juce::RangedAudioParameter& gain;
    juce::RangedAudioParameter& threshold;
    juce::Slider lead, follow;
    juce::SliderParameterAttachment leadAttachment, followAttachment;
    staple::LinkedDrag linked;
};
} // namespace

TEST_CASE ("An Alt-drag on the lead moves the follower the opposite way; a plain drag moves the lead alone")
{
    harness::OpenEditor<TestProcessor> host;
    Linked l (host);
    l.follow.setValue (-20.0, juce::sendNotificationSync);
    l.drag (6.0, true);
    CHECK_THAT (l.lead.getValue(), WithinAbs (6.0, 1.0e-4));
    CHECK_THAT (l.follow.getValue(), WithinAbs (-26.0, 1.0e-4));
    CHECK_THAT (l.threshold.convertFrom0to1 (l.threshold.getValue()), WithinAbs (-26.0, 1.0e-3));
    CHECK_FALSE (l.linked.isLinking());
    l.drag (10.0, false);
    CHECK_THAT (l.follow.getValue(), WithinAbs (-26.0, 1.0e-4));
}

TEST_CASE ("A linked drag stops the lead where the follower meets its end")
{
    harness::OpenEditor<TestProcessor> host;
    Linked l (host);
    l.follow.setValue (-5.0, juce::sendNotificationSync);
    // Gain down by 10 would push Threshold to +5, past its 0 dB end: Threshold stops at 0, Gain at -5.
    l.drag (-10.0, true);
    CHECK_THAT (l.follow.getValue(), WithinAbs (0.0, 1.0e-4));
    CHECK_THAT (l.lead.getValue(), WithinAbs (-5.0, 1.0e-4));
}

TEST_CASE ("A linked drag is one undo step")
{
    harness::OpenEditor<TestProcessor> host;
    Linked l (host);
    l.follow.setValue (-20.0, juce::sendNotificationSync);
    host.settle();
    const int before = host.processor.editHistory().undoSteps();
    l.drag (4.0, true);
    CHECK (host.processor.editHistory().undoSteps() == before + 1);
}

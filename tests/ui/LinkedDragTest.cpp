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
    explicit Linked (harness::OpenEditor<TestProcessor>& h, double ratio = 1.0)
        : host (h), gain (h.parameter (TestProcessor::gainId)), threshold (h.parameter (TestProcessor::thresholdId)),
          leadAttachment (gain, lead), followAttachment (threshold, follow), linked (lead, follow, threshold, ratio)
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

TEST_CASE ("A linked drag follows its ratio, stops at the follower's lower end, and ignores a right-button press")
{
    harness::OpenEditor<TestProcessor> host;

    SECTION ("ratio 2")
    {
        Linked l (host, 2.0);
        CHECK_THAT (l.linked.getRatio(), WithinAbs (2.0, 1.0e-4));
        l.follow.setValue (-20.0, juce::sendNotificationSync);
        l.drag (3.0, true);
        CHECK_THAT (l.follow.getValue(), WithinAbs (-26.0, 1.0e-4));
        CHECK_THAT (l.lead.getValue(), WithinAbs (3.0, 1.0e-4));
    }

    SECTION ("ratio 0.5")
    {
        Linked l (host, 0.5);
        l.follow.setValue (-20.0, juce::sendNotificationSync);
        l.drag (-10.0, true);
        CHECK_THAT (l.follow.getValue(), WithinAbs (-15.0, 1.0e-4));
        CHECK_THAT (l.lead.getValue(), WithinAbs (-10.0, 1.0e-4));
    }

    SECTION ("ratio 2 stopped")
    {
        Linked l (host, 2.0);
        l.follow.setValue (-4.0, juce::sendNotificationSync);
        l.drag (-5.0, true);
        CHECK_THAT (l.follow.getValue(), WithinAbs (0.0, 1.0e-4));
        CHECK_THAT (l.lead.getValue(), WithinAbs (-2.0, 1.0e-4));
    }

    SECTION ("lower end, ratio 1")
    {
        Linked l (host);
        l.follow.setValue (-75.0, juce::sendNotificationSync);
        l.drag (10.0, true);
        CHECK_THAT (l.follow.getValue(), WithinAbs (-80.0, 1.0e-4));
        CHECK_THAT (l.lead.getValue(), WithinAbs (5.0, 1.0e-4));
    }

    SECTION ("right button")
    {
        Linked l (host);
        l.follow.setValue (-20.0, juce::sendNotificationSync);
        l.linked.mouseDown (harness::mouseEvent (l.lead, {}, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::altModifier)));
        CHECK (! l.linked.isLinking());
        l.lead.setValue (5.0, juce::sendNotificationSync);
        CHECK_THAT (l.follow.getValue(), WithinAbs (-20.0, 1.0e-4));
    }
}

TEST_CASE ("A linked drag's gesture begins at an Alt press and ends at the release, a new press, or the link going")
{
    harness::OpenEditor<TestProcessor> host;

    SECTION ("the gesture's life")
    {
        Linked l (host);
        int gestureStarts = 0, gestureEnds = 0;

        struct GestureCounter final : juce::AudioProcessorParameter::Listener
        {
            juce::RangedAudioParameter& parameter;
            int& starts, & ends;
            GestureCounter (juce::RangedAudioParameter& p, int& s, int& e) : parameter (p), starts (s), ends (e) { parameter.addListener (this); }
            ~GestureCounter() override { parameter.removeListener (this); }
            void parameterValueChanged (int, float) override {}
            void parameterGestureChanged (int, bool gestureIsStarting) override
            {
                if (gestureIsStarting) ++starts; else ++ends;
            }
        };
        GestureCounter counter (l.threshold, gestureStarts, gestureEnds);

        const auto alt = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
        const auto plain = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);

        // An Alt press starts the gesture.
        l.linked.mouseDown (harness::mouseEvent (l.lead, {}, alt));
        CHECK (l.linked.isLinking());
        CHECK (gestureStarts == 1);
        CHECK (gestureEnds == 0);

        // A second Alt press, with no release between, ends the gesture and starts a fresh one.
        l.linked.mouseDown (harness::mouseEvent (l.lead, {}, alt));
        CHECK (gestureStarts == 2);
        CHECK (gestureEnds == 1);
        CHECK (l.linked.isLinking());

        // The release ends it.
        l.linked.mouseUp (harness::mouseEvent (l.lead, {}));
        CHECK (gestureEnds == 2);
        CHECK (! l.linked.isLinking());

        // A second release does nothing.
        l.linked.mouseUp (harness::mouseEvent (l.lead, {}));
        CHECK (gestureEnds == 2);

        // A plain left press, after the Alt press above, ends the gesture and starts no new one.
        l.linked.mouseDown (harness::mouseEvent (l.lead, {}, alt));
        l.linked.mouseDown (harness::mouseEvent (l.lead, {}, plain));
        CHECK (! l.linked.isLinking());
        CHECK (gestureStarts == 3);
        CHECK (gestureEnds == 3);

        // A second link on the same lead: an Alt press starts it, and the link going ends it.
        std::optional<staple::LinkedDrag> second (std::in_place, l.lead, l.follow, l.threshold);
        second->mouseDown (harness::mouseEvent (l.lead, {}, alt));
        CHECK (second->isLinking());
        CHECK (gestureStarts == 4);
        second.reset();
        CHECK (gestureEnds == 4);
    }
}

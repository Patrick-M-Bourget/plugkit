#pragma once

#include "Gallery.h"
#include "noise1/plugin/Body.h"
#include "noise1/plugin/PluginEditor.h"

namespace gallery
{
// Only compiled with the sibling checkout. The two standalone studies attach
// directly to the same APVTS and Session as the editor, including Undo and A/B.
struct NoisePreview
{
    explicit NoisePreview (noise1::PluginProcessor& p) : owner (p) {}

    void mount (PageContext& page, const std::function<void()>& reflow)
    {
        auto& panel = page.add ("noise1   /   Hum, Denoise and Expand", "noise1/plugin/Body.h   Controls",
                                "Use the Frequency ring for Q and the Threshold ring for hysteresis. Choose Gated to try Detection. Open Timing to shape Expand.", 1080, noise1::Controls::stripHeight);
        controls = &panel.make<noise1::Controls> (owner);
        controls->relayout = reflow;
        fit (panel, *controls, 1080, [c = controls] {
            return noise1::Controls::stripHeight + (c->drawerOpen() ? noise1::Controls::cardSpace : 0);
        });
        auto& strip = page.add ("noise1   /   Quality, algorithm and levels", "noise1/plugin/PluginEditor.h   Footer",
                                "Live has no delay. Choose Monitor or Studio to learn a profile, then compare Wiener and Subtraction under Algorithm.", 960, 40);
        auto& footer = strip.make<noise1::Footer> (owner);
        footer.uiScaleMenu().onPicked = [&p = owner] (int) {
            if (auto* editor = dynamic_cast<noise1::PluginEditor*> (p.getActiveEditor()))
                editor->applyUiScale();
        };
        fit (strip, footer, 960, [] { return 40; });
    }

    // Fit the production geometry, including the open drawer, at narrow widths.
    static void fit (Specimen& card, juce::Component& child, int width, std::function<int()> height)
    {
        auto& frame = card.make<juce::Component>();
        card.place (frame, card.stageBounds());
        frame.addAndMakeVisible (child);
        card.setHoverTarget (child);
        card.onFit = [&card, &frame, &child, width, height] (int available) {
            child.setSize (width, height());
            card.fitWindow (available, child, frame, width, child.getHeight());
        };
    }

    void update (double rate, int block)
    {
        const auto state = owner.display();
        controls->update (state);
        learning = state.capture.state == noise1::PluginProcessor::Learner::State::capturing;
        // Model a host stopping and restarting after an edit settles. These
        // settings cannot be applied in processBlock. Keep Learn uninterrupted.
        const auto bank = owner.heldSettings().hum;
        const auto quality = owner.requestedQuality();
        if (learning || (! state.pending && ! owner.qualityPending()) || bank != lastBank || quality != lastQuality)
            settled = 0;
        else if (++settled >= 10)
        {
            owner.releaseResources();
            owner.prepareToPlay (rate, block);
            settled = 0;
        }
        lastBank = bank;
        lastQuality = quality;
    }

    // Constant mains hum plus uncorrelated hiss. Drop the foreground during
    // the actual three-second measurement, including the first requested block.
    void fill (juce::AudioBuffer<float>& buffer, juce::int64 start, double rate)
    {
        constexpr auto tau = juce::MathConstants<double>::twoPi;
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const double t = static_cast<double> (start + i) / rate;
            const double phase = tau * 60 * t;
            const double hum = 0.02 * std::sin (phase) + 0.008 * std::sin (2 * phase) + 0.004 * std::sin (3 * phase);
            const double beat = std::fmod (t, 0.6);
            const double envelope = learning ? 0.0 : std::min (1.0, beat * 100) * std::exp (-beat * 7);
            const double phrase = envelope * (0.32 * std::sin (tau * 220 * t) + 0.13 * std::sin (tau * 880 * t));
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.setSample (ch, i, static_cast<float> (phrase + hum + 0.018 * (hiss.nextDouble() - 0.5)));
        }
    }

    noise1::PluginProcessor& owner;
    noise1::Controls* controls = nullptr;
    noise1::Hum lastBank;
    noise1::Quality lastQuality = noise1::Quality::live;
    juce::Random hiss { 20261217 };
    bool learning = false;
    int settled = 0;
};
} // namespace gallery

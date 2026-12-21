#pragma once

#include "FooterSelector.h"
#include <array>
#include <functional>

namespace plugkit::ui
{
// Stereo programme level. Feed the rectified, smoothed linear output of VuDetector.
// Calibration is a display preference and never scales the signal.
class VuMeter final : public juce::Component
{
public:
    VuMeter();
    void setLevels (std::array<float, 2> levels, bool mono = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    FooterSelector& calibration() { return reference; }
    // Session restores do not fire the user edit callback.
    void setReferenceIndex (int index);
    int referenceIndexValue() const { return static_cast<int> (referenceIndex); }
    std::function<void (int)> onReferenceChanged;
    float referenceDb() const { return references[referenceIndex]; }
    float readingDb (size_t channel) const;

private:
    void updateDescription();
    void paintDial (juce::Graphics&, juce::Rectangle<float>, size_t channel) const;
    static constexpr std::array<float, 5> references { -20, -18, -14, -10, -8 };
    size_t referenceIndex = 2;
    std::array<float, 2> envelope {};
    bool mono = false;
    FooterSelector reference;
};
} // namespace plugkit::ui

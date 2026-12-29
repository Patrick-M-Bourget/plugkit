#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, in gate1's look, with delay1's switch on plain choices.

#include "../Tokens.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <vector>

namespace staple
{

// A switch between a few choices, all in view at once, one click to pick: view names sit on the display with an underline,
// while processing choices share a quiet recessed track. Each segment is a button titled with its choice, so a screen reader reads "Duck, selected". On a
// choice parameter, a pick moves it as one gesture, one undo step, and the switch follows the host; on plain choices
// (editor state, such as delay1's Trail and Field), a pick calls picked and the owner sets what it shows with setChosen.
class SegmentedSwitch final : public juce::Component
{
public:
    explicit SegmentedSwitch (juce::RangedAudioParameter& parameter);
    SegmentedSwitch (const juce::String& name, const juce::StringArray& choices, std::function<void (int)> picked);
    ~SegmentedSwitch() override;

    // Callback choices navigate by default. Parameter choices select a processing setting.
    // Override for editor state stored as a parameter, or settings that only affect the editor.
    void setNavigation (bool enabled);

    void setRefined (bool enabled)
    {
        refined = enabled;
        repaint();
    }

    int chosen() const { return choice; }
    void setChosen (int index);
    // The segment for a choice, by index.
    juce::Button& segment (int index);
    int idealWidth() const;

    void resized() override;
    void paint (juce::Graphics& g) override;

    static constexpr int height = tokens::controls::switchHeight;

private:
    class Segment;
    void addSegments (const juce::String& name, const juce::StringArray& choices);
    void pick (int index);

    std::vector<std::unique_ptr<Segment>> segments;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::function<void (int)> picked;
    int choice = 0;
    bool refined = false, navigation = true;
};

} // namespace staple

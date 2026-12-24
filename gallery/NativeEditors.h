#pragma once

#include "Gallery.h"
#include <map>
#include <optional>
#include "plugkit/ui/Session.h"

namespace staple { class HeroControl; class SlideOutPanel; }

namespace gallery
{
juce::Component& liveCompPanel (juce::Component&, Specimen&);

// Generated factories isolate each product's JUCE definitions. Freeze and Key
// Listen are momentary states on the processor, outside the saved parameter tree.
struct Momentary
{
    std::function<bool()> read;
    std::function<void (bool)> write;
};
using Processor = std::unique_ptr<juce::AudioProcessor>;
// One processor per visited product, owned by the Gallery window. Only the
// displayed page owns an editor, a playhead and connections to the studies.
struct LiveSessions
{
    struct Instance
    {
        Processor processor;
        juce::File scratch;
        double tempo = 120;
        GalleryProcessor::Send send = GalleryProcessor::Send::offbeat;
        ~Instance()
        {
            processor.reset();
            if (scratch != juce::File()) scratch.deleteRecursively();
        }
    };
    std::function<std::optional<PaletteChoices> (const juce::String&)> paletteFor;
    bool monoInput = false;
    std::map<juce::String, Instance> products;
};

struct StudyBindings
{
    // Forward only real user gestures. Value refreshes and simulated signals
    // are not edits and must leave the production Undo/Redo stacks alone.
    void forwardGesture (juce::RangedAudioParameter& example, juce::RangedAudioParameter& product,
                         std::function<void (bool)> boundary = {});
    std::vector<std::unique_ptr<juce::AudioProcessorParameter::Listener>> gestures;
    bool updating = false;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> attachments;
    std::function<void()> refresh;
};
struct Product
{
    const char* name;
    Processor (*create) (const juce::File&);
    plugkit::ui::Session& (*session) (juce::AudioProcessor&);
    Momentary (*momentary) (juce::AudioProcessor&);
    void (*connect) (juce::AudioProcessor&, GalleryProcessor&, StudyBindings&) = nullptr;
};
template <class T>
plugkit::ui::Session& productSession (juce::AudioProcessor& processor)
{
    return static_cast<T&> (processor).session();
}
const Product* findProduct (const juce::String&);
bool verifyNativeEditors (GalleryProcessor&, const juce::File& folder);
// One set of bindings drives both study construction and live updates. Keep
// the source processor alive until every attachment and formatter is gone.
struct LiveStudies
{
    struct Binding
    {
        juce::RangedAudioParameter& product;
        bool inverted;
    };
    LiveStudies (const Product&, LiveSessions*);
    const Product& factory;
    LiveSessions::Instance standalone;
    LiveSessions::Instance& instance;
    std::map<juce::String, Binding> bindings;
    bool complete = true;
    std::function<void (int)> routeSidechain;
    std::unique_ptr<GalleryProcessor> studies;
};
std::unique_ptr<LiveStudies> makeLiveStudies (const juce::String&, LiveSessions*);
void addNativeFooters (PageContext&, LiveSessions*, std::function<void()> reflow);
void addNativeEditor (PageContext&, LiveStudies&, std::function<void()> reflow);
}

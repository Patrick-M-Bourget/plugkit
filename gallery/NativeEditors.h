#pragma once

#include "Gallery.h"
#include <map>
#include "plugkit/ui/Session.h"

namespace gallery
{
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
        ~Instance()
        {
            processor.reset();
            if (scratch != juce::File()) scratch.deleteRecursively();
        }
    };
    std::map<juce::String, Instance> products;
};

struct StudyBindings
{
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
void addNativeEditor (PageContext&, const juce::String& product, LiveSessions*, std::function<void()> reflow);
}

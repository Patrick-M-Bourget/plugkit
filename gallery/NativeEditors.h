#pragma once

#include "Gallery.h"

namespace gallery
{
// Only linked when the two product checkouts are available.
std::unique_ptr<juce::AudioProcessor> make_comp1 (juce::File);
std::unique_ptr<juce::AudioProcessor> make_delay1 (juce::File);
bool delayFrozen (juce::AudioProcessor&);
void setDelayFrozen (juce::AudioProcessor&, bool);
bool verifyNativeEditors (GalleryProcessor&, const juce::File& folder);
void addNativeEditor (PageContext&, const juce::String& product);
}

// Copied from eq1's plugin/ShapeIcon.cpp (eq1 at d715e43); listed in eq1#231.

#include "plugkit/ui/eq/ShapeIcon.h"
#include "plugkit/ui/staple/controls/Knob.h"

namespace plugkit::ui::eq
{

void setBandGlyph (staple::Knob& knob, BandGlyph glyph)
{
    const bool frequency = glyph == BandGlyph::frequency;
    knob.paintFaceContent = [&knob, frequency] (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour ink) {
        const float position = static_cast<float> (knob.valueToProportionOfLength (knob.getValue()));
        const auto centre = area.getCentre();
        const float x = centre.x + (frequency ? (position - 0.5f) * 11.0f : 0.0f);
        const float y = centre.y + (frequency ? 1.0f : 5.0f);
        auto curve = [&] (float width, float alpha) {
            juce::Path path;
            path.startNewSubPath (centre.x - 12, y);
            path.lineTo (x - width, y);
            path.cubicTo (x - width * 0.4f, y, x - width * 0.5f, y - 10, x, y - 10);
            path.cubicTo (x + width * 0.5f, y - 10, x + width * 0.4f, y, x + width, y);
            path.lineTo (centre.x + 12, y);
            g.setColour (ink.withMultipliedAlpha (alpha));
            g.strokePath (path, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        if (frequency)
        {
            curve (6.0f, 1.0f);
            for (float direction : { -1.0f, 1.0f })
                g.drawArrow ({ centre.x, y + 6, centre.x + direction * 10, y + 6 }, 1.2f, 5, 3);
        }
        else
        {
            curve (12, 0.32f);
            curve (10.5f - 8 * position, 1.0f);
        }
    };
}

staple::Icon shapeIcon (Shape shape)
{
    using staple::Icon;
    switch (shape)
    {
        case Shape::Bell: return Icon::bell;
        case Shape::LowShelf: return Icon::lowShelf;
        case Shape::LowCut: return Icon::lowCut;
        case Shape::HighShelf: return Icon::highShelf;
        case Shape::HighCut: return Icon::highCut;
        case Shape::Notch: return Icon::notch;
        case Shape::BandPass: return Icon::bandPass;
        case Shape::TiltShelf: return Icon::tiltShelf;
        case Shape::FlatTilt: return Icon::flatTilt;
        case Shape::AllPass: return Icon::allPass;
    }
    return Icon::bell;
}

} // namespace plugkit::ui::eq

// The live Gallery and the component tests share this page order and routing.
#include "PageBuilders.h"

namespace gallery
{
const std::vector<PageInfo>& pages()
{
    using namespace catalogue;
    static const std::vector<PageInfo> all {
        { "eq1", "eq1", "Band editing, dynamics, detection and analyzer settings.", eqPage, true },
        { "reverb1", "reverb1", "Tail, Room, Field and Frequency views linked to the reverb controls.", reverbPage, true },
        { "limiter1", "limiter1", "Level, VU and Loudness in Full and Compact, plus linked controls.", limiterPage, true },
        { "gate1", "gate1", "Gate and Duck with live reduction, threshold, hysteresis and timing.", gatePage, true },
        { "comp1", "comp1", "Compression, detector EQ, timing and transfer curve.", compPage, true },
        { "delay1", "delay1", "Ping-pong echoes, stereo field, loop response and tap controls.", delayPage, true },
#if defined (PLUGKIT_GALLERY_NOISE1)
        { "noise1", "noise1", "Learn a noise profile, reduce hum and hiss, then inspect the removed signal.", [] (PageContext&) {}, true },
#endif
        { "Plugin footer", "footer", "Compare production footers. The separate studies below use a simulated limiter.", footerPage },
        { "Switches and tabs", "switches", "Section tabs, the view selector, switches, pills, chips and section icons.", switchesPage },
        { "Tooltips", "tooltips", "Compare editable hover values with the explanation in the help strip.", tooltipsPage },
        { "Meters", "meters", "Stereo VU, peak, RMS and gain reduction. Find the In and Out trays under Plugin footer.", metersPage },
        { "Knobs and rings", "knobs", "From a single Knob to a Wheel with a value, satellite, dots and corner actions.", [](PageContext& page) { knobsPage (page); wheelExamples (page); } },
        { "Tokens", "tokens", "Staple's colours, type, radii and spacing (staple/Tokens.h, staple/Fonts.h).", tokensPage },
        { "Icons", "icons", "Every staple::Icon, and the IconButton toggle they sit on.", iconsPage },
        { "Noise spectrum", "noise", "Input, profile, harmonics and confidence.", noisePage },
    };
    return all;
}

} // namespace gallery

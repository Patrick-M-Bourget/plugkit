#include "PluginProcessor.h"
#include "plugkit/ui/EditorTick.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string_view>
#include <iostream>
#include <numeric>
#include <vector>
#include <sys/resource.h>

namespace
{
double cpuMs()
{
    timespec now {};
    clock_gettime (CLOCK_THREAD_CPUTIME_ID, &now);
    return 1000. * double (now.tv_sec) + 1.e-6 * double (now.tv_nsec);
}

void emit (const char* label, std::vector<double> times)
{
    std::sort (times.begin(), times.end());
    std::cout << label << " " << std::accumulate (times.begin(), times.end(), 0.) / double (times.size())
              << " " << times[(times.size() - 1) * 95 / 100] << "\n";
}
}

int main (int argc, char** argv)
{
    const bool idleOnly = argc == 3 && std::string_view (argv[2]) == "--idle-only";
    const bool snapshot = argc == 3 && std::string_view (argv[2]) == "--snapshot";
    if (argc != 2 && ! idleOnly && ! snapshot) return 1;
    juce::ScopedJuceInitialiser_GUI gui;
    juce::ScopedNoDenormals flush;
    juce::File folder (argv[1]);
    PRODUCT::PluginProcessor p (folder.getChildFile ("settings"), folder.getChildFile ("presets"));
    constexpr int block = 128;
    p.setRateAndBufferSizeDetails (48000., block);
    p.prepareToPlay (48000., block);
    if (p.getMainBusNumInputChannels() != 2 || p.getMainBusNumOutputChannels() != 2) return 2;
    juce::AudioBuffer<float> audio (std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), block);
    juce::MidiBuffer midi;
    juce::Random random (470);
    auto play = [&] (bool bypass) {
        audio.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* data = audio.getWritePointer (ch);
            for (int n = 0; n < block; ++n) data[n] = (random.nextFloat() - 0.5f) * 0.55f;
        }
        const auto t = cpuMs();
        if (bypass) p.processBlockBypassed (audio, midi);
        else p.processBlock (audio, midi);
        return cpuMs() - t;
    };
    if (! idleOnly)
    {
        for (bool bypass : {false, true})
        {
            for (int i = 0; i < 750; ++i) play (bypass);
            std::vector<double> times;
            for (int i = 0; i < 150; ++i)
            {
                double duration = 0.;
                for (int j = 0; j < 25; ++j) duration += play (bypass);
                times.push_back (duration * 100. / (25. * block / 48.));
            }
            emit (bypass ? "bypass_pct" : "active_pct", times);
        }
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setTopLeftPosition (-16000, -16000);
    ed->addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses
                      | juce::ComponentPeer::windowIgnoresMouseClicks);
    ed->setVisible (true);
    if (! ed->isShowing()) return 4;
    auto& tick = dynamic_cast<plugkit::ui::EditorTick::Host&> (*ed).editorTick();
    std::cout << "size " << ed->getWidth() << " " << ed->getHeight() << "\n";
    juce::Image image;
    if (! idleOnly)
        image = juce::Image (juce::Image::ARGB, 2 * ed->getWidth(), 2 * ed->getHeight(), true, juce::NativeImageType());
    std::vector<double> paints;
    for (int frame = 0; frame < (idleOnly ? 60 : 150); ++frame)
    {
        for (int j = 0; j < (frame % 4 == 0 ? 7 : 6); ++j) play (false);
        auto before = tick.count();
        for (int t = 0; t < 250 && tick.count() == before; ++t)
        {
            juce::Timer::callPendingTimersSynchronously();
            if (tick.count() == before) juce::Thread::sleep (1);
        }
        if (tick.count() == before) return 3;
        if (idleOnly) continue;
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        const auto start = cpuMs();
        ed->paintEntireComponent (g, false);
        if (frame >= 30) paints.push_back (cpuMs() - start);
    }
    if (! idleOnly) emit ("paint_ms", paints);
    std::cout << "signal_tick_hz " << tick.rateHz() << "\n";
    if (snapshot)
    {
        rusage usage {};
        if (getrusage (RUSAGE_SELF, &usage) != 0) return 5;
        // macOS reports peak resident bytes for the entire probe, including the editor.
        std::cout << "peak_bytes " << usage.ru_maxrss << "\n";
    }
    else
    {
        const auto stoppedAt = juce::Time::getMillisecondCounterHiRes();
        for (int seconds : { 4, 12 })
        {
            while (juce::Time::getMillisecondCounterHiRes() < stoppedAt + seconds * 1000.)
            {
                juce::Timer::callPendingTimersSynchronously();
                juce::Thread::sleep (5);
            }
            std::cout << "stopped_" << seconds << "s_hz " << tick.rateHz() << "\n";
        }
    }
    ed.reset();
    p.releaseResources();
}

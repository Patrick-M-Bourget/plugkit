// Offline two-instance check for the seven production VST3s. See docs/SUITE-UX-VERIFICATION.md.
// Supply one VST3 bundle and the bass-stereo.wav from scripts/review-audio.py.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>
#include <iostream>
#include <cmath>
#include <stdexcept>
using namespace juce;
namespace
{
constexpr int rate = 48000;
constexpr int endSample = rate * 10;

auto& parameter (AudioProcessor& processor, const String& name)
{
    for (auto* p : processor.getParameters())
        if (p->getName (100) == name)
            return *p;
    throw std::runtime_error ("Missing parameter " + name.toStdString());
}
void set (AudioProcessor& processor, const String& name, const String& text)
{
    auto& p = parameter (processor, name);
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.getValueForText (text));
    p.endChangeGesture();
}
} // namespace

int main (int argc, char** argv)
try
{
    if (argc != 3)
    {
        std::cerr << "Usage: plugkit_vst3_recall_check <plugin.vst3> <bass-stereo.wav>\n";
        return 2;
    }
    ScopedJuceInitialiser_GUI gui;
    AudioPluginFormatManager formats;
    addHeadlessDefaultFormatsToManager (formats);
    OwnedArray<PluginDescription> descriptions;
    for (int f = 0; f < formats.getNumFormats(); ++f)
    {
        auto* format = formats.getFormat (f);
        if (format->getName() == "VST3")
            format->findAllTypesForFile (
                descriptions,
                File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[1])).getFullPathName());
    }
    if (descriptions.size() != 1)
        throw std::runtime_error ("Expected a single VST3 product");
    const auto& description = *descriptions[0];
    auto input = File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[2])).createInputStream();
    if (!input)
        throw std::runtime_error ("Missing audio fixture");
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatReader> reader (wav.createReaderFor (input.release(), true));
    if (!reader || reader->numChannels != 2 || reader->lengthInSamples != endSample || reader->sampleRate != rate)
        throw std::runtime_error ("Expected the 10 second 48 kHz stereo review fixture");
    AudioBuffer<float> pcm (2, endSample);
    if (!reader->read (&pcm, 0, endSample, 0, true, true))
        throw std::runtime_error ("Could not read review fixture");
    int failures = 0;
    for (int mix : {0, 100})
        for (int block : {128, 512})
        {
            auto create = [&] {
                String error;
                auto p = formats.createPluginInstance (description, rate, block, error);
                if (!p)
                    throw std::runtime_error (error.toStdString());
                auto layout = p->getBusesLayout();
                layout.getChannelSet (true, 0) = layout.getChannelSet (false, 0) = AudioChannelSet::stereo();
                for (int bus = 1; bus < p->getBusCount (true); ++bus)
                    layout.getChannelSet (true, bus) = AudioChannelSet::disabled();
                if (!p->setBusesLayout (layout))
                    throw std::runtime_error ("Layout refused");
                p->setNonRealtime (true);
                return p;
            };
            auto a = create(), b = create();
            auto initial = parameter (*b, "Output Gain").getValue();
            set (*a, "Output Gain", "-6");
            set (*a, "Mix", String (mix) + "%");
            if (parameter (*b, "Output Gain").getValue() != initial ||
                parameter (*a, "Output Gain").getValue() == initial)
                throw std::runtime_error ("Output gain crossed instances or did not change");
            if (std::abs (parameter (*a, "Mix").getValue() - mix / 100.0f) > 1.e-5f)
                throw std::runtime_error ("Mix did not reach its requested endpoint");
            MemoryBlock state;
            a->getStateInformation (state);
            if (!state.getSize())
                throw std::runtime_error ("Empty plugin state");
            b->setStateInformation (state.getData(), (int)state.getSize());
            for (auto name : {"Output Gain", "Mix"})
            {
                auto x = parameter (*a, name).getValue(), y = parameter (*b, name).getValue();
                if (std::abs (x - y) > 1.e-5f)
                {
                    std::cerr << name << " failed state recall " << x << " -> " << y << std::endl;
                    return 7;
                }
            }
            a->prepareToPlay (rate, block);
            b->prepareToPlay (rate, block);
            const int delay = a->getLatencySamples();
            if (delay < 0 || delay >= rate || delay != b->getLatencySamples())
                throw std::runtime_error ("Invalid or inconsistent latency");
            AudioBuffer<float> x (2, block), y (2, block);
            MidiBuffer midi;
            double mismatch = 0., trimError = 0., bypassError = 0., peak = 0., tail = 0., lateTail = 0.;
            const int split = (rate * 7 + block - 1) / block * block;

            for (int off = 0; off < endSample; off += block)
            {
                // Check trim away from the smoothing interval. Bypass starts at the first
                // block boundary at or after 6 s, even when the block does not divide 6 s.
                if (off == rate * 4)
                    for (auto* p : {a.get(), b.get()})
                        set (*p, "Output Gain", "-12");
                if (off >= rate * 6 && off < rate * 6 + block)
                    for (auto* p : {a.get(), b.get()})
                        parameter (*p, "Global Bypass").setValueNotifyingHost (1);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i)
                        x.setSample (c, i, off + i < endSample ? pcm.getSample (c, off + i) : 0.f);
                y.makeCopyOf (x, true);
                // After bypass settles, feed silence to B. Subtract its ringing tail to isolate the new dry signal.
                if (off >= split)
                    y.clear();
                a->processBlock (x, midi);
                midi.clear();
                b->processBlock (y, midi);
                midi.clear();
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i)
                    {
                        double u = x.getSample (c, i), v = y.getSample (c, i);
                        if (!std::isfinite (u) || !std::isfinite (v))
                            throw std::runtime_error ("Non-finite sample");
                        if (off < split)
                            mismatch = std::max (mismatch, std::abs (u - v));
                        peak = std::max (peak, std::abs (u));
                        int t = off + i - delay;
                        if (t < rate || t >= endSample)
                            continue;
                        double dry = pcm.getSample (c, t);
                        if (mix == 0 && (t < rate * 4 - delay || (t > rate * 5 && t < rate * 6 - delay)))
                            trimError = std::max (
                                trimError, std::abs (u - dry * std::pow (10., (t < rate * 4 ? -6. : -12.) / 20.)));
                        if (t >= split)
                        {
                            bypassError = std::max (bypassError, std::abs ((u - v) - dry));
                            tail = std::max (tail, std::abs (v));
                            if (t > rate * 9)
                                lateTail = std::max (lateTail, std::abs (v));
                        }
                    }
            }
            a->releaseResources();
            b->releaseResources();
            std::cout << description.name << " Mix " << mix << " block " << block << " latency " << delay << " peak "
                      << peak << " instanceDifference " << mismatch << " dryTrimError "
                      << (mix == 0 ? String (trimError, 10) : String ("n/a")) << " bypassError " << bypassError
                      << " tail " << tail << " late " << lateTail << std::endl;
            // These two products preserve the existing tail through bypass.
            const bool expectTail = mix == 100 && (description.name == "delay1" || description.name == "reverb1");
            const bool unexpectedTail = expectTail ? (tail <= 0.0001 || lateTail >= tail) : tail > 0.0001;
            failures += peak <= 0 || mismatch > 0.0001 || trimError > 0.0001 || bypassError > 0.0001 || unexpectedTail;
        }
    return failures ? 10 : 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << std::endl;
    return 1;
}

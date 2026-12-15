#pragma once

// What an EQ display (EqDisplay.h) and its Hover Card need from their plugin beyond its Band parameters: its undo
// history, sample rate, whether Stereo Placement means anything, its Display Range, Live Gains, Solo, Global Bypass and
// Analyzer taps. eq1's PluginProcessor answered these directly (eq1 at d715e43); a plugin implements what it has and
// leaves the rest at their defaults: no Live Gains, no Solo, no Analyzer, a fixed 12 dB Display Range. New for
// plugkit#419.

#include "plugkit/ui/AnalyzerSettings.h"
#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/eq/BandClipboard.h"

#include <atomic>

namespace plugkit::ui::eq
{

// The Analyzer's taps, as eq1 has them.
enum class Tap
{
    preEq,
    postEq,
    sidechain,
};

class EqHost
{
public:
    virtual ~EqHost() = default;

    virtual EditHistory& editHistory() = 0;
    // The rate the curves are drawn at: plugkit::ui::sampleRateOrAssumed of the plugin.
    virtual double sampleRate() const = 0;
    // False on a mono track, where Stereo Placement means nothing and a Side Band is silent.
    virtual bool isStereoPlacementAvailable() const { return true; }

    // The Display Range in dB (6, 12 or 30), and zooming it out to fit the Heard Gains (DisplayRange.h).
    virtual int displayRangeDb() const { return 12; }
    virtual void fitDisplayRangeToHeardGains() {}

    // A Dynamic Band's Live Gain now, in dB as heard.
    virtual double liveGainDb (int /*slot*/) const { return 0.0; }

    // Solo while a handle is held: the Soloed slot (0 for none), and holding and letting go of it for the display.
    virtual int soloSlot() const { return 0; }
    virtual void holdSolo (int /*slot*/) {}
    virtual void releaseSolo() {}

    // Global Bypass's raw value, which the curves and handles fade with; nullptr for none.
    virtual const std::atomic<float>* globalBypass() const { return nullptr; }

    // The Analyzer: what it shows (no spectrum, by default), and its taps, read and drained as eq1's are.
    virtual AnalyzerSettings analyzerSettings() const
    {
        AnalyzerSettings settings;
        settings.showPreEq = settings.showPostEq = settings.showSidechain = false;
        return settings;
    }
    virtual int readAnalysis (Tap, float*, int) { return 0; }
    virtual void skipAnalysis (Tap) {}
    virtual int analysisCapacity() const { return 0; }

    // What Copy writes and Paste reads.
    virtual ClipboardFormat clipboardFormat() const { return {}; }
};

} // namespace plugkit::ui::eq

#pragma once

// A three-second, user-triggered measurement of noise-only audio. Split the input block at
// the Learn command and pass the post-hum samples from that point on. All methods and
// borrowed profile views belong to one thread. Only prepare() may allocate.

#include "plugkit/AudioBlock.h"
#include "plugkit/SpectralAnalyzer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace plugkit::dynamics
{

// Version 1 measures linked mono/stereo mean power using P5's periodic Hann and W/4
// amplitude reference at every bin, including DC and Nyquist. Only bins() is populated.
struct NoiseProfile
{
    static constexpr int maxWindow = 4096;
    std::uint32_t version = 1;
    double sampleRate = 0.0;
    int numChannels = 0;
    int windowSize = 0;
    int hopSize = 0;
    int frameCount = 0;
    int captureSamples = 0;
    std::uint64_t humFingerprint = 0;
    std::array<float, maxWindow / 2 + 1> profileDb {};

    std::span<const float> bins() const noexcept
    {
        if (windowSize <= 0 || windowSize > maxWindow)
            return {};
        return { profileDb.data(), static_cast<std::size_t> (windowSize / 2 + 1) };
    }
};

class NoiseProfileLearner
{
public:
    enum class State { empty, capturing, pending, ready, failed };
    enum class Error { none, invalidFormat, missingInput, incomplete, nonFinite, clipped, silent, overRange };

    struct Readout
    {
        State state = State::empty;
        Error error = Error::none;
        std::uint64_t generation = 0;
        int receivedSamples = 0;
        int requiredSamples = 0;
        int completedFrames = 0;
    };

    // Off the audio thread. A format change invalidates a candidate but keeps the previous
    // profile and its original metadata. Check compatibility before using that profile.
    bool prepare (double sampleRate, int numChannels, int windowSize)
    {
        reset();
        status_.requiredSamples = 0;
        analyzer_.reset();
        if (! std::isfinite (sampleRate) || sampleRate < 44100.0 || sampleRate > 192000.0
            || (numChannels != 1 && numChannels != 2) || (windowSize != 1024 && windowSize != 4096))
        {
            fail (Error::invalidFormat);
            return false;
        }

        rate_ = sampleRate;
        channels_ = numChannels;
        window_ = windowSize;
        ring_.resize (channels_ * window_);
        frame_.resize (window_);
        spectrum_.resize (window_);
        power_.resize (window_ / 2 + 1);
        analyzer_.emplace (window_);
        status_.requiredSamples = static_cast<int> (std::round (3.0 * rate_));
        return true;
    }

    // Supply a distinct generation for each request. No earlier samples can enter the
    // first FFT because every slot is overwritten before the first frame is measured.
    void begin (std::uint64_t generation, std::uint64_t humFingerprint = 0) noexcept
    {
        reset();
        status_.generation = generation;
        if (! analyzer_)
        {
            fail (Error::invalidFormat);
            return;
        }
        hum_ = humFingerprint;
        sumSquares_ = 0.0;
        std::fill (power_.begin(), power_.end(), 0.0);
        status_.state = State::capturing;
    }

    void consume (ConstAudioBlock block) noexcept
    {
        if (status_.state != State::capturing || block.numSamples == 0)
            return;
        if (block.numSamples < 0 || block.numChannels != channels_ || ! block.channels
            || ! block.channels[0] || (channels_ == 2 && ! block.channels[1]))
            return fail (Error::missingInput);

        const int count = std::min (block.numSamples, status_.requiredSamples - status_.receivedSamples);
        for (int i = 0; i < count; ++i)
        {
            const int slot = status_.receivedSamples % window_;
            for (int ch = 0; ch < channels_; ++ch)
            {
                const double x = block.channels[ch][i];
                if (! std::isfinite (x))
                    return fail (Error::nonFinite);
                if (std::abs (x) >= 1.0)
                    return fail (Error::clipped);
                sumSquares_ += x * x;
                ring_[ch * window_ + slot] = x;
            }
            ++status_.receivedSamples;
            if (status_.receivedSamples == window_ + status_.completedFrames * (window_ / 2))
                measureFrame();
        }
        if (status_.receivedSamples == status_.requiredSamples)
            complete();
    }

    // End of input before the requested duration is a failed capture. A user cancel,
    // bypass or transport reset simply discards the request.
    void finish() noexcept
    {
        if (status_.state == State::capturing)
            fail (Error::incomplete);
    }

    void cancel() noexcept { reset(); }

    void reset() noexcept
    {
        status_ = { hasActive_ ? State::ready : State::empty, Error::none, 0, 0, status_.requiredSamples, 0 };
    }

    void clear() noexcept
    {
        hasActive_ = false;
        reset();
    }

    Readout readout() const noexcept { return status_; }

    // Treat returned pointers as borrowed until the next mutating call. The two slots
    // keep a partial or rejected replacement from changing the accepted measurement.
    const NoiseProfile* active() const noexcept { return hasActive_ ? &profiles_[activeIndex_] : nullptr; }
    const NoiseProfile* pending() const noexcept
    {
        return status_.state == State::pending ? &profiles_[1 - activeIndex_] : nullptr;
    }

    bool accept (std::uint64_t generation) noexcept
    {
        if (! pending() || generation != status_.generation)
            return false;
        activeIndex_ = 1 - activeIndex_;
        hasActive_ = true;
        status_.state = State::ready;
        return true;
    }

private:
    void fail (Error reason) noexcept
    {
        status_.error = reason;
        status_.state = State::failed;
    }

    void measureFrame() noexcept
    {
        const int oldest = status_.receivedSamples % window_;
        for (int ch = 0; ch < channels_; ++ch)
        {
            const double* samples = ring_.data() + ch * window_;
            const int first = window_ - oldest;
            for (int i = 0; i < first; ++i)
                frame_[i] = samples[oldest + i] * analyzer_->windowWeight (i);
            for (int i = first; i < window_; ++i)
                frame_[i] = samples[i - first] * analyzer_->windowWeight (i);
            analyzer_->forward (frame_.data(), spectrum_.data());
            for (std::size_t k = 0; k < power_.size(); ++k)
                power_[k] += std::norm (spectrum_[k]);
        }
        ++status_.completedFrames;
    }

    void complete() noexcept
    {
        if (sumSquares_ <= 1.0e-10 * status_.requiredSamples * channels_)
            return fail (Error::silent);

        auto& candidate = profiles_[1 - activeIndex_];
        const double reference = window_ / 4.0;
        const double divisor = reference * reference * status_.completedFrames * channels_;
        for (std::size_t k = 0; k < power_.size(); ++k)
        {
            const double mean = power_[k] / divisor;
            if (mean > 1.0)
                return fail (Error::overRange);
            candidate.profileDb[k] = static_cast<float> (10.0 * std::log10 (std::max (mean, 1.0e-16)));
        }
        candidate.sampleRate = rate_;
        candidate.numChannels = channels_;
        candidate.windowSize = window_;
        candidate.hopSize = window_ / 2;
        candidate.frameCount = status_.completedFrames;
        candidate.captureSamples = status_.receivedSamples;
        candidate.humFingerprint = hum_;
        status_.state = State::pending;
    }

    Readout status_;
    std::array<NoiseProfile, 2> profiles_ {};
    int activeIndex_ = 0;
    bool hasActive_ = false;
    double rate_ = 0.0;
    int channels_ = 0, window_ = 0;
    std::uint64_t hum_ = 0;
    double sumSquares_ = 0.0;
    std::optional<SpectralAnalyzer<double>> analyzer_;
    std::vector<double> ring_, frame_, power_;
    std::vector<std::complex<double>> spectrum_;
};

} // namespace plugkit::dynamics

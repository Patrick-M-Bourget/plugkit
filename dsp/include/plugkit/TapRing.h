#pragma once

// New in plugkit, lifted from comp1's engine/src/LevelTaps.h (TapRing) and eq1's engine/src/AnalysisFifo.h, the same
// ring: comp1's template over its items, with eq1's push from a function of each sample's index. eq1's AnalysisFifo is
// TapRing<float, 1>. MeanTap, the tap of one point on the audio path as the mean of its channels, is comp1's MeanTap,
// eq1's pushMonoMix and reverb1's analysis taps, one piece.

#include "plugkit/AudioBlock.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

namespace plugkit
{

// A tap's ring: a single-producer single-consumer ring of Items, each covering samplesPerItem samples of the audio
// (a sample of the Analyzer's tap is one, a record of a 16-sample run is runSamples). The audio thread pushes, one
// reader pops; when the reader falls behind, new items are dropped, so what it reads stays in order with no gap inside
// what it gets.
//
// The capacity is a power of two covering at least minimumSeconds of items at the prepared sample rate: the time
// between two editor frames, with margin. The reader may go on reading while the host prepares the Engine again, so
// a ring is never freed or moved while the Engine lives: a prepare that needs more replaces it with a bigger one and
// keeps the old one, and a prepare that needs less keeps the ring it has (a plugin's footprint counts every ring).
template <typename Item, int samplesPerItem>
class TapRing
{
    static_assert (samplesPerItem > 0);

public:
    static constexpr double minimumSeconds = 0.15;

    // The smallest power of two of items covering minimumSeconds at sampleRate.
    static int capacityFor (double sampleRate)
    {
        const auto needed = static_cast<unsigned> (std::max (1.0, std::ceil (minimumSeconds * sampleRate / samplesPerItem)));
        return static_cast<int> (std::bit_ceil (needed));
    }

    // Allocates when the sample rate needs a bigger ring than the one held; otherwise leaves the ring, and what it
    // holds, alone.
    void prepare (double sampleRate)
    {
        const auto needed = static_cast<std::size_t> (capacityFor (sampleRate));
        if (auto* ring = current.load (std::memory_order_relaxed); ring != nullptr && ring->items.size() >= needed)
            return;
        rings.push_back (std::make_unique<Ring> (needed));
        current.store (rings.back().get(), std::memory_order_release);
    }

    // How many items the ring holds: the most one pop can return.
    int capacity() const
    {
        const auto* ring = current.load (std::memory_order_acquire);
        return ring == nullptr ? 0 : static_cast<int> (ring->items.size());
    }

    // From the audio thread. Dropped when the ring is full.
    void push (const Item& item) { push (&item, 1); }

    // From the audio thread: count items, oldest first, as count pushes of one would push them, those that don't fit
    // dropped.
    void push (const Item* items, int count)
    {
        push (count, [items] (int i) { return items[i]; });
    }

    // From the audio thread: itemAt (0) ... itemAt (count - 1), oldest first, as push (items, count) would push them.
    // itemAt is called only for the items that fit.
    template <typename ItemAt>
    void push (int count, ItemAt itemAt)
    {
        auto* ring = current.load (std::memory_order_acquire);
        if (ring == nullptr)
            return;
        const auto write = ring->writeIndex.load (std::memory_order_relaxed);
        const auto read = ring->readIndex.load (std::memory_order_acquire);
        const auto n = std::min (static_cast<std::size_t> (std::max (count, 0)), ring->items.size() - (write - read));
        for (std::size_t i = 0; i < n; ++i)
            ring->items[(write + i) & ring->mask] = itemAt (static_cast<int> (i));
        ring->writeIndex.store (write + n, std::memory_order_release);
    }

    // From the reader thread: copies up to maxItems, oldest first, and returns how many.
    int pop (Item* destination, int maxItems)
    {
        auto* ring = current.load (std::memory_order_acquire);
        if (ring == nullptr)
            return 0;
        const auto read = ring->readIndex.load (std::memory_order_relaxed);
        const auto write = ring->writeIndex.load (std::memory_order_acquire);
        const auto n = std::min (static_cast<std::size_t> (std::max (maxItems, 0)), write - read);
        for (std::size_t i = 0; i < n; ++i)
            destination[i] = ring->items[(read + i) & ring->mask];
        ring->readIndex.store (read + n, std::memory_order_release);
        return static_cast<int> (n);
    }

    // From the reader thread: drops what the ring holds, so the next pop returns only items pushed after this. It
    // moves the read index up to the write index, which the producer only ever sees grow, as after a pop.
    void skip()
    {
        auto* ring = current.load (std::memory_order_acquire);
        if (ring == nullptr)
            return;
        ring->readIndex.store (ring->writeIndex.load (std::memory_order_acquire), std::memory_order_release);
    }

private:
    // A ring's indices live with its items, so a reader finishing a pop on an outgrown ring touches nothing of the
    // new one. Its items start value-initialised (0 for a sample).
    struct Ring
    {
        explicit Ring (std::size_t capacity) : items (capacity), mask (capacity - 1) {}
        std::vector<Item> items;
        std::size_t mask;
        std::atomic<std::size_t> writeIndex { 0 }, readIndex { 0 };
    };

    std::vector<std::unique_ptr<Ring>> rings; // every ring made since construction, the current one last
    std::atomic<Ring*> current { nullptr };
};

// A tap of one point on the audio path, for an Analyzer: one sample per sample of the audio, the mean of the channels
// there, on a TapRing<float, 1>. A non-finite mean goes in as silence, as the audio plays it, and a piece with no
// channels as silence, so the tap stays one sample per sample. It pushes straight into the ring, with no buffer of its
// own, so it allocates only in prepare (as TapRing's).
class MeanTap : public TapRing<float, 1>
{
public:
    // From the audio thread: the mean of piece's channels, each sample.
    void push (ConstAudioBlock piece)
    {
        const float scale = piece.numChannels > 0 ? 1.0f / static_cast<float> (piece.numChannels) : 0.0f;
        TapRing::push (piece.numSamples, [&piece, scale] (int i) {
            float sum = 0.0f;
            for (int ch = 0; ch < piece.numChannels; ++ch)
                sum += piece.channels[ch][i];
            const float mean = sum * scale;
            return std::isfinite (mean) ? mean : 0.0f;
        });
    }

    using TapRing::push;
};

} // namespace plugkit

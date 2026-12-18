#pragma once

#include "plugkit/NoiseProfileCodec.h"

#include <atomic>
#include <mutex>
#include <stdexcept>
#include <type_traits>

namespace plugkit::dynamics
{

namespace profileDetail
{
// Latest-value SPSC mailbox. Only the writer touches back, only the reader touches front.
// The middle index carries a dirty bit. Each exchange releases one slot and acquires
// exclusive ownership of another. A lapped writer recycles only its unread publication.
template <typename T>
class NoiseProfileMailbox
{
    static_assert (std::is_trivially_copyable_v<T>);
    static_assert (std::atomic<unsigned>::is_always_lock_free);

public:
    void publish (const T& value) noexcept
    {
        slots[back] = value;
        back = middle.exchange (back | dirty, std::memory_order_acq_rel) & ~dirty;
    }

    // Borrowed until this reader's next take().
    const T* take() noexcept
    {
        if ((middle.load (std::memory_order_acquire) & dirty) == 0)
            return nullptr;
        front = middle.exchange (front, std::memory_order_acq_rel) & ~dirty;
        return &slots[front];
    }

    const T& current() const noexcept { return slots[front]; }

private:
    static constexpr unsigned dirty = 4;
    std::array<T, 3> slots {};
    std::atomic<unsigned> middle { 1 };
    unsigned front = 0, back = 2;
};

} // namespace profileDetail

struct NoiseProfileSnapshot
{
    std::uint64_t generation = 0;
    std::optional<NoiseProfile> saved;
    bool active = false;
};

// One per prepared stream. The producer and snapshot locks serialize non-audio callers
// only. The audio thread exclusively calls consume(), with two bounded slot transfers.
// For offline renders submit commands on the same thread before the desired hop.
class NoiseProfileExchange
{
public:
    NoiseProfileExchange (double rate, int channels, int w)
        : sampleRate (rate), numChannels (channels), windowSize (w)
    {
        if (! NoiseProfileCodec::validFormat (rate, channels, w))
            throw std::invalid_argument ("Unsupported noise profile format");
    }

    // Audio thread. Call once when the learner enters pending. This separate mailbox
    // frees the learner to start another measurement before the worker catches up.
    bool publishLearned (const NoiseProfileLearner& learner) noexcept
    {
        const auto* profile = learner.pending();
        if (! profile)
            return false;
        captures.publish ({ learner.readout().generation, *profile, false });
        return true;
    }

    // One worker drains captures. A later generation (including cancel or clear)
    // wins even if it arrived during conversion to linear power.
    bool submitLearned()
    {
        const auto* capture = captures.take();
        return capture && replace (capture->generation, *capture->saved);
    }

    // Control thread. Stamp requests in intent order, before asynchronous work starts.
    // Failed Learn keeps the current session's accepted measurement.
    bool replace (std::uint64_t generation, const NoiseProfile& profile)
    {
        if (! NoiseProfileCodec::valid (profile) || ! compatible (profile))
            return false;
        return submit (generation, profile, false);
    }

    // A malformed session still submits a clear. A valid incompatible session remains
    // available for saving and later re-preparation, but contributes no attenuation.
    bool restore (std::uint64_t generation, NoiseProfileCodec::View bytes)
    {
        auto decoded = NoiseProfileCodec::decode (bytes);
        return submit (generation, decoded, true) && decoded.has_value();
    }

    bool clear (std::uint64_t generation) { return submit (generation, {}, true); }

    // Withdraw an unconsumed Learn. A clear or session restore must survive coalescing
    // even when a later Learn is submitted and then cancelled before the next hop.
    bool cancel (std::uint64_t generation)
    {
        std::lock_guard lock (producer);
        if (generation <= newest)
            return false;
        newest = generation;
        auto command = lastSession;
        command.cancelThrough = generation;
        commands.publish (command);
        return true;
    }

    NoiseProfileSnapshot snapshot()
    {
        std::lock_guard lock (readers);
        snapshots.take();
        return snapshots.current();
    }

    const double sampleRate;
    const int numChannels, windowSize;

private:
    friend class SpectralDenoiseStage;
    struct Command
    {
        NoiseProfileSnapshot state;
        std::array<float, NoiseProfile::maxWindow / 2 + 1> power {};
        std::uint64_t cancelThrough = 0;
    };

    bool compatible (const NoiseProfile& p) const noexcept
    {
        return p.sampleRate == sampleRate && p.numChannels == numChannels && p.windowSize == windowSize;
    }

    bool submit (std::uint64_t generation, const std::optional<NoiseProfile>& profile, bool session)
    {
        Command command;
        command.state = { generation, profile, profile && compatible (*profile) };
        if (command.state.active)
            for (std::size_t i = 0; i < profile->bins().size(); ++i)
                command.power[i] = std::pow (10.0f, profile->profileDb[i] / 10.0f);

        std::lock_guard lock (producer);
        if (generation <= newest)
            return false;
        newest = generation;
        if (session)
            lastSession = command;
        commands.publish (command);
        return true;
    }

    const Command* consume() noexcept
    {
        const auto* command = commands.take();
        if (! command)
            return nullptr;
        const bool change = command->state.generation > accepted.generation;
        if (change)
            accepted = command->state;
        if (command->cancelThrough)
            accepted.generation = command->cancelThrough;
        snapshots.publish (accepted);
        return change ? command : nullptr;
    }

    profileDetail::NoiseProfileMailbox<NoiseProfileSnapshot> captures;
    std::mutex producer, readers;
    std::uint64_t newest = 0;
    Command lastSession;
    profileDetail::NoiseProfileMailbox<Command> commands;
    NoiseProfileSnapshot accepted;
    profileDetail::NoiseProfileMailbox<NoiseProfileSnapshot> snapshots;
};

} // namespace plugkit::dynamics

#pragma once

// New in plugkit, for delay1 (#156, #157): what a stage on a wet signal (a delay's repeats, a reverb's tail) listens
// to. Key Source Input keys it from the dry input, before the wet path; Sidechain from the plugin's sidechain bus. It
// never listens to the wet signal itself or to a feedback path, so the repeats can't hold it open or duck themselves.

#include "plugkit/AudioBlock.h"

namespace plugkit::dynamics
{

enum class KeySource
{
    Input,
    Sidechain
};

// The key for a piece: the dry input's piece with Input; with Sidechain the sidechain's piece, or none (nullptr) when no
// sidechain is connected. Its pointers are the caller's, so it allocates nothing.
inline const ConstAudioBlock* keyBlock (KeySource source, const ConstAudioBlock& input, const ConstAudioBlock* sidechain)
{
    return source == KeySource::Input ? &input : sidechain;
}

} // namespace plugkit::dynamics

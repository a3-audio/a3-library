// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace a3::links
{
// JackOutput's process callback without JACK: the source renders into a buffer of its own, which is
// then copied to the port buffers. Not into the ports themselves: wrapping more than JUCE's 32
// preallocated channel pointers in an AudioBuffer would allocate in every callback.
class PortRenderer
{
public:
    // Not on the audio thread (it allocates): `channels` ports, blocks of up to `frames`.
    void prepare (int channels, int frames);
    // Audio thread. No allocation for a block up to the prepared size; a larger one still plays, the
    // buffer grows then (a fallback that allocates: JACK announces its block size first).
    void render (juce::AudioSource&, float* const* destinations, int frames);

    int preparedFrames() const { return buffer.getNumSamples(); }
    // Where the samples live, for a test that the audio thread kept the buffer.
    const float* storage() const { return buffer.getNumChannels() > 0 ? buffer.getReadPointer (0) : nullptr; }

private:
    juce::AudioBuffer<float> buffer;
};
}

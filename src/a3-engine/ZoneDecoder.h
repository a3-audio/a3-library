// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "IemNode.h"
#include "ZoneFiles.h"
#include <memory>
#include <vector>

namespace a3
{
// IEM's SimpleDecoder for one loudspeaker zone, as a3-core runs it: the 16-channel (3rd order) bus
// in, the layout's decoder channels out, read as the zone's ports in the engine's order (the sub if
// the layout has one, then tops 1..N in Routing order). Nothing else: no level, no gate, no test
// noise; a program puts its own stages around it (the Core: ZoneNoise into channels() before and
// after decode, its level stage and output gate on channels() before the ports are read).
// Moved from a3-core's ZoneDecoder (2026-12-01).
//
// Threads: construct and prepare off the audio thread (they allocate); load, decode, process and
// emit on it, count <= the prepared block; none of them allocates.
class ZoneDecoder
{
public:
    static constexpr int busChannels = 16;   // order 3

    // Throws std::runtime_error naming "<name>.parameters.json" or "<name>.decoder.json" when IEM
    // refuses one, or "<name>: ..." when it refuses the channel count.
    ZoneDecoder (const ZoneDesign&, const juce::String& name);
    void prepare (double sampleRate, int blockSize);

    void load (const juce::AudioBuffer<float>& bus16, int count);   // the bus into channels(), the rest cleared
    void decode (int count);                                         // channels() in place
    void process (const juce::AudioBuffer<float>& bus16, int count) { load (bus16, count); decode (count); }

    // The working channels: max(16, the decoder's) of them, the bus after load, the decoder's
    // outputs (channel c at index c - 1) after decode.
    float* const* channels() { return buffer.getArrayOfWritePointers(); }
    int numOutputs() const { return outputs; }   // the decoder's output channels (Layout::numOutputs)

    bool hasSub() const { return subChannel > 0; }
    int ports() const { return (hasSub() ? 1 : 0) + (int) topChannels.size(); }
    int channelOf (int port) const;          // 1-based decoder channel
    const float* port (int index) const;     // what the port carries now
    // Copies ports 0..numDestinations-1 (at most ports()) to destinations[i] + offset; nullptr skips one.
    void emit (float* const* destinations, int numDestinations, int offset, int count) const;
    void copyPort (int index, float* destination, int offset, int count) const;   // nullptr: nothing

private:
    std::unique_ptr<IemNode> decoder;
    juce::AudioBuffer<float> buffer;
    int outputs = 0;
    int subChannel = 0;
    std::vector<int> topChannels;
};
}

// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ZoneDecoder.h"
#include <algorithm>

namespace a3
{
namespace
{
// A buffer view with more channels than JUCE's preallocated table would allocate.
constexpr int maxViewChannels = 31;
}

ZoneDecoder::ZoneDecoder (const ZoneDesign& design, const juce::String& name)
    : outputs (design.layout.numOutputs()), subChannel (design.layout.subChannel), topChannels (design.layout.topChannels)
{
    decoder = createIemNode (IemKind::simpleDecoder, busChannels, outputs, name);
    requireOk (decoder->setParameters (design.parameters), name + ".parameters.json");
    requireOk (decoder->loadDecoderConfig (design.layout.decoderJson), name + ".decoder.json");
}

void ZoneDecoder::prepare (double sampleRate, int blockSize)
{
    buffer.setSize (std::max (busChannels, decoder->processor().getTotalNumOutputChannels()), blockSize);
    decoder->prepare (sampleRate, blockSize);
}

void ZoneDecoder::load (const juce::AudioBuffer<float>& bus16, int count)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        if (ch < busChannels)
            juce::FloatVectorOperations::copy (buffer.getWritePointer (ch), bus16.getReadPointer (ch), count);
        else
            juce::FloatVectorOperations::clear (buffer.getWritePointer (ch), count);
    }
}

void ZoneDecoder::decode (int count)
{
    jassert (buffer.getNumChannels() <= maxViewChannels);
    juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), count);
    decoder->process (view);
}

int ZoneDecoder::channelOf (int port) const
{
    return hasSub() && port == 0 ? subChannel : topChannels[(size_t) (port - (hasSub() ? 1 : 0))];
}

const float* ZoneDecoder::port (int index) const
{
    return buffer.getReadPointer (channelOf (index) - 1);
}

void ZoneDecoder::copyPort (int index, float* destination, int offset, int count) const
{
    if (destination != nullptr)
        juce::FloatVectorOperations::copy (destination + offset, port (index), count);
}

void ZoneDecoder::emit (float* const* destinations, int numDestinations, int offset, int count) const
{
    const int given = std::min (numDestinations, ports());
    for (int index = 0; index < given; ++index)
        copyPort (index, destinations[index], offset, count);
}
}

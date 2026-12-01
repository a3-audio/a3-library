// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "PortRenderer.h"

namespace a3::links
{
void PortRenderer::prepare (int channels, int frames)
{
    buffer.setSize (channels, frames);
}

void PortRenderer::render (juce::AudioSource& source, float* const* destinations, int frames)
{
    if (frames > buffer.getNumSamples())
        buffer.setSize (buffer.getNumChannels(), frames, false, false, true);
    source.getNextAudioBlock (juce::AudioSourceChannelInfo (&buffer, 0, frames));
    for (int i = 0; i < buffer.getNumChannels(); ++i)
        juce::FloatVectorOperations::copy (destinations[i], buffer.getReadPointer (i), frames);
}
}

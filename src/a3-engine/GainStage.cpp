// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "GainStage.h"
#include <cmath>
#include "Laws.h"

namespace a3
{
namespace
{
// PurestGain::gainForA inverted. Silence stands where control 0 does, at A 0 (-40 dB).
float parameterFor (float linearGain, bool isSilence)
{
    return isSilence ? 0.0f : (float) ((20.0 * std::log10 ((double) linearGain) + 40.0) / 80.0);
}
}

void GainStage::prepare (double sampleRate)
{
    gain.prepare (sampleRate);
    silence.prepare (sampleRate);
}

void GainStage::set (float control)
{
    gain.setParameters ((float) laws::slopeVolume (control), 1.0f);
    silence.setOpen (! laws::isSilent (control));
}

void GainStage::setGain (float linearGain, bool muted)
{
    const bool isSilence = ! (linearGain > 0.0f);
    gain.setParameters (parameterFor (linearGain, isSilence), 1.0f);
    silence.setOpen (! isSilence && ! muted);
}

void GainStage::process (float* const* io, int numSamples, int numChannels)
{
    gain.process (io, numSamples, numChannels);
    silence.process (io, numSamples, numChannels);
}
}

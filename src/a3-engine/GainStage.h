// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "PurestGain.h"
#include "SilenceFade.h"

namespace a3
{
// A volume: PurestGain (one gain for all channels) and, behind it, silence at 0 (R18). The Core's MASTER,
// BOOTH, RETURN and PHONES, A3 Tunes' MAIN, BOOTH and PHONES, and the decks' stem knobs.
// The first level after prepare is taken without a glide. No allocation, no lock.
class GainStage
{
public:
    void prepare (double sampleRate);
    void set (float control);   // wire value 0..1 at laws::stageGain, latched on PurestGain's grid
    // The same stage for a knob with a scale of its own: a linear gain, 1 = 0 dB, 0 (or no number) = silence.
    // muted: exact silence through the silence half's 10 ms alone, so it comes back at the knob's level.
    void setGain (float linearGain, bool muted = false);
    void process (float* const* io, int numSamples, int numChannels = 2);
    // At rest at 0: process writes exact zeros. False while it still fades, and once a level is set.
    bool silent() const { return silence.closed(); }

private:
    PurestGain gain;
    SilenceFade silence;
};
}

// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <vector>
#include <juce_dsp/juce_dsp.h>
#include "ControlBlock.h"

namespace a3
{
enum class FilterKind { svf = 0, ladder = 1 };

// How `frequency` is read. desk: the cutoff of the side `mode` names, the caller's on/off switches the filter
// (laws::filterCutoffHz; the A3 desk, Core). bipolar: one knob is all of it, 0.5 off, left low-pass, right
// high-pass (laws::bipolarFilter); `mode` and the caller's on/off are not read.
enum class FilterLaw { desk = 0, bipolar = 1 };

struct FilterControls   // desk/Motion values, as on the wire
{
    std::atomic<int> kind { 0 };        // FilterKind
    std::atomic<int> mode { 1 };        // 1 = high-pass, 0 = low-pass (Core's FX_MODE_NUMBERS)
    std::atomic<float> frequency { 0.5f }, resonance { 0.0f };
    std::atomic<int> law { 0 };         // FilterLaw; not on the wire, the owner sets it
};

// The DJ filter on `numChannels` channels in place (2 for the analog strip, 16
// for the deck strip), one set of coefficients and weights for all of them.
//
// Both kinds always run. On/off and kind move through a 10 ms linear weight
// crossfade (dry, SVF, ladder); the cutoff is smoothed per sample over 20 ms
// toward the value latched on the 128-frame control grid. The ladder takes
// that cutoff every ladderSubBlock frames (its own smoothing covers the rest).
// A change of high/low-pass mode dips through dry: the filtered weight fades to
// 0 over 10 ms, the type switches there with the filter state reset, and the
// weight fades back over 10 ms. A mode request during the dip only retargets.
// The bipolar law (FilterLaw) changes three things: at rest in the centre the samples are not touched at all
// (bit-exact, and the SVF does not run); coming from there, or at the bottom of a side change's dip, the
// cutoff jumps to its new value instead of gliding there from the other side's.
// At most maxChannels (64) channels.
class DjFilter
{
public:
    // Ignores FilterControls::kind and always filters with the SVF. For B-format: the ladder
    // saturates its input, so channels of different amplitude would get different gain.
    void setSvfOnly (bool only) { svfOnly = only; }
    void prepare (double sampleRate, int maxBlock, int numChannels);   // allocates
    void reset();   // clears the filter state, no allocation; the controls are re-latched
    // The first numChannels of those prepared (fewer: a B-format of a lower order); more than prepared: nothing.
    void process (float* const* io, int numChannels, int numSamples, bool on, const FilterControls& controls);

private:
    static constexpr int maxChannels = 64;
    static constexpr int ladderSubBlock = 32;

    void latch (bool on, const FilterControls& controls);
    void processChunk (float* const* io, int count);
    void render (float* const* io, int count);
    void latchBipolar (const FilterControls& controls);
    void setWeights (bool on, bool useLadder);
    bool resting() const;   // the filtered weights stand at 0
    void switchMode();
    void applyMode();
    void clearFilters();

    double sampleRate = 44100.0;
    int maxBlock = 0, channels = 0;
    int active = 0;   // of them, in the current process call
    bool bipolar = false;
    float newSideHz = 0.0f;   // bipolar: the cutoff the requested side starts at
    bool svfOnly = false, initialised = false, highPass = true, requestedHighPass = true;
    float lastResonance = -1.0f, lastCutoff = -1.0f;
    ControlGrid grid;
    int ladderPhase = 0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> cutoff, resonance, svfWeight, ladderWeight, dipGain;
    juce::dsp::StateVariableTPTFilter<float> svf;
    juce::dsp::LadderFilter<float> ladder;
    std::vector<float> ladderOut, cutoffs, resonances, dips;   // channel-major scratch (ladderOut), per-sample curves
};
}

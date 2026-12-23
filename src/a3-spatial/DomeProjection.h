// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "StemDirection.h"

#include <juce_graphics/juce_graphics.h>

#include <array>
#include <vector>

// Where the dome (SphereLook::dome, SphereView's top view) draws what, as pure functions. Places are in
// horizon radii from the middle: x to the right, y down, the horizon at 1. Front is up, left is left,
// straight up is the middle, as in StemViewer's top view.
namespace dome
{
// The dome's parts as shares of its outer radius: the bezel ends where the well begins, the horizon lies
// a little inside the well.
constexpr float wellShare = 0.876f, horizonShare = 0.803f;

juce::Point<float> at (double azimuth, double elevation);

// The higher a stem, the larger its dot: it is nearer to the eye above.
float dotRadius (double elevation);

// A stem under the horizon is folded up into the disc (the view has no other place for it) and drawn hollow.
bool belowHorizon (double elevation);

// A raised stem's line down to its place on the horizon; none close to the horizon, where it would be all dot.
bool hasFoot (double elevation);
juce::Point<float> footOnHorizon (double azimuth);

// The stereo pair's own circle from L to R through the stem, where IEM's StereoEncoder puts it.
std::array<juce::Point<float>, 9> widthArc (const StemDirection&);

// The stems that share one place on the disc, each group in the given order; a stem below the horizon never
// shares with one above it.
std::vector<std::vector<int>> samePlace (const std::vector<StemDirection>&);

// A shared dot's equal slices, radians clockwise from the top.
struct Slice { float from, to; };
std::vector<Slice> splitAngles (int stems);
}

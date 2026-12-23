// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "EditorStyle.h"
#include "SphereView.h"

// The dome painted (SphereLook::dome): SphereView's own, not for its hosts. `area` is the dome's square, the
// bezel's outer edge touching its sides.
namespace dome
{
// The bezel with its ticks and F L B R, the well and its rings: nothing in it moves, so SphereView keeps it
// as a picture.
void paintGround (juce::Graphics&, juce::Rectangle<float> area, const EditorStyle&);

struct Stems
{
	const std::vector<StemDirection>& directions;
	const std::vector<std::vector<SphereView::TailPoint>>& tails;
	const std::vector<bool>& muted;
	int selected;
};
// Every stem: first all tails, feet and arcs, then all dots, so no line crosses a dot.
void paintStems (juce::Graphics&, juce::Rectangle<float> area, const EditorStyle&, const Stems&);
}

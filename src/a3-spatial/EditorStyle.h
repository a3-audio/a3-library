// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_graphics/juce_graphics.h>

#include <array>

// How SphereView draws the sphere seen from above. `flat`: a disc with rings, StemDeck's sheet and A³ Tunes'
// EDIT page. `dome`: a well in a raised bezel, for a sphere that is watched and not edited (A³ Tunes' LIVE
// page, decided 2026-12-23): a higher stem is larger, one below the horizon hollow, and each has a tail.
enum class SphereLook { flat, dome };

// The look of the event editor's widgets (the sphere view, a3-analysis' event panel): their owner
// fills it from its own palette (A³ Tunes from palette::, StemDeck from its skin) and hands it to
// the widgets by reference; they read it in paint and resized. After changing it at run time, call
// the widget's styleChanged(). The defaults are StemDeck's Theme.h colours.
struct EditorStyle
{
	juce::Colour background { 0xff121315 };
	juce::Colour panel { 0xff1c1d20 };
	juce::Colour outline { 0xff34363b };
	juce::Colour text { 0xffdcdcdc };
	juce::Colour textDim { 0xff8b8e94 };
	juce::Colour selected { 0xffff8a3d };
	// Record: the armed REC key and the blob it moves; idle, the key keeps a dark red ground.
	juce::Colour rec { 0xffe0566b };
	juce::Colour recIdle { 0xff3a1c26 };
	juce::Colour recIdleText { 0xffffd0d6 };
	// The dome's ground at its edge and a hollow dot's inside; the flat look has no well.
	juce::Colour well { 0xff08090a };
	// One per stem, repeated for files with more stems.
	std::array<juce::Colour, 4> stems { juce::Colour (0xffe8a33d), juce::Colour (0xff4fb3bf),
										juce::Colour (0xffd06a86), juce::Colour (0xff8f9bd6) };
	// The stems shown beside the selected one (the sphere's other three): their colour at this alpha
	// over the ground, so where they sit stays comparable without competing with the selected stem.
	float otherStemAlpha = 0.3f;
	// Grows the marks a widget draws (dots, rings, the blob, strokes) and the panel's text against
	// its own geometry: 1 is the editor on a desktop screen, more for a touch screen seen from
	// further away. Never a size in pixels.
	float scale = 1.0f;
	SphereLook sphereLook = SphereLook::flat;

	juce::Colour stem (int slot) const
	{
		const auto count = (int) stems.size();
		return stems[(size_t) (((slot % count) + count) % count)];
	}

	juce::Colour otherStem (int slot) const { return stem (slot).withMultipliedAlpha (otherStemAlpha); }
};

// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "DomePaint.h"

#include "DomeProjection.h"

#include <algorithm>
#include <cmath>

namespace dome
{
namespace
{
// Lengths as shares of the dome's outer radius.
constexpr float hairline = 0.0104f;
constexpr float tickFrom = 0.912f, tickTo = 0.964f, letterAt = 0.938f, letterHeight = 0.115f;
constexpr float crossArm = 0.041f;
constexpr float footDot = 0.0187f, footDash = 0.0155f, footGap = 0.026f;
constexpr float arcStroke = 0.0166f, arcEnd = 0.0228f;
constexpr float hollowStroke = 0.0207f, dotOutline = 0.0083f;
constexpr float ringAway = 0.031f, ringStroke = 0.0155f, sharedDotGrowth = 0.0176f;
constexpr float glowReach = 2.3f;   // of the dot's radius

constexpr float mutedAlpha = 0.35f, glowAlpha = 0.5f, arcAlpha = 0.5f, arcEndAlpha = 0.85f, footLineAlpha = 0.3f;

// The tail in thirds of its age, the oldest first: thin and faint to wide and clear.
struct TailPart { float from, stroke, alpha; };
constexpr TailPart tailParts[] = { { 2.0f / 3.0f, 0.0124f, 0.1f }, { 1.0f / 3.0f, 0.0218f, 0.22f }, { 0.0f, 0.0311f, 0.42f } };

struct Geometry
{
	juce::Point<float> centre;
	float outer;

	explicit Geometry (juce::Rectangle<float> area)
		: centre (area.getCentre()), outer (std::min (area.getWidth(), area.getHeight()) / 2.0f) {}

	float horizon() const { return outer * horizonShare; }
	float length (float share) const { return outer * share; }
	float stroke (float share) const { return std::max (1.0f, outer * share); }
	juce::Point<float> place (juce::Point<float> onDisc) const { return centre + onDisc * horizon(); }
	juce::Rectangle<float> circle (float radius) const { return circle (centre, radius); }
	static juce::Rectangle<float> circle (juce::Point<float> middle, float radius)
	{
		return juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (middle);
	}
	// `share` of the outer radius away from the middle, clockwise from the front.
	juce::Point<float> rim (float share, float degrees) const
	{
		return centre.getPointOnCircumference (outer * share, juce::degreesToRadians (degrees));
	}
};

// Between the text and the dim text: the letters beside the front's, a foot, an arc several stems share.
juce::Colour neutral (const EditorStyle& style) { return style.text.interpolatedWith (style.textDim, 0.45f); }

void paintBezel (juce::Graphics& g, const Geometry& at, const EditorStyle& style)
{
	const auto body = at.circle (at.outer - 0.5f);
	g.setGradientFill (juce::ColourGradient::vertical (style.outline, body.getY(),
													   style.outline.interpolatedWith (style.background, 0.6f), body.getBottom()));
	g.fillEllipse (body);
	g.setColour (style.background);
	g.drawEllipse (body, 1.0f);

	const auto half = juce::MathConstants<float>::halfPi;
	juce::Path light;
	const auto lit = at.outer - 1.5f;
	light.addCentredArc (at.centre.x, at.centre.y, lit, lit, 0.0f, -half, half, true);
	g.setColour (style.text.withAlpha (0.16f));
	g.strokePath (light, juce::PathStrokeType (1.0f));

	g.setColour (style.textDim);
	for (int degrees = 30; degrees < 360; degrees += 30)
		if (degrees % 90 != 0)
			g.drawLine ({ at.rim (tickFrom, (float) degrees), at.rim (tickTo, (float) degrees) }, at.stroke (hairline));

	const auto letters = at.length (letterHeight);
	g.setFont (juce::FontOptions (letters, juce::Font::bold));
	for (const auto& [name, degrees] : { std::pair { "F", 0.0f }, std::pair { "R", 90.0f }, std::pair { "B", 180.0f },
										 std::pair { "L", 270.0f } })
	{
		g.setColour (degrees > 0.0f ? style.text.interpolatedWith (style.textDim, 0.68f) : style.text);
		g.drawText (name, Geometry::circle (at.rim (letterAt, degrees), letters), juce::Justification::centred, false);
	}
}

void paintWell (juce::Graphics& g, const Geometry& at, const EditorStyle& style)
{
	const auto radius = at.length (wellShare);
	juce::ColourGradient depth (style.outline.interpolatedWith (style.background, 0.5f), at.centre, style.well,
								at.centre.translated (radius, 0.0f), true);
	depth.addColour (0.55, style.background);
	g.setGradientFill (depth);
	g.fillEllipse (at.circle (radius));
	g.setColour (style.well);
	g.drawEllipse (at.circle (radius), 1.0f);

	// The lower lip catches the light.
	const auto half = juce::MathConstants<float>::halfPi;
	juce::Path lip;
	lip.addCentredArc (at.centre.x, at.centre.y, radius, radius, 0.0f, half, 3.0f * half, true);
	g.setColour (style.text.withAlpha (0.12f));
	g.strokePath (lip, juce::PathStrokeType (1.0f));
}

void paintRings (juce::Graphics& g, const Geometry& at, const EditorStyle& style)
{
	const auto stroke = at.stroke (hairline);
	g.setColour (style.text.withAlpha (0.22f));
	g.drawEllipse (at.circle (at.horizon()), stroke);
	g.setColour (style.text.withAlpha (0.1f));
	for (const double elevation : { 30.0, 60.0 })
		g.drawEllipse (at.circle (at.horizon() * dome::at (0.0, elevation).getDistanceFromOrigin()), stroke);
	const auto arm = at.length (crossArm);
	g.setColour (style.text.withAlpha (0.3f));
	g.drawLine ({ at.centre.translated (0.0f, -arm), at.centre.translated (0.0f, arm) }, stroke);
	g.drawLine ({ at.centre.translated (-arm, 0.0f), at.centre.translated (arm, 0.0f) }, stroke);
}

void paintTail (juce::Graphics& g, const Geometry& at, const std::vector<SphereView::TailPoint>& tail, juce::Colour colour)
{
	for (const auto& part : tailParts)
	{
		juce::Path line;
		const auto until = part.from + 1.0f / 3.0f;
		for (size_t i = 1; i < tail.size(); ++i)
		{
			const auto age = (tail[i - 1].age + tail[i].age) / 2.0f;
			if (age < part.from || age >= until)
				continue;
			if (line.isEmpty())
				line.startNewSubPath (at.place (dome::at (tail[i - 1].azimuth, tail[i - 1].elevation)));
			line.lineTo (at.place (dome::at (tail[i].azimuth, tail[i].elevation)));
		}
		g.setColour (colour.withMultipliedAlpha (part.alpha));
		g.strokePath (line, juce::PathStrokeType (at.stroke (part.stroke), juce::PathStrokeType::curved));
	}
}

void paintFoot (juce::Graphics& g, const Geometry& at, const StemDirection& pose, const EditorStyle& style, float alpha)
{
	const auto foot = at.place (footOnHorizon (pose.azimuth));
	const float dashes[] = { at.length (footDash), at.length (footGap) };
	g.setColour (style.text.withAlpha (footLineAlpha * alpha));
	g.drawDashedLine ({ at.place (dome::at (pose.azimuth, pose.elevation)), foot }, dashes, 2, at.stroke (hairline));
	g.setColour (neutral (style).withMultipliedAlpha (alpha));
	g.fillEllipse (Geometry::circle (foot, at.length (footDot)));
}

void paintArc (juce::Graphics& g, const Geometry& at, const StemDirection& pose, juce::Colour colour)
{
	const auto points = widthArc (pose);
	juce::Path arc;
	arc.startNewSubPath (at.place (points.front()));
	for (size_t i = 1; i < points.size(); ++i)
		arc.lineTo (at.place (points[i]));
	g.setColour (colour.withMultipliedAlpha (arcAlpha));
	g.strokePath (arc, juce::PathStrokeType (at.stroke (arcStroke), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
	g.setColour (colour.withMultipliedAlpha (arcEndAlpha));
	for (const auto& end : { points.front(), points.back() })
		g.fillEllipse (Geometry::circle (at.place (end), at.length (arcEnd)));
}

void paintGlow (juce::Graphics& g, juce::Point<float> place, float dot, juce::Colour colour)
{
	const auto reach = dot * glowReach;
	g.setGradientFill (juce::ColourGradient (colour.withMultipliedAlpha (glowAlpha), place, colour.withAlpha (0.0f),
											 place.translated (reach, 0.0f), true));
	g.fillEllipse (Geometry::circle (place, reach));
}

struct Painter
{
	juce::Graphics& g;
	const Geometry at;
	const EditorStyle& style;
	const Stems& stems;

	const StemDirection& pose (int stem) const { return stems.directions[(size_t) stem]; }
	bool isMuted (int stem) const { return stem < (int) stems.muted.size() && stems.muted[(size_t) stem]; }
	float alpha (int stem) const { return isMuted (stem) ? mutedAlpha : 1.0f; }
	juce::Colour colour (int stem) const { return style.stem (stem).withMultipliedAlpha (alpha (stem)); }
	float markScale() const { return std::max (0.1f, style.scale); }

	// Under the dots: where the group's stems came from, their place on the horizon and their widths. Several
	// stems at one place share a grey arc; each width among them is drawn once.
	void lines (const std::vector<int>& group) const
	{
		for (const auto stem : group)
			if (stem < (int) stems.tails.size())
				paintTail (g, at, stems.tails[(size_t) stem], colour (stem));

		const auto strongest = *std::max_element (group.begin(), group.end(), [this] (int a, int b) { return alpha (a) < alpha (b); });
		const auto shared = group.size() > 1;
		if (hasFoot (pose (group.front()).elevation))
			paintFoot (g, at, pose (group.front()), style, alpha (strongest));
		std::vector<float> widths;
		for (const auto stem : group)
		{
			const auto width = pose (stem).width;
			if (std::any_of (widths.begin(), widths.end(), [width] (float drawn) { return std::abs (drawn - width) < 1.0f; }))
				continue;
			widths.push_back (width);
			paintArc (g, at, pose (stem), shared ? neutral (style).withMultipliedAlpha (alpha (strongest)) : colour (stem));
		}
	}

	void dot (const std::vector<int>& group) const
	{
		const auto& first = pose (group.front());
		const auto place = at.place (dome::at (first.azimuth, first.elevation));
		const auto shared = group.size() > 1;
		const auto radius = (at.horizon() * dotRadius (first.elevation) + (shared ? at.length (sharedDotGrowth) : 0.0f)) * markScale();
		const auto hollow = belowHorizon (first.elevation);

		if (! shared && ! isMuted (group.front()))
			paintGlow (g, place, radius, colour (group.front()));
		// The lines end at the dot: a faint or hollow one would let them through.
		g.setColour (style.well);
		g.fillEllipse (Geometry::circle (place, radius));
		if (shared)
			paintSlices (group, place, radius, hollow);
		else if (hollow)
			paintHollow (group.front(), place, radius);
		else
		{
			g.setColour (colour (group.front()));
			g.fillEllipse (Geometry::circle (place, radius));
			g.setColour (style.background);
			g.drawEllipse (Geometry::circle (place, radius), std::max (0.8f, at.length (dotOutline)));
		}

		if (std::find (group.begin(), group.end(), stems.selected) == group.end())
			return;
		g.setColour (style.selected);
		g.drawEllipse (Geometry::circle (place, radius + at.length (ringAway)), at.stroke (ringStroke));
	}

private:
	void paintHollow (int stem, juce::Point<float> place, float radius) const
	{
		const auto stroke = at.stroke (hollowStroke);
		g.setColour (colour (stem));
		g.drawEllipse (Geometry::circle (place, radius - stroke / 2.0f), stroke);
	}

	void paintSlices (const std::vector<int>& group, juce::Point<float> place, float radius, bool hollow) const
	{
		const auto area = Geometry::circle (place, radius);
		const auto slices = splitAngles ((int) group.size());
		const auto inside = hollow ? 1.0f - at.stroke (hollowStroke) / radius : 0.0f;
		for (size_t i = 0; i < group.size(); ++i)
		{
			juce::Path slice;
			slice.addPieSegment (area, slices[i].from, slices[i].to, inside);
			g.setColour (colour (group[i]));
			g.fillPath (slice);
			g.setColour (style.background);
			g.strokePath (slice, juce::PathStrokeType (std::max (0.8f, at.length (dotOutline))));
		}
	}
};
}

void paintGround (juce::Graphics& g, juce::Rectangle<float> area, const EditorStyle& style)
{
	const Geometry at (area);
	paintBezel (g, at, style);
	paintWell (g, at, style);
	paintRings (g, at, style);
}

void paintStems (juce::Graphics& g, juce::Rectangle<float> area, const EditorStyle& style, const Stems& stems)
{
	auto groups = samePlace (stems.directions);
	// The selected stem's dot last: no other dot lies over its ring.
	std::stable_partition (groups.begin(), groups.end(), [&stems] (const std::vector<int>& group)
						   { return std::find (group.begin(), group.end(), stems.selected) == group.end(); });
	const Painter painter { g, Geometry (area), style, stems };
	for (const auto& group : groups)
		painter.lines (group);
	for (const auto& group : groups)
		painter.dot (group);
}
}

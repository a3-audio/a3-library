// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "DomeProjection.h"

#include "StemViewer.h"

#include <algorithm>
#include <cmath>

namespace dome
{
namespace
{
constexpr float dotAtHorizon = 0.062f, dotGrowth = 0.0565f;   // of the horizon's radius: on it, and what straight up adds
constexpr double horizonSlack = 0.5;    // degrees: a played pose on the horizon rounds to either side of it
constexpr double footFrom = 4.0;        // degrees: below, the foot lies under the dot
constexpr float samePlaceWithin = 0.02f;   // horizon radii: less than a third of a dot
}

juce::Point<float> at (double azimuth, double elevation)
{
	const auto r = (90.0 - std::abs (std::clamp (elevation, -90.0, 90.0))) / 90.0;
	const auto a = azimuth * juce::MathConstants<double>::pi / 180.0;
	return { (float) (-r * std::sin (a)), (float) (-r * std::cos (a)) };
}

float dotRadius (double elevation)
{
	return dotAtHorizon + dotGrowth * (float) (std::clamp (elevation, 0.0, 90.0) / 90.0);
}

bool belowHorizon (double elevation)
{
	return elevation < -horizonSlack;
}

bool hasFoot (double elevation)
{
	return elevation > footFrom;
}

juce::Point<float> footOnHorizon (double azimuth)
{
	return at (azimuth, 0.0);
}

std::array<juce::Point<float>, 9> widthArc (const StemDirection& pose)
{
	std::array<juce::Point<float>, 9> arc;
	const auto last = (double) (arc.size() - 1);
	for (size_t i = 0; i < arc.size(); ++i)
	{
		const auto side = 1.0 - 2.0 * (double) i / last;   // L is +1, R is -1
		const auto channel = StemViewer::channelOf ({ pose.azimuth, pose.elevation, pose.width }, side);
		arc[i] = at (channel.azimuth, channel.elevation);
	}
	return arc;
}

std::vector<std::vector<int>> samePlace (const std::vector<StemDirection>& stems)
{
	std::vector<std::vector<int>> groups;
	for (int stem = 0; stem < (int) stems.size(); ++stem)
	{
		const auto shares = [&] (const std::vector<int>& group)
		{
			const auto& first = stems[(size_t) group.front()];
			const auto& pose = stems[(size_t) stem];
			return belowHorizon (first.elevation) == belowHorizon (pose.elevation)
				   && at (first.azimuth, first.elevation).getDistanceFrom (at (pose.azimuth, pose.elevation)) < samePlaceWithin;
		};
		const auto found = std::find_if (groups.begin(), groups.end(), shares);
		if (found != groups.end())
			found->push_back (stem);
		else
			groups.push_back ({ stem });
	}
	return groups;
}

std::vector<Slice> splitAngles (int stems)
{
	std::vector<Slice> slices;
	const auto edge = [stems] (int i) { return juce::MathConstants<float>::twoPi * (float) i / (float) stems; };
	for (int i = 0; i < stems; ++i)
		slices.push_back ({ edge (i), edge (i + 1) });
	return slices;
}
}

// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Where one stem sits, in degrees: azimuth (0 front, +90 left, -180..180), elevation (-90..90, up
// positive) and the stereo width of its pair (0..360). Plain numbers, so the sphere view knows no
// file format and no event list: a3-analysis fills these from the events.
struct StemDirection
{
	float azimuth = 0.0f, elevation = 0.0f, width = 60.0f;
};

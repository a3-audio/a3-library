// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A stem's one-shot pad as the sphere view shows it. The shots themselves
// (MotionLite) live in a3-analysis; only this state is shared with the view,
// so the enum keeps its namespace and MotionLite.h takes it from here.
namespace motionlite
{
	enum class PadState { idle, armed, running };
}

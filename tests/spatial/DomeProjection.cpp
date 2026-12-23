// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "DomeProjection.h"

#include "StemViewer.h"

#include <gtest/gtest.h>

#include <numeric>

namespace
{
constexpr float tolerance = 1.0e-4f;
float fromMiddle(juce::Point<float> p) { return p.getDistanceFromOrigin(); }
} // namespace

TEST(DomeProjection, FrontIsUpLeftIsLeftAndStraightUpIsTheMiddle)
{
    EXPECT_NEAR(dome::at(0.0, 0.0).y, -1.0f, tolerance);
    EXPECT_NEAR(dome::at(0.0, 0.0).x, 0.0f, tolerance);
    EXPECT_NEAR(dome::at(90.0, 0.0).x, -1.0f, tolerance);
    EXPECT_NEAR(dome::at(-90.0, 0.0).x, 1.0f, tolerance);
    EXPECT_NEAR(dome::at(180.0, 0.0).y, 1.0f, tolerance);
    EXPECT_NEAR(fromMiddle(dome::at(37.0, 90.0)), 0.0f, tolerance);
    EXPECT_NEAR(fromMiddle(dome::at(37.0, 45.0)), 0.5f, tolerance) << "the height is linear in the distance";
}

TEST(DomeProjection, ItIsTheFlatTopViewsProjection)
{
    StemViewer flat;
    flat.setBounds(0, 0, 400, 400);
    const auto middle = flat.getLocalBounds().toFloat().getCentre();
    const auto horizon = flat.pointOf(0.0f, 0.0f).getDistanceFrom(middle);
    for (const float azimuth : {-170.0f, -33.0f, 12.0f, 95.0f})
        for (const float elevation : {-60.0f, -5.0f, 0.0f, 20.0f, 88.0f})
            EXPECT_LT(flat.pointOf(azimuth, elevation).getDistanceFrom(middle + dome::at(azimuth, elevation) * horizon), 0.01f);
}

TEST(DomeProjection, HigherIsLarger)
{
    EXPECT_GT(dome::dotRadius(0.0), 0.03f);
    EXPECT_GT(dome::dotRadius(30.0), dome::dotRadius(0.0));
    EXPECT_GT(dome::dotRadius(90.0), dome::dotRadius(30.0));
    EXPECT_LT(dome::dotRadius(90.0), 0.15f);
    EXPECT_FLOAT_EQ(dome::dotRadius(-40.0), dome::dotRadius(0.0)) << "below the horizon: no smaller than on it";
}

TEST(DomeProjection, BelowTheHorizonIsHollowAndHasNoFoot)
{
    EXPECT_TRUE(dome::belowHorizon(-30.0));
    EXPECT_FALSE(dome::belowHorizon(0.0));
    EXPECT_FALSE(dome::belowHorizon(-0.01)) << "rounding on the horizon is not below it";
    EXPECT_FALSE(dome::belowHorizon(30.0));
    EXPECT_FALSE(dome::hasFoot(-30.0));
    EXPECT_FALSE(dome::hasFoot(0.0));
    EXPECT_TRUE(dome::hasFoot(20.0));
}

TEST(DomeProjection, TheFootStandsOnTheHorizonUnderTheStem)
{
    const auto foot = dome::footOnHorizon(60.0), stem = dome::at(60.0, 50.0);
    EXPECT_NEAR(fromMiddle(foot), 1.0f, tolerance);
    EXPECT_NEAR(foot.x * stem.y - foot.y * stem.x, 0.0f, tolerance) << "on the stem's own radius";
}

TEST(DomeProjection, TheArcRunsFromLeftToRightThroughTheStem)
{
    const StemDirection pose{40.0f, 20.0f, 90.0f};
    const auto arc = dome::widthArc(pose);
    const auto ends = [&](double side) {
        const auto channel = StemViewer::channelOf({pose.azimuth, pose.elevation, pose.width}, side);
        return dome::at(channel.azimuth, channel.elevation);
    };
    EXPECT_LT(arc.front().getDistanceFrom(ends(1.0)), 0.001f) << "L first";
    EXPECT_LT(arc.back().getDistanceFrom(ends(-1.0)), 0.001f);
    EXPECT_LT(arc[4].getDistanceFrom(dome::at(40.0, 20.0)), 0.001f);

    for (const auto& point : dome::widthArc({40.0f, 20.0f, 0.0f}))
        EXPECT_LT(point.getDistanceFrom(dome::at(40.0, 20.0)), 0.001f) << "no width: no arc";
}

TEST(DomeProjection, StemsAtOnePlaceAreOneGroup)
{
    using Groups = std::vector<std::vector<int>>;
    EXPECT_EQ(dome::samePlace({}), Groups{});
    EXPECT_EQ(dome::samePlace({{0, 0, 60}, {90, 0, 60}, {0, 0, 20}, {0, 0.5f, 60}}), (Groups{{0, 2, 3}, {1}}));
    EXPECT_EQ(dome::samePlace({{10, 90, 60}, {-120, 90, 60}}), (Groups{{0, 1}})) << "straight up has no azimuth";
    EXPECT_EQ(dome::samePlace({{179.9f, 0, 60}, {-179.9f, 0, 60}}), (Groups{{0, 1}})) << "across the seam";
    EXPECT_EQ(dome::samePlace({{30, 30, 60}, {30, -30, 60}}), (Groups{{0}, {1}})) << "one above, one below";
}

TEST(DomeProjection, ASharedDotIsSplitEvenlyFromTheTop)
{
    for (const int stems : {2, 3, 4})
    {
        const auto slices = dome::splitAngles(stems);
        ASSERT_EQ((int)slices.size(), stems);
        EXPECT_FLOAT_EQ(slices.front().from, 0.0f);
        EXPECT_NEAR(slices.back().to, juce::MathConstants<float>::twoPi, tolerance);
        for (size_t i = 1; i < slices.size(); ++i)
        {
            EXPECT_FLOAT_EQ(slices[i].from, slices[i - 1].to);
            EXPECT_NEAR(slices[i].to - slices[i].from, slices[0].to, tolerance);
        }
    }
}

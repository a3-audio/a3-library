// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// SphereView in the dome look: a sphere that is watched, seen from above.
#include "DomeProjection.h"
#include "SphereView.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>

namespace
{
constexpr int side = 400;

struct Dome : ::testing::Test
{
    juce::ScopedJuceInitialiser_GUI init;
    EditorStyle style = domeStyle();
    SphereView view{style};

    // Stem colours far from the greys of the ground and from each other.
    static EditorStyle domeStyle()
    {
        EditorStyle s;
        s.sphereLook = SphereLook::dome;
        s.selected = juce::Colour(0xff00ffff);
        s.stems = {juce::Colour(0xffff0000), juce::Colour(0xff00ff00), juce::Colour(0xff4040ff), juce::Colour(0xffffff00)};
        return s;
    }

    Dome()
    {
        view.setTabsShown(false);
        view.setBounds(0, 0, side, side);
    }

    juce::Image picture() { return view.createComponentSnapshot(view.getLocalBounds(), false, 1.0f, juce::SoftwareImageType()); }
    float horizon() const { return view.pointOf(0.0, 0.0).getDistanceFrom(view.sphereArea().getCentre()); }
    juce::Rectangle<int> around(double azimuth, double elevation, float radius) const
    {
        return juce::Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(view.pointOf(azimuth, elevation)).toNearestInt();
    }

    static bool near(juce::Colour a, juce::Colour b, int tolerance = 60)
    {
        return std::abs(a.getRed() - b.getRed()) + std::abs(a.getGreen() - b.getGreen()) + std::abs(a.getBlue() - b.getBlue())
               < tolerance;
    }
    static int count(const juce::Image& image, juce::Rectangle<int> area, juce::Colour colour)
    {
        int found = 0;
        area = area.getIntersection(image.getBounds());
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                found += near(image.getPixelAt(x, y), colour) ? 1 : 0;
        return found;
    }
    static int changed(const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area)
    {
        int found = 0;
        area = area.getIntersection(a.getBounds());
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                found += a.getPixelAt(x, y) == b.getPixelAt(x, y) ? 0 : 1;
        return found;
    }
    static juce::Colour at(const juce::Image& image, juce::Point<float> p)
    {
        return image.getPixelAt(juce::roundToInt(p.x), juce::roundToInt(p.y));
    }
};
} // namespace

TEST_F(Dome, OnlyTheViewFromAboveIsTheDome)
{
    EXPECT_TRUE(view.domeShown());
    view.setView(SphereView::View::side);
    EXPECT_FALSE(view.domeShown());
    const EditorStyle flat;
    EXPECT_EQ(flat.sphereLook, SphereLook::flat) << "nobody gets the dome without asking";
    EXPECT_FALSE(SphereView(flat).domeShown());
}

TEST_F(Dome, TheSideViewIsTheFlatLooks)
{
    auto flat = style;
    flat.sphereLook = SphereLook::flat;
    SphereView other(flat);
    other.setTabsShown(false);
    for (auto* v : {&view, &other})
    {
        v->setView(SphereView::View::side);
        v->setBounds(0, 0, side, side);
        v->setDirections({{20.0f, 30.0f, 60.0f}});
    }
    EXPECT_EQ(changed(picture(), other.createComponentSnapshot(other.getLocalBounds(), false, 1.0f, juce::SoftwareImageType()),
                      view.getLocalBounds()), 0);
}

// Seen from above again after the side view: the places are the dome's at once, no resize needed.
TEST_F(Dome, SwitchingTheViewKeepsTheGeometryRight)
{
    const auto before = view.pointOf(70.0, 20.0);
    view.setView(SphereView::View::side);
    view.setView(SphereView::View::top);
    EXPECT_EQ(view.pointOf(70.0, 20.0), before);
}

TEST_F(Dome, TheGroundFillsTheSquareAndLeavesTheCornersToTheTile)
{
    const auto image = picture();
    EXPECT_FLOAT_EQ(view.sphereArea().getWidth(), (float)side) << "the bezel reaches the edge";
    EXPECT_EQ(image.getPixelAt(3, 3).getAlpha(), 0) << "the tile behind shows";
    EXPECT_EQ(image.getPixelAt(side - 4, side - 4).getAlpha(), 0);
    EXPECT_EQ(image.getPixelAt(side / 2, side / 2 + 40).getAlpha(), 255);
    const auto wellEdge = image.getPixelAt(side / 2 + (int)(side / 2 * 0.86f), side / 2 + 20);
    const auto middle = image.getPixelAt(side / 2 + 20, side / 2 + 20);
    EXPECT_GT(middle.getBrightness(), wellEdge.getBrightness()) << "the well is lighter in the middle";
    EXPECT_NEAR(horizon(), side * 0.5f * dome::horizonShare, 0.5f);
}

TEST_F(Dome, AStemStandsAtItsPlaceInItsColour)
{
    view.setDirections({{45.0f, 15.0f, 60.0f}, {-100.0f, 40.0f, 60.0f}});
    const auto image = picture();
    EXPECT_TRUE(near(at(image, view.pointOf(45.0, 15.0)), style.stem(0)));
    EXPECT_TRUE(near(at(image, view.pointOf(-100.0, 40.0)), style.stem(1)));
}

TEST_F(Dome, AHigherStemIsLarger)
{
    view.setDirections({{45.0f, 0.0f, 0.0f}, {-135.0f, 60.0f, 0.0f}});
    const auto image = picture();
    const auto low = count(image, around(45.0, 0.0, 0.14f * horizon()), style.stem(0));
    const auto high = count(image, around(-135.0, 60.0, 0.14f * horizon()), style.stem(1));
    EXPECT_GT(high, low * 3 / 2);
}

TEST_F(Dome, AStemBelowTheHorizonIsHollow)
{
    view.setDirections({{45.0f, -30.0f, 0.0f}});
    const auto image = picture();
    EXPECT_TRUE(near(at(image, view.pointOf(45.0, -30.0)), style.well)) << "the middle is the well's black";
    EXPECT_GT(count(image, around(45.0, -30.0, 0.1f * horizon()), style.stem(0)), 20) << "the ring is the stem's";
}

TEST_F(Dome, TheSelectedStemHasARingAndTheOthersStayInFull)
{
    view.setDirections({{45.0f, 15.0f, 0.0f}, {-100.0f, 15.0f, 0.0f}});
    view.setSelectedStem(1);
    const auto image = picture();
    EXPECT_GT(count(image, around(-100.0, 15.0, 0.2f * horizon()), style.selected), 30);
    EXPECT_EQ(count(image, around(45.0, 15.0, 0.2f * horizon()), style.selected), 0);
    EXPECT_TRUE(near(at(image, view.pointOf(45.0, 15.0)), style.stem(0))) << "not pale: LIVE watches all four";
}

TEST_F(Dome, AMutedStemIsFaint)
{
    view.setDirections({{45.0f, 15.0f, 0.0f}, {-100.0f, 15.0f, 0.0f}});
    view.setMuted({false, true});
    const auto image = picture();
    EXPECT_TRUE(near(at(image, view.pointOf(45.0, 15.0)), style.stem(0)));
    const auto faint = at(image, view.pointOf(-100.0, 15.0));
    EXPECT_FALSE(near(faint, style.stem(1)));
    EXPECT_GT(faint.getGreen(), faint.getRed() + 40) << "still its own colour";
}

TEST_F(Dome, StemsAtOnePlaceShareADot)
{
    view.setDirections({{0.0f, 40.0f, 0.0f}, {0.0f, 40.0f, 0.0f}, {0.0f, 40.0f, 0.0f}, {0.0f, 40.0f, 0.0f}});
    const auto image = picture();
    const auto place = view.pointOf(0.0, 40.0);
    const auto off = 0.05f * horizon();
    // Four quarters, clockwise from the top.
    EXPECT_TRUE(near(at(image, place + juce::Point<float>(off, -off)), style.stem(0)));
    EXPECT_TRUE(near(at(image, place + juce::Point<float>(off, off)), style.stem(1)));
    EXPECT_TRUE(near(at(image, place + juce::Point<float>(-off, off)), style.stem(2)));
    EXPECT_TRUE(near(at(image, place + juce::Point<float>(-off, -off)), style.stem(3)));
}

TEST_F(Dome, ARaisedStemHasAFootOnTheHorizon)
{
    view.setDirections({{45.0f, 60.0f, 0.0f}});
    const auto raised = picture();
    view.setDirections({});
    EXPECT_GT(changed(raised, picture(), around(45.0, 0.0, 3.0f)), 4);
    EXPECT_GT(changed(raised, picture(), around(45.0, 30.0, 4.0f)), 2) << "the line down to it";
}

TEST_F(Dome, TheWidthIsAnArc)
{
    view.setDirections({{45.0f, 0.0f, 0.0f}});
    const auto narrow = picture();
    view.setDirections({{45.0f, 0.0f, 90.0f}});
    const auto wide = picture();
    EXPECT_GT(changed(narrow, wide, around(90.0, 0.0, 4.0f)), 8) << "L's end";
    EXPECT_GT(changed(narrow, wide, around(0.0, 0.0, 4.0f)), 8) << "R's end";
    EXPECT_GT(changed(narrow, wide, around(67.5, 0.0, 3.0f)), 4) << "along the horizon between them, not across";
}

TEST_F(Dome, TheTailFadesTowardsItsEnd)
{
    view.setDirections({{0.0f, 20.0f, 0.0f}});
    const auto still = picture();
    view.setTails({{{120.0, 20.0, 1.0f}, {90.0, 20.0, 0.75f}, {60.0, 20.0, 0.45f}, {30.0, 20.0, 0.25f}, {0.0, 20.0, 0.0f}}});
    const auto moving = picture();
    // On the drawn chords, away from the horizon's rings.
    const auto middleOf = [&](double from, double to) { return (view.pointOf(from, 20.0) + view.pointOf(to, 20.0)) / 2.0f; };
    const auto fresh = at(moving, middleOf(30.0, 0.0)), old = at(moving, middleOf(120.0, 90.0));
    EXPECT_GT(fresh.getRed(), old.getRed() + 30);
    EXPECT_GT(old.getRed(), at(still, middleOf(120.0, 90.0)).getRed() + 5) << "faint, but there";
}

TEST_F(Dome, TheFlatLookIgnoresTailsAndMutes)
{
    const EditorStyle flat;
    SphereView other(flat);
    other.setBounds(0, 0, side, side);
    other.setDirections({{45.0f, 15.0f, 60.0f}});
    const auto shot = [&] { return other.createComponentSnapshot(other.getLocalBounds(), false, 1.0f, juce::SoftwareImageType()); };
    const auto before = shot();
    other.setTails({{{90.0, 20.0, 1.0f}, {45.0, 15.0, 0.0f}}});
    other.setMuted({true});
    EXPECT_EQ(changed(before, shot(), other.getLocalBounds()), 0);
}

TEST_F(Dome, AStyleChangedAtRunTimeRepaintsTheGround)
{
    const auto before = picture();
    style.outline = juce::Colour(0xffb03030);
    view.styleChanged();
    EXPECT_GT(changed(before, picture(), {side / 2 - 20, 0, 40, 12}), 100) << "the bezel takes the new colour";
}

// The REC blob and its geometry work on the dome too: a drag lands where it is drawn.
TEST_F(Dome, ADragReadsTheDirectionUnderIt)
{
    for (const auto& d : {SphereView::Direction{30.0, 10.0}, {-120.0, 65.0}, {175.0, 0.0}})
    {
        const auto read = view.directionAt(view.pointOf(d.azimuth, d.elevation));
        EXPECT_NEAR(read.azimuth, d.azimuth, 0.2);
        EXPECT_NEAR(read.elevation, d.elevation, 0.2);
    }
}

// A3_SPHERE_PICTURES=<folder>: the dome at LIVE's size and large, and what one repaint costs beside the flat view.
TEST_F(Dome, PicturesAndCostWhenAsked)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("A3_SPHERE_PICTURES", {});
    if (folder.isEmpty())
        GTEST_SKIP() << "A3_SPHERE_PICTURES is not set";
    constexpr int live = 193;
    const auto shown = [&](SphereView& sphere, bool moving) {
        sphere.setTabsShown(false);
        sphere.setBounds(0, 0, live, live);
        sphere.setSelectedStem(moving ? 1 : 3);
        if (!moving)
        {
            sphere.setDirections({{0.0f, 0.0f, 60.0f}, {0.0f, 0.0f, 60.0f}, {-120.0f, -30.0f, 40.0f}, {90.0f, 70.0f, 90.0f}});
            return;
        }
        sphere.setDirections({{5.0f, 4.0f, 50.0f}, {85.0f, 45.0f, 34.0f}, {-90.0f, 20.0f, 40.0f}, {170.0f, 5.0f, 64.0f}});
        std::vector<std::vector<SphereView::TailPoint>> tails(4);
        for (int i = 0; i <= 42; ++i)
        {
            const auto age = 1.0f - (float)i / 42.0f;
            tails[0].push_back({5.0 - 20.0 * age, 4.0, age});
            tails[1].push_back({85.0 - 100.0 * age, 45.0 - 25.0 * age, age});
            tails[2].push_back({-90.0 + 40.0 * age, 20.0 + 40.0 * age, age});
            tails[3].push_back({170.0 + 30.0 * age, 5.0, age});
        }
        sphere.setTails(tails);
        sphere.setMuted({false, false, false, true});
    };
    EditorStyle tunes;
    tunes.sphereLook = SphereLook::dome;
    tunes.selected = tunes.text;
    const EditorStyle flat;
    SphereView moving(tunes), still(tunes), today(flat);
    shown(moving, true);
    shown(still, false);
    shown(today, true);
    constexpr int zoom = 3;
    juce::Image sheet(juce::Image::ARGB, 3 * live * zoom, live * zoom, true, juce::SoftwareImageType());
    juce::Graphics g(sheet);
    g.fillAll(tunes.panel);
    int column = 0;
    for (auto* sphere : {&today, &moving, &still})
        g.drawImageAt(sphere->createComponentSnapshot(sphere->getLocalBounds(), false, (float)zoom, juce::SoftwareImageType()),
                      live * zoom * column++, 0);
    const auto file = juce::File(folder).getChildFile("dome.png");
    file.deleteFile();
    juce::FileOutputStream stream(file);
    ASSERT_TRUE(stream.openedOk());
    ASSERT_TRUE(juce::PNGImageFormat().writeImageToStream(sheet, stream));

    for (auto [name, sphere] : {std::pair{"flat", &today}, std::pair{"dome", &moving}})
    {
        constexpr int paints = 500;
        const auto started = std::chrono::steady_clock::now();
        for (int i = 0; i < paints; ++i)
            sphere->createComponentSnapshot(sphere->getLocalBounds(), false, 1.0f, juce::SoftwareImageType());
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - started;
        std::printf("[ dome cost ] %s: %.3f ms a repaint at %d px\n", name, took.count() / paints, live);
    }
}

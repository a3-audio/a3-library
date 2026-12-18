// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// The sphere view's tests, moved from A³ Tunes (tests/ui/SphereViewTest.cpp and the two sphere-only
// cases of SphereRecTest.cpp) onto plain numbers, plus the style and the directions in degrees.
#include "SphereView.h"

#include <gtest/gtest.h>

#include <cmath>

// The view is a component: it needs JUCE's GUI initialised, no X window.
namespace
{
juce::Image paint(SphereView& view)
{
    view.setBounds(0, 0, 400, 440);
    return view.createComponentSnapshot(view.getLocalBounds(), false, 1.0f);
}

bool near(juce::Colour a, juce::Colour b, int tolerance = 12)
{
    return std::abs(a.getRed() - b.getRed()) + std::abs(a.getGreen() - b.getGreen())
               + std::abs(a.getBlue() - b.getBlue())
           < tolerance;
}

juce::Colour pixelAt(const juce::Image& image, juce::Point<float> p)
{
    return image.getPixelAt(juce::roundToInt(p.x), juce::roundToInt(p.y));
}

int pixelsNear(const juce::Image& image, juce::Rectangle<int> area, juce::Colour colour)
{
    int count = 0;
    area = area.getIntersection(image.getBounds());
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            count += near(image.getPixelAt(x, y), colour, 30) ? 1 : 0;
    return count;
}

int pixelsChanged(const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area)
{
    int changed = 0;
    area = area.getIntersection(a.getBounds());
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            changed += near(a.getPixelAt(x, y), b.getPixelAt(x, y)) ? 0 : 1;
    return changed;
}

StemDirection direction(float azimuth, float elevation, float width = 60.0f)
{
    return {azimuth, elevation, width};
}

const std::vector<StemDirection> fourApart{direction(0.0f, 0.0f), direction(90.0f, 0.0f), direction(-90.0f, 30.0f),
                                           direction(180.0f, 60.0f)};

// Colours far from the defaults and from each other, so a sample can only match the field it reads.
EditorStyle loudStyle()
{
    EditorStyle style;
    style.background = juce::Colour(0xff102080);
    style.panel = juce::Colour(0xff206020);
    style.text = juce::Colour(0xffffff00);
    style.selected = juce::Colour(0xff00ffff);
    style.rec = juce::Colour(0xffff00ff);
    style.stems = {juce::Colour(0xffff0000), juce::Colour(0xff00ff00), juce::Colour(0xffffffff),
                   juce::Colour(0xff808080)};
    return style;
}
// Away from the grid's rings (0, 30, 60 degrees up) and axes, so a sample there sees one stem over
// the ground and nothing else.
const std::vector<StemDirection> offTheGrid{direction(45.0f, 15.0f), direction(110.0f, 45.0f),
                                            direction(-45.0f, 75.0f), direction(-135.0f, 15.0f)};
} // namespace

TEST(SphereView, PaintsFourStemsAtTheirPoses)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.setDirections(fourApart);
    const auto image = paint(view);
    for (int s = 0; s < 4; ++s)
    {
        const auto& p = fourApart[(size_t)s];
        const auto at = view.pointOf(p.azimuth, p.elevation);
        EXPECT_TRUE(view.sphereArea().contains(at)) << "stem " << s;
        EXPECT_TRUE(near(pixelAt(image, at), style.stem(s))) << "stem " << s << " at " << at.toString();
    }
    // Front is up, left is left, as StemDeck's sphere (StemViewer) shows it.
    const auto centre = view.sphereArea().getCentre();
    EXPECT_LT(view.pointOf(0.0, 0.0).y, centre.y);
    EXPECT_LT(view.pointOf(90.0, 0.0).x, centre.x);
    EXPECT_NEAR(view.pointOf(0.0, 90.0).getDistanceFrom(centre), 0.0f, 1.0f) << "straight up is the middle";
}

TEST(SphereView, SelectedStemHighlighted)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.setDirections(fourApart);
    view.setSelectedStem(1);
    const auto image = paint(view);
    const auto around = [&view](int s) {
        const auto& p = fourApart[(size_t)s];
        return juce::Rectangle<float>(60.0f, 60.0f).withCentre(view.pointOf(p.azimuth, p.elevation)).toNearestInt();
    };
    EXPECT_GT(pixelsNear(image, around(1), style.selected), 20);
    EXPECT_EQ(pixelsNear(image, around(2), style.selected), 0);
    EXPECT_EQ(pixelsNear(image, around(3), style.selected), 0);
}

TEST(SphereView, SideViewUsesElevation)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.setDirections({direction(0.0f, 0.0f), direction(0.0f, 60.0f), direction(180.0f, -30.0f)});
    view.setView(SphereView::View::side);
    EXPECT_EQ(view.view(), SphereView::View::side);
    const auto image = paint(view);

    const auto level = view.pointOf(0.0, 0.0), up = view.pointOf(0.0, 60.0), behindBelow = view.pointOf(180.0, -30.0);
    EXPECT_LT(up.y, level.y) << "higher is higher";
    EXPECT_GT(behindBelow.y, level.y);
    EXPECT_GT(level.x, behindBelow.x) << "front to the right, behind to the left";
    EXPECT_TRUE(near(pixelAt(image, level), style.stem(0)));
    EXPECT_TRUE(near(pixelAt(image, up), style.stem(1)));
}

TEST(SphereView, TiltViewShowsBothDirectionAndHeight)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    // Not fourApart: from behind and above, (180, 60) lands where (0, 0) does.
    view.setDirections({direction(0.0f, 0.0f), direction(90.0f, 0.0f), direction(-90.0f, 0.0f), direction(0.0f, 60.0f)});
    view.setView(SphereView::View::tilt);
    const auto image = paint(view);
    EXPECT_LT(view.pointOf(0.0, 60.0).y, view.pointOf(0.0, 0.0).y);
    EXPECT_LT(view.pointOf(90.0, 0.0).x, view.pointOf(-90.0, 0.0).x);
    EXPECT_TRUE(near(pixelAt(image, view.pointOf(0.0, 0.0)), style.stem(0)));
}

TEST(SphereView, TheTabsSwitchTheView)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.pressView(SphereView::View::tilt);
    EXPECT_EQ(view.view(), SphereView::View::tilt);
    view.pressView(SphereView::View::top);
    EXPECT_EQ(view.view(), SphereView::View::top);
}

TEST(SphereView, ATrailIsDrawnForThePath)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.setDirections(fourApart);
    const auto bare = paint(view);
    view.setTrail({{30.0, 10.0}, {60.0, 10.0}, {90.0, 40.0}});
    const auto withTrail = paint(view);
    const auto area = juce::Rectangle<float>(view.pointOf(30.0, 10.0), view.pointOf(90.0, 40.0)).expanded(4.0f);
    EXPECT_GT(pixelsChanged(bare, withTrail, area.toNearestInt()), 30);
}

// From A³ Tunes' SphereRec suite: the blob is the view's, so its tests came with it.
TEST(SphereView, RecOffDoesNotEdit)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.setBounds(0, 0, 400, 440);
    int calls = 0;
    view.onBlob = [&calls](SphereView::Blob, SphereView::Direction) { ++calls; };
    const auto centre = view.sphereArea().getCentre();
    view.dragBlob(SphereView::Blob::down, centre);
    view.dragBlob(SphereView::Blob::move, centre.translated(10.0f, 0.0f));
    view.dragBlob(SphereView::Blob::up, centre.translated(10.0f, 0.0f));
    EXPECT_EQ(calls, 0);

    view.setRecArmed(true);
    view.dragBlob(SphereView::Blob::down, centre);
    view.dragBlob(SphereView::Blob::move, centre.translated(10.0f, 0.0f));
    view.dragBlob(SphereView::Blob::up, centre.translated(10.0f, 0.0f));
    EXPECT_EQ(calls, 3);
}

TEST(SphereView, TheBlobLandsWhereItIsDrawn)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.setBounds(0, 0, 400, 440);
    view.setDirections({direction(0.0f, 0.0f)});
    view.setSelectedStem(0);
    for (const auto shown : {SphereView::View::top, SphereView::View::side, SphereView::View::tilt})
    {
        view.setView(shown);
        for (const auto& [azimuth, elevation] : std::vector<std::pair<double, double>>{{30.0, 20.0}, {-120.0, 45.0}})
        {
            if (shown == SphereView::View::side && azimuth > 0.0)
                continue; // a stem straight ahead counts as on the right, the near half
            if (shown == SphereView::View::tilt && std::abs(azimuth) > 90.0)
                continue; // the blob stays on the half the stem is on: the front
            const auto found = view.directionAt(view.pointOf(azimuth, elevation));
            EXPECT_NEAR(found.azimuth, azimuth, 0.5) << (int)shown;
            EXPECT_NEAR(found.elevation, elevation, 0.5) << (int)shown;
        }
    }
}

TEST(SphereView, StyleColoursAreUsed)
{
    juce::ScopedJuceInitialiser_GUI init;
    auto style = loudStyle();
    SphereView view(style);
    view.setDirections(offTheGrid);
    view.setSelectedStem(0);
    view.setRecArmed(true);
    view.setBounds(0, 0, 400, 440);
    const auto blobAt = view.pointOf(-45.0, 20.0);
    view.dragBlob(SphereView::Blob::down, blobAt); // held: drawn until the release

    const auto check = [&view, &blobAt](const EditorStyle& expected) {
        const auto image = view.createComponentSnapshot(view.getLocalBounds(), false, 1.0f);
        const auto area = view.sphereArea();
        EXPECT_TRUE(near(image.getPixelAt(2, 435), expected.panel)) << "panel, outside the disc";
        // Inside the disc, between the grid rings and away from every stem: the ground.
        EXPECT_TRUE(near(pixelAt(image, view.pointOf(135.0, 45.0)), expected.background)) << "background";
        // The selected stem 0 in full, the others pale (Task 5.5).
        for (int s = 0; s < 4; ++s)
        {
            const auto& p = offTheGrid[(size_t)s];
            const auto shown = s == 0 ? expected.stem(s) : expected.background.overlaidWith(expected.otherStem(s));
            EXPECT_TRUE(near(pixelAt(image, view.pointOf(p.azimuth, p.elevation)), shown)) << "stem " << s;
        }
        const auto& selected = offTheGrid[0];
        const auto selectedAround = juce::Rectangle<float>(60.0f, 60.0f)
                                        .withCentre(view.pointOf(selected.azimuth, selected.elevation))
                                        .toNearestInt();
        EXPECT_GT(pixelsNear(image, selectedAround, expected.selected), 20) << "selected ring";
        const auto blobAround = juce::Rectangle<float>(60.0f, 60.0f).withCentre(blobAt).toNearestInt();
        EXPECT_GT(pixelsNear(image, blobAround, expected.rec), 20) << "blob";
        // JUCE's V4 key draws its on colour at 0.9 saturation (without keyboard focus). Before Task
        // 5.5 this sample also caught the selected ring of a stem straight ahead, which reaches
        // above the sphere's area; the stems now sit off the rim, so it sees the tab alone.
        const auto tab = expected.selected.withMultipliedSaturation(0.9f);
        EXPECT_GT(pixelsNear(image, image.getBounds().withHeight((int)area.getY()), tab), 20)
            << "the shown view's tab";
    };
    check(style);

    // A skin switch at run time: the owner changes the style and says so; nothing stays stale.
    style.panel = juce::Colour(0xff602020);
    style.background = juce::Colour(0xff303030);
    style.selected = juce::Colour(0xffff8000);
    style.rec = juce::Colour(0xff0080ff);
    style.stems = {juce::Colour(0xff00ffff), juce::Colour(0xffffff00), juce::Colour(0xffff00ff),
                   juce::Colour(0xff000000)};
    view.styleChanged();
    check(style);
}


// Plan 11, Task 5.5: the editor edits one stem; the sphere still shows all four, the others pale.
TEST(SphereView, SphereDrawsSelectedFullAndOthersPale)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto style = loudStyle();
    SphereView view(style);
    view.setDirections(offTheGrid);
    view.setSelectedStem(1);
    const auto image = paint(view);
    for (int s = 0; s < 4; ++s)
    {
        const auto& p = offTheGrid[(size_t)s];
        const auto seen = pixelAt(image, view.pointOf(p.azimuth, p.elevation));
        const auto expected = s == 1 ? style.stem(s) : style.background.overlaidWith(style.otherStem(s));
        EXPECT_TRUE(near(seen, expected)) << "stem " << s << " drew " << seen.toDisplayString(false) << ", not "
                                          << expected.toDisplayString(false);
        if (s != 1)
            EXPECT_FALSE(near(seen, style.stem(s), 60)) << "stem " << s << " is pale, not full";
    }

    // A pale stem has no width: its L and R are not drawn, however wide it is.
    const auto narrow = paint(view);
    auto wide = offTheGrid;
    wide[3].width = 120.0f;
    view.setDirections(wide);
    const auto widened = paint(view);
    const auto& pale = offTheGrid[3];
    for (const auto side : {-60.0f, 60.0f})
    {
        const auto around = juce::Rectangle<float>(30.0f, 30.0f)
                                .withCentre(view.pointOf(pale.azimuth + side, pale.elevation))
                                .toNearestInt();
        EXPECT_EQ(pixelsChanged(narrow, widened, around), 0) << "a pale stem's side at " << side;
    }
}

TEST(SphereView, SelectedStemShowsPathOthersDont)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto style = loudStyle();
    SphereView view(style);
    view.setDirections(offTheGrid);
    const std::vector<SphereView::Direction> first{{10.0, 5.0}, {40.0, 5.0}, {70.0, 20.0}, {90.0, 35.0}};
    const std::vector<SphereView::Direction> second{{-100.0, 40.0}, {-130.0, 35.0}, {-160.0, 45.0}, {-175.0, 60.0}};
    const auto areaOf = [&view](const std::vector<SphereView::Direction>& path) {
        juce::Array<juce::Point<float>> points;
        for (const auto& point : path)
            points.add(view.pointOf(point.azimuth, point.elevation));
        return juce::Rectangle<float>::findAreaContainingPoints(points.getRawDataPointer(), points.size())
            .expanded(4.0f)
            .toNearestInt();
    };

    for (const auto selected : {1, 2})
    {
        view.setSelectedStem(selected);
        view.setTrails({});
        const auto bare = paint(view);
        view.setTrails({{}, first, second, {}});
        const auto withTrails = paint(view);
        const auto& shown = selected == 1 ? first : second;
        const auto& hidden = selected == 1 ? second : first;
        EXPECT_GT(pixelsChanged(bare, withTrails, areaOf(shown)), 30) << "the selected stem " << selected << "'s path";
        EXPECT_EQ(pixelsChanged(bare, withTrails, areaOf(hidden)), 0) << "another stem's path, with " << selected;
    }
}

TEST(SphereView, ScaleChangesTheBlobSize)
{
    juce::ScopedJuceInitialiser_GUI init;
    auto style = loudStyle();
    SphereView view(style);
    view.setBounds(0, 0, 400, 440);
    view.setRecArmed(true);
    const auto at = view.pointOf(-45.0, 20.0);
    const auto blobPixels = [&] {
        view.dragBlob(SphereView::Blob::down, at);
        const auto image = view.createComponentSnapshot(view.getLocalBounds(), false, 1.0f);
        view.dragBlob(SphereView::Blob::up, at);
        return pixelsNear(image, image.getBounds(), style.rec);
    };
    const auto normal = blobPixels();
    style.scale = 2.0f;
    view.styleChanged();
    const auto doubled = blobPixels();
    EXPECT_GT(normal, 20);
    // Twice the radius: the ring's area grows by about four (its stroke grows with it).
    EXPECT_GT(doubled, 3 * normal) << normal << " -> " << doubled;
    EXPECT_LT(doubled, 6 * normal) << normal << " -> " << doubled;
}

TEST(SphereView, DirectionsAreDegreesAndWidthDrawsASpan)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto style = loudStyle();
    SphereView view(style);
    view.setBounds(0, 0, 400, 440);
    const auto centre = view.sphereArea().getCentre();
    const auto rim = view.pointOf(0.0, 0.0).getDistanceFrom(centre);

    // Degrees: 90 is a quarter turn to the left on the horizon (the rim), 45 up is half way in.
    const auto left = view.pointOf(90.0, 0.0);
    EXPECT_NEAR(left.x, centre.x - rim, 1.0f);
    EXPECT_NEAR(left.y, centre.y, 1.0f);
    EXPECT_NEAR(view.pointOf(0.0, 45.0).getDistanceFrom(centre), rim / 2.0f, 1.0f);
    view.setDirections({direction(90.0f, 0.0f, 0.0f)});
    EXPECT_TRUE(near(pixelAt(paint(view), left), style.stem(0))) << "the stem is drawn at 90 degrees";

    // The selected stem's width is drawn as its L and R either side: 120 degrees wide puts them at
    // +-60 on the horizon; a width of 0 draws nothing there.
    view.setSelectedStem(0);
    view.setDirections({direction(0.0f, 0.0f, 0.0f)});
    const auto narrow = paint(view);
    view.setDirections({direction(0.0f, 0.0f, 120.0f)});
    const auto wide = paint(view);
    for (const auto side : {60.0, -60.0})
    {
        const auto around = juce::Rectangle<float>(30.0f, 30.0f).withCentre(view.pointOf(side, 0.0)).toNearestInt();
        EXPECT_GT(pixelsChanged(narrow, wide, around), 20) << "a side at " << side;
    }
    const auto behind = juce::Rectangle<float>(30.0f, 30.0f).withCentre(view.pointOf(180.0, 0.0)).toNearestInt();
    EXPECT_EQ(pixelsChanged(narrow, wide, behind), 0) << "nothing behind";
}

namespace
{
// A box around where IEM puts a stem's L (side +1) or R (side -1) in the view's current projection.
juce::Rectangle<int> aroundSide(const SphereView& view, const StemDirection& stem, double side, float box = 24.0f)
{
    const auto channel = StemViewer::channelOf({stem.azimuth, stem.elevation, stem.width}, side);
    return juce::Rectangle<float>(box, box).withCentre(view.pointOf(channel.azimuth, channel.elevation)).toNearestInt();
}

// Stem `s` wide, every other stem as it was: what changes is s's pair alone.
std::vector<StemDirection> widened(std::vector<StemDirection> stems, int s, float width)
{
    stems[(size_t)s].width = width;
    return stems;
}

// Apart in every view, the far side included, and away from each other's L and R at 90 wide.
const std::vector<StemDirection> spread{direction(30.0f, 10.0f), direction(130.0f, 50.0f), direction(-60.0f, 20.0f),
                                        direction(-150.0f, 40.0f)};
} // namespace

// The editor's viewers (A³ Tunes, 2026-12-18): "for all blobs the width must always be visible" —
// with nothing selected every stem shows its L and R, in the top, the side and the tilt view alike.
TEST(SphereView, AskedForAllWidthsEveryStemShowsItsPairInEveryView)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto style = loudStyle();
    SphereView view(style);
    view.setAllWidthsShown(true);
    for (const auto shown : {SphereView::View::top, SphereView::View::side, SphereView::View::tilt})
    {
        view.setView(shown);
        for (int s = 0; s < 4; ++s)
        {
            view.setDirections(widened(spread, s, 0.0f));
            const auto narrow = paint(view);
            view.setDirections(widened(spread, s, 90.0f));
            const auto wide = paint(view);
            for (const auto side : {1.0, -1.0})
                EXPECT_GT(pixelsChanged(narrow, wide, aroundSide(view, widened(spread, s, 90.0f)[(size_t)s], side)), 20)
                    << "view " << (int)shown << ", stem " << s << ", side " << side;
        }
    }
}

// Asked for all widths, a selected stem still stands out: its pair is drawn exactly as without the
// request, the others' pairs only in their pale colour.
TEST(SphereView, AskedForAllWidthsTheSelectedStemsPairIsUnchangedAndTheOthersPale)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto style = loudStyle();
    SphereView view(style);
    view.setDirections(widened(spread, 1, 90.0f));
    view.setSelectedStem(1);
    const auto alone = paint(view);
    view.setAllWidthsShown(true);
    const auto all = paint(view);
    const auto& selected = widened(spread, 1, 90.0f)[1];
    for (const auto side : {1.0, -1.0})
        EXPECT_EQ(pixelsChanged(alone, all, aroundSide(view, selected, side, 16.0f)), 0) << "the selected's side " << side;

    // A pale stem's pair is there, and never in its full colour.
    const auto& pale = spread[2];
    for (const auto side : {1.0, -1.0})
    {
        const auto box = aroundSide(view, pale, side);
        EXPECT_GT(pixelsChanged(alone, all, box), 10) << "the pale stem's side " << side;
        EXPECT_EQ(pixelsNear(all, box, style.stem(2)), 0) << "the pale stem's side " << side << " is pale";
    }
}

// Not asked (StemDeck's sheet): as before, only the selected stem's pair, and only from above.
TEST(SphereView, NotAskedOnlyTheSelectedStemShowsItsPairAndOnlyFromAbove)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto style = loudStyle();
    SphereView view(style);
    view.setSelectedStem(1);
    for (const auto shown : {SphereView::View::side, SphereView::View::tilt})
    {
        view.setView(shown);
        view.setDirections(widened(spread, 1, 0.0f));
        const auto narrow = paint(view);
        view.setDirections(widened(spread, 1, 90.0f));
        const auto wide = paint(view);
        for (const auto side : {1.0, -1.0})
            EXPECT_EQ(pixelsChanged(narrow, wide, aroundSide(view, widened(spread, 1, 90.0f)[1], side)), 0)
                << "view " << (int)shown << ", side " << side;
    }
}

// The recorder's snap grid (plan 11, Task 6.4): where a recorded point can land along the selected
// stem's path, one mark per grid step; the host computes the directions. While snap is off the host
// gives none and the sphere draws nothing for it.
TEST(SphereView, SnapGridDrawnInTheSphere)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto style = loudStyle();
    SphereView view(style);
    view.setDirections(offTheGrid);
    view.setSelectedStem(0);
    const auto bare = paint(view);
    view.setSnapMarks({});
    EXPECT_EQ(pixelsChanged(bare, paint(view), view.getLocalBounds()), 0) << "no marks: nothing drawn";

    const std::vector<SphereView::Direction> marks{{20.0, 20.0}, {50.0, 40.0}, {-70.0, 50.0}};
    view.setSnapMarks(marks);
    EXPECT_EQ(view.snapMarksShown(), 3u);
    const auto withMarks = paint(view);
    for (const auto& mark : marks)
    {
        const auto around = juce::Rectangle<float>(12.0f, 12.0f).withCentre(view.pointOf(mark.azimuth, mark.elevation));
        EXPECT_GT(pixelsChanged(bare, withMarks, around.toNearestInt()), 6) << "a mark at " << mark.azimuth;
        // The text colour at the mark's alpha over the sphere's ground.
        const auto ink = style.background.overlaidWith(style.text.withAlpha(0.8f));
        EXPECT_GT(pixelsNear(withMarks, around.toNearestInt(), ink), 3) << "in the style's text colour";
    }
    const auto away = juce::Rectangle<float>(12.0f, 12.0f).withCentre(view.pointOf(-160.0, 20.0)).toNearestInt();
    EXPECT_EQ(pixelsChanged(bare, withMarks, away), 0) << "nothing where no mark is";

    view.setSnapMarks({});
    EXPECT_EQ(pixelsChanged(bare, paint(view), view.getLocalBounds()), 0) << "snap off again: gone";
}

// A host that lays out its own view keys (StemDeck's sheet, fingertip-sized) hides the view's tabs;
// the sphere then takes the whole height.
TEST(SphereView, TabsCanBeLeftToTheHost)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    SphereView view(style);
    view.setBounds(0, 0, 300, 300);
    const auto withTabs = view.sphereArea();
    EXPECT_LT(withTabs.getHeight(), 300.0f);
    view.setTabsShown(false);
    const auto bare = view.sphereArea();
    // The whole height, less the room the marks at the rim need (WithoutTabsTheMarksAtTheRimStayInside).
    EXPECT_GT(bare.getHeight(), 0.85f * 300.0f);
    EXPECT_FLOAT_EQ(bare.getWidth(), bare.getHeight());
    EXPECT_EQ(bare.getCentre(), view.getLocalBounds().toFloat().getCentre());
    for (int i = 0; i < view.getNumChildComponents(); ++i)
        EXPECT_FALSE(view.getChildComponent(i)->isVisible()) << "tab " << i;
    view.pressView(SphereView::View::side);
    EXPECT_EQ(view.view(), SphereView::View::side) << "the view still switches by its call";
    view.setTabsShown(true);
    EXPECT_EQ(view.sphereArea(), withTabs);
}

// Without the tabs nothing stands between the rim and the component's edge: the selected stem's ring
// at the front (the rim's top in the top view) must still be drawn whole.
TEST(SphereView, WithoutTabsTheMarksAtTheRimStayInside)
{
    juce::ScopedJuceInitialiser_GUI init;
    auto style = loudStyle();
    style.scale = 1.3f; // StemDeck's touch sheet
    SphereView view(style);
    view.setTabsShown(false);
    view.setDirections({direction(0.0f, 0.0f), direction(180.0f, 0.0f), direction(90.0f, 0.0f), direction(-90.0f, 0.0f)});
    view.setSelectedStem(0);
    view.setBounds(0, 0, 335, 335); // square, as the sheet gives it
    const auto image = view.createComponentSnapshot(view.getLocalBounds(), false, 1.0f);
    const auto edgeRows = juce::Rectangle<int>(0, 0, image.getWidth(), 2);
    EXPECT_EQ(pixelsNear(image, edgeRows, style.selected), 0) << "the ring is not cut at the top";
    EXPECT_EQ(pixelsNear(image, edgeRows.withY(image.getHeight() - 2), style.stem(1)), 0) << "nor the dot behind";
    const auto top = view.pointOf(0.0, 0.0);
    EXPECT_GT(pixelsNear(image, juce::Rectangle<float>(80.0f, 80.0f).withCentre(top).toNearestInt(), style.selected), 20)
        << "the ring is drawn";
}

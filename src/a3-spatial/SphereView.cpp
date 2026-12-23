// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "SphereView.h"

#include "DomePaint.h"
#include "DomeProjection.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace
{
constexpr int tabGroup = 21;
const char* const tabNames[] = {"Top", "Side", "3D tilt"};
// Shares: of the component's height, and of the sphere's radius.
constexpr float tabShare = 0.08f;
constexpr float dotShare = 0.07f, ringShare = 1.6f, farDotShare = 0.75f;
// As StemViewer draws its grid and pair (StemViewer.cpp).
constexpr float gridAlpha = 0.18f, pairAlpha = 0.5f, trailAlpha = 0.85f;
constexpr double tiltDegrees = 60.0; // from the top view towards a view from behind
constexpr float blobShare = 0.11f;    // of the sphere's radius
constexpr float blobFillAlpha = 0.25f;
constexpr float snapMarkShare = 0.022f; // of the sphere's radius
constexpr float snapMarkAlpha = 0.8f;
// What the selected ring reaches beyond the rim, of the sphere's side (StemViewer keeps a little
// of it inside already): dotShare x ringShare of a radius about half the side.
constexpr float rimShare = 0.5f * dotShare * ringShare;

double degrees(double radiansValue)
{
    return radiansValue * 180.0 / juce::MathConstants<double>::pi;
}

double radians(double degrees)
{
    return degrees * juce::MathConstants<double>::pi / 180.0;
}

struct Vector
{
    double x, y, z; // x front, y left, z up (StemViewer's axes)
};

Vector vectorOf(double azimuth, double elevation)
{
    const auto a = radians(azimuth), e = radians(elevation);
    return {std::cos(e) * std::cos(a), std::cos(e) * std::sin(a), std::sin(e)};
}

bool sameTails(const std::vector<std::vector<SphereView::TailPoint>>& a, const std::vector<std::vector<SphereView::TailPoint>>& b)
{
    const auto samePoint = [](const SphereView::TailPoint& p, const SphereView::TailPoint& q) {
        return juce::exactlyEqual(p.azimuth, q.azimuth) && juce::exactlyEqual(p.elevation, q.elevation)
               && juce::exactlyEqual(p.age, q.age);
    };
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [&samePoint](const auto& p, const auto& q) {
        return std::equal(p.begin(), p.end(), q.begin(), q.end(), samePoint);
    });
}

bool sameDirections(const std::vector<StemDirection>& a, const std::vector<StemDirection>& b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const StemDirection& p, const StemDirection& q) {
        return juce::exactlyEqual(p.azimuth, q.azimuth) && juce::exactlyEqual(p.elevation, q.elevation)
               && juce::exactlyEqual(p.width, q.width);
    });
}
} // namespace

SphereView::SphereView(const EditorStyle& editorStyle) : style(editorStyle)
{
    for (int i = 0; i < 3; ++i)
    {
        tabs[i].setButtonText(tabNames[i]);
        tabs[i].setRadioGroupId(tabGroup);
        tabs[i].setClickingTogglesState(true);
        tabs[i].onClick = [this, i] { pressView((View)i); };
        addAndMakeVisible(tabs[i]);
    }
    styleChanged();
    showTabs();
}

void SphereView::styleChanged()
{
    for (auto& tab : tabs)
    {
        tab.setColour(juce::TextButton::buttonOnColourId, style.selected);
        tab.setColour(juce::TextButton::textColourOnId, style.background);
    }
    domeGround = {};
    fitTopView();
    repaint();
}

// The style's scale, never below a hair: a zero would make every mark vanish.
float SphereView::markScale() const
{
    return std::max(0.1f, style.scale);
}

void SphereView::setDirections(std::vector<StemDirection> newDirections)
{
    if (sameDirections(directions, newDirections))
        return;
    directions = std::move(newDirections);
    repaint();
}

void SphereView::setSelectedStem(int stem)
{
    if (stem == selectedStem)
        return;
    selectedStem = stem;
    repaint();
}

void SphereView::setAllWidthsShown(bool shown)
{
    allWidths = shown;
    repaint();
}

void SphereView::setTrail(std::vector<Direction> newTrail)
{
    trail = std::move(newTrail);
    repaint();
}

void SphereView::setTrails(std::vector<std::vector<Direction>> newTrails)
{
    stemTrails = std::move(newTrails);
    repaint();
}

void SphereView::setTails(std::vector<std::vector<TailPoint>> newTails)
{
    if (sameTails(tails, newTails))
        return;
    tails = std::move(newTails);
    repaint();
}

void SphereView::setMuted(std::vector<bool> newMuted)
{
    if (muted == newMuted)
        return;
    muted = std::move(newMuted);
    repaint();
}

bool SphereView::domeShown() const
{
    return style.sphereLook == SphereLook::dome && shownView == View::top;
}

void SphereView::setView(View newView)
{
    shownView = newView;
    fitTopView();
    showTabs();
    repaint();
}

void SphereView::setTabsShown(bool shown)
{
    tabsShown = shown;
    for (auto& tab : tabs)
        tab.setVisible(shown);
    resized();
    repaint();
}

void SphereView::setSnapMarks(std::vector<Direction> marks)
{
    snapMarks = std::move(marks);
    repaint();
}

// Small dots in the text colour along the path, under the stems: the grid is information about
// where points land, so it reads as structure, never as a stem.
void SphereView::paintSnapMarks(juce::Graphics& g) const
{
    if (snapMarks.empty())
        return;
    const auto size = radius() * snapMarkShare * markScale();
    g.setColour(style.text.withAlpha(snapMarkAlpha));
    for (const auto& mark : snapMarks)
        g.fillEllipse(juce::Rectangle<float>(2.0f * size, 2.0f * size).withCentre(pointOf(mark.azimuth, mark.elevation)));
}

void SphereView::pressView(View newView)
{
    setView(newView);
}

void SphereView::showTabs()
{
    tabs[(int)shownView].setToggleState(true, juce::dontSendNotification);
}

juce::Rectangle<float> SphereView::sphereArea() const
{
    auto area = getLocalBounds().toFloat();
    if (tabsShown)
        area.removeFromTop((float)getHeight() * tabShare);
    auto side = std::min(area.getWidth(), area.getHeight());
    // Without the tabs nothing keeps the rim off the edge: room for the selected ring at the rim. The dome's
    // horizon lies inside its bezel, which may touch the edge.
    if (!tabsShown && !domeShown())
        side /= 1.0f + 2.0f * rimShare * markScale();
    return area.withSizeKeepingCentre(side, side);
}

// The disc radius of StemDeck's view, so all three views share its rim.
float SphereView::radius() const
{
    if (domeShown())
        return sphereArea().getWidth() / 2.0f * dome::horizonShare;
    const auto local = topView.getLocalBounds().toFloat();
    return topView.pointOf(0.0f, 0.0f).getDistanceFrom(local.getCentre());
}

SphereView::Projected SphereView::project(double azimuth, double elevation) const
{
    const auto area = sphereArea();
    if (domeShown())
        return {area.getCentre() + dome::at(azimuth, elevation) * radius(), 1.0f};
    if (shownView == View::top)
        return {topView.pointOf((float)azimuth, (float)elevation) + area.getTopLeft(), 1.0f};

    const auto centre = area.getCentre();
    const auto r = (double)radius();
    const auto v = vectorOf(azimuth, elevation);
    if (shownView == View::side)
        return {centre + juce::Point<float>((float)(r * v.x), (float)(-r * v.z)), (float)-v.y};

    const auto t = radians(tiltDegrees);
    const auto up = v.x * std::cos(t) + v.z * std::sin(t);
    return {centre + juce::Point<float>((float)(-r * v.y), (float)(-r * up)),
            (float)(-v.x * std::sin(t) + v.z * std::cos(t))};
}

juce::Point<float> SphereView::pointOf(double azimuth, double elevation) const
{
    return project(azimuth, elevation).point;
}

// Whether the selected stem is on the near half of the side or tilt view (none selected: near).
bool SphereView::nearSideOfSelected() const
{
    if (selectedStem < 0 || selectedStem >= (int)directions.size())
        return true;
    const auto& pose = directions[(size_t)selectedStem];
    return project(pose.azimuth, pose.elevation).depth >= 0.0f;
}

SphereView::Direction SphereView::directionAt(juce::Point<float> point) const
{
    const auto centre = sphereArea().getCentre();
    const auto r = (double)radius();
    if (r <= 0.0)
        return {};
    auto across = (double)(point.x - centre.x) / r, up = (double)(centre.y - point.y) / r;
    const auto length = std::hypot(across, up);
    if (length > 1.0)
    {
        across /= length;
        up /= length;
    }
    if (shownView == View::top)
    {
        // StemViewer: the distance from the middle is 90 minus the elevation, front up, left left.
        const auto elevation = 90.0 * (1.0 - std::min(1.0, length));
        return {degrees(std::atan2(-across, up)), elevation};
    }
    const auto depth = std::sqrt(std::max(0.0, 1.0 - across * across - up * up)) * (nearSideOfSelected() ? 1.0 : -1.0);
    Vector v{};
    if (shownView == View::side)
        v = {across, -depth, up};
    else
    {
        // The tilt's projection turned back: screen up and depth are the view's two axes.
        const auto t = radians(tiltDegrees);
        v = {up * std::cos(t) - depth * std::sin(t), -across, up * std::sin(t) + depth * std::cos(t)};
    }
    return {degrees(std::atan2(v.y, v.x)), degrees(std::asin(juce::jlimit(-1.0, 1.0, v.z)))};
}

void SphereView::setRecArmed(bool shouldBeArmed)
{
    armed = shouldBeArmed;
    if (!armed)
        blob.reset();
    repaint();
}

void SphereView::dragBlob(Blob phase, juce::Point<float> point)
{
    if (!armed)
        return;
    if (phase == Blob::down && !sphereArea().expanded(radius() * blobShare * markScale()).contains(point))
        return;
    if (phase != Blob::down && !blob)
        return;
    blob = point;
    if (phase == Blob::up)
        blob.reset();
    repaint();
    if (onBlob)
        onBlob(phase, directionAt(point));
}

void SphereView::mouseDown(const juce::MouseEvent& e)
{
    dragBlob(Blob::down, e.position);
}

void SphereView::mouseDrag(const juce::MouseEvent& e)
{
    dragBlob(Blob::move, e.position);
}

void SphereView::mouseUp(const juce::MouseEvent& e)
{
    dragBlob(Blob::up, e.position);
}

void SphereView::paintBlob(juce::Graphics& g) const
{
    if (!blob)
        return;
    const auto direction = directionAt(*blob);
    const auto at = pointOf(direction.azimuth, direction.elevation);
    const auto size = radius() * blobShare * markScale();
    const auto area = juce::Rectangle<float>(2.0f * size, 2.0f * size).withCentre(at);
    g.setColour(style.rec.withAlpha(blobFillAlpha));
    g.fillEllipse(area);
    g.setColour(style.rec);
    g.drawEllipse(area, std::max(1.5f, size * 0.18f));
}

void SphereView::paint(juce::Graphics& g)
{
    if (domeShown())
        paintDome(g);
    else
        paintFlat(g);
    paintBlob(g);
}

void SphereView::paintDome(juce::Graphics& g)
{
    const auto area = sphereArea();
    const auto density = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto pixels = juce::roundToInt(area.getWidth() * density);
    if (pixels <= 0)
        return;
    if (domeGround.getWidth() != pixels)
    {
        domeGround = juce::Image(juce::Image::ARGB, pixels, pixels, true);
        juce::Graphics ground(domeGround);
        dome::paintGround(ground, domeGround.getBounds().toFloat(), style);
    }
    g.setOpacity(1.0f);
    g.drawImage(domeGround, area);
    paintTrail(g, trail);
    if (selectedStem >= 0 && selectedStem < (int)stemTrails.size())
        paintTrail(g, stemTrails[(size_t)selectedStem]);
    paintSnapMarks(g);
    dome::paintStems(g, area, style, {directions, tails, muted, selectedStem});
}

void SphereView::paintFlat(juce::Graphics& g)
{
    g.fillAll(style.panel);
    const auto area = sphereArea();
    const auto r = radius();
    g.setColour(style.background);
    g.fillEllipse(juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(area.getCentre()));
    paintGrid(g);
    paintTrail(g, trail);
    if (selectedStem >= 0 && selectedStem < (int)stemTrails.size())
        paintTrail(g, stemTrails[(size_t)selectedStem]);
    paintSnapMarks(g);

    // Far side first, so a stem in front covers one behind; the selected stem last of all, so no
    // pale stem lies over the one in full.
    std::vector<int> order((size_t)directions.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [this](int a, int b) {
        if ((a == selectedStem) != (b == selectedStem))
            return b == selectedStem;
        const auto da = project(directions[(size_t)a].azimuth, directions[(size_t)a].elevation).depth;
        const auto db = project(directions[(size_t)b].azimuth, directions[(size_t)b].elevation).depth;
        return da < db;
    });
    for (auto stem : order)
        paintStem(g, stem);
}

void SphereView::paintGrid(juce::Graphics& g) const
{
    const auto centre = sphereArea().getCentre();
    const auto r = radius();
    const auto stroke = std::max(1.0f, r * 0.01f * markScale());
    g.setColour(style.text.withAlpha(gridAlpha));
    g.drawEllipse(juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(centre), stroke);
    for (const double elevation : {0.0, 30.0, 60.0})
    {
        const auto e = radians(elevation);
        switch (shownView)
        {
        case View::top:
        {
            const auto ring = r * (float)(90.0 - elevation) / 90.0f;
            g.drawEllipse(juce::Rectangle<float>(2.0f * ring, 2.0f * ring).withCentre(centre), stroke);
            break;
        }
        case View::side:
        {
            const auto half = r * (float)std::cos(e);
            const auto y = centre.y - r * (float)std::sin(e);
            g.drawLine(centre.x - half, y, centre.x + half, y, stroke);
            break;
        }
        case View::tilt:
        {
            const auto t = radians(tiltDegrees);
            const auto across = r * (float)std::cos(e);
            const auto ringCentre = centre.translated(0.0f, -r * (float)(std::sin(e) * std::sin(t)));
            g.drawEllipse(juce::Rectangle<float>(2.0f * across, 2.0f * across * (float)std::cos(t)).withCentre(ringCentre),
                          stroke);
            break;
        }
        }
    }
    // The front-back and left-right axes through the middle, and the front as a dot.
    g.drawLine({pointOf(0.0, 0.0), pointOf(180.0, 0.0)}, stroke);
    g.drawLine({pointOf(90.0, 0.0), pointOf(-90.0, 0.0)}, stroke);
    if (shownView == View::side)
        g.drawLine({pointOf(0.0, 90.0), pointOf(0.0, -90.0)}, stroke);
    const auto front = r * dotShare * markScale();
    g.fillEllipse(juce::Rectangle<float>(front, front).withCentre(pointOf(0.0, 0.0)));
}

void SphereView::paintTrail(juce::Graphics& g, const std::vector<Direction>& path) const
{
    if (path.size() < 2)
        return;
    juce::Path line;
    line.startNewSubPath(pointOf(path.front().azimuth, path.front().elevation));
    for (size_t i = 1; i < path.size(); ++i)
        line.lineTo(pointOf(path[i].azimuth, path[i].elevation));
    const auto r = radius();
    const auto scale = markScale();
    const float dashes[] = {r * 0.04f * scale, r * 0.03f * scale};
    juce::Path dashed;
    juce::PathStrokeType(std::max(1.5f, r * 0.012f * scale)).createDashedStroke(dashed, line, dashes, 2);
    g.setColour(style.selected.withAlpha(trailAlpha));
    g.fillPath(dashed);
}

bool SphereView::pairShown(int stem) const
{
    if (allWidths)
        return true;
    return stem == selectedStem && shownView == View::top;
}

// The pair as StemDeck shows it: L and R where IEM's StereoEncoder puts them, in this view's projection.
void SphereView::paintPair(juce::Graphics& g, const StemDirection& pose, juce::Point<float> centre, juce::Colour colour,
                           float dot, float stroke) const
{
    g.setColour(colour);
    for (const auto side : {1.0, -1.0})
    {
        const auto channel = StemViewer::channelOf({pose.azimuth, pose.elevation, pose.width}, side);
        const auto at = pointOf(channel.azimuth, channel.elevation);
        g.drawLine({centre, at}, stroke);
        g.drawEllipse(juce::Rectangle<float>(1.4f * dot, 1.4f * dot).withCentre(at), stroke);
    }
}

void SphereView::paintStem(juce::Graphics& g, int stem) const
{
    const auto& pose = directions[(size_t)stem];
    // With a stem selected the others are pale, so where they sit stays comparable to it.
    const auto inFull = selectedStem < 0 || stem == selectedStem;
    const auto colour = inFull ? style.stem(stem) : style.otherStem(stem);
    const auto r = radius();
    const auto projected = project(pose.azimuth, pose.elevation);
    // Depth by size alone: the colour stays the stem's identity.
    const auto dot = r * dotShare * markScale() * (projected.depth < 0.0f ? farDotShare : 1.0f);
    const auto stroke = std::max(1.0f, dot * 0.25f);

    if (pairShown(stem))
        paintPair(g, pose, projected.point, colour.withMultipliedAlpha(pairAlpha), dot, stroke);

    g.setColour(colour);
    g.fillEllipse(juce::Rectangle<float>(2.0f * dot, 2.0f * dot).withCentre(projected.point));
    if (stem != selectedStem)
        return;
    const auto ring = dot * ringShare;
    g.setColour(style.selected);
    g.drawEllipse(juce::Rectangle<float>(2.0f * ring, 2.0f * ring).withCentre(projected.point), stroke);
}

void SphereView::resized()
{
    auto row = getLocalBounds().removeFromTop(juce::roundToInt((float)getHeight() * tabShare));
    const auto width = std::min(row.getWidth(), juce::roundToInt((float)row.getHeight() * 9.0f));
    row = row.withSizeKeepingCentre(width, row.getHeight()).reduced(0, row.getHeight() / 8);
    const auto each = row.getWidth() / 3;
    for (auto& tab : tabs)
        tab.setBounds(row.removeFromLeft(each).reduced(2, 0));
    fitTopView();
}

void SphereView::fitTopView()
{
    const auto area = sphereArea();
    topView.setBounds(0, 0, juce::roundToInt(area.getWidth()), juce::roundToInt(area.getHeight()));
}

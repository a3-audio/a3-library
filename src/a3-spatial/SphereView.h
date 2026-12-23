// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "EditorStyle.h"
#include "StemDirection.h"
#include "StemViewer.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

// All stems of the track at the playhead in one sphere, seen from the top, the side or tilted, with
// the view tabs above it. The top view is StemDeck's (a3-library's StemViewer: front up, left left,
// the rim the horizon, straight up the middle); the selected stem is ringed and shows its L and R
// as StemViewer draws them and its path as a dashed trail, the other stems pale beside it (the
// editor edits one stem at a time, 2026-11-29). With REC armed a press and
// drag in the sphere is the blob: its direction goes out through onBlob (SphereRec records it).
// Without REC the sphere only shows. Plain numbers in degrees, no file format: a3-analysis'
// directionsAt fills the directions from the events. Moved from A³ Tunes (2026-11-29).
// Colours and the size of its marks come from the owner's EditorStyle, read in paint.
// With the style's sphereLook the view from above is a dome instead of the flat disc (DomeProjection.h);
// it leaves its corners unpainted, so the tile it stands in shows.
class SphereView : public juce::Component
{
public:
    enum class View
    {
        top,
        side, // seen from the right: front to the right, up up
        tilt  // from behind and above
    };

    struct Direction
    {
        double azimuth = 0.0, elevation = 0.0;
    };

    // One place a stem was at: age 0 now, 1 at the tail's end.
    struct TailPoint
    {
        double azimuth = 0.0, elevation = 0.0;
        float age = 0.0f;
    };

    enum class Blob
    {
        down,
        move,
        up
    };

    // The style outlives the view (its owner holds both).
    explicit SphereView(const EditorStyle&);

    // After the owner changed the style: the tabs take its colours, the sphere repaints.
    void styleChanged();

    // Stem i (colour style.stem(i)) at directions[i]; repaints only on a change.
    void setDirections(std::vector<StemDirection>);
    // The stem shown in full (its pose, its L and R, its path); the others are drawn pale, with
    // neither width (unless all widths are shown) nor path, so where they sit stays comparable. -1:
    // none, every stem in full.
    void setSelectedStem(int stem);
    int selectedStemShown() const { return selectedStem; }
    // Every stem's L and R in every view, the selected stem's as before and the pale ones' pale (the
    // editor's viewers: the width of every stem always visible). Off: only the selected stem's pair,
    // only from above (StemDeck's sheet).
    void setAllWidthsShown(bool);
    bool allWidthsShown() const { return allWidths; }
    // A path drawn as it is, whichever stem is selected (the selected event's).
    void setTrail(std::vector<Direction>);
    // One path per stem (trails[i] is stem i's); only the selected stem's is drawn.
    void setTrails(std::vector<std::vector<Direction>>);
    // The dome only (the flat look ignores both): where each stem came from, oldest first (tails[i] is stem
    // i's), and which stems are silent, drawn faint. How long a tail is, is the owner's to say.
    void setTails(std::vector<std::vector<TailPoint>>);
    void setMuted(std::vector<bool>);
    const std::vector<std::vector<TailPoint>>& tailsShown() const { return tails; }
    const std::vector<bool>& mutedShown() const { return muted; }
    // Whether this view is drawn as the dome: the style asks for it and the view is the one from above.
    bool domeShown() const;
    void setView(View);
    View view() const { return shownView; }
    // The view's own tabs above the sphere; a host that lays out its own view keys (StemDeck's sheet,
    // fingertip-sized, under the sphere) hides them, and the sphere takes the whole height.
    void setTabsShown(bool);
    // The recorder's snap grid along the selected stem's path: one mark per grid step, where a
    // recorded point can land (a3-analysis' snapMarksAt computes them from the events). Snap is a
    // grid in time, not in space: the marks lie on the path, the blob is never pulled to them. None:
    // snap off, nothing drawn.
    void setSnapMarks(std::vector<Direction>);
    size_t snapMarksShown() const { return snapMarks.size(); }
    // What a tab press does, callable from a test.
    void pressView(View);

    // Where a direction is drawn in the current view, in this component.
    juce::Point<float> pointOf(double azimuth, double elevation) const;
    juce::Rectangle<float> sphereArea() const;
    // The direction drawn at `point` (outside the rim: on it). The top view shows the upper half; in
    // the side and tilt views the blob stays on the half (near or far) the selected stem is on.
    Direction directionAt(juce::Point<float>) const;

    void setRecArmed(bool);
    bool recArmed() const { return armed; }
    // What the mouse does in the sphere, callable from a test: with REC armed, onBlob hears it.
    void dragBlob(Blob, juce::Point<float>);
    std::function<void(Blob, Direction)> onBlob;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Projected
    {
        juce::Point<float> point;
        float depth; // towards the viewer; below 0 is the far side
    };

    Projected project(double azimuth, double elevation) const;
    float radius() const;
    // The hidden top view takes the sphere's size (it is the flat look's geometry).
    void fitTopView();
    void paintFlat(juce::Graphics&);
    void paintDome(juce::Graphics&);
    void paintGrid(juce::Graphics&) const;
    void paintTrail(juce::Graphics&, const std::vector<Direction>&) const;
    void paintSnapMarks(juce::Graphics&) const;
    void paintStem(juce::Graphics&, int stem) const;
    bool pairShown(int stem) const;
    void paintPair(juce::Graphics&, const StemDirection&, juce::Point<float> centre, juce::Colour, float dot,
                   float stroke) const;
    void paintBlob(juce::Graphics&) const;
    bool nearSideOfSelected() const;
    void showTabs();

    float markScale() const;

    const EditorStyle& style;
    std::vector<StemDirection> directions;
    std::vector<Direction> trail;
    std::vector<std::vector<Direction>> stemTrails;
    std::vector<Direction> snapMarks;
    std::vector<std::vector<TailPoint>> tails;
    std::vector<bool> muted;
    bool tabsShown = true;
    bool allWidths = false;
    int selectedStem = -1;
    View shownView = View::top;
    bool armed = false;
    std::optional<juce::Point<float>> blob; // while a REC press is held
    juce::TextButton tabs[3];
    // The dome's ground in the display's own pixels, painted again only for another size or style.
    juce::Image domeGround;
    // StemDeck's top view as geometry: sized to the sphere square, never shown.
    StemViewer topView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SphereView)
};

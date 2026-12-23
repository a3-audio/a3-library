// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// StemDeck's sheet and A³ Tunes' EDIT page draw SphereView flat. A second look (EditorStyle's
// sphereLook) must not move one pixel of it: a sheet of the flat view, stored before the dome was
// written, compared bit by bit. No text in it (the tabs are hidden), so no font decides.
// A3_SPHERE_PICTURES=<folder> writes the sheet as it is painted now.
#include "SphereView.h"

#include <gtest/gtest.h>

namespace
{
constexpr int side = 200, columns = 4, rows = 2;

struct Case
{
    SphereView::View view;
    int selected;
    bool allWidths, path, recording;
    float scale;
};

const Case cases[] = {
    {SphereView::View::top, -1, false, false, false, 1.0f}, {SphereView::View::top, 1, false, true, false, 1.0f},
    {SphereView::View::top, 0, true, false, false, 1.3f},   {SphereView::View::top, 2, false, true, true, 1.0f},
    {SphereView::View::side, -1, true, false, false, 1.0f}, {SphereView::View::side, 3, false, true, true, 1.0f},
    {SphereView::View::tilt, -1, true, true, false, 1.0f},  {SphereView::View::tilt, 0, false, false, true, 1.3f}};

juce::Image flatSheet()
{
    juce::Image sheet(juce::Image::ARGB, columns * side, rows * side, true, juce::SoftwareImageType());
    juce::Graphics g(sheet);
    int index = 0;
    for (const auto& c : cases)
    {
        EditorStyle style;
        style.scale = c.scale;
        SphereView view(style);
        view.setTabsShown(false);
        view.setBounds(0, 0, side, side);
        view.setView(c.view);
        view.setDirections({{0.0f, 0.0f, 60.0f}, {110.0f, 45.0f, 90.0f}, {-60.0f, -30.0f, 20.0f}, {-140.0f, 70.0f, 180.0f}});
        view.setSelectedStem(c.selected);
        view.setAllWidthsShown(c.allWidths);
        if (c.path)
        {
            view.setTrail({{20.0, 10.0}, {60.0, 30.0}, {100.0, 20.0}, {150.0, -20.0}});
            view.setSnapMarks({{20.0, 10.0}, {60.0, 30.0}, {100.0, 20.0}});
        }
        view.setRecArmed(c.recording);
        if (c.recording)
            view.dragBlob(SphereView::Blob::down, {(float)side * 0.4f, (float)side * 0.6f});
        const auto picture = view.createComponentSnapshot(view.getLocalBounds(), false, 1.0f, juce::SoftwareImageType());
        g.drawImageAt(picture, (index % columns) * side, (index / columns) * side);
        ++index;
    }
    return sheet;
}
} // namespace

TEST(SphereFlat, FlatIsUnchanged)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto now = flatSheet();
    const auto folder = juce::SystemStats::getEnvironmentVariable("A3_SPHERE_PICTURES", {});
    if (folder.isNotEmpty())
    {
        const auto file = juce::File(folder).getChildFile("flat.png");
        file.deleteFile();
        juce::FileOutputStream stream(file);
        ASSERT_TRUE(stream.openedOk());
        ASSERT_TRUE(juce::PNGImageFormat().writeImageToStream(now, stream));
    }
#if ! JUCE_INTEL
    GTEST_SKIP() << "the stored picture was painted on x86-64; elsewhere the floats may round otherwise";
#endif
    const auto stored = juce::ImageFileFormat::loadFrom(juce::File(A3_SPHERE_DATA "/flat.png"));
    ASSERT_TRUE(stored.isValid()) << A3_SPHERE_DATA;
    ASSERT_EQ(stored.getBounds(), now.getBounds());
    int changed = 0;
    for (int y = 0; y < now.getHeight(); ++y)
        for (int x = 0; x < now.getWidth(); ++x)
            changed += stored.getPixelAt(x, y) == now.getPixelAt(x, y) ? 0 : 1;
    EXPECT_EQ(changed, 0) << "pixels of the flat sphere changed: StemDeck and EDIT would look different";
}

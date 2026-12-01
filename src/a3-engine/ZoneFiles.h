// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "Layout.h"
#include <juce_core/juce_core.h>
#include <optional>
#include <vector>

// A loudspeaker zone as a3-core stores it, read the one way the Core and A³ Tunes both read it.
// Moved from a3-core's SpatialConfig (2026-12-01), which still reads the rest of a variant directory.
namespace a3
{
// IEM's value for an order in its Ambisonic Order choice (0 = auto, 1 = 0th ... 4 = 3rd).
constexpr float iemOrderSetting (int order) { return (float) (order + 1); }
constexpr float iemOrderThree = iemOrderSetting (3);

// Plain JSON files in one directory. A refusal leaves "<file>: <reason>" in `error` (the
// reference given at construction); a later refusal replaces an earlier one.
class ConfigDirectoryReader
{
public:
    ConfigDirectoryReader (const juce::File& directory, juce::String& error) : dir (directory), error (error) {}

    std::optional<juce::String> readText (const juce::String& name);
    std::optional<juce::var> readJson (const juce::String& name);
    std::optional<juce::var> readParameters (const juce::String& name);   // a JSON object {id: value}
    bool fail (const juce::String& name, const juce::String& reason);     // always false
    const juce::File& directory() const { return dir; }

private:
    juce::File dir;
    juce::String& error;
};

// A copy of `parameters` (a JSON object) with `orderId` set: the files keep IEM's "auto", the
// programs set the order explicitly.
juce::var withOrder (const juce::var& parameters, const char* orderId, float iemOrder);

// One zone's decoder: the routing parsed from <zone>.decoder.json (IEM's AllRADecoder output,
// verbatim) and the SimpleDecoder parameters from <zone>.parameters.json, inputOrderSetting set
// to 3rd order (the zone decodes the 16-channel bus).
struct ZoneDesign
{
    Layout layout;
    juce::var parameters;
};

// <zone>.decoder.json and <zone>.parameters.json from the reader's directory. Both are read before
// either is judged, so the later file's refusal is the one reported; a layout parseLayout refuses
// is reported against the decoder file. nullopt and the reason in the reader's error.
std::optional<ZoneDesign> readZoneDesign (ConfigDirectoryReader&, const juce::String& zone);

// The same for one directory (a Core variant: /usr/share/a3-engine/spatial or
// ~/.config/a3/engine/spatial/<variant>/), zone "main" or "booth".
std::optional<ZoneDesign> loadZone (const juce::File& directory, const juce::String& zone, juce::String& error);

// The speaker variants as a3-core's ZONES page walks them (a3-core's spatialChoices and
// variantDisplayName, written here for A³ Tunes, 2026-12-01). A variant is a directory with a
// main.decoder.json.
bool holdsZoneVariant (const juce::File& directory);
// userRoot (~/.config/a3/engine/spatial) and then installed (/usr/share/a3-engine/spatial), each if
// it holds a variant; then userRoot's own sub-folders that do, by name, none starting with a dot.
// An empty File is no place.
std::vector<juce::File> zoneVariants (const juce::File& userRoot, const juce::File& installed);
// What the Core calls a variant: variant.json's "name", except a folder directly in userRoot (a
// variant the user saved), which goes by its folder name; no readable name: the folder name.
juce::String zoneVariantName (const juce::File& directory, const juce::File& userRoot);
}

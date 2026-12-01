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
// Writing a variant of one's own (A3 Tunes' layout editor, 2026-12-01). a3-core's SPEAKERS page writes the
// same two zone files (its ConfigEdits writeZoneFiles and SpeakersPage parameters, written here so Tunes
// is not a second copy; the Core still has its own); the Core stages a whole copy of a variant and checks
// it by loading its whole config, which stays the Core's.

// <zone>.decoder.json (IEM's text, verbatim) and <zone>.parameters.json into `directory`.
juce::Result writeZoneFiles (const juce::File& directory, const juce::String& zone, const juce::String& decoderJson,
                             const juce::var& parameters);

// A zone's sub and crossover as SimpleDecoder's parameters hold them: swMode 1 names the sub's channel
// (swChannel), otherwise there is none (0); the crossover is the sub's low pass (150 Hz when unset).
struct ZoneCrossover
{
    int subChannel = 0;
    float crossoverHz = 150.0f;
};
ZoneCrossover zoneCrossoverOf (const juce::var& parameters);
// A copy of `base` with the sub (0: none) and the crossover (the sub's low pass and the tops' high pass),
// and SimpleDecoder's weights choice for the one IEM designed with (`designedJson`'s Decoder.Weights).
juce::var designedZoneParameters (const juce::var& base, int subChannel, float crossoverHz, const juce::String& designedJson);
// What a3-core ships for its main zone (data/spatial/main.parameters.json): a new layout starts from it.
juce::var defaultZoneParameters();

// One's own variant: a direct, visible child directory of `root`, by path, and no link (a link could
// point at an installed one). An installed variant (a3-core's) never is. a3-core's isUserVariant.
bool isOwnZoneVariant (const juce::File& directory, const juce::File& root);
// Why `name` cannot name a new variant in `root` ("" when it can), in plain words: blank, a slash or a
// backslash, a leading dot or ".." anywhere (no hidden folder, no path; an inner dot as in "Club 5.1" is
// fine, and exactly as strict as isOwnZoneVariant), a control character, or a folder of that
// name, ignoring case, is there.
juce::String zoneVariantNameRefusal (const juce::File& root, const juce::String& name);
// <root>/<name>/ holding <zone>.decoder.json, <zone>.parameters.json and variant.json {"name": name}.
// Staged in <root>/.staging/<name>, kept only once loadZone reads it back, then renamed into place: a
// variant that does not load is never left behind, and the refusal is loadZone's ("<file>: <reason>")
// or the name's. nullopt and the reason in `error`.
std::optional<juce::File> saveZoneVariant (const juce::File& root, const juce::String& name, const juce::String& zone,
                                           const juce::String& decoderJson, const juce::var& parameters, juce::String& error);
// The same over one's own `existing` variant, keeping its folder and the name its variant.json gives
// it (the folder's when it gives none): the new one is staged and read back
// first; only then the old one steps aside and the new one takes its place (the old one is back if that
// rename fails). A refusal leaves the old one as it was.
std::optional<juce::File> replaceZoneVariant (const juce::File& existing, const juce::File& root, const juce::String& zone,
                                              const juce::String& decoderJson, const juce::var& parameters, juce::String& error);
// Deletes one's own variant; anything else is refused.
juce::Result deleteZoneVariant (const juce::File& directory, const juce::File& root);
}

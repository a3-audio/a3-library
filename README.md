# A³ Library

The C++ code that both the A³ Core (`a3-core`) and StemDeck (`a3-stemdeck`) compile: the gain laws,
the JACK link planning, the delay parameters and the IEM nodes (spatial audio from the
IEMPluginSuite, compiled in rather than hosted as plug-ins). Both programs take this repository as
the submodule `third_party/a3-library`, so neither has to carry the other.

Imported on 2026-11-28 from a3-core `7daa7fbf` (history stays in a3-core). The directory names are
a3-core's, so `#include "a3-engine/Laws.h"`, `"a3-links/LinkPlan.h"` and `"a3-delay/DelayParameters.h"`
compile unchanged.

## Install from the A³ apt archive

This repository ships no package of its own; its code is compiled into `a3-core-app`, `stemdeck` and `a3tunes`. Install those from the signed A³ apt archive: see [installing A³](https://a3-audio.github.io/a3-doc/configuration/install.html).

## Targets

| Target | What | Links |
|---|---|---|
| `a3-engine-core` | `Laws`, `PurestGain`, `GainStage` (a volume: PurestGain and exact silence at 0), `SmoothEQ3`, `Isolator3` (Airwindows rebuilds), `Meters`, `Biquad.h`, `SilenceFade.h`, `ControlBlock.h` | nothing (plain C++) |
| `a3-strip` | the mixer channel DSP as the Core runs it: `DjFilter` (by the desk's HP/LP law or as one bipolar knob, `FilterControls::law`), `ChannelStrip` (the analog channel), `DeckStrip` (a deck's 16-channel B-format channel) | `a3-engine-core`, the JUCE target (juce_dsp) |
| `a3-delay` | `DelayParameters`: the delay page's values as DualDelay's | nothing (plain C++) |
| `a3-links` | `LinkMap`, `LinkPlan`, `JackLinker` | the JUCE target (juce_core), libjack |
| `a3-jack-output` | `JackOutput` (a JACK client with N named output ports and optional inputs; keeps a `LinkMap`'s links), `PortRenderer` (its render step) | `a3-links`; the JUCE target needs juce_audio_basics and juce_events |
| `a3-iem` | `IemNode`, `Layout` (and `zonePortNames`: a zone's ports as the Core names them), `AllRadDesign` (and `placeAllRadEditor`: IEM's editor scaled into a host's room), `ZoneNoise`, `ZoneFiles` (`loadZone`: a Core speaker variant's zone; `zoneVariants`, `zoneVariantName`: the variants as the Core lists them; `saveZoneVariant`, `replaceZoneVariant`, `deleteZoneVariant`: a variant of one's own, written as the Core stores one and kept only once it reads back), `ZoneDecoder` (that zone's SimpleDecoder and routing, as the Core runs it) over six IEM plug-ins | the JUCE target |
| `a3-spatial-law` | `SpatialLaw`, `Buses.h`, `PadState.h`: the deck's spatial laws and buses | `a3-engine-core` (plain C++) |
| `a3-spatial` | `DeckSpatial`, `SteadyBed`, `DecoderGate.h`: one deck's spatial engine | `a3-spatial-law`, `a3-iem` |
| `a3-spatial-view` | `StemViewer`: the sphere view of one stem's stereo pair; `SphereView`: all stems in one sphere (top, side, tilt) with the REC blob, on plain degrees (`StemDirection.h`), coloured by an `EditorStyle.h`, seen from above flat or as a dome (`SphereLook`) | `a3-spatial-law`, the JUCE target |

The spatial engine (`src/a3-spatial/`, flat includes such as `"DeckSpatial.h"`) came from StemDeck
and a3-analysis on 2026-11-29, so StemDeck, the Core and A³ Tunes share one. The one-shot shapes
(`MotionLite`) stay in a3-analysis; only their pad state is here, because the sphere view shows it.
This library knows nothing of a3-analysis or a3-mkv-format.

`SphereView` came from A³ Tunes on 2026-11-29 (plan 11, Stage 5) without the file format: it takes
`StemDirection`s in degrees, and a3-analysis' `directionsAt` fills them from the events. Its colours
and the size of its marks come from an `EditorStyle` the owner fills from its own palette and hands
over by reference; after changing it at run time the owner calls `styleChanged()`.

`EditorStyle::sphereLook` picks how the view from above is drawn. `flat`, the default, is the editor's
disc (StemDeck's sheet, A³ Tunes' EDIT page); `tests/data/sphere/flat.png` pins it bit by bit
(`SphereFlat.FlatIsUnchanged`). `dome` is for a sphere that is watched (A³ Tunes' LIVE page): a higher
stem is larger, one below the horizon hollow, stems at one place share a split dot, a silent one is
faint (`setMuted`), and each has a tail (`setTails`: the owner keeps the past positions and their ages).

`cmake/A3IemNodes.cmake` defines `a3_add_iem_nodes(<suffix> <juce target>)`, which this directory
calls once as `a3_add_iem_nodes("" <juce target>)` to make `a3-iem`. A consumer can call it again
with another suffix and another JUCE library (a3-core's VST3-host null tests do). DualDelay and
AllRADecoder are compiled from patched copies in the build tree (`patches/iem/`); the submodule
stays clean at its pin.

### JUCE: the consumer's, not a copy

The library does not decide which JUCE modules or definitions a program uses (a3-core builds JUCE
with FFTW and ALSA, StemDeck with neither). A consumer creates its own JUCE module library first and
names it:

```cmake
set(A3_LIBRARY_ONLY ON)                      # no tests
set(A3_LIBRARY_JUCE_TARGET a3-engine-juce)   # the program's JUCE library target
add_subdirectory(third_party/a3-library)
target_link_libraries(my-app PRIVATE a3-engine-core a3-links a3-iem a3-delay)
```

Standalone (`A3_LIBRARY_JUCE_TARGET` empty), the library builds its own `a3-library-juce` with the
modules the IEM nodes need, without FFTW. The JUCE FFT patch check (`CheckJuceFftPatch.cmake`)
therefore stays with a3-core, which is the one that turns FFTW on.

## Build and test

Needs JUCE 9 at `~/local/juce` (or `CMAKE_PREFIX_PATH`), libjack, GoogleTest, `patch`, and the
submodule:

```sh
git submodule update --init third_party/IEMPluginSuite   # not --recursive
JOBS=2 ./test.sh                                           # build in build/, run ctest
```

The tests are the ones from a3-core's `tests/engine/` that need only this library's files. Cases
that need a3-core's engine (`SpatialConfig`, `DelayLoop`) stay there. The spatial engine's tests run
in `a3-spatial-tests`; its bed parity test (`SteadyBed.MatchesTheEnginesBed`) needs an a3-core
checkout beside this one (`A3_LIBRARY_A3_CORE_CHECKOUT`, default `../a3-core`) and is left out
without it.

## Licence

REUSE-compliant: see `.reuse/dep5` and `LICENSES/`. Code GPL-3.0-or-later; the PurestGain rebuild and
the Airwindows reference also MIT; IEMPluginSuite GPL-3.0-or-later, its HRIR data CC-BY-3.0, its
fonts Apache-2.0.

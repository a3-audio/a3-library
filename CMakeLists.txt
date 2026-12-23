# SPDX-FileCopyrightText: 2026 Raphael Eismann
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
project(a3-library VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Standalone only: a consumer's own compiler launcher already reaches this directory.
find_program(CCACHE_PROGRAM ccache)
if(PROJECT_IS_TOP_LEVEL AND CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CMAKE_COMMAND}" -E env
        "CCACHE_BASEDIR=${CMAKE_SOURCE_DIR}" "CCACHE_NOHASHDIR=true" "${CCACHE_PROGRAM}")
endif()

# A consumer (a3-core, StemDeck) adds this directory with A3_LIBRARY_ONLY=ON and names its own JUCE
# module library in A3_LIBRARY_JUCE_TARGET: the libraries here then compile against the one JUCE of
# the program, with that program's module set and definitions (a3-core: FFTW and ALSA; StemDeck:
# neither). Standalone, the library builds a JUCE library of its own for its tests.
option(A3_LIBRARY_ONLY "Only the libraries: no tests" OFF)
set(A3_LIBRARY_JUCE_TARGET "" CACHE STRING
    "Existing JUCE module library target to build against (empty: build a3-library-juce)")

if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/IEMPluginSuite/MultiEncoder/Source/PluginProcessor.cpp)
    message(FATAL_ERROR "third_party/IEMPluginSuite is not initialised: git submodule update --init third_party/IEMPluginSuite (not --recursive)")
endif()

if(A3_LIBRARY_JUCE_TARGET)
    if(NOT TARGET ${A3_LIBRARY_JUCE_TARGET})
        message(FATAL_ERROR "A3_LIBRARY_JUCE_TARGET names ${A3_LIBRARY_JUCE_TARGET}, which is not a target: create it before add_subdirectory")
    endif()
    set(a3_library_juce ${A3_LIBRARY_JUCE_TARGET})
else()
    find_package(JUCE CONFIG REQUIRED)
    # JUCE's way for module code outside an app: a library of its own that carries the modules and
    # their definitions. The modules are PRIVATE: a juce:: target hands its module .cpp files to every
    # target that links it publicly, so each consumer would compile its own copy of JUCE.
    add_library(a3-library-juce STATIC)
    target_link_libraries(a3-library-juce
        PRIVATE juce::juce_core juce::juce_audio_basics juce::juce_audio_formats juce::juce_audio_processors
        juce::juce_dsp juce::juce_gui_extra juce::juce_opengl juce::juce_osc juce::juce_recommended_config_flags)
    # JUCE_MODAL_LOOPS_PERMITTED is IEM's global definition; it changes module code,
    # so it has to be on the library that compiles the modules.
    target_compile_definitions(a3-library-juce PUBLIC JUCE_STANDALONE_APPLICATION=1
        JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_JACK=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_compile_definitions(a3-library-juce INTERFACE $<TARGET_PROPERTY:a3-library-juce,COMPILE_DEFINITIONS>)
    target_include_directories(a3-library-juce INTERFACE $<TARGET_PROPERTY:a3-library-juce,INCLUDE_DIRECTORIES>)
    set(a3_library_juce a3-library-juce)
endif()

# The airwindows-derived gain laws and the strip's plain units (SmoothEQ3, Isolator3, the meters,
# with the header-only Biquad and SilenceFade): plain C++, no JUCE.
add_library(a3-engine-core STATIC src/a3-engine/Laws.cpp src/a3-engine/PurestGain.cpp src/a3-engine/GainStage.cpp
    src/a3-engine/SmoothEQ3.cpp src/a3-engine/Isolator3.cpp src/a3-engine/Meters.cpp)
# Both roots: "a3-engine/Laws.h" and, for the consumer's engine code beside it, "Laws.h".
target_include_directories(a3-engine-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src/a3-engine)
target_compile_options(a3-engine-core PRIVATE -Wall -Wextra -Werror=switch)

# The mixer channel DSP, moved from a3-core (2026-12-07) so the Core and A3 Tunes share one: the DJ
# filter (juce_dsp's SVF and ladder), the analog ChannelStrip (TRIM, EQ, Isolator3 band, VOLUME) and the
# 16-channel DeckStrip. Built against the program's JUCE, so the filter rounds as the program does.
add_library(a3-strip STATIC src/a3-engine/DjFilter.cpp src/a3-engine/ChannelStrip.cpp src/a3-engine/DeckStrip.cpp)
target_link_libraries(a3-strip PUBLIC a3-engine-core ${a3_library_juce})
target_compile_options(a3-strip PRIVATE -Wall -Wextra -Werror=switch)

# The delay page's values as DualDelay's parameters: plain C++, no JUCE and no engine headers, so
# Core (the beat it announces), the engine and the patched DualDelay share one rule.
add_library(a3-delay STATIC src/a3-delay/DelayParameters.cpp)
target_include_directories(a3-delay PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(a3-delay PRIVATE -Wall -Wextra -Werror=switch)

# The link planning and the JACK linker: juce_core and libjack only, no engine headers.
find_package(PkgConfig REQUIRED)
pkg_check_modules(JACK REQUIRED IMPORTED_TARGET jack)
add_library(a3-links STATIC src/a3-links/LinkPlan.cpp src/a3-links/LinkMap.cpp src/a3-links/JackLinker.cpp)
target_include_directories(a3-links PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(a3-links PUBLIC ${a3_library_juce} PkgConfig::JACK)
target_compile_options(a3-links PRIVATE -Wall -Wextra -Werror=switch)

# The JACK client with N named output ports (and optional input ports) over the linker: one for StemDeck's decks
# and A3 Tunes' speakers (moved from StemDeck 2026-12-01). JUCE's own JACK device mirrors the port count of the
# client it connects to, so it cannot name its ports or have more than the card has. juce_audio_basics (the
# source it plays) and juce_events (the linker's timer) from the program's JUCE.
add_library(a3-jack-output STATIC src/a3-links/JackOutput.cpp src/a3-links/PortRenderer.cpp)
target_link_libraries(a3-jack-output PUBLIC a3-links)
target_compile_options(a3-jack-output PRIVATE -Wall -Wextra -Werror=switch)

# The IEM nodes as a3-iem; a3_add_iem_nodes stays callable for a second JUCE build (a3-core's
# VST3-host null tests) under another suffix.
include(cmake/A3IemNodes.cmake)
a3_add_iem_nodes("" ${a3_library_juce})

# The deck's spatial engine, moved from StemDeck and a3-analysis (2026-11-29) so StemDeck, the Core
# and A³ Tunes share one. Flat includes ("SpatialLaw.h", "DeckSpatial.h"), as in the programs that
# had them. Three targets, so a program takes only what it needs:
#   a3-spatial-law  the laws, the buses and the pad state: plain C++, no JUCE, no IEM (a3-analysis
#                   compiles these sources itself when it is built without this directory)
#   a3-spatial      one deck's engine (DeckSpatial, SteadyBed) over the IEM nodes
#   a3-spatial-view the sphere views, JUCE components: StemViewer (one stem, the deck's) and
#                   SphereView (all stems in plain degrees, the event editor's; colours from an
#                   EditorStyle), and StemKeys (the editor's row of stem keys)
# All three round as x86-64 does on every machine (-ffp-contract=off), as in StemDeck and a3-analysis
# where they came from: GCC on aarch64 fuses a*b+c by default, and IEM's StereoEncoder then lands a
# rounding step off its stored quaternion, so its listeners run -- and allocate -- on the audio thread.
add_library(a3-spatial-law STATIC src/a3-spatial/SpatialLaw.cpp)
target_include_directories(a3-spatial-law PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/a3-spatial)
target_link_libraries(a3-spatial-law PUBLIC a3-engine-core)
target_compile_options(a3-spatial-law PRIVATE -Wall -Wextra -Werror=switch -ffp-contract=off)

add_library(a3-spatial STATIC src/a3-spatial/SteadyBed.cpp src/a3-spatial/DeckSpatial.cpp)
target_link_libraries(a3-spatial PUBLIC a3-spatial-law a3-iem)
target_compile_options(a3-spatial PRIVATE -Wall -Wextra -Werror=switch -ffp-contract=off)

add_library(a3-spatial-view STATIC src/a3-spatial/StemViewer.cpp src/a3-spatial/SphereView.cpp
    src/a3-spatial/DomeProjection.cpp src/a3-spatial/DomePaint.cpp src/a3-spatial/StemKeys.cpp)
target_link_libraries(a3-spatial-view PUBLIC a3-spatial-law ${a3_library_juce})
target_compile_options(a3-spatial-view PRIVATE -Wall -Wextra -Werror=switch -ffp-contract=off)

if(A3_LIBRARY_ONLY)
    return()
endif()

enable_testing()
add_subdirectory(tests)

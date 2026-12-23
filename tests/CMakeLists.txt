# SPDX-FileCopyrightText: 2026 Raphael Eismann
# SPDX-License-Identifier: GPL-3.0-or-later
find_package(GTest REQUIRED)

# The upstream Airwindows plugins (PurestGain, SmoothEQ3, Isolator3), unchanged, as the references
# the rebuilds are held against.
file(GLOB REFERENCE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/reference/airwindows/*/*.cpp)
# Every plugin defines the VST entry point of the same name; rename it per plugin (in the compile,
# not in the unchanged sources) so they can share a binary.
foreach(src IN LISTS REFERENCE_SOURCES)
    get_filename_component(plugin "${src}" NAME_WE)
    set_source_files_properties("${src}" PROPERTIES
        COMPILE_DEFINITIONS "createEffectInstance=createEffectInstance_${plugin}")
endforeach()
add_library(a3-library-reference STATIC reference/PurestGainReference.cpp reference/SmoothEQ3Reference.cpp
    reference/Isolator3Reference.cpp ${REFERENCE_SOURCES})
target_include_directories(a3-library-reference PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/reference
    ${CMAKE_CURRENT_SOURCE_DIR}/reference/airwindows
    ${CMAKE_CURRENT_SOURCE_DIR}/reference/shim)
target_compile_options(a3-library-reference PRIVATE -w)   # upstream code, unchanged

add_executable(a3-library-tests Laws.cpp PurestGain.cpp GainStage.cpp DelayParameters.cpp LinkMap.cpp LinkPlan.cpp
    JuceEnvironment.cpp IemCompileTrial.cpp IemNode.cpp Layout.cpp AllRadDesign.cpp ZoneNoise.cpp DualDelay.cpp
    SpatialLaw.cpp Buses.cpp ZoneFiles.cpp ZoneDecoder.cpp JackFormat.cpp JackOutput.cpp
    SmoothEQ3.cpp Isolator3.cpp Meters.cpp DjFilter.cpp ChannelStrip.cpp DeckStrip.cpp)
target_include_directories(a3-library-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(a3-library-tests PRIVATE a3-engine-core a3-strip a3-delay a3-links a3-jack-output a3-iem a3-spatial-law a3-library-reference
    GTest::gtest GTest::gtest_main)
target_compile_definitions(a3-library-tests PRIVATE
    A3_CURVES_GOLDEN="${CMAKE_CURRENT_SOURCE_DIR}/data/curves-golden.json"
    A3_IEM_PRESETS_DIR="${PROJECT_SOURCE_DIR}/third_party/IEMPluginSuite/SimpleDecoder/Source/Presets"
    A3_SPATIAL_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/spatial"
    A3_SPATIAL_BOOTH_6_1_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/spatial-booth-6.1"
    A3_ZONE_GOLDEN_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/zone-golden")
include(GoogleTest)
gtest_discover_tests(a3-library-tests)

# The deck's spatial engine and the sphere view (moved from StemDeck with their tests). A runner of
# its own: the timing test prints a table, and the view needs JUCE's GUI initialised (no window).
add_executable(a3-spatial-tests spatial/DeckSpatial.cpp spatial/DeckSpatialTiming.cpp spatial/StemViewer.cpp
    spatial/SphereView.cpp spatial/SphereFlat.cpp spatial/DomeProjection.cpp
    spatial/SphereDome.cpp spatial/StemKeys.cpp)
target_include_directories(a3-spatial-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/spatial)
target_link_libraries(a3-spatial-tests PRIVATE a3-spatial a3-spatial-view GTest::gtest GTest::gtest_main)
target_compile_definitions(a3-spatial-tests PRIVATE A3_SPHERE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/sphere")
# SteadyBed against the engine's own bed: the Core's SpatialConfig reading the Core's bed files.
# Neither is in this library, so the test needs an a3-core checkout beside this one (the umbrella's
# layout); without it, it is left out.
set(A3_LIBRARY_A3_CORE_CHECKOUT ${PROJECT_SOURCE_DIR}/../a3-core
    CACHE PATH "a3-core checkout for the SteadyBed parity test (optional)")
if(EXISTS ${A3_LIBRARY_A3_CORE_CHECKOUT}/src/a3-engine/SpatialConfig.cpp
        AND EXISTS ${A3_LIBRARY_A3_CORE_CHECKOUT}/data/spatial/encoder.parameters.json)
    target_sources(a3-spatial-tests PRIVATE spatial/SteadyBed.cpp
        ${A3_LIBRARY_A3_CORE_CHECKOUT}/src/a3-engine/SpatialConfig.cpp)
    target_include_directories(a3-spatial-tests PRIVATE ${A3_LIBRARY_A3_CORE_CHECKOUT}/src/a3-engine)
    target_compile_definitions(a3-spatial-tests PRIVATE
        A3_CORE_SPATIAL_DATA="${A3_LIBRARY_A3_CORE_CHECKOUT}/data/spatial")
else()
    message(STATUS "No a3-core checkout at ${A3_LIBRARY_A3_CORE_CHECKOUT}: SteadyBed.MatchesTheEnginesBed left out")
endif()
gtest_discover_tests(a3-spatial-tests)

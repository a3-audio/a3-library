# SPDX-FileCopyrightText: 2026 Raphael Eismann
# SPDX-License-Identifier: GPL-3.0-or-later
find_package(GTest REQUIRED)

# The upstream Airwindows PurestGain, unchanged, as the reference the rebuild is held against.
add_library(a3-library-reference STATIC reference/PurestGainReference.cpp
    reference/airwindows/PurestGain/PurestGain.cpp reference/airwindows/PurestGain/PurestGainProc.cpp)
target_include_directories(a3-library-reference PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/reference
    ${CMAKE_CURRENT_SOURCE_DIR}/reference/airwindows
    ${CMAKE_CURRENT_SOURCE_DIR}/reference/shim)
target_compile_options(a3-library-reference PRIVATE -w)   # upstream code, unchanged

add_executable(a3-library-tests Laws.cpp PurestGain.cpp DelayParameters.cpp LinkMap.cpp LinkPlan.cpp
    JuceEnvironment.cpp IemCompileTrial.cpp IemNode.cpp Layout.cpp AllRadDesign.cpp ZoneNoise.cpp DualDelay.cpp)
target_include_directories(a3-library-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(a3-library-tests PRIVATE a3-engine-core a3-delay a3-links a3-iem a3-library-reference
    GTest::gtest GTest::gtest_main)
target_compile_definitions(a3-library-tests PRIVATE
    A3_CURVES_GOLDEN="${CMAKE_CURRENT_SOURCE_DIR}/data/curves-golden.json"
    A3_IEM_PRESETS_DIR="${PROJECT_SOURCE_DIR}/third_party/IEMPluginSuite/SimpleDecoder/Source/Presets"
    A3_SPATIAL_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/spatial")
include(GoogleTest)
gtest_discover_tests(a3-library-tests)

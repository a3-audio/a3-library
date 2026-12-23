// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>
#include "TestSignals.h"
#include "GainStage.h"
#include "Laws.h"
#include "PurestGain.h"
#include "SilenceFade.h"

namespace
{
constexpr double rate = 44100.0;
constexpr int block = 128;
constexpr size_t fadeFrames = 442;   // SilenceFade's 10 ms at 44.1 kHz, rounded up

a3test::Stereo ones (size_t frames)
{
    return { std::vector<float> (frames, 1.0f), std::vector<float> (frames, 1.0f) };
}

float largestStep (const std::vector<float>& x)
{
    float worst = 0.0f;
    for (size_t i = 1; i < x.size(); ++i)
        worst = std::max (worst, std::abs (x[i] - x[i - 1]));
    return worst;
}

a3::GainStage stageAt (float control)
{
    a3::GainStage stage;
    stage.prepare (rate);
    stage.set (control);
    return stage;
}
}

TEST (GainStage, ZeroIsExactSilence)
{
    auto stage = stageAt (0.0f);
    EXPECT_TRUE (stage.silent()) << "it starts where its control is";
    const auto out = a3test::runInBlocks (stage, a3test::noise (4410, 0.9f, 1), block);
    for (size_t i = 0; i < out.l.size(); ++i)
        ASSERT_TRUE (out.l[i] == 0.0f && out.r[i] == 0.0f) << "frame " << i;
}

TEST (GainStage, TheTopIsExactlyUnity)
{
    ASSERT_EQ (a3::laws::stageGain (1.0), 1.0);
    auto stage = stageAt (1.0f);
    const auto in = a3test::noise (44100, 0.9f, 2);
    EXPECT_EQ (a3test::maxAbsDiff (in, a3test::runInBlocks (stage, in, block)), 0.0);
    EXPECT_FALSE (stage.silent());
}

TEST (GainStage, BackAtTheTopItSettlesToExactlyUnity)
{
    auto stage = stageAt (1.0f);
    const auto in = a3test::noise (88200, 0.9f, 3);
    const auto out = a3test::runInBlocks (stage, in, block, [&] (size_t start) { stage.set (start < 4410 ? 0.3f : 1.0f); });
    for (size_t i = 66150; i < in.l.size(); ++i)
        ASSERT_EQ (out.l[i], in.l[i]) << "frame " << i;
}

TEST (GainStage, HoldsStageGainInBetween)
{
    for (const float control : { 0.05f, 0.25f, 0.5f, 0.8f })
    {
        auto stage = stageAt (control);
        const auto out = a3test::runInBlocks (stage, ones (4410), block);
        for (const float x : out.l)
            ASSERT_NEAR (x / a3::laws::stageGain (control), 1.0, 1e-5) << "control " << control;
    }
}

// A3 Core's stages as they were before the move: PurestGain at slopeVolume, then SilenceFade at isSilent.
TEST (GainStage, ASweepIsPurestGainThenSilenceFade)
{
    const auto in = a3test::noise (44100, 0.8f, 4);
    const auto controlAt = [] (size_t start)
    { return (float) std::max (0.0, std::sin ((double) start / 3000.0)); };   // up, down and resting at 0

    a3::GainStage stage;
    stage.prepare (rate);
    const auto out = a3test::runInBlocks (stage, in, 100, [&] (size_t start) { stage.set (controlAt (start)); });

    a3::PurestGain gain;
    a3::SilenceFade silence;
    gain.prepare (rate);
    silence.prepare (rate);
    auto expected = in;
    for (size_t start = 0; start < in.l.size(); start += 100)
    {
        const float control = controlAt (start);
        gain.setParameters ((float) a3::laws::slopeVolume (control), 1.0f);
        silence.setOpen (! a3::laws::isSilent (control));
        float* io[2] { expected.l.data() + start, expected.r.data() + start };
        gain.process (io, 100, 2);
        silence.process (io, 100, 2);
    }
    EXPECT_EQ (a3test::maxAbsDiff (out, expected), 0.0);
}

// A level set mid-block waits for PurestGain's next 128-frame boundary.
TEST (GainStage, AStepStartsOnThe128FrameGrid)
{
    auto stage = stageAt (1.0f);
    auto x = ones (512);
    float* head[2] { x.l.data(), x.r.data() };
    stage.process (head, 50, 2);
    stage.set (0.5f);
    float* tail[2] { x.l.data() + 50, x.r.data() + 50 };
    stage.process (tail, 462, 2);
    for (size_t i = 0; i < 128; ++i)
        ASSERT_EQ (x.l[i], 1.0f) << "frame " << i;
    for (size_t i = 128; i < 512; ++i)
        ASSERT_LT (x.l[i], x.l[i - 1]) << "frame " << i;
}

TEST (GainStage, AJumpDoesNotClick)
{
    auto stage = stageAt (1.0f);
    const auto out = a3test::runInBlocks (stage, ones (44100), block,
                                          [&] (size_t start) { stage.set (start >= 8820 && start < 22050 ? 0.0f : 1.0f); });
    EXPECT_LT (largestStep (out.l), 0.005f) << "a full-scale jump, spread over the 10 ms fade";
    for (size_t i = 8832 + fadeFrames; i < 22050; ++i)
        ASSERT_EQ (out.l[i], 0.0f) << "silent 10 ms after the jump, frame " << i;
    EXPECT_NEAR (out.l.back(), 1.0f, 1e-4f);
}

TEST (GainStage, IsSilentOnlyAtRestAtZero)
{
    auto stage = stageAt (1.0f);
    auto x = ones (1024);
    float* io[2] { x.l.data(), x.r.data() };
    stage.process (io, block, 2);
    stage.set (0.0f);
    EXPECT_FALSE (stage.silent()) << "it fades first";
    stage.process (io, block, 2);
    EXPECT_FALSE (stage.silent());
    stage.process (io, (int) fadeFrames, 2);
    EXPECT_TRUE (stage.silent());
    stage.set (0.4f);
    EXPECT_FALSE (stage.silent());
}

// setGain: the same stage for a knob with a scale of its own (StemDeck's stem knob, -60..+6 dB).
TEST (GainStageLinear, HoldsTheGainItIsGivenAndIsExactAtUnityAndZero)
{
    const auto in = a3test::noise (4410, 0.4f, 5);
    for (const float gain : { 0.0f, 0.002f, 0.1f, 0.5f, 1.0f, 1.9952623f })
    {
        a3::GainStage stage;
        stage.prepare (rate);
        stage.setGain (gain);
        const auto out = a3test::runInBlocks (stage, in, block);
        for (size_t i = 0; i < in.l.size(); ++i)
        {
            if (gain == 0.0f || gain == 1.0f)
                ASSERT_EQ (out.l[i], in.l[i] * gain) << "gain " << gain;
            else
                ASSERT_NEAR (out.l[i], in.l[i] * gain, 2e-6f) << "gain " << gain;
        }
    }
}

TEST (GainStageLinear, AGainThatIsNoLevelIsSilence)
{
    for (const float gain : { -1.0f, std::numeric_limits<float>::quiet_NaN() })
    {
        a3::GainStage stage;
        stage.prepare (rate);
        stage.setGain (gain);
        EXPECT_TRUE (stage.silent());
    }
}

// The mute is the silence half alone: 10 ms down to exact 0, 10 ms back to the knob's level.
TEST (GainStageLinear, AMuteIsExactSilenceAndComesBackAtTheKnobsLevel)
{
    a3::GainStage stage;
    stage.prepare (rate);
    const auto out = a3test::runInBlocks (stage, ones (8192), block,
                                          [&] (size_t start) { stage.setGain (0.5f, start >= 1024 && start < 4096); });
    for (size_t i = 0; i < 1024; ++i)
        ASSERT_NEAR (out.l[i], 0.5f, 1e-6f);
    for (size_t i = 1024 + fadeFrames; i < 4096; ++i)
        ASSERT_EQ (out.l[i], 0.0f) << "frame " << i;
    for (size_t i = 4096 + fadeFrames; i < 8192; ++i)
        ASSERT_NEAR (out.l[i], 0.5f, 1e-6f) << "frame " << i;
    EXPECT_LT (largestStep (out.l), 0.005f);
}

TEST (GainStageLinear, FollowsTheSameLawAsSet)
{
    const auto in = a3test::noise (44100, 0.8f, 6);
    const auto controlAt = [] (size_t start) { return (float) (0.5 + 0.5 * std::sin ((double) start / 3000.0)); };
    a3::GainStage control, linear;
    control.prepare (rate);
    linear.prepare (rate);
    const auto a = a3test::runInBlocks (control, in, block, [&] (size_t s) { control.set (controlAt (s)); });
    const auto b = a3test::runInBlocks (linear, in, block, [&] (size_t s) { linear.setGain ((float) a3::laws::stageGain (controlAt (s))); });
    EXPECT_LT (a3test::maxAbsDiff (a, b), 2e-6);
}

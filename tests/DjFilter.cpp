// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>
#include "DjFilter.h"
#include "Laws.h"
#include "TestSignals.h"

namespace
{
constexpr double rate = 44100.0;

// The control value whose cutoff is `hz`, found by a scan over the law.
float controlAt (bool highPass, double hz)
{
    float best = 0.0f;
    double bestError = 1e9;
    for (int i = 0; i <= 10000; ++i)
    {
        const double c = i / 10000.0;
        const double error = std::abs (std::log (a3::laws::filterCutoffHz (highPass, c) / hz));
        if (error < bestError)
            bestError = error, best = (float) c;
    }
    return best;
}

void setUp (a3::FilterControls& c, int kind, bool highPass, double hz, float resonance = 0.0f)
{
    c.kind = kind;
    c.mode = highPass ? 1 : 0;
    c.frequency = controlAt (highPass, hz);
    c.resonance = resonance;
}

struct Multi
{
    std::vector<std::vector<float>> ch;
    std::vector<float*> ptr (size_t offset)
    {
        std::vector<float*> p;
        for (auto& c : ch)
            p.push_back (c.data() + offset);
        return p;
    }
};

Multi runFilter (a3::DjFilter& f, Multi in, const a3::FilterControls& c, bool on, int block)
{
    const size_t total = in.ch[0].size();
    for (size_t s = 0; s < total; s += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, total - s);
        auto p = in.ptr (s);
        f.process (p.data(), (int) p.size(), n, on, c);
    }
    return in;
}

Multi fromSine (int channels, double hz, size_t frames, float level = 0.5f)
{
    const auto s = a3test::sine (frames, hz, rate, level);
    return { std::vector<std::vector<float>> ((size_t) channels, s.l) };
}

double rmsTail (const std::vector<float>& x, size_t from)
{
    double sum = 0.0;
    for (size_t i = from; i < x.size(); ++i)
        sum += (double) x[i] * x[i];
    return std::sqrt (sum / (double) (x.size() - from));
}
}

TEST (DjFilter, HighPassCutsLowsLowPassCutsHighs)
{
    for (int kind : { 0, 1 })
        for (bool highPass : { true, false })
        {
            const double stopHz = highPass ? 100.0 : 10000.0;
            const double passHz = highPass ? 10000.0 : 100.0;
            a3::FilterControls c;
            setUp (c, kind, highPass, 1000.0);
            const size_t frames = 44100;
            double stopped = 0.0, passed = 0.0;
            for (double hz : { stopHz, passHz })
            {
                a3::DjFilter f;
                f.prepare (rate, 512, 2);
                const auto in = fromSine (2, hz, frames);
                const auto out = runFilter (f, in, c, true, 512);
                const double ratio = rmsTail (out.ch[0], 22050) / rmsTail (in.ch[0], 22050);
                (hz == stopHz ? stopped : passed) = ratio;
            }
            EXPECT_LE (20.0 * std::log10 (stopped), -20.0) << "kind " << kind << " hp " << highPass;
            EXPECT_GT (20.0 * std::log10 (passed), -6.0) << "kind " << kind << " hp " << highPass;
        }
}

TEST (DjFilter, OffIsTransparent)
{
    for (int kind : { 0, 1 })
    {
        a3::FilterControls c;
        setUp (c, kind, true, 1000.0, 0.5f);
        a3::DjFilter f;
        f.prepare (rate, 512, 2);
        const auto in = fromSine (2, 440.0, 20000);
        const auto out = runFilter (f, in, c, false, 256);
        double worst = 0.0;
        for (size_t i = 0; i < in.ch[0].size(); ++i)
            worst = std::max (worst, (double) std::abs (out.ch[0][i] - in.ch[0][i]));
        EXPECT_LE (worst, 1e-7);

        // on, then off again: transparent after the crossfade
        a3::DjFilter g;
        g.prepare (rate, 512, 2);
        auto buf = fromSine (2, 440.0, 20000);
        auto p = buf.ptr (0);
        g.process (p.data(), 2, 5000, true, c);
        auto q = buf.ptr (5000);
        g.process (q.data(), 2, 15000, false, c);
        const auto ref = fromSine (2, 440.0, 20000);
        for (size_t i = 8000; i < 20000; ++i)
            ASSERT_NEAR (buf.ch[0][i], ref.ch[0][i], 1e-7) << i;
    }
}

namespace
{
// A 200 Hz sine through a 1 kHz filter that changes it strongly (high-pass: about
// -28 dB; low-pass: passes). `change` flips one thing at changeFrame; returns the
// largest sample-to-sample step after the start-up, in units of the dry sine's own.
// Controls take effect on the 128-frame grid: the change is applied at frame 22016, 0.85 of a 200 Hz period
// in (sin = -0.8), where a hard step is large.
constexpr size_t changeFrame = 22000;
constexpr size_t stepBlock = 100;

struct FilterSetting { bool highPass; double cutoffHz; float resonance; };
const FilterSetting strongHighPass { true, 1000.0, 0.0f };
// A low-pass just above the sine: 12 dB (SVF) and 24 dB (ladder) differ clearly in phase there, and with
// a little resonance in level, yet neither amplifies the sine much.
const FilterSetting nearLowPass { false, 400.0, 0.2f };

double largestStepRelativeToDry (bool startOn, int startKind, const FilterSetting& start,
                                 const std::function<void (a3::FilterControls&, bool&)>& change)
{
    const size_t frames = 44100, settled = 8000;
    const auto dry = fromSine (2, 200.0, frames, 0.5f);
    double dryStep = 0.0;
    for (size_t i = 1; i < frames; ++i)
        dryStep = std::max (dryStep, (double) std::abs (dry.ch[0][i] - dry.ch[0][i - 1]));

    a3::FilterControls c;
    setUp (c, startKind, start.highPass, start.cutoffHz, start.resonance);
    bool on = startOn;
    a3::DjFilter f;
    f.prepare (rate, 512, 2);
    auto buf = dry;
    for (size_t s = 0; s < frames; s += stepBlock)
    {
        if (s == changeFrame)
            change (c, on);
        const int n = (int) std::min (stepBlock, frames - s);
        auto p = buf.ptr (s);
        f.process (p.data(), 2, n, on, c);
    }
    double step = 0.0;
    for (size_t i = settled; i < frames; ++i)
        step = std::max (step, (double) std::abs (buf.ch[0][i] - buf.ch[0][i - 1]));
    return step / dryStep;
}
}

TEST (DjFilter, SwitchingIsClickFree)
{
    constexpr double limit = 2.0;
    for (int startKind : { 0, 1 })
    {
        SCOPED_TRACE (startKind);
        {
            SCOPED_TRACE ("off -> on");
            EXPECT_LE (largestStepRelativeToDry (false, startKind, strongHighPass, [] (a3::FilterControls&, bool& on) { on = true; }), limit);
        }
        {
            SCOPED_TRACE ("on -> off");
            EXPECT_LE (largestStepRelativeToDry (true, startKind, strongHighPass, [] (a3::FilterControls&, bool& on) { on = false; }), limit);
        }
        {
            SCOPED_TRACE ("kind");
            EXPECT_LE (largestStepRelativeToDry (true, startKind, strongHighPass,
                                                 [&] (a3::FilterControls& c, bool&) { c.kind = 1 - startKind; }), limit);
        }
        {
            SCOPED_TRACE ("off -> on, near low-pass");
            EXPECT_LE (largestStepRelativeToDry (false, startKind, nearLowPass, [] (a3::FilterControls&, bool& on) { on = true; }), limit);
        }
        {
            SCOPED_TRACE ("on -> off, near low-pass");
            EXPECT_LE (largestStepRelativeToDry (true, startKind, nearLowPass, [] (a3::FilterControls&, bool& on) { on = false; }), limit);
        }
        {
            SCOPED_TRACE ("kind, near low-pass");
            EXPECT_LE (largestStepRelativeToDry (true, startKind, nearLowPass,
                                                 [&] (a3::FilterControls& c, bool&) { c.kind = 1 - startKind; }), limit);
        }
        {
            SCOPED_TRACE ("mode high-pass -> low-pass");
            EXPECT_LE (largestStepRelativeToDry (true, startKind, strongHighPass,
                                                 [] (a3::FilterControls& c, bool&) { setUp (c, c.kind, false, 1000.0); }), limit);
        }
        {
            SCOPED_TRACE ("mode low-pass -> high-pass");
            EXPECT_LE (largestStepRelativeToDry (true, startKind, FilterSetting { false, 1000.0, 0.0f },
                                                 [] (a3::FilterControls& c, bool&) { setUp (c, c.kind, true, 1000.0); }), limit);
        }
    }
}

TEST (DjFilter, AnyBlockSize)
{
    for (int kind : { 0, 1 })
    {
        a3::FilterControls c;
        setUp (c, kind, true, 1000.0, 0.4f);
        const auto in = fromSine (2, 700.0, 30000);
        Multi reference;
        for (int block : { 64, 128, 1000, 512 })
        {
            a3::DjFilter f;
            f.prepare (rate, 512, 2);
            // toggle on after a while so the crossfade and the latch grid are in play
            Multi buf = in;
            size_t s = 0;
            while (s < buf.ch[0].size())
            {
                const int n = (int) std::min<size_t> ((size_t) block, buf.ch[0].size() - s);
                auto p = buf.ptr (s);
                f.process (p.data(), 2, n, s >= 1000, c);
                s += (size_t) n;
            }
            if (reference.ch.empty())
                reference = buf;
            else
                for (size_t i = 0; i < buf.ch[0].size(); ++i)
                    ASSERT_NEAR (buf.ch[0][i], reference.ch[0][i], 1e-6) << "block " << block << " at " << i;
        }
    }
}

TEST (DjFilter, SixteenChannelsAreIdentical)
{
    for (int kind : { 0, 1 })
    {
        a3::FilterControls c;
        setUp (c, kind, true, 1000.0, 0.3f);

        a3::DjFilter wide;
        wide.prepare (rate, 512, 16);
        const auto same = fromSine (16, 300.0, 20000);
        const auto out = runFilter (wide, same, c, true, 300);
        for (int ch = 1; ch < 16; ++ch)
            EXPECT_EQ (out.ch[(size_t) ch], out.ch[0]) << "channel " << ch;

        // different signals: each equals the 2-channel result of its own signal
        Multi mixed;
        for (int ch = 0; ch < 16; ++ch)
            mixed.ch.push_back (a3test::sine (20000, 100.0 + 90.0 * ch, rate, 0.4f).l);
        a3::DjFilter wide2;
        wide2.prepare (rate, 512, 16);
        const auto outWide = runFilter (wide2, mixed, c, true, 300);
        for (int ch = 0; ch < 16; ++ch)
        {
            a3::DjFilter narrow;
            narrow.prepare (rate, 512, 2);
            Multi two { { mixed.ch[(size_t) ch], mixed.ch[(size_t) ch] } };
            const auto outNarrow = runFilter (narrow, two, c, true, 300);
            EXPECT_EQ (outWide.ch[(size_t) ch], outNarrow.ch[0]) << "channel " << ch;
        }
    }
}

namespace
{
// Every control of the desk's law moved while it runs: the knob, high/low-pass, on/off, the resonance, the kind.
std::vector<float> deskLawRun (int kind)
{
    const size_t frames = 40000;
    auto in = fromSine (2, 180.0, frames, 0.3f);
    const auto mid = a3test::sine (frames, 1300.0, rate, 0.2f), high = a3test::sine (frames, 7100.0, rate, 0.1f);
    for (auto& channel : in.ch)
        for (size_t i = 0; i < frames; ++i)
            channel[i] += mid.l[i] + high.l[i];
    a3::FilterControls c;
    c.kind = kind;
    a3::DjFilter f;
    f.prepare (rate, 512, 2);
    constexpr size_t block = 128;
    for (size_t s = 0; s < frames; s += block)
    {
        const size_t n = std::min (block, frames - s), index = s / block;
        c.frequency = 0.5f + 0.5f * (float) std::sin (0.05 * (double) index);
        c.mode = (index / 40) % 2 == 0 ? 1 : 0;
        c.resonance = (index / 25) % 2 == 0 ? 0.0f : 0.6f;
        const bool on = (index / 70) % 3 != 2;
        auto p = in.ptr (s);
        f.process (p.data(), 2, (int) n, on, c);
    }
    return in.ch[0];
}
}

// Core plays the desk's law (HP/LP key, on/off): its output, recorded before the bipolar law came in.
TEST (DjFilter, TheDeskLawIsUnchanged)
{
    const std::vector<float> golden[] {
        { 0.0188986361f, 0.00891444087f, 0.229617015f, -0.124699175f, -0.201189831f, 0.00260702311f, 0.391943276f,
          -0.132417142f, 0.00371845439f, -0.523220599f, -0.286601454f, -0.197241127f, 0.197564542f, 0.0102718025f,
          -0.376331955f, 0.449433565f, 0.231869504f, -0.10139744f, 0.316573679f, 0.257913321f },
        { -0.0585143268f, 0.0243004262f, 0.227996618f, 0.0102912039f, -0.295887172f, -0.0943838432f, -0.080769062f,
          -0.0910082161f, 0.116579175f, -0.523220599f, -0.286601454f, -0.197241127f, 0.197564542f, 0.193109393f,
          -0.276867002f, -0.12477994f, 0.102640435f, -0.0834062248f, 0.000549077988f, 0.125163019f } };
    for (int kind : { 0, 1 })
    {
        const auto out = deskLawRun (kind);
        for (size_t row = 0; row < golden[kind].size(); ++row)
            EXPECT_NEAR (out[1500 + 2003 * row], golden[kind][row], 1e-6) << "kind " << kind << ", row " << row;
    }
}

namespace
{
using Knob = std::function<float (size_t frame)>;   // the bipolar FILTER knob over time

std::vector<float> bipolarRun (const std::vector<float>& in, const Knob& knob, int block = 128)
{
    a3::FilterControls c;
    c.law = (int) a3::FilterLaw::bipolar;
    a3::DjFilter f;
    f.prepare (rate, 512, 2);
    Multi buf { { in, in } };
    for (size_t s = 0; s < in.size(); s += (size_t) block)
    {
        c.frequency = knob (s);
        auto p = buf.ptr (s);
        f.process (p.data(), 2, (int) std::min ((size_t) block, in.size() - s), false, c);   // no on/off key: the knob is it
    }
    EXPECT_EQ (buf.ch[0], buf.ch[1]);
    return buf.ch[0];
}

double largestStep (const std::vector<float>& x, size_t from = 1)
{
    double step = 0.0;
    for (size_t i = from; i < x.size(); ++i)
        step = std::max (step, (double) std::abs (x[i] - x[i - 1]));
    return step;
}

constexpr size_t moveFrame = 22016;   // on the 128-frame grid

Knob jump (float from, float to) { return [=] (size_t frame) { return frame < moveFrame ? from : to; }; }

Knob turn (float from, float to, double seconds)
{
    return [=] (size_t frame) {
        const double t = std::clamp (((double) frame - (double) moveFrame) / (seconds * rate), 0.0, 1.0);
        return from + (to - from) * (float) t;
    };
}
}

TEST (DjFilter, BipolarLeftIsLowPassRightIsHighPass)
{
    const size_t frames = 44100;
    const auto levelDb = [&] (double hz, float knob) {
        const auto in = a3test::sine (frames, hz, rate, 0.5f).l;
        return 20.0 * std::log10 (rmsTail (bipolarRun (in, jump (knob, knob)), 22050) / rmsTail (in, 22050));
    };
    EXPECT_LT (levelDb (5000.0, 0.2f), -20.0);
    EXPECT_GT (levelDb (60.0, 0.2f), -1.0);
    EXPECT_LT (levelDb (60.0, 0.8f), -20.0);
    EXPECT_GT (levelDb (5000.0, 0.8f), -1.0);
}

// Bit for bit, not "nearly": the sign of a zero and a denormal come through too.
TEST (DjFilter, BipolarCentreIsBitExact)
{
    auto in = a3test::noise (44100, 0.9f, 7).l;
    in[30000] = -0.0f;
    in[30001] = 1e-40f;
    const auto sameBits = [] (float a, float b) { return std::memcmp (&a, &b, sizeof a) == 0; };
    for (float knob : { 0.5f, 0.49f, 0.51f })
    {
        const auto out = bipolarRun (in, jump (knob, knob));
        for (size_t i = 0; i < in.size(); ++i)
            ASSERT_TRUE (sameBits (out[i], in[i])) << "knob " << knob << " at " << i;
    }
    for (float from : { 0.0f, 0.3f, 0.7f, 1.0f })
    {
        const auto out = bipolarRun (in, jump (from, 0.5f));
        EXPECT_FALSE (sameBits (out[moveFrame - 1], in[moveFrame - 1])) << "it filtered before";
        for (size_t i = moveFrame + 441; i < in.size(); ++i)   // 10 ms later
            ASSERT_TRUE (sameBits (out[i], in[i])) << "from " << from << " at " << i;
    }
}

TEST (DjFilter, BipolarCrossingTheCentreHasNoStepAndNoHole)
{
    const auto in = a3test::sine (66150, 1000.0, rate, 0.5f).l;
    constexpr size_t window = 441;   // ten periods, 10 ms
    for (double seconds : { 0.0, 0.02, 0.05, 0.5 })
        for (bool rightwards : { true, false })
        {
            const auto out = bipolarRun (in, turn (rightwards ? 0.4f : 0.6f, rightwards ? 0.6f : 0.4f, seconds));
            EXPECT_LE (largestStep (out, 8000), 1.1 * largestStep (in)) << seconds << " s, rightwards " << rightwards;
            for (size_t at = 8000; at + window <= out.size(); at += 50)
            {
                double sum = 0.0;
                for (size_t i = at; i < at + window; ++i)
                    sum += (double) out[i] * out[i];
                const double db = 10.0 * std::log10 (sum / (double) window / (0.5 * 0.5 / 2.0));
                ASSERT_GT (db, -1.0) << seconds << " s, rightwards " << rightwards << ", at " << at;
            }
        }
}

TEST (DjFilter, BipolarMovesAreClickFree)
{
    const auto in = a3test::sine (44100, 200.0, rate, 0.5f).l;
    struct Move { float from, to; };
    for (const auto& move : { Move { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 0.5f, 0.0f }, { 0.5f, 1.0f }, { 0.0f, 0.5f }, { 1.0f, 0.5f } })
        for (double seconds : { 0.0, 0.03 })
            EXPECT_LE (largestStep (bipolarRun (in, turn (move.from, move.to, seconds)), 8000), 2.0 * largestStep (in))
                << move.from << " to " << move.to << " in " << seconds << " s";
}

namespace
{
constexpr size_t fade = 441;   // 10 ms

// From `start` on: a high-pass at the knob's right end, its state clear, fading in from dry over 10 ms.
void expectHighPassFadesInFrom (size_t start, const std::vector<float>& in, const std::vector<float>& out)
{
    juce::dsp::StateVariableTPTFilter<float> highPass;
    highPass.prepare ({ rate, 512, 1 });
    highPass.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highPass.setCutoffFrequency ((float) a3::laws::bipolarFilter (1.0).hz);
    highPass.setResonance (0.7071f);
    for (size_t i = 0; i < 3 * fade; ++i)
    {
        const float x = in[start + i];
        const float weight = std::min (1.0f, (float) (i + 1) / (float) fade);
        ASSERT_NEAR (out[start + i], x + weight * (highPass.processSample (0, x) - x), 1e-4) << i;
    }
}
}

// End to end the other way: 10 ms out through dry, then the new side fades in at its own cutoff from the first
// sample. A glide there would sweep through the whole spectrum.
TEST (DjFilter, BipolarASideChangeStartsAtTheNewCutoff)
{
    const auto in = a3test::sine (44100, 1000.0, rate, 0.5f).l;
    expectHighPassFadesInFrom (moveFrame + fade, in, bipolarRun (in, jump (0.0f, 1.0f)));
}

// Low-pass before, now resting in the centre: nothing of the old side is heard, so there is no dip to wait for.
TEST (DjFilter, BipolarFromTheCentreStartsOnTheNewSideAtOnce)
{
    const auto in = a3test::sine (44100, 100.0, rate, 0.5f).l;
    expectHighPassFadesInFrom (moveFrame, in, bipolarRun (in, [] (size_t frame) {
        return frame < 8000 ? 0.0f : frame < moveFrame ? 0.5f : 1.0f;
    }));
}

TEST (DjFilter, BipolarDoesNotDependOnTheBlockSize)
{
    const auto in = a3test::noise (44100, 0.5f, 11).l;
    // Moves at multiples of 1280 only, a boundary of every block below.
    const Knob knob = [] (size_t frame) { constexpr float at[] { 0.5f, 0.1f, 0.9f, 0.5f, 0.7f, 0.3f }; return at[(frame / 1280) % 6]; };
    const auto reference = bipolarRun (in, knob, 64);
    for (int block : { 128, 256, 160 })
    {
        const auto out = bipolarRun (in, knob, block);
        for (size_t i = 0; i < in.size(); ++i)
            ASSERT_NEAR (out[i], reference[i], 1e-6) << "block " << block << " at " << i;
    }
}

// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — unit tests for the pure C++ engines (no JUCE needed).
#include "dsp/DeckEngine.h"
#include "dsp/MixerFx.h"
#include "dsp/Sampler.h"
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf ("  ok   "); std::printf (__VA_ARGS__); std::printf ("\n"); } \
                              else { ++failures; std::printf ("  FAIL "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

using namespace tv;

static DeckParams quietDeck()
{
    DeckParams p;
    p.wowDepth = p.flutterDepth = 0; p.rumble = 0; p.dust = p.pops = p.hiss = 0; p.thump = 0; p.skipSens = 0;
    p.startTime = 0.01f; p.brakeTime = 0.5f; p.leadIn = 0; p.igd = 0; p.humLevel = 0;
    return p;
}

struct DeckRig
{
    DeckEngine d; double sr; std::vector<float> L, R, dL, dR, g;
    explicit DeckRig (double s) : sr (s) { d.prepare (sr); d.setSeed (7); L.resize (512); R.resize (512); dL.resize (512); dR.resize (512); g.resize (512); }
    void run (const AudioData* rec, const DeckParams& p, double seconds, std::vector<float>* capture = nullptr)
    {
        int total = (int) (seconds * sr);
        BeatInfo b { 0.0, 2.0 / sr };
        while (total > 0)
        {
            int n = std::min (512, total);
            d.process (rec, p, b, L.data(), R.data(), dL.data(), dR.data(), g.data(), n);
            if (capture) capture->insert (capture->end(), L.begin(), L.begin() + n);
            total -= n; b.ppqStart += n * b.beatsPerSample;
        }
    }
};

int main()
{
    std::printf ("Analysis\n");
    AudioData brk = makeFactoryBreak (44100.0);
    CHECK (std::abs (brk.bpm - 90.0) < 1.0, "factory break BPM detected as %.2f (expected 90)", brk.bpm);
    CHECK (brk.onsets.size() >= 16, "found %d transients", (int) brk.onsets.size());
    CHECK (brk.overview.size() == 1024, "colour overview built");
    SliceMap sm; int64_t taps[64]; for (auto& t : taps) t = -1;
    computeSlices (brk, ChopMode::Grid, 16, taps, sm);
    CHECK (sm.count == 16 && sm.start[1] == brk.length() / 16, "grid chop: 16 equal slices");

    std::printf ("Deck physics\n");
    {
        DeckRig r (48000.0); DeckParams p = quietDeck();
        r.d.onNewRecord (0, brk.sampleRate); r.d.play (0);
        r.run (&brk, p, 1.0);
        const double p0 = r.d.pos; r.run (&brk, p, 1.0);
        CHECK (std::abs ((r.d.pos - p0) - 44100.0) < 2.0, "33 1/3 at 0%%: 1 s of host time plays %.1f source samples (44100)", r.d.pos - p0);
        p.pitch = 0.08; r.run (&brk, p, 0.5);
        const double p1 = r.d.pos; r.run (&brk, p, 1.0);
        CHECK (std::abs ((r.d.pos - p1) - 44100.0 * 1.08) < 2.0, "+8%% pitch plays %.1f per second (47628)", r.d.pos - p1);
        p.pitch = 0; p.rpmPlayed = 45.0; r.run (&brk, p, 0.5);
        const double p2 = r.d.pos; r.run (&brk, p, 1.0);
        CHECK (std::abs ((r.d.pos - p2) - 44100.0 * 45.0 / (100.0 / 3.0)) < 2.0, "45 RPM plays 1.35x (%.1f)", r.d.pos - p2);
        p.rpmPlayed = 100.0 / 3.0;
        r.d.pause(); r.run (&brk, p, 0.3);
        CHECK (r.d.vel > 0.0 && r.d.vel < 1.0, "brake: still slowing after 0.3 s (vel %.3f)", r.d.vel);
        r.run (&brk, p, 0.5);
        CHECK (r.d.vel == 0.0, "brake: stopped after the 0.5 s brake time");
        // hand / scratch follows the target position
        const double spr = 1.8 * 44100.0;
        const double startRev = r.d.pos / spr;
        r.d.setHand (true, startRev + 0.5); r.run (&brk, p, 0.3);
        CHECK (std::abs (r.d.pos / spr - (startRev + 0.5)) < 0.005, "scratch: record follows the hand to +0.5 rev");
        r.d.setHand (true, startRev); r.run (&brk, p, 0.3);
        CHECK (std::abs (r.d.pos / spr - startRev) < 0.005, "scratch: and back again");
        r.d.setHand (false, 0);
        // locked groove keeps the needle inside one revolution
        p.lockedGroove = true; r.d.play (0); r.run (&brk, p, 0.05);
        const double lockStart = r.d.pos; bool inside = true;
        for (int k = 0; k < 40; ++k) { r.run (&brk, p, 0.1); inside &= r.d.pos >= lockStart - 2000 && r.d.pos < lockStart + spr + 2000; }
        CHECK (inside, "locked groove loops one revolution");
        p.lockedGroove = false;
    }
    {
        // run-out + auto-return
        AudioData shortRec; shortRec.sampleRate = 48000; shortRec.L.assign (48000, 0.1f); shortRec.R = shortRec.L;
        DeckRig r (48000.0); DeckParams p = quietDeck(); p.runOut = true; p.autoReturn = true;
        r.d.onNewRecord (0, 48000); r.d.play (0);
        r.run (&shortRec, p, 1.0 + 1.8 * 2 + 0.2);
        CHECK (r.d.armUp && r.d.atEnd, "auto-return lifts the arm after two run-out loops");
    }
    {
        // determinism
        DeckParams p; p.leadIn = 0;
        std::vector<float> a, b, c;
        DeckRig r1 (44100.0), r2 (44100.0), r3 (44100.0); r3.d.setSeed (8);
        for (auto* r : { &r1, &r2, &r3 }) { r->d.onNewRecord (0, brk.sampleRate); r->d.play (0); }
        r1.run (&brk, p, 2.0, &a); r2.run (&brk, p, 2.0, &b); r3.run (&brk, p, 2.0, &c);
        CHECK (a == b, "same seed gives identical crackle and output");
        CHECK (a != c, "a different seed gives different crackle");
        double rms = 0; bool finite = true; for (float v : a) { rms += v * v; finite &= std::isfinite (v); }
        CHECK (finite && std::sqrt (rms / a.size()) > 0.02, "deck output is finite and audible (rms %.3f)", std::sqrt (rms / a.size()));
    }

    std::printf ("Mixer\n");
    {
        MixerFx m; m.prepare (48000, 512); MixerParams p; p.drive = 0;
        std::vector<float> L (4800), R (4800), fg (4800);
        auto sine = [&] (double f) { for (int i = 0; i < 4800; ++i) L[(size_t) i] = R[(size_t) i] = (float) std::sin (kTwoPi * f * i / 48000.0); };
        auto rmsTail = [&] { double s = 0; for (int i = 2400; i < 4800; ++i) s += L[(size_t) i] * L[(size_t) i]; return std::sqrt (s / 2400); };
        sine (50); m.process (L.data(), R.data(), nullptr, fg.data(), p, 4800); const double open = rmsTail();
        m.reset(); sine (50); p.killL = true; m.process (L.data(), R.data(), nullptr, fg.data(), p, 4800); const double killed = rmsTail();
        CHECK (20 * std::log10 (killed / open) < -20, "low kill removes a 50 Hz tone (%.1f dB)", 20 * std::log10 (killed / open));
        p.killL = false; p.xfader = 0.99f; p.cutLagMm = 1.0f; m.reset(); sine (1000);
        m.process (L.data(), R.data(), nullptr, fg.data(), p, 4800);
        CHECK (fg[4799] < 1e-4f, "crossfader inside the cut-in lag is fully closed");
        p.hamster = true; m.reset(); m.process (L.data(), R.data(), nullptr, fg.data(), p, 4800);
        CHECK (fg[4799] > 0.99f, "hamster switch flips the crossfader");
    }

    std::printf ("Scratch patterns\n");
    {
        int edges = 0; float pos, g, last = 1;
        for (int i = 0; i < 1000; ++i) { patterns::eval (patterns::Transformer, i / 1000.0f, pos, g); if (g != last) ++edges; last = g; }
        CHECK (edges == 15, "transformer gate chops 8 times per cycle (%d edges)", edges);
        patterns::eval (patterns::Baby, 0.5f, pos, g);
        CHECK (std::abs (pos - 1.0f) < 1e-3f, "baby scratch reaches the full throw mid-cycle");
    }

    std::printf ("Sampler\n");
    {
        AudioData clicks; clicks.sampleRate = 48000; clicks.L.assign (48000 * 2, 0.0f); clicks.R = clicks.L;
        for (int s = 0; s < 16; ++s) { clicks.L[(size_t) (s * 6000)] = 1.0f; clicks.R[(size_t) (s * 6000)] = 1.0f; }
        computeSlices (clicks, ChopMode::Grid, 16, taps, sm);
        Sampler smp; smp.prepare (48000); SamplerParams sp; sp.zeroSnap = false; sp.microFade = false; sp.level = 1.0f; sp.attackMs = 0.0f;
        std::vector<float> L (24000, 0), R (24000, 0);
        PadEvent ev; ev.offset = 300; ev.pad = 0; ev.vel = 1.0f; ev.on = true;
        BeatInfo beat { 0.0, 2.0 / 48000.0 };          // 120 BPM
        smp.process (&clicks, sm, sp, &ev, 1, beat, L.data(), R.data(), 24000);
        int first = -1; for (int i = 0; i < 24000; ++i) if (std::abs (L[(size_t) i]) > 1e-6f) { first = i; break; }
        CHECK (first == 300, "pad hit lands exactly on its sample offset (%d)", first);
        // note repeat 1/16 at 120 BPM: 0.125 s = 6000 samples
        smp.reset(); std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
        sp.repeat = 3; ev.offset = 0;
        smp.process (&clicks, sm, sp, &ev, 1, beat, L.data(), R.data(), 24000);
        std::vector<int> hits; for (int i = 0; i < 24000; ++i) if (L[(size_t) i] > 0.5f) hits.push_back (i);
        CHECK (hits.size() >= 4 && hits[0] == 0 && hits[1] == 6000 && hits[2] == 12000 && hits[3] == 18000, "note repeat 1/16 retriggers every 6000 samples");
        smp.reset(); std::fill (L.begin(), L.end(), 0.0f); sp.swing = 75;
        smp.process (&clicks, sm, sp, &ev, 1, beat, L.data(), R.data(), 24000);
        hits.clear(); for (int i = 0; i < 24000; ++i) if (L[(size_t) i] > 0.5f) hits.push_back (i);
        CHECK (hits.size() >= 3 && hits[1] == 9000 && hits[2] == 12000, "75%% swing pushes the off-beat 16th to 9000");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL ENGINE TESTS PASSED" : "ENGINE TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}

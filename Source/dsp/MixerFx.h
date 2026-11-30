// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — DJ mixer channel and lo-fi colour:
// trim, phono preamp drive, bass drive, 3-band isolator, bipolar filter, mono/MS tools,
// sub-bass mono maker, tone, room sim, vintage sampler DAC, cassette pass, SP-404 style comp,
// channel fader and scratch crossfader (curve, cut-in lag, hamster, transform).
#pragma once
#include "DspCore.h"
#include <vector>

namespace tv
{
struct MixerParams
{
    float gainDb = 0, drive = 0.2f, bassDrive = 0; int preamp = 0;
    float eqLowDb = 0, eqMidDb = 0, eqHighDb = 0; bool killL = false, killM = false, killH = false; float xLow = 250, xHigh = 2500;
    float filter = 0, filterRes = 0.3f;
    int monoMode = 0, msMode = 0; bool phaseInv = false; float monoBassHz = 0;
    float tone = 1.0f; int room = 0;
    int dac = 0; float bits = 24, rate = 48000; bool antiAlias = true;
    float cassette = 0, sp404 = 0;
    float lineFader = 1, lineCurve = 0.5f, xfader = 0, xCurve = 0.8f, cutLagMm = 1.0f; bool hamster = false, transform = false;
};

class MixerFx
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        delayL.assign (8192, 0.0f); delayR.assign (8192, 0.0f);
        (void) maxBlock;
        comp.set (1.0, 120.0, sr);
        gateSmooth.setLP (900.0, sr);
        reset();
    }
    void setSeed (uint64_t s) { rng.seed (s ^ 0xA5A5A5A5ULL); }
    void reset()
    {
        for (auto& ch : iso) for (auto& b : ch) b.reset();
        for (auto* b : { &mb1, &mb2, &r1L, &r2L, &r3L, &r1R, &r2R, &r3R, &aa1L, &aa2L, &aa1R, &aa2R, &bassShL, &bassShR })
            b->reset();
        svfL.reset(); svfR.reset();
        for (auto* o : { &toneL, &toneR, &bdL, &bdR, &tubeDcL, &tubeDcR, &seventiesL, &seventiesR, &casLpL, &casLpR, &casHiss, &wobble })
            o->reset();
        std::fill (delayL.begin(), delayL.end(), 0.0f); std::fill (delayR.begin(), delayR.end(), 0.0f);
        holdL = holdR = 0; decAcc = 1.0; wIdx = 0; casPh1 = casPh2 = 0; dropGain = 1; dropTarget = 1; dropLeft = 0; comp.env = 0;
        gateSmooth.y = 1.0f;
    }

    // Processes in place (pre-fader result) and writes the per-sample fader gain.
    void process (float* L, float* R, const float* patternGate, float* faderGain, const MixerParams& p, int n)
    {
        update (p);
        const float trim = dbToGain (p.gainDb);
        const float d = 1.0f + p.drive * 8.0f, dNorm = 1.0f / std::sqrt (d);
        const float bd = p.bassDrive;
        const float gLo = (p.killL || p.eqLowDb <= -25.9f) ? 0.0f : dbToGain (p.eqLowDb);
        const float gMi = (p.killM || p.eqMidDb <= -25.9f) ? 0.0f : dbToGain (p.eqMidDb);
        const float gHi = (p.killH || p.eqHighDb <= -25.9f) ? 0.0f : dbToGain (p.eqHighDb);
        const bool eqFlat = std::abs (gLo - 1.0f) < 1e-6f && std::abs (gMi - 1.0f) < 1e-6f && std::abs (gHi - 1.0f) < 1e-6f;
        const float fAmt = clampf (std::abs (p.filter) / 0.05f, 0, 1);
        const bool useDac = p.dac > 0;
        const float bits = useDac ? dacBits : p.bits;
        const double rate = useDac ? dacRate : p.rate;
        const bool aa = useDac ? dacAA : p.antiAlias;
        const bool crush = bits < 23.9f, decimate = rate < sr * 0.99;
        const float steps = std::pow (2.0f, bits - 1.0f);
        const double decInc = rate / sr;
        const float lineG = std::pow (clampf (p.lineFader, 0, 1), 1.0f + 3.0f * p.lineCurve);
        float xg = 1.0f;
        {
            float x = p.hamster ? 1.0f - p.xfader : p.xfader;
            float open = 1.0f - clampf (p.cutLagMm, 0.1f, 5.0f) / 45.0f;
            float t = x / open;
            float k = (1.0f - p.xCurve) * 2.0f + 0.01f;
            xg = t >= 1.0f ? 0.0f : std::pow ((float) std::cos (t * kPi * 0.5), k);
        }

        for (int i = 0; i < n; ++i)
        {
            float l = L[i] * trim, r = R[i] * trim;
            // phono preamp drive
            if (p.drive > 0.001f)
            {
                float sl, sR;
                switch (p.preamp)
                {
                    case 1:  sl = tubeDcL.hp (std::tanh (d * l + 0.15f * d * l * l)); sR = tubeDcR.hp (std::tanh (d * r + 0.15f * d * r * r)); break;
                    case 2:  sl = seventiesL.lp (std::tanh (d * l * 0.8f) * 1.1f); sR = seventiesR.lp (std::tanh (d * r * 0.8f) * 1.1f); break;
                    default: sl = clipPoly (d * l); sR = clipPoly (d * r); break;
                }
                l += p.drive * (sl * dNorm - l); r += p.drive * (sR * dNorm - r);
            }
            // bass drive / input transformer weight
            if (bd > 0.001f)
            {
                float lowL = bdL.lp (l), lowR = bdR.lp (r);
                l += bd * (std::tanh (lowL * (1 + 6 * bd)) * 0.9f - lowL * 0.4f);
                r += bd * (std::tanh (lowR * (1 + 6 * bd)) * 0.9f - lowR * 0.4f);
                l = bassShL.process (l); r = bassShR.process (r);
            }
            // isolator EQ
            if (! eqFlat)
            {
                l = isolate (iso[0], l, gLo, gMi, gHi);
                r = isolate (iso[1], r, gLo, gMi, gHi);
            }
            // bipolar DJ filter
            if (fAmt > 0)
            {
                float lp, bp, hp, lp2, bp2, hp2;
                svfL.process (l, lp, bp, hp); svfR.process (r, lp2, bp2, hp2);
                float fl = p.filter < 0 ? lp : hp, fr = p.filter < 0 ? lp2 : hp2;
                l += fAmt * (fl - l); r += fAmt * (fr - r);
            }
            // stereo tools
            switch (p.monoMode) { case 1: { float m = 0.5f * (l + r); l = r = m; break; } case 2: r = l; break; case 3: l = r; break; default: break; }
            if (p.msMode == 1) { float m = 0.5f * (l + r); l = r = m; }
            else if (p.msMode == 2) { float s = 0.5f * (l - r); l = s; r = -s; }
            if (p.phaseInv) { l = -l; r = -r; }
            if (p.monoBassHz > 20.0f)
            {
                float m = 0.5f * (l + r), s = 0.5f * (l - r);
                s -= mb2.process (mb1.process (s));
                l = m + s; r = m - s;
            }
            // tone + room
            if (p.tone < 0.995f) { l = toneL.lp (l); r = toneR.lp (r); }
            if (p.room > 0) { l = r3L.process (r2L.process (r1L.process (l))); r = r3R.process (r2R.process (r1R.process (r))); if (p.room == 2) { float m = 0.5f * (l + r); l = 0.3f * l + 0.7f * m; r = 0.3f * r + 0.7f * m; } }
            // vintage sampler DAC: anti-alias, sample-rate reduction, bit depth
            if (decimate || crush)
            {
                float il = l, ir = r;
                if (decimate && aa) { il = aa2L.process (aa1L.process (il)); ir = aa2R.process (aa1R.process (ir)); }
                if (decimate)
                {
                    decAcc += decInc;
                    if (decAcc >= 1.0) { decAcc -= 1.0; holdL = il; holdR = ir; }
                    il = holdL; ir = holdR;
                }
                if (crush) { il = std::round (il * steps) / steps; ir = std::round (ir * steps) / steps; }
                l = il; r = ir;
                if (useDac && p.dac == 1) { l = std::tanh (l * 1.3f) / 1.1f; r = std::tanh (r * 1.3f) / 1.1f; }
            }
            // cassette pass
            if (p.cassette > 0.001f)
            {
                const float c = p.cassette;
                delayL[(size_t) wIdx] = l; delayR[(size_t) wIdx] = r;
                casPh1 += 0.55 / sr; casPh1 -= std::floor (casPh1); casPh2 += 6.5 / sr; casPh2 -= std::floor (casPh2);
                float wob = wobble.lp (rng.bip());
                double dms = 6.0 + c * (1.3 * std::sin (kTwoPi * casPh1) + 0.15 * std::sin (kTwoPi * casPh2) + 8.0 * wob);
                double rd = (double) wIdx - dms * 0.001 * sr; while (rd < 0) rd += (double) delayL.size();
                l = readRing (delayL, rd); r = readRing (delayR, rd);
                wIdx = (wIdx + 1) % (int) delayL.size();
                float h = casHiss.hp (rng.bip()) * 0.006f * c;
                l = casLpL.lp (std::tanh (l * (1.0f + c)) / (1.0f + 0.5f * c)) + h;
                r = casLpR.lp (std::tanh (r * (1.0f + c)) / (1.0f + 0.5f * c)) + h;
                if (dropLeft <= 0 && rng.uf() < c * 0.25f / (float) sr) { dropLeft = (int) ((0.03 + 0.06 * rng.uni()) * sr); dropTarget = 0.35f + 0.3f * rng.uf(); }
                if (dropLeft > 0) --dropLeft; else dropTarget = 1.0f;
                dropGain += 0.004f * (dropTarget - dropGain);
                l *= dropGain; r *= dropGain;
            }
            // SP-404 style pumping compressor
            if (p.sp404 > 0.001f)
            {
                float env = comp.process (0.5f * (l + r));
                float edb = 20.0f * std::log10 (env + 1e-6f);
                float over = std::max (0.0f, edb + 24.0f);
                float grDb = -over * (1.0f - 1.0f / 8.0f) * p.sp404;
                float gg = dbToGain (grDb + p.sp404 * 9.0f);
                l *= gg; r *= gg;
            }
            L[i] = l; R[i] = r;
            // faders: channel line fader * crossfader * transform * auto-scratch gate (lightly smoothed)
            float gt = (p.transform ? 0.0f : 1.0f) * (patternGate ? patternGate[i] : 1.0f) * xg;
            faderGain[i] = lineG * gateSmooth.lp (gt);
        }
    }

private:
    static float clipPoly (float x) { x = clampf (x, -1.5f, 1.5f); return x - (4.0f / 27.0f) * x * x * x; }
    static float readRing (const std::vector<float>& b, double pos)
    {
        size_t n = b.size(); size_t i = (size_t) pos; float f = (float) (pos - (double) i);
        return b[i % n] * (1 - f) + b[(i + 1) % n] * f;
    }
    void update (const MixerParams& p)
    {
        // Linkwitz-Riley 4th-order band splits (each band = two Butterworth biquads)
        for (auto& ch : iso)
        {
            setKeep (ch[0], [&] (Biquad& b) { b.setLP (p.xLow, 0.7071, sr); });  setKeep (ch[1], [&] (Biquad& b) { b.setLP (p.xLow, 0.7071, sr); });
            setKeep (ch[2], [&] (Biquad& b) { b.setHP (p.xLow, 0.7071, sr); });  setKeep (ch[3], [&] (Biquad& b) { b.setHP (p.xLow, 0.7071, sr); });
            setKeep (ch[4], [&] (Biquad& b) { b.setLP (p.xHigh, 0.7071, sr); }); setKeep (ch[5], [&] (Biquad& b) { b.setLP (p.xHigh, 0.7071, sr); });
            setKeep (ch[6], [&] (Biquad& b) { b.setHP (p.xHigh, 0.7071, sr); }); setKeep (ch[7], [&] (Biquad& b) { b.setHP (p.xHigh, 0.7071, sr); });
        }
        if (std::abs (p.filter) > 0.0f)
        {
            double fc = p.filter < 0 ? 20000.0 * std::pow (60.0 / 20000.0, (double) -p.filter) : 20.0 * std::pow (8000.0 / 20.0, (double) p.filter);
            svfL.set (fc, 0.5 + p.filterRes * 8.0, sr); svfR.set (fc, 0.5 + p.filterRes * 8.0, sr);
        }
        if (p.monoBassHz > 20.0f) { setKeep (mb1, [&] (Biquad& b) { b.setLP (p.monoBassHz, 0.7071, sr); }); setKeep (mb2, [&] (Biquad& b) { b.setLP (p.monoBassHz, 0.7071, sr); }); }
        toneL.setLP (1500.0 * std::pow (22000.0 / 1500.0, (double) p.tone), sr); toneR.a = toneL.a;
        bdL.setLP (180, sr); bdR.a = bdL.a;
        setKeep (bassShL, [&] (Biquad& b) { b.setLowShelf (90, p.bassDrive * 4.0, sr); }); setKeep (bassShR, [&] (Biquad& b) { b.setLowShelf (90, p.bassDrive * 4.0, sr); });
        tubeDcL.setLP (15, sr); tubeDcR.a = tubeDcL.a;
        seventiesL.setLP (9000, sr); seventiesR.a = seventiesL.a;
        switch (p.room)
        {
            case 1: roomSet (120, 1500, 4.0, 7000); break;     // boombox
            case 2: roomSet (300, 2000, 6.0, 5000); break;     // crate-shop portable
            case 3: roomSet (30, 80, 1.0, 20000); break;       // studio monitors
            default: break;
        }
        // DAC presets: SP-1200, MPC60, MPC3000, S950, SP-404
        const float b[] = { 24, 12, 12, 16, 12, 16 }; const double rt[] = { 48000, 26040, 40000, 44100, 31250, 44100 }; const bool a[] = { true, false, true, true, true, true };
        int k = std::min (5, std::max (0, p.dac));
        dacBits = b[k]; dacRate = rt[k]; dacAA = a[k];
        double rate = p.dac > 0 ? dacRate : p.rate;
        setKeep (aa1L, [&] (Biquad& bq) { bq.setLP (rate * 0.45, 0.54, sr); }); aa1R = copyC (aa1R, aa1L);
        setKeep (aa2L, [&] (Biquad& bq) { bq.setLP (rate * 0.45, 1.31, sr); }); aa2R = copyC (aa2R, aa2L);
        casLpL.setLP (16000.0 - 8000.0 * p.cassette, sr); casLpR.a = casLpL.a;
        casHiss.setLP (3000, sr); wobble.setLP (3, sr);
    }
    template <typename F> static void setKeep (Biquad& b, F f) { float z1 = b.z1, z2 = b.z2; f (b); b.z1 = z1; b.z2 = z2; }
    static Biquad copyC (Biquad dst, const Biquad& s) { dst.b0 = s.b0; dst.b1 = s.b1; dst.b2 = s.b2; dst.a1 = s.a1; dst.a2 = s.a2; return dst; }
    static float isolate (Biquad* b, float x, float gLo, float gMi, float gHi)
    {
        const float lo = b[1].process (b[0].process (x));
        const float rest = b[3].process (b[2].process (x));
        const float mid = b[5].process (b[4].process (rest));
        const float hi = b[7].process (b[6].process (rest));
        return gLo * lo + gMi * mid + gHi * hi;
    }
    void roomSet (double hp, double pk, double pkDb, double lp)
    {
        setKeep (r1L, [&] (Biquad& b) { b.setHP (hp, 0.7071, sr); }); r1R = copyC (r1R, r1L);
        setKeep (r2L, [&] (Biquad& b) { b.setPeak (pk, 0.9, pkDb, sr); }); r2R = copyC (r2R, r2L);
        setKeep (r3L, [&] (Biquad& b) { b.setLP (lp, 0.7071, sr); }); r3R = copyC (r3R, r3L);
    }

    double sr = 44100.0;
    SplitMix64 rng { 3 };
    Biquad iso[2][8];
    Biquad mb1, mb2, r1L, r2L, r3L, r1R, r2R, r3R, aa1L, aa2L, aa1R, aa2R, bassShL, bassShR;
    Svf svfL, svfR;
    OnePole toneL, toneR, bdL, bdR, tubeDcL, tubeDcR, seventiesL, seventiesR, casLpL, casLpR, casHiss, wobble, gateSmooth;
    EnvFollower comp;
    std::vector<float> delayL, delayR;
    int wIdx = 0, dropLeft = 0;
    float holdL = 0, holdR = 0, dropGain = 1, dropTarget = 1, dacBits = 24; double dacRate = 48000; bool dacAA = true;
    double decAcc = 1.0, casPh1 = 0, casPh2 = 0;
};
} // namespace tv

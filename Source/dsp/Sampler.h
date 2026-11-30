// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — MPC-style 16-pad chop sampler with banks, choke, modes, 16 levels,
// note repeat with swing, zero-crossing snap and micro fades.
#pragma once
#include "AudioData.h"
#include "DeckEngine.h"

namespace tv
{
struct SamplerParams
{
    int padMode = 0;            // 0 one-shot, 1 gate, 2 loop
    bool choke = false, reverse = false, zeroSnap = true, microFade = true, normalize = false;
    float pitch = 0, attackMs = 1, releaseMs = 50, filter = 1, swing = 50, level = 0.8f;
    int levels = 0;             // 0 off, 1 pitch, 2 velocity, 3 filter
    int repeat = 0;             // 0 off, 1 1/4, 2 1/8, 3 1/16, 4 1/32, 5 1/8T, 6 1/16T
    int bank = 0;
};

struct PadEvent { int offset = 0; int pad = 0; float vel = 1.0f; bool on = true; };

class Sampler
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& v : voices) v = Voice(); for (auto& h : held) h = false; for (auto& a : activity) a = 0; }
    float activity[16] {};
    int lastTriggeredPad = 0;

    static double repeatStep (int r)
    {
        const double s[] = { 0, 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
        return s[std::min (6, std::max (0, r))];
    }

    void process (const AudioData* src, const SliceMap& sl, const SamplerParams& p, const PadEvent* ev, int nEv,
                  const BeatInfo& beat, float* L, float* R, int n)
    {
        // note-repeat grid offsets inside this block
        int rep[64]; int nRep = 0;
        if (p.repeat > 0 && beat.beatsPerSample > 0)
        {
            const double step = repeatStep (p.repeat);
            const bool straight = p.repeat <= 4;
            const double swingOff = straight ? (clampd (p.swing, 50, 75) - 50.0) / 50.0 * step : 0.0;
            const double t0 = beat.ppqStart, t1 = t0 + n * beat.beatsPerSample;
            for (long long k = (long long) std::floor (t0 / step) - 1; nRep < 64; ++k)
            {
                double t = (double) k * step + ((k & 1) ? swingOff : 0.0);
                if (t >= t1) { if ((double) k * step >= t1) break; else continue; }
                if (t < t0 - 1e-9) continue;
                int off = (int) std::ceil ((t - t0) / beat.beatsPerSample - 1e-4);
                if (off < n) rep[nRep++] = off;
            }
        }
        const double srcSr = src ? src->sampleRate : sr;
        const float norm = (src && p.normalize) ? 0.9f / std::max (1e-4f, src->peak) : 1.0f;
        int ei = 0, ri = 0;
        for (int i = 0; i < n; ++i)
        {
            while (ei < nEv && ev[ei].offset <= i)
            {
                const auto& e = ev[ei++];
                if (e.pad < 0 || e.pad > 15) continue;
                if (e.on) { held[e.pad] = true; trigger (src, sl, p, e.pad, e.vel, srcSr); heldVel[e.pad] = e.vel; }
                else { held[e.pad] = false; if (p.padMode != 0) for (auto& v : voices) if (v.active && v.pad == e.pad) v.stage = 2; }
            }
            while (ri < nRep && rep[ri] <= i)
            {
                ++ri;
                for (int k = 0; k < 16; ++k) if (held[k] && i > 0) trigger (src, sl, p, k, heldVel[k], srcSr);
            }
            float oL = 0, oR = 0;
            if (src)
                for (auto& v : voices)
                    if (v.active) renderOne (v, *src, p, oL, oR);
            L[i] += oL * p.level * norm; R[i] += oR * p.level * norm;
        }
        for (int k = 0; k < 16; ++k)
        {
            float a = 0;
            for (auto& v : voices) if (v.active && v.pad == k) a = std::max (a, v.env * v.vel);
            activity[k] = a;
        }
    }

private:
    struct Voice
    {
        bool active = false; int pad = 0; double pos = 0, inc = 1; int64_t s = 0, e = 0; bool rev = false, loop = false;
        float vel = 1, env = 0, attStep = 1, relMul = 0.99f, fastRel = 0.99f; int stage = 0; bool fast = false;
        Svf f, fR; bool filt = false;
    };

    void trigger (const AudioData* src, const SliceMap& sl, const SamplerParams& p, int pad, float vel, double srcSr)
    {
        lastTriggeredPad = pad;
        if (! src || src->length() <= 0) return;
        int slice = p.levels > 0 ? levelsSlice : p.bank * 16 + pad;
        if (p.levels == 0) levelsSlice = slice;
        if (slice < 0 || slice >= sl.count || sl.end[slice] <= sl.start[slice]) return;
        if (p.choke) for (auto& v : voices) if (v.active) { v.stage = 2; v.fast = true; }
        Voice& v = voices[(size_t) pad];
        v = Voice(); v.active = true; v.pad = pad;
        v.s = sl.start[slice]; v.e = sl.end[slice];
        if (p.zeroSnap) v.s = snapToZero (*src, v.s, v.e);
        double st = p.pitch + (p.levels == 1 ? (double) (pad - 8) : 0.0);
        v.inc = std::pow (2.0, st / 12.0) * srcSr / sr;
        v.rev = p.reverse; v.pos = v.rev ? (double) v.e - 1.0 : (double) v.s;
        v.loop = p.padMode == 2;
        v.vel = p.levels == 2 ? (float) (pad + 1) / 16.0f : vel;
        float cut = p.levels == 3 ? 0.1f + 0.9f * (float) pad / 15.0f : p.filter;
        v.filt = cut < 0.995f;
        if (v.filt) { v.f.set (80.0 * std::pow (20000.0 / 80.0, (double) cut), 0.9, sr); v.fR = v.f; }
        v.attStep = p.attackMs <= 0.05f ? 1.0f : (float) (1.0 / (p.attackMs * 0.001 * sr));
        v.relMul = (float) std::exp (-4.6 / (std::max (5.0f, p.releaseMs) * 0.001 * sr));
        v.fastRel = (float) std::exp (-4.6 / (0.003 * sr));
        v.env = v.attStep >= 1.0f ? 1.0f : 0.0f; v.stage = v.attStep >= 1.0f ? 1 : 0;
    }

    static int64_t snapToZero (const AudioData& a, int64_t s, int64_t e)
    {
        const int64_t lim = std::min<int64_t> (256, std::max<int64_t> (0, e - s - 1));
        for (int64_t d = 0; d < lim; ++d)
        {
            int64_t k = s + d;
            if (k + 1 < a.length() && ((a.L[(size_t) k] <= 0 && a.L[(size_t) k + 1] > 0) || (a.L[(size_t) k] >= 0 && a.L[(size_t) k + 1] < 0))) return k + 1;
        }
        return s;
    }

    void renderOne (Voice& v, const AudioData& a, const SamplerParams& p, float& oL, float& oR)
    {
        // envelope
        if (v.stage == 0) { v.env += v.attStep; if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; } }
        else if (v.stage == 2) { v.env *= v.fast ? v.fastRel : v.relMul; if (v.env < 1e-4f) { v.active = false; return; } }
        // micro fades at the slice edges
        float edge = 1.0f;
        if (p.microFade)
        {
            const double fade = 0.002 * a.sampleRate;
            double fromStart = v.rev ? (double) v.e - v.pos : v.pos - (double) v.s;
            double toEnd = v.rev ? v.pos - (double) v.s : (double) v.e - v.pos;
            edge = (float) std::min (1.0, std::min (fromStart / fade + (v.loop ? 1.0 : 0.0), toEnd / fade + (v.loop ? 1.0 : 0.0)));
            edge = clampf (edge, 0, 1);
        }
        float l = readHermite (a.L.data(), a.length(), v.pos), r = readHermite (a.R.data(), a.length(), v.pos);
        if (v.filt)
        {
            float lp, bp, hp;
            v.f.process (l, lp, bp, hp); l = lp;
            v.fR.process (r, lp, bp, hp); r = lp;
        }
        const float g = v.env * v.vel * edge;
        oL += l * g; oR += r * g;
        v.pos += v.rev ? -v.inc : v.inc;
        const bool past = v.rev ? v.pos < (double) v.s : v.pos >= (double) v.e;
        if (past)
        {
            if (v.loop && v.stage != 2 && held[v.pad]) v.pos = v.rev ? (double) v.e - 1.0 : (double) v.s;
            else v.active = false;
        }
    }

    double sr = 44100.0;
    Voice voices[16];
    bool held[16] {};
    float heldVel[16] {};
    int levelsSlice = 0;
};
} // namespace tv

// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — loaded audio ("the record") plus its analysis:
// silence trim, colour waveform overview, transient onsets, BPM estimate, slice maps.
#pragma once
#include "DspCore.h"
#include <vector>
#include <string>
#include <numeric>

namespace tv
{
struct AudioData
{
    std::vector<float> L, R;
    double sampleRate = 44100.0;
    std::string name;
    std::vector<int64_t> onsets;          // transient positions (samples)
    double bpm = 0.0;                     // detected tempo (0 = unknown)
    float peak = 1.0f;
    struct Col { float lo = 0, mid = 0, hi = 0; };
    std::vector<Col> overview;            // colour waveform columns

    int64_t length() const { return (int64_t) L.size(); }
    double seconds() const { return (double) L.size() / sampleRate; }
};

namespace analysis
{
inline void trimSilence (AudioData& a, float threshold = 0.0015f)
{
    const int64_t n = a.length();
    int64_t s = 0, e = n;
    while (s < n && std::abs (a.L[(size_t) s]) < threshold && std::abs (a.R[(size_t) s]) < threshold) ++s;
    while (e > s && std::abs (a.L[(size_t) e - 1]) < threshold && std::abs (a.R[(size_t) e - 1]) < threshold) --e;
    if (s == 0 && e == n) return;
    s = std::max<int64_t> (0, s - 64);
    a.L = std::vector<float> (a.L.begin() + s, a.L.begin() + e);
    a.R = std::vector<float> (a.R.begin() + s, a.R.begin() + e);
}

inline void computeOverview (AudioData& a, int cols = 1024)
{
    a.overview.assign ((size_t) cols, {});
    const int64_t n = a.length();
    if (n <= 0) return;
    OnePole lo, hi; lo.setLP (200, a.sampleRate); hi.setLP (2500, a.sampleRate);
    std::vector<double> sl ((size_t) cols, 0), sm ((size_t) cols, 0), sh ((size_t) cols, 0), cnt ((size_t) cols, 0);
    a.peak = 1e-6f;
    for (int64_t i = 0; i < n; ++i)
    {
        float x = 0.5f * (a.L[(size_t) i] + a.R[(size_t) i]);
        a.peak = std::max (a.peak, std::max (std::abs (a.L[(size_t) i]), std::abs (a.R[(size_t) i])));
        float l = lo.lp (x), h = x - hi.lp (x), m = x - l - h;
        size_t c = (size_t) std::min<int64_t> (cols - 1, i * cols / n);
        sl[c] += l * l; sm[c] += m * m; sh[c] += h * h; cnt[c] += 1;
    }
    float mx = 1e-9f;
    for (size_t c = 0; c < (size_t) cols; ++c)
    {
        double k = std::max (1.0, cnt[c]);
        a.overview[c] = { (float) std::sqrt (sl[c] / k), (float) std::sqrt (sm[c] / k), (float) std::sqrt (sh[c] / k) };
        mx = std::max (mx, a.overview[c].lo + a.overview[c].mid + a.overview[c].hi);
    }
    for (auto& c : a.overview) { c.lo /= mx; c.mid /= mx; c.hi /= mx; }
}

// Onset-strength envelope (positive energy flux) at a fixed hop
inline std::vector<float> onsetEnvelope (const AudioData& a, int hop)
{
    const int64_t n = a.length();
    std::vector<float> env;
    if (n < hop * 4) return env;
    OnePole hp; hp.setLP (120, a.sampleRate);
    float prev = 0;
    env.reserve ((size_t) (n / hop + 1));
    for (int64_t s = 0; s + hop <= n; s += hop)
    {
        double e = 0;
        for (int64_t i = s; i < s + hop; ++i)
        {
            float x = 0.5f * (a.L[(size_t) i] + a.R[(size_t) i]);
            float y = x - 0.6f * hp.lp (x);       // gently favour transients over sub rumble
            e += y * y;
        }
        float v = (float) std::log1p (1000.0 * e / hop);
        env.push_back (std::max (0.0f, v - prev));
        prev = v;
    }
    return env;
}

inline void detectOnsets (AudioData& a, int maxOnsets = 64)
{
    a.onsets.clear();
    const int hop = 256;
    auto env = onsetEnvelope (a, hop);
    if (env.size() < 8) return;
    double mean = std::accumulate (env.begin(), env.end(), 0.0) / env.size(), var = 0;
    for (float v : env) var += (v - mean) * (v - mean);
    const double thr = mean + 1.0 * std::sqrt (var / env.size());
    const int minGap = (int) (0.07 * a.sampleRate / hop) + 1;
    std::vector<std::pair<float, int>> peaks;
    for (int i = 1; i + 1 < (int) env.size(); ++i)
        if (env[(size_t) i] > thr && env[(size_t) i] >= env[(size_t) i - 1] && env[(size_t) i] >= env[(size_t) i + 1])
            peaks.push_back ({ env[(size_t) i], i });
    std::sort (peaks.begin(), peaks.end(), [] (auto& x, auto& y) { return x.first > y.first; });
    std::vector<int> chosen;
    for (auto& p : peaks)
    {
        bool ok = true;
        for (int c : chosen) if (std::abs (c - p.second) < minGap) { ok = false; break; }
        if (ok) chosen.push_back (p.second);
        if ((int) chosen.size() >= maxOnsets) break;
    }
    std::sort (chosen.begin(), chosen.end());
    for (int c : chosen) a.onsets.push_back (std::max<int64_t> (0, (int64_t) (c - 1) * hop));
}

// Autocorrelation tempo estimate, folded into 70..140 BPM (hip-hop friendly)
inline double detectBpm (const AudioData& a)
{
    const int hop = 512;
    auto env = onsetEnvelope (a, hop);
    if (env.size() < 64) return 0.0;
    const double fr = a.sampleRate / hop;
    {   // light smoothing makes the periodicity robust to hop rounding
        std::vector<float> sm (env.size(), 0.0f); const float k[5] = { 0.25f, 0.5f, 1.0f, 0.5f, 0.25f };
        for (size_t i = 0; i < env.size(); ++i)
            for (int j = -2; j <= 2; ++j) { long q = (long) i + j; if (q >= 0 && q < (long) env.size()) sm[i] += k[j + 2] * env[(size_t) q]; }
        env.swap (sm);
    }
    double mean = std::accumulate (env.begin(), env.end(), 0.0) / env.size();
    for (auto& v : env) v = (float) (v - mean);
    auto ac = [&] (int lag) { if (lag <= 0 || lag + 2 >= (int) env.size()) return 0.0; double s = 0; for (size_t i = (size_t) lag; i < env.size(); ++i) s += env[i] * env[i - (size_t) lag]; return s / (double) (env.size() - (size_t) lag); };
    auto acn = [&] (int lag) { return std::max (ac (lag - 1), std::max (ac (lag), ac (lag + 1))); };
    const int lagMin = (int) std::floor (fr * 60.0 / 180.0), lagMax = (int) std::ceil (fr * 60.0 / 60.0);
    if (lagMax + 2 >= (int) env.size()) return 0.0;
    int best = lagMin; double bestV = -1e30;
    for (int l = lagMin; l <= lagMax; ++l)
    {
        double bpmL = 60.0 * fr / l;
        double wgt = std::exp (-0.5 * std::pow (std::log2 (bpmL / 100.0) / 0.9, 2.0));
        double v = (ac (l) + acn (2 * l) + acn (4 * l) + acn (8 * l)) * wgt;   // beat, half-bar, bar, two bars
        if (v > bestV) { bestV = v; best = l; }
    }
    // refine on the 4-beat lag for precision
    double lagRef = best;
    int l4 = best * 4;
    if (l4 + 2 < (int) env.size() / 2)
    {
        int b4 = l4; double v4 = -1e30;
        for (int l = l4 - 3; l <= l4 + 3; ++l) { double v = ac (l); if (v > v4) { v4 = v; b4 = l; } }
        double ym = ac (b4 - 1), y0 = ac (b4), yp = ac (b4 + 1), den = ym - 2 * y0 + yp;
        double off = std::abs (den) > 1e-12 ? 0.5 * (ym - yp) / den : 0.0;
        lagRef = (b4 + clampd (off, -0.5, 0.5)) / 4.0;
    }
    double bpm = 60.0 * fr / lagRef;
    while (bpm < 70.0) bpm *= 2.0;
    while (bpm >= 140.0) bpm *= 0.5;
    return bpm;
}

inline void analyse (AudioData& a)
{
    computeOverview (a);
    detectOnsets (a);
    a.bpm = detectBpm (a);
}
} // namespace analysis

// Slice map for the 64 chop slots (pads × banks)
struct SliceMap
{
    int64_t start[64] {}, end[64] {};
    int count = 0;
};

enum class ChopMode { Grid = 0, Transients = 1, Tap = 2 };

inline void computeSlices (const AudioData& a, ChopMode mode, int gridDiv, const int64_t* tapPoints, SliceMap& out)
{
    const int64_t n = a.length();
    out.count = 0;
    if (n <= 0) return;
    if (mode == ChopMode::Grid || (mode == ChopMode::Transients && a.onsets.size() < 2))
    {
        int d = std::max (1, std::min (64, gridDiv));
        for (int i = 0; i < d; ++i) { out.start[i] = n * i / d; out.end[i] = n * (i + 1) / d; }
        out.count = d;
    }
    else if (mode == ChopMode::Transients)
    {
        int k = std::min<int> (64, (int) a.onsets.size());
        for (int i = 0; i < k; ++i)
        {
            out.start[i] = a.onsets[(size_t) i];
            out.end[i] = (i + 1 < (int) a.onsets.size()) ? a.onsets[(size_t) i + 1] : n;
        }
        out.count = k;
    }
    else
    {
        for (int i = 0; i < 64; ++i)
        {
            int64_t s = tapPoints[i];
            if (s < 0 || s >= n) { out.start[i] = out.end[i] = 0; continue; }
            int64_t e = n;
            for (int j = 0; j < 64; ++j) if (tapPoints[j] > s && tapPoints[j] < e) e = tapPoints[j];
            out.start[i] = s; out.end[i] = std::min (e, s + (int64_t) (4.0 * a.sampleRate));
        }
        out.count = 64;
    }
}

// Built-in "factory crate" record: a royalty-free 90 BPM boom-bap break with soul chords,
// generated in code so the plugin makes sound the moment it loads.
inline AudioData makeFactoryBreak (double sr, uint64_t seed = 1990)
{
    AudioData a; a.sampleRate = sr; a.name = "Factory Break - 90 BPM";
    const double bpm = 90.0, beat = 60.0 / bpm; const int bars = 8;
    const int64_t n = (int64_t) (bars * 4 * beat * sr);
    a.L.assign ((size_t) n, 0.0f); a.R.assign ((size_t) n, 0.0f);
    SplitMix64 rng (seed);
    auto addKick = [&] (double t, float g) {
        int64_t s0 = (int64_t) (t * sr); double ph = 0;
        for (int64_t i = 0; i < (int64_t) (0.45 * sr) && s0 + i < n; ++i) {
            double tt = i / sr, f = 45 + 95 * std::exp (-tt * 28); ph += kTwoPi * f / sr;
            float v = g * (float) (std::sin (ph) * std::exp (-tt * 7.5) + (i < 60 ? 0.3 * rng.bip() : 0));
            a.L[(size_t) (s0 + i)] += v; a.R[(size_t) (s0 + i)] += v; } };
    auto addSnare = [&] (double t, float g) {
        int64_t s0 = (int64_t) (t * sr); OnePole bp; bp.setLP (5200, sr); double ph = 0;
        for (int64_t i = 0; i < (int64_t) (0.3 * sr) && s0 + i < n; ++i) {
            double tt = i / sr; ph += kTwoPi * 185 / sr; float nz = rng.bip(); float hpN = nz - bp.lp (nz);
            float v = g * (float) (0.55 * hpN * std::exp (-tt * 16) + 0.45 * std::sin (ph) * std::exp (-tt * 30));
            a.L[(size_t) (s0 + i)] += v * 0.95f; a.R[(size_t) (s0 + i)] += v; } };
    auto addHat = [&] (double t, float g, double dec) {
        int64_t s0 = (int64_t) (t * sr); OnePole lp; lp.setLP (7000, sr);
        for (int64_t i = 0; i < (int64_t) (0.12 * sr) && s0 + i < n; ++i) {
            double tt = i / sr; float nz = rng.bip(); float v = g * (nz - lp.lp (nz)) * (float) std::exp (-tt * dec);
            a.L[(size_t) (s0 + i)] += v * 0.8f; a.R[(size_t) (s0 + i)] += v; } };
    const int kick[] = { 0, 6, 10 }, kick2[] = { 0, 3, 7, 10 };
    for (int bar = 0; bar < bars; ++bar)
    {
        double b0 = bar * 4 * beat;
        for (int k : (bar % 2 ? std::vector<int> (kick2, kick2 + 4) : std::vector<int> (kick, kick + 3)))
            addKick (b0 + k * beat / 4, 0.85f);
        addSnare (b0 + 1 * beat, 0.7f); addSnare (b0 + 3 * beat, 0.7f);
        for (int s = 0; s < 8; ++s)
            addHat (b0 + s * beat / 2 + (s % 2 ? 0.035 : 0.0), s % 2 ? 0.18f : 0.26f, s == 7 && bar % 2 ? 9 : 38);
    }
    // soul chord stabs (Am9 / Dm9 / Fmaj7 / E7) with a warm filtered saw-ish voice
    const double chords[4][4] = { { 57, 60, 64, 71 }, { 50, 57, 60, 64 }, { 53, 57, 60, 64 }, { 52, 56, 59, 62 } };
    for (int bar = 0; bar < bars; ++bar)
    {
        const double* ch = chords[bar % 4];
        for (int hit = 0; hit < 2; ++hit)
        {
            double t0 = bar * 4 * beat + (hit == 0 ? 0.0 : 2.5 * beat);
            int64_t s0 = (int64_t) (t0 * sr), len = (int64_t) ((hit == 0 ? 1.9 : 1.2) * beat * sr);
            OnePole lp; lp.setLP (1800, sr);
            double ph[4] = { 0, 0.25, 0.5, 0.75 };
            for (int64_t i = 0; i < len && s0 + i < n; ++i)
            {
                double tt = i / sr, v = 0;
                for (int k = 0; k < 4; ++k)
                {
                    double f = 440.0 * std::pow (2.0, (ch[k] - 69) / 12.0) * (1 + 0.0015 * std::sin (kTwoPi * 5.1 * tt + k));
                    ph[k] += f / sr; ph[k] -= std::floor (ph[k]);
                    v += (2 * ph[k] - 1) * 0.5 + std::sin (kTwoPi * ph[k]) * 0.5;
                }
                float env = (float) (std::min (1.0, tt / 0.01) * std::exp (-tt * 1.6));
                float y = lp.lp ((float) v) * 0.085f * env;
                a.L[(size_t) (s0 + i)] += y * 1.05f; a.R[(size_t) (s0 + i)] += y * 0.95f;
            }
        }
    }
    analysis::analyse (a);
    return a;
}
} // namespace tv

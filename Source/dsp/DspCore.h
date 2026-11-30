// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — small, dependency-free DSP building blocks.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace tv
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline double clampd (double x, double lo, double hi) { return std::min (hi, std::max (lo, x)); }
inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
inline float smooth01 (float x) { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

// Seeded random numbers (SplitMix64) so the same seed always gives identical playback.
struct SplitMix64
{
    uint64_t s = 1;
    explicit SplitMix64 (uint64_t seed = 1) : s (seed) {}
    void seed (uint64_t v) { s = v; }
    uint64_t next()
    {
        uint64_t z = (s += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    double uni() { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }
    float uf() { return (float) uni(); }
    float bip() { return (float) (uni() * 2.0 - 1.0); }
};

struct OnePole
{
    float a = 1.0f, y = 0.0f;
    void setLP (double fc, double sr) { a = (float) (1.0 - std::exp (-kTwoPi * clampd (fc, 1.0, sr * 0.49) / sr)); }
    float lp (float x) { y += a * (x - y); return y; }
    float hp (float x) { return x - lp (x); }
    void reset() { y = 0.0f; }
};

// RBJ biquad, transposed direct form II
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float process (float x)
    {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
        a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
    }
    static double w (double f, double sr) { return kTwoPi * clampd (f, 5.0, sr * 0.49) / sr; }
    void setLP (double f, double q, double sr)
    {
        double o = w (f, sr), c = std::cos (o), al = std::sin (o) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setHP (double f, double q, double sr)
    {
        double o = w (f, sr), c = std::cos (o), al = std::sin (o) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setBP (double f, double q, double sr)
    {
        double o = w (f, sr), c = std::cos (o), al = std::sin (o) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void setPeak (double f, double q, double db, double sr)
    {
        double A = std::pow (10.0, db / 40.0), o = w (f, sr), c = std::cos (o), al = std::sin (o) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setLowShelf (double f, double db, double sr)
    {
        double A = std::pow (10.0, db / 40.0), o = w (f, sr), c = std::cos (o), s = std::sin (o);
        double al = s / 2 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
             (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void setHighShelf (double f, double db, double sr)
    {
        double A = std::pow (10.0, db / 40.0), o = w (f, sr), c = std::cos (o), s = std::sin (o);
        double al = s / 2 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
             (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
    void setFlat() { set (1, 0, 0, 1, 0, 0); }
};

// Topology-preserving state-variable filter (Simper) — used for the DJ filter and pad filters
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (double fc, double q, double sr)
    {
        g = (float) std::tan (kPi * clampd (fc, 10.0, sr * 0.45) / sr);
        k = (float) (1.0 / std::max (0.3, q));
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    void process (float v0, float& lp, float& bp, float& hp)
    {
        float v3 = v0 - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
};

struct EnvFollower
{
    float att = 0.01f, rel = 0.001f, env = 0;
    void set (double attMs, double relMs, double sr)
    {
        att = (float) (1.0 - std::exp (-1.0 / (attMs * 0.001 * sr)));
        rel = (float) (1.0 - std::exp (-1.0 / (relMs * 0.001 * sr)));
    }
    float process (float x) { x = std::abs (x); env += (x > env ? att : rel) * (x - env); return env; }
};

inline float softClip (float x) { return std::tanh (x); }

// 4-point Hermite interpolation of a mono buffer; outside [0,len) reads as silence
inline float readHermite (const float* d, int64_t len, double pos)
{
    if (pos < -1.0 || pos >= (double) len) return 0.0f;
    int64_t i = (int64_t) std::floor (pos);
    float f = (float) (pos - (double) i);
    auto at = [&] (int64_t k) { return (k >= 0 && k < len) ? d[k] : 0.0f; };
    float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    float c1 = 0.5f * (x1 - xm1);
    float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}
} // namespace tv

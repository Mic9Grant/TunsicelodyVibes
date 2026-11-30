// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — the turntable: platter/motor physics, scratching, tonearm & cartridge
// colour, and the vinyl surface (dust, pops, warp, wear, run-out, locked groove).
#pragma once
#include "AudioData.h"

namespace tv
{
struct DeckParams
{
    // speed
    double rpmPlayed = 100.0 / 3.0, rpmCut = 100.0 / 3.0, pitch = 0.0; bool reverse = false;
    int driveType = 0; float torque = 0.7f, startTime = 0.4f, brakeTime = 0.6f, inertia = 0.5f; int slipmat = 0;
    float wowDepth = 0.1f, wowRate = 0.55f; bool wowSync = true; float flutterDepth = 0.1f, flutterRate = 9.0f;
    float rumble = 0.1f, bearing = 0.0f, offCenter = 0.0f, spinback = 1.5f, releaseTime = 0.06f; bool power = true;
    // arm & cartridge
    int cartridge = 0, stylus = 0; float stylusWear = 0, dustBuild = 0.2f, igd = 0.4f, trackForce = 3.0f, antiSkate = 3.0f;
    float separation = 0.8f, azimuth = 0, vta = 0, armRes = 0.2f, thump = 0.5f, skipSens = 0.2f; bool grooveLock = false, autoReturn = true;
    // vinyl
    int recordSize = 0, pressing = 1, warpProfile = 0, humType = 0;
    float dust = 0.3f, dustTone = 0.5f, pops = 0.2f, staticPops = 0, hiss = 0.2f, deepScratch = 0, warp = 0, wear = 0;
    float cueBurn = 0.5f, crackleWidth = 0.7f, leadIn = 1.0f, humLevel = 0.2f, noiseDuck = 0.3f;
    bool pitchFollow = true, wetPlay = false, runOut = true, lockedGroove = false, slip = false, phono = true; float riaaCal = 0;
    // scratching
    bool patternActive = false; int pattern = 0; double patternBeats = 1.0; float throwRev = 0.25f, humanize = 0.2f;
    float bend = 0.0f; int nudge = 0;
};

struct BeatInfo { double ppqStart = 0.0, beatsPerSample = 0.0; };

// Auto-scratch shapes. phase 0..1 over one cycle -> record offset (0..1 of the throw) and fader gate.
namespace patterns
{
enum Type { Baby = 0, Chirp, Transformer, Flare2, Tear, Orbit, Crab, Count };
inline float stroke (float x) { x = clampf (x, 0, 1); return 0.5f - 0.5f * (float) std::cos (kPi * x); }
inline float clicks (float x, int n, float w)   // x = 0..1 within a stroke: 0 = closed click
{
    for (int k = 1; k <= n; ++k) { float c = (float) k / (n + 1); if (std::abs (x - c) < w * 0.5f) return 0.0f; }
    return 1.0f;
}
inline void eval (int type, float ph, float& pos, float& gate)
{
    const bool fwd = ph < 0.5f; const float sx = fwd ? ph * 2.0f : (ph - 0.5f) * 2.0f;
    pos = fwd ? stroke (sx) : 1.0f - stroke (sx); gate = 1.0f;
    switch (type)
    {
        case Chirp:       gate = 1.0f - smooth01 ((sx - 0.25f) / 0.45f); break;
        case Transformer: gate = std::fmod (ph * 8.0f, 1.0f) < 0.5f ? 1.0f : 0.0f; break;
        case Flare2:      gate = clicks (sx, 2, 0.12f); break;
        case Tear:
            if (fwd) pos = sx < 0.45f ? 0.5f * stroke (sx / 0.4f) : (sx < 0.55f ? 0.5f : 0.5f + 0.5f * stroke ((sx - 0.55f) / 0.4f));
            break;
        case Orbit:       gate = clicks (sx, 1, 0.16f); break;
        case Crab:        gate = clicks (sx, 4, 0.08f); break;
        default: break;
    }
}
} // namespace patterns

class DeckEngine
{
public:
    // ---------- setup
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        duck.set (8, 250, sr);
        lowEnv.set (5, 120, sr);
        reset();
    }
    void setSeed (uint64_t s) { rng.seed (s * 0x9E3779B97F4A7C15ULL + 77); }
    void reset()
    {
        pos = 0; vel = 0; motorOn = false; armUp = true; recovering = false; spinActive = false;
        handPrev = false; patternPrev = false; lockActive = false; pendingReturn = false; thumpEnv = 0;
        dustBunny = 0; dirt = 0; std::fill (std::begin (wearMap), std::end (wearMap), 0.0f);
        for (auto* b : { &cL1, &cR1, &cL2, &cR2, &cL3, &cR3, &sL, &sR, &phL1, &phR1, &phL2, &phR2, &armL, &armR, &bearBp })
            b->reset();
        for (auto* o : { &hissL, &hissR, &crkHpL, &crkHpR, &crkLpL, &crkLpR, &popLp, &rumLp, &rumLpN, &warpLp, &igdL, &igdR, &dustL, &dustR, &wetL, &wetR, &wearHpL, &wearHpR })
            o->reset();
        popEnvL = popEnvR = 0; flutNoise = 0; wowPhase = flutPhase = humPhase = rumPhase = 0;
    }
    void onNewRecord (double leadInSeconds, double srcRate) { reset(); pos = -leadInSeconds * srcRate; armUp = true; }

    // ---------- commands (called between segments on the audio thread)
    void play (double dropPosSamples)
    {
        if (armUp) { armUp = false; thumpEnv = 1.0f; if (atEnd) pos = dropPosSamples; atEnd = false; runoutLoops = 0; }
        motorOn = true; recovering = false; spinActive = false; pendingReturn = false;
    }
    void pause() { motorOn = false; spinActive = false; }
    void stop (double returnPosSamples) { motorOn = false; pendingReturn = true; returnPos = returnPosSamples; }
    void spinbackStart (float mult) { vel = -3.0 * mult; motorOn = false; spinActive = true; }
    void needleDrop (double posSamples) { pos = posSamples; if (armUp) { armUp = false; } thumpEnv = 1.0f; lockActive = false; atEnd = false; runoutLoops = 0; }
    void jumpTo (double posSamples) { pos = posSamples; lockActive = false; atEnd = false; runoutLoops = 0; if (armUp) armUp = false; slipPos = pos; }
    void haltInstant() { motorOn = false; vel = 0; spinActive = false; }
    void cleanStylus() { dustBunny = 0; }
    void brushRecord() { dirt = 0; }
    void setHand (bool active, double targetRev) { handActive = active; handTarget = targetRev; }

    // ---------- readouts
    double pos = 0, vel = 0;             // pos in source samples; vel = speed ratio (1 = nominal 33 at 0%)
    double lastSpeed = 0;                // including wow/flutter etc
    bool motorOn = false, armUp = true, atEnd = false;
    float dustBunny = 0, dirt = 0;
    float meterIn = 0;
    double secondsPerRev (const DeckParams& p) const { return 60.0 / p.rpmCut; }

    // ---------- processing
    // rec may be null (no record). out*/dry* receive the deck signal (with/without vinyl colour), gate the fader gate from patterns.
    void process (const AudioData* rec, const DeckParams& p, const BeatInfo& beat,
                  float* outL, float* outR, float* dryL, float* dryR, float* gate, int n)
    {
        const double srcSr = rec ? rec->sampleRate : sr;
        const int64_t len = rec ? rec->length() : 0;
        const float* dL = rec ? rec->L.data() : nullptr;
        const float* dR = rec ? rec->R.data() : nullptr;
        const double ratio = srcSr / sr;
        const double spr = secondsPerRev (p) * srcSr;            // source samples per revolution
        const double minPos = -(double) p.leadIn * srcSr - 0.5 * spr;
        const double nominal = (p.rpmPlayed / p.rpmCut) * (1.0 + p.pitch) * (p.reverse ? -1.0 : 1.0);
        const double nudgeMul = p.nudge > 0 ? 1.06 : (p.nudge < 0 ? 0.92 : 1.0);
        const double dt = 1.0 / sr;
        updateCoefficients (p, rec, len);

        // drive-type and mat character
        const float driveTorque[] = { 1.0f, 0.45f, 0.8f }, driveWow[] = { 1.0f, 2.2f, 1.4f }, driveFlut[] = { 0.6f, 1.0f, 1.8f }, driveRum[] = { 0.6f, 1.0f, 2.2f };
        const float matRecover[] = { 4.0f, 2.5f, 0.6f, 1.2f };
        const int dt3 = std::min (2, std::max (0, p.driveType));
        const float inertiaF = 0.5f + 1.5f * p.inertia;
        const float pressNoise[] = { 0.7f, 1.0f, 1.6f, 1.3f }, pressWarp[] = { 0.5f, 1.0f, 2.0f, 1.2f }, pressHiss[] = { 0.8f, 1.0f, 1.4f, 2.0f };
        const int pr = std::min (3, std::max (0, p.pressing));
        const float wearMac = p.wear;
        const float hissAmt = clampf (p.hiss + wearMac * 0.6f, 0, 1.6f) * pressHiss[pr];
        const float crackleRate = (p.dust * (0.5f + dirt) + wearMac * 0.8f) * 380.0f * pressNoise[pr] * (p.wetPlay ? 0.3f : 1.0f);
        const float popRate = (p.pops + wearMac * 0.6f) * 4.5f * pressNoise[pr] * (p.wetPlay ? 0.3f : 1.0f);
        const float staticRate = p.staticPops * 0.7f;
        const float warpAmt = p.warp * pressWarp[pr];
        const double humW = kTwoPi * (p.humType == 1 ? 50.0 : 60.0) / sr;
        const bool handNow = handActive || p.patternActive;
        const float wearDist = clampf (p.stylusWear + wearMac * 0.5f + (pr == 3 ? 0.15f : 0.0f), 0, 1.5f);
        const float mistrack = clampf ((1.6f - p.trackForce) / 1.1f, 0, 1);
        const float antiMis = clampf ((p.antiSkate - p.trackForce) / 3.0f, -1, 1);
        const float balL = 1.0f + 0.12f * antiMis + 0.1f * p.azimuth, balR = 1.0f - 0.12f * antiMis - 0.1f * p.azimuth;
        const float xtalk = (p.cartridge == 2 ? std::max (0.3f, (1.0f - p.separation)) : (1.0f - p.separation)) * 0.5f;

        for (int i = 0; i < n; ++i)
        {
            // ---- auto-scratch pattern drives the "hand"
            float g = 1.0f;
            double target = handTarget;
            if (p.patternActive)
            {
                double b = beat.ppqStart + i * beat.beatsPerSample;
                if (! patternPrev) { patternAnchor = pos / spr; patternStart = b; lastCycle = -1; }
                double rel = (b - patternStart) / std::max (0.125, p.patternBeats);
                long long cyc = (long long) std::floor (rel);
                if (cyc != lastCycle) { lastCycle = cyc; jitT = p.humanize * 0.04f * rng.bip(); jitA = 1.0f + p.humanize * 0.18f * rng.bip(); }
                float ph = (float) (rel - (double) cyc) + jitT; ph -= std::floor (ph);
                float off, gg; patterns::eval (p.pattern, ph, off, gg);
                target = patternAnchor + off * p.throwRev * jitA; g = gg;
            }
            patternPrev = p.patternActive;
            if (gate) gate[i] = g;

            // ---- platter velocity
            const bool bendNow = std::abs (p.bend) > 0.03f;
            const bool slipEvent = handNow || bendNow || spinActive;
            if (p.slip && slipEvent && ! slipWasEvent) slipPos = pos;
            if (handNow)
            {
                double desired = (target * spr - pos) / (0.012 * srcSr);
                desired = clampd (desired, -30.0, 30.0);
                vel += (desired - vel) * 0.06 * (44100.0 / sr);
                recovering = true; spinActive = false;
            }
            else if (bendNow)
            {
                vel += (p.bend * 4.0 * p.spinback - vel) * 0.004 * (44100.0 / sr);
                recovering = true;
            }
            else
            {
                const bool driven = motorOn && p.power;
                const double tgt = driven ? nominal * nudgeMul : 0.0;
                double rate;
                if (driven)
                {
                    if (p.nudge != 0) rate = 2.0;
                    else if (recovering) rate = std::max (std::abs (nominal), 0.5) / std::max (0.005f, p.releaseTime) * (0.3 + 1.4 * p.torque) * driveTorque[dt3] * matRecover[std::min (3, std::max (0, p.slipmat))] / inertiaF;
                    else rate = std::max (std::abs (nominal), 0.5) / std::max (0.005f, p.startTime);
                }
                else if (spinActive) rate = 3.0 * p.spinback / (0.8 + inertiaF);
                else if (p.power) rate = 1.0 / std::max (0.0002f, p.brakeTime);
                else rate = 1.0 / (2.5 + 6.0 * p.inertia);
                const double step = rate * dt;
                const double d = tgt - vel;
                if (std::abs (d) <= step) { vel = tgt; recovering = false; if (spinActive && ! driven) spinActive = false; }
                else vel += d > 0 ? step : -step;
            }
            if (p.slip)
            {
                if (slipEvent) { if (motorOn && p.power) slipPos += nominal * ratio; }
                else if (slipWasEvent) { pos = slipPos; vel = (motorOn && p.power) ? nominal : vel; recovering = false; }
            }
            slipWasEvent = slipEvent;
            handPrev = handNow;

            // ---- speed modulation: wow, flutter, off-centre hole, warp
            const double ang = pos / spr;
            const double frac = ang - std::floor (ang);
            wowPhase += p.wowRate * dt; wowPhase -= std::floor (wowPhase);
            flutPhase += p.flutterRate * dt; flutPhase -= std::floor (flutPhase);
            flutNoise += 0.002f * (rng.bip() - flutNoise);
            const double wow = p.wowDepth * 0.015 * driveWow[dt3] * std::sin (kTwoPi * (p.wowSync ? frac : wowPhase));
            const double flut = p.flutterDepth * 0.003 * driveFlut[dt3] * (std::sin (kTwoPi * flutPhase) + 6.0 * flutNoise);
            const double offc = p.offCenter * 0.012 * std::sin (kTwoPi * frac + 0.7);
            float bump = (float) std::exp (-std::pow ((frac - 0.5) / 0.03, 2.0));
            const double warpPitch = p.warpProfile == 0 ? warpAmt * 0.004 * std::sin (kTwoPi * frac * 2.0) : warpAmt * 0.006 * (bump - 0.06);
            const double mod = handNow ? (offc + warpPitch) : (wow + flut + offc + warpPitch);
            const double speed = vel * (1.0 + mod);
            lastSpeed = speed;
            const double prevPos = pos;
            pos += speed * ratio;
            if (pos < minPos) { pos = minPos; if (vel < 0) vel = 0; }

            // ---- locked groove / run-out / auto-return
            if (p.lockedGroove && ! armUp)
            {
                if (! lockActive) { lockActive = true; lockStart = pos; }
                while (pos >= lockStart + spr) pos -= spr;
                while (pos < lockStart) pos += spr;
            }
            else lockActive = false;
            bool inRunout = len > 0 && pos >= (double) len;
            if (inRunout && ! armUp && ! handNow)
            {
                if (p.runOut && pos >= (double) len + spr) { pos -= spr; ++runoutLoops; }
                const bool lift = p.autoReturn && (p.runOut ? runoutLoops >= 2 : pos >= (double) len + 1.5 * spr);
                if (lift) { armUp = true; atEnd = true; motorOn = false; }
            }
            if (pendingReturn && std::abs (vel) < 1e-4 && ! handNow)
            {
                pendingReturn = false; pos = returnPos; armUp = true; atEnd = false; lockActive = false;
            }

            // ---- needle skipping
            if (++skipCounter >= 128)
            {
                skipCounter = 0;
                const float accel = (float) std::abs (vel - velAtCheck); velAtCheck = vel;
                if (! armUp && ! p.grooveLock && p.skipSens > 0 && len > 0)
                {
                    float risk = (handNow ? clampf (accel * 0.5f, 0, 1) * 0.4f : 0.0f) + lowEnv.env * 1.5f * 0.02f + mistrack * 0.6f * 0.02f + std::abs (antiMis) * 0.02f;
                    float prob = p.skipSens * p.skipSens * p.skipSens * risk * 0.05f;
                    if (rng.uf() < prob)
                    {
                        double dir = handNow ? (rng.uf() < 0.5f ? 1.0 : -1.0) : (antiMis < 0 ? 1.0 : -1.0);
                        pos = clampd (pos + dir * spr, minPos, (double) std::max<int64_t> (len, 1) + spr);
                        popEnvL = popEnvR = 0.5f; popSign = 1.0f; ++skips;
                    }
                }
            }

            // ---- read the groove
            float rawL = 0, rawR = 0;
            if (! armUp && dL)
            {
                rawL = readHermite (dL, len, pos);
                rawR = readHermite (dR, len, pos);
            }
            dryL[i] = rawL; dryR[i] = rawR;

            // ---- cartridge / stylus colour
            float l = rawL + xtalk * rawR, r = rawR + xtalk * rawL;
            l *= balL; r *= balR;
            l = cL3.process (cL2.process (cL1.process (l))); r = cR3.process (cR2.process (cR1.process (r)));
            l = sL.process (l); r = sR.process (r);
            l = igdL.lp (l); r = igdR.lp (r);
            if (igdAmt > 0) { l += igdAmt * 0.35f * (l * std::abs (l)); r += igdAmt * 0.35f * (r * std::abs (r)); }
            if (wearDist > 0)
            {
                float hl = wearHpL.hp (l), hr = wearHpR.hp (r);
                l += wearDist * 0.6f * (std::tanh (hl * 5.0f) / 5.0f * 2.0f - hl * 0.4f);
                r += wearDist * 0.6f * (std::tanh (hr * 5.0f) / 5.0f * 2.0f - hr * 0.4f);
            }
            if (mistrack > 0) { float th = 0.75f - 0.35f * mistrack; l = th * std::tanh (l / th); r = th * std::tanh (r / th); }
            l = dustL.lp (l); r = dustR.lp (r);
            if (dustBunny > 0.05f) { l += dustBunny * 0.2f * (std::tanh (3 * l) / 3 - l * 0.3f); r += dustBunny * 0.2f * (std::tanh (3 * r) / 3 - r * 0.3f); }
            if (p.wetPlay) { l = wetL.lp (l); r = wetR.lp (r); }
            meterIn = std::max (meterIn * 0.9995f, std::max (std::abs (l), std::abs (r)));

            // ---- surface noise
            const float mono = 0.5f * (rawL + rawR);
            const float envM = duck.process (mono);
            lowEnv.process (rumLp.lp (mono) * 3.0f);
            float nL = 0, nR = 0;
            const float spd = (float) std::abs (speed);
            if (! armUp)
            {
                const float f = p.pitchFollow ? std::min (spd, 3.0f) : (spd > 0.02f ? 1.0f : 0.0f);
                // hiss (+ cue-burn wear where you scratch a lot)
                const int bin = len > 0 ? (int) clampd (pos / (double) len * 128.0, 0, 127) : 0;
                const float burn = p.cueBurn * wearMap[bin];
                const float hAmp = (hissAmt * 0.011f + burn * 0.03f) * std::sqrt (f);
                nL += hissL.lp (rng.bip()) * hAmp * 2.2f;
                nR += hissR.lp (rng.bip()) * hAmp * 2.2f;
                // crackle (dust)
                if (rng.uf() < crackleRate * f / (float) sr)
                {
                    float u = rng.uf(); float a = (0.03f + 0.22f * u * u * u) * (rng.uf() < 0.5f ? -1.f : 1.f);
                    float pan = 0.5f + 0.5f * p.crackleWidth * rng.bip();
                    crkInL += a * (1.0f - pan) * 2.0f; crkInR += a * pan * 2.0f;
                }
                // pops
                if (rng.uf() < popRate * f / (float) sr)
                {
                    float a = 0.12f + 0.45f * rng.uf(); float pan = 0.5f + 0.25f * p.crackleWidth * rng.bip();
                    popEnvL = a * (1.0f - pan) * 2.0f; popEnvR = a * pan * 2.0f; popSign = rng.uf() < 0.5f ? -1.f : 1.f;
                }
                // static discharge
                if (staticRate > 0 && rng.uf() < staticRate * std::min (f, 1.0f) / (float) sr)
                { float a = (0.5f + 0.4f * rng.uf()) * (rng.uf() < 0.5f ? -1.f : 1.f); nL += a; nR += a * 0.9f; staticTail = -a * 0.6f; }
                else if (std::abs (staticTail) > 0.0f) { nL += staticTail; nR += staticTail; staticTail = 0; }
                // deep scratch: one tick per revolution at a fixed platter angle
                const double a0 = prevPos / spr - 0.37, a1 = pos / spr - 0.37;
                if (p.deepScratch > 0 && (long long) std::floor (a0) != (long long) std::floor (a1)) { popEnvL = popEnvR = p.deepScratch * 0.5f; popSign = 1.0f; }
                // run-out groove: rhythmic tick each revolution
                if (inRunout && p.runOut && (long long) std::floor (prevPos / spr) != (long long) std::floor (pos / spr)) { popEnvL = popEnvR = 0.22f; popSign = -1.0f; }
                // warp thump (low-frequency bump each revolution)
                float wsig = p.warpProfile == 0 ? (float) std::sin (kTwoPi * frac) * 0.05f : (bump - 0.06f) * 0.4f;
                float thumpW = warpLp.lp (wsig * warpAmt * std::min (spd, 1.5f));
                nL += thumpW; nR += thumpW;
                // bearing grind
                if (p.bearing > 0)
                { float bn = bearBp.process (rng.bip()) * p.bearing * 0.035f * std::min (spd, 1.2f) * (0.6f + 0.4f * (float) std::sin (kTwoPi * frac * 3.0)); nL += bn; nR += bn; }
            }
            // filtered crackle + pops
            {
                float cl = crkLpL.lp (crkHpL.hp (crkInL)), cr = crkLpR.lp (crkHpR.hp (crkInR));
                crkInL = crkInR = 0;
                float pl = popEnvL * popSign, prr = popEnvR * popSign;
                popEnvL *= popDecay; popEnvR *= popDecay;
                float pm = popLp.lp (0.5f * (pl + prr));
                nL += cl + pm + 0.3f * pl; nR += cr + pm + 0.3f * prr;
            }
            // needle-drop thump
            if (thumpEnv > 1e-4f)
            {
                float s = p.thump * (0.55f * (float) std::sin (kTwoPi * 38.0 * thumpT) * thumpEnv + (thumpT < 0.002 ? 0.35f * rng.bip() : 0.0f));
                thumpT += dt; thumpEnv *= thumpDecay;
                nL += s; nR += s;
            }
            else thumpT = 0;
            // motor rumble (follows platter speed)
            if (p.rumble > 0)
            {
                float rn = rumLpN.lp (rng.bip()) * 5.0f;
                rumPhase += 28.0 * std::min (std::abs (vel), 1.5) * dt; rumPhase -= std::floor (rumPhase);
                float rs = p.rumble * driveRum[dt3] * (0.03f * rn + 0.006f * (float) std::sin (kTwoPi * rumPhase)) * (float) std::min (std::abs (vel), 1.2);
                nL += rs; nR += rs;
            }
            // ducking: noise sits down under loud music, comes up in quiet parts
            const float duckG = 1.0f + p.noiseDuck * (0.4f - clampf (envM * 4.0f, 0, 1));
            l += nL * duckG; r += nR * duckG;
            // ground-loop hum (needle-independent)
            if (p.humType > 0 && p.humLevel > 0)
            {
                humPhase += humW; if (humPhase > kTwoPi) humPhase -= kTwoPi;
                float h = p.humLevel * 0.012f * (float) (std::sin (humPhase) + 0.5 * std::sin (3 * humPhase) + 0.25 * std::sin (5 * humPhase));
                l += h; r += h;
            }
            // phono stage (RIAA) / line (un-EQ'd) + tonearm resonance
            l = phL2.process (phL1.process (l)); r = phR2.process (phR1.process (r));
            l = armL.process (l); r = armR.process (r);

            outL[i] = l; outR[i] = r;

            // ---- wear bookkeeping (cue burn grows where the record gets scratched)
            if (handNow && len > 0)
            {
                const int bin = (int) clampd (pos / (double) len * 128.0, 0, 127);
                wearMap[bin] = std::min (1.0f, wearMap[bin] + (float) (std::abs (speed) * dt * 0.02));
            }
        }
        // slow accumulation of dust on stylus and record
        const float blockSec = (float) (n / sr), spdAbs = (float) std::min (std::abs (lastSpeed), 2.0);
        if (! armUp)
        {
            dustBunny = std::min (1.0f, dustBunny + p.dustBuild * 0.004f * spdAbs * blockSec);
            dirt = std::min (1.0f, dirt + 0.0015f * spdAbs * blockSec);
        }
    }

    int skips = 0;
    double slipPos = 0;

private:
    void updateCoefficients (const DeckParams& p, const AudioData* rec, int64_t len)
    {
        // cartridge voicing
        switch (p.cartridge)
        {
            case 0:  setCart (120, 3.0, 3000, 0.8, 1.2, 9000, -2.0); break;   // Shure M44-7: punchy bass
            case 1:  setCart (100, 0.0, 12000, 1.0, 2.0, 10000, 2.5); break;  // Ortofon Concorde: crisp highs
            case 2:  setCart (150, -4.0, 2000, 1.2, 4.0, 6000, -9.0); break;  // vintage ceramic: honky, dull
            default: setCart (100, 0.5, 5000, 0.7, 0.0, 14000, 1.0); break;   // hi-fi elliptical: flat & open
        }
        const double stylusFc[] = { 15000, 19000, 21000 };
        const double heavyDull = std::max (0.0, (double) p.trackForce - 4.0) * 2.0;
        sL.setLP (stylusFc[std::min (2, std::max (0, p.stylus))] * std::pow (0.5, heavyDull / 3.0), 0.75, sr);
        sR = copyCoeffs (sR, sL);
        // VTA tilt rides on the high shelf
        cL3.setHighShelf (cartHiF, cartHiDb + p.vta * 2.0, sr); cR3 = copyCoeffs (cR3, cL3);
        // inner-groove distortion grows towards the label (smaller records suffer more)
        const double sizeMul[] = { 1.0, 0.8, 1.3, 1.6 }, profMul[] = { 1.0, 0.75, 0.5 };
        double progress = (len > 0) ? clampd (pos / (double) len, 0, 1) : 0;
        double amt = p.igd * sizeMul[std::min (3, std::max (0, p.recordSize))] * profMul[std::min (2, std::max (0, p.stylus))] * progress * progress;
        igdAmt = (float) amt;
        double igdFc = 20000.0 - 13000.0 * clampd (amt, 0, 1) - 9000.0 * p.wear;
        igdL.setLP (igdFc, sr); igdR.a = igdL.a;
        dustL.setLP (20000.0 * (1.0 - 0.85 * dustBunny), sr); dustR.a = dustL.a;
        wetL.setLP (13000, sr); wetR.a = wetL.a;
        wearHpL.setLP (4000, sr); wearHpR.a = wearHpL.a;
        // phono: proper RIAA (flat) with calibration tilt, or "line" = un-EQ'd thin and bright
        if (p.phono) { phL1.setLowShelf (100, p.riaaCal * 3.0, sr); phL2.setHighShelf (10000, -p.riaaCal * 3.0, sr); }
        else         { phL1.setLowShelf (500, -18.0, sr); phL2.setHighShelf (2000, 9.0, sr); }
        phR1 = copyCoeffs (phR1, phL1); phR2 = copyCoeffs (phR2, phL2);
        armL.setPeak (10.0, 2.5, p.armRes * 14.0, sr); armR = copyCoeffs (armR, armL);
        // noise colours
        const float follow = p.pitchFollow ? (float) std::min (std::abs (lastSpeed), 3.0) : 1.0f;
        hissL.setLP (2500.0 + 11000.0 * follow, sr); hissR.a = hissL.a;
        crkHpL.setLP (300.0 + 4700.0 * p.dustTone * std::max (0.25f, follow), sr); crkHpR.a = crkHpL.a;
        crkLpL.setLP ((2500.0 + 12000.0 * p.dustTone) * std::max (0.2f, std::min (follow, 1.5f)), sr); crkLpR.a = crkLpL.a;
        popLp.setLP (2600.0 * std::max (0.3f, std::min (follow, 1.5f)), sr);
        popDecay = (float) std::exp (-1.0 / (0.0007 * sr));
        thumpDecay = (float) std::exp (-1.0 / (0.09 * sr));
        rumLp.setLP (150, sr); rumLpN.setLP (25, sr); warpLp.setLP (40, sr);
        bearBp.setBP (3200, 2.0, sr);
        (void) rec;
    }
    void setCart (double lf, double ldb, double pf, double pq, double pdb, double hf, double hdb)
    {
        cL1.setLowShelf (lf, ldb, sr); cR1 = copyCoeffs (cR1, cL1);
        cL2.setPeak (pf, pq, pdb, sr); cR2 = copyCoeffs (cR2, cL2);
        cartHiF = hf; cartHiDb = hdb;
    }
    static Biquad copyCoeffs (Biquad dst, const Biquad& src)
    { dst.b0 = src.b0; dst.b1 = src.b1; dst.b2 = src.b2; dst.a1 = src.a1; dst.a2 = src.a2; return dst; }

    double sr = 44100.0;
    SplitMix64 rng { 1 };
    bool recovering = false, spinActive = false, handActive = false, handPrev = false, patternPrev = false, slipWasEvent = false;
    bool lockActive = false, pendingReturn = false;
    double handTarget = 0, patternAnchor = 0, patternStart = 0, lockStart = 0, returnPos = 0, velAtCheck = 0;
    long long lastCycle = -1; float jitT = 0, jitA = 1;
    int runoutLoops = 0, skipCounter = 0;
    double wowPhase = 0, flutPhase = 0, humPhase = 0, rumPhase = 0, thumpT = 0, cartHiF = 9000, cartHiDb = 0;
    float flutNoise = 0, igdAmt = 0, thumpEnv = 0, popEnvL = 0, popEnvR = 0, popSign = 1, staticTail = 0, crkInL = 0, crkInR = 0;
    float popDecay = 0.97f, thumpDecay = 0.999f;
    float wearMap[128] {};
    Biquad cL1, cR1, cL2, cR2, cL3, cR3, sL, sR, phL1, phR1, phL2, phR2, armL, armR, bearBp;
    OnePole hissL, hissR, crkHpL, crkHpR, crkLpL, crkLpR, popLp, rumLp, rumLpN, warpLp, igdL, igdR, dustL, dustR, wetL, wetR, wearHpL, wearHpR;
    EnvFollower duck, lowEnv;
};
} // namespace tv

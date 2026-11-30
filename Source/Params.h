// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — every automatable parameter in one table.
// Columns: id, name, type (f=float, i=whole number, c=choice, b=switch), min, max, default,
//          skew centre (0 = linear), unit, choices.
#pragma once

#define TV_PARAMS(X) \
  /* ---- deck & playback ---- */ \
  X(rpm,          "RPM",                    'c', 0, 3, 0, 0, "", "33 1/3|45|78|33+45 Combo") \
  X(pitch,        "Pitch Fader",            'f', -1, 1, 0, 0, "fader", "") \
  X(pitchRange,   "Pitch Range",            'c', 0, 4, 0, 0, "", "+/-8%|+/-10%|+/-16%|+/-50%|+/-100%") \
  X(quartz,       "Quartz Lock",            'b', 0, 1, 0, 0, "", "") \
  X(reverse,      "Reverse Platter",        'b', 0, 1, 0, 0, "", "") \
  X(syncMode,     "Host Tempo Sync",        'c', 0, 3, 0, 0, "", "Off|Sync 1x|Sync Half-Time|Sync Double-Time") \
  X(sourceBpm,    "Record BPM",             'f', 40, 240, 90, 0, "BPM", "") \
  X(transportLock,"DAW Transport Lock",     'b', 0, 1, 0, 0, "", "") \
  X(slip,         "Slip Mode",              'b', 0, 1, 0, 0, "", "") \
  X(lockedGroove, "Locked Groove",          'b', 0, 1, 0, 0, "", "") \
  X(autoReturn,   "Auto-Return",            'b', 0, 1, 1, 0, "", "") \
  X(grooveLock,   "Skip-Proof Groove Lock", 'b', 0, 1, 0, 0, "", "") \
  X(power,        "Power",                  'b', 0, 1, 1, 0, "", "") \
  X(leadIn,       "Lead-In Length",         'f', 0, 4, 1, 0, "s", "") \
  /* ---- motor & platter ---- */ \
  X(driveType,    "Drive Type",             'c', 0, 2, 0, 0, "", "Direct Drive|Belt Drive|Idler Wheel") \
  X(slipmat,      "Slipmat",                'c', 0, 3, 0, 0, "", "Butter Rug|Felt|Rubber Mat|Neoprene") \
  X(torque,       "Motor Torque",           'f', 0, 1, 0.7f, 0, "%", "") \
  X(startTime,    "Start-Up Time",          'f', 0.01f, 5, 0.4f, 0.5f, "s", "") \
  X(brakeTime,    "Brake Time",             'f', 0, 8, 0.6f, 0.8f, "s", "") \
  X(inertia,      "Platter Weight",         'f', 0, 1, 0.5f, 0, "%", "") \
  X(wowFlutter,   "Wow & Flutter",          'f', 0, 1, 0.5f, 0, "%", "") \
  X(wowDepth,     "Wow Depth",              'f', 0, 1, 0.1f, 0, "%", "") \
  X(wowSync,      "Wow Synced To Platter",  'b', 0, 1, 1, 0, "", "") \
  X(wowRate,      "Wow Rate",               'f', 0.1f, 5, 0.55f, 1.0f, "Hz", "") \
  X(flutterDepth, "Flutter Depth",          'f', 0, 1, 0.1f, 0, "%", "") \
  X(flutterRate,  "Flutter Rate",           'f', 2, 25, 9, 0, "Hz", "") \
  X(rumble,       "Motor Rumble",           'f', 0, 1, 0.1f, 0, "%", "") \
  X(bearing,      "Bearing Noise",          'f', 0, 1, 0, 0, "%", "") \
  X(offCenter,    "Off-Center Spindle",     'f', 0, 1, 0, 0, "%", "") \
  /* ---- tonearm & cartridge ---- */ \
  X(cartridge,    "Cartridge",              'c', 0, 3, 0, 0, "", "Shure M44-7|Ortofon Concorde|Vintage Ceramic|Hi-Fi Elliptical") \
  X(stylus,       "Stylus Tip",             'c', 0, 2, 0, 0, "", "Spherical|Elliptical|MicroLine") \
  X(stylusWear,   "Stylus Wear",            'f', 0, 1, 0, 0, "%", "") \
  X(dustBuild,    "Dust Bunny Buildup",     'f', 0, 1, 0.2f, 0, "%", "") \
  X(igd,          "Inner Groove Distortion",'f', 0, 1, 0.4f, 0, "%", "") \
  X(trackForce,   "Tracking Force",         'f', 0.5f, 5, 3, 0, "g", "") \
  X(antiSkate,    "Anti-Skate",             'f', 0, 5, 3, 0, "g", "") \
  X(separation,   "Channel Separation",     'f', 0, 1, 0.8f, 0, "%", "") \
  X(azimuth,      "Azimuth Tilt",           'f', -1, 1, 0, 0, "bi", "") \
  X(vta,          "VTA",                    'f', -1, 1, 0, 0, "bi", "") \
  X(armRes,       "Tonearm Resonance",      'f', 0, 1, 0.2f, 0, "%", "") \
  X(thump,        "Needle Drop Thump",      'f', 0, 1, 0.5f, 0, "%", "") \
  X(skipSens,     "Needle Skip",            'f', 0, 1, 0.2f, 0, "%", "") \
  /* ---- vinyl ---- */ \
  X(recordSize,   "Record Size",            'c', 0, 3, 0, 0, "", "12in LP|12in Single|10in Dubplate|7in 45 Single") \
  X(pressing,     "Pressing",               'c', 0, 3, 1, 0, "", "180g Audiophile|120g Standard|Flexi-Disc|Acetate Dubplate") \
  X(dust,         "Surface Dust",           'f', 0, 1, 0.3f, 0, "%", "") \
  X(dustTone,     "Dust Brightness",        'f', 0, 1, 0.5f, 0, "%", "") \
  X(pops,         "Pops & Clicks",          'f', 0, 1, 0.2f, 0, "%", "") \
  X(staticPops,   "Static Pops",            'f', 0, 1, 0, 0, "%", "") \
  X(hiss,         "Surface Hiss",           'f', 0, 1, 0.2f, 0, "%", "") \
  X(deepScratch,  "Deep Scratch Tick",      'f', 0, 1, 0, 0, "%", "") \
  X(warp,         "Record Warp",            'f', 0, 1, 0, 0, "%", "") \
  X(warpProfile,  "Warp Profile",           'c', 0, 1, 0, 0, "", "Dish Warp|Edge Warp") \
  X(wear,         "Wear Age",               'f', 0, 1, 0, 0, "%", "") \
  X(cueBurn,      "Cue Burn",               'f', 0, 1, 0.5f, 0, "%", "") \
  X(crackleWidth, "Crackle Width",          'f', 0, 1, 0.7f, 0, "%", "") \
  X(pitchFollow,  "Crackle Pitch Follow",   'b', 0, 1, 1, 0, "", "") \
  X(wetPlay,      "Wet Play",               'b', 0, 1, 0, 0, "", "") \
  X(runOut,       "Run-Out Loop",           'b', 0, 1, 1, 0, "", "") \
  X(hum,          "Ground Hum",             'c', 0, 2, 0, 0, "", "Off|50 Hz|60 Hz") \
  X(humLevel,     "Hum Level",              'f', 0, 1, 0.2f, 0, "%", "") \
  X(noiseDuck,    "Noise Ducking",          'f', 0, 1, 0.3f, 0, "%", "") \
  X(vinylColor,   "Vinyl Colour",           'c', 0, 5, 0, 0, "", "Black Wax|Translucent Red|Translucent Blue|Gold|Splatter|Clear Lathe Cut") \
  /* ---- mixer ---- */ \
  X(gain,         "Input Gain",             'f', -24, 24, 0, 0, "dB", "") \
  X(eqLow,        "EQ Low",                 'f', -26, 6, 0, 0, "eq", "") \
  X(eqMid,        "EQ Mid",                 'f', -26, 6, 0, 0, "eq", "") \
  X(eqHigh,       "EQ High",                'f', -26, 6, 0, 0, "eq", "") \
  X(killLow,      "Kill Low",               'b', 0, 1, 0, 0, "", "") \
  X(killMid,      "Kill Mid",               'b', 0, 1, 0, 0, "", "") \
  X(killHigh,     "Kill High",              'b', 0, 1, 0, 0, "", "") \
  X(xLow,         "Low/Mid Crossover",      'f', 60, 600, 250, 200, "Hz", "") \
  X(xHigh,        "Mid/High Crossover",     'f', 1000, 8000, 2500, 2500, "Hz", "") \
  X(filter,       "DJ Filter",              'f', -1, 1, 0, 0, "filter", "") \
  X(filterRes,    "Filter Resonance",       'f', 0, 1, 0.3f, 0, "%", "") \
  X(lineFader,    "Channel Fader",          'f', 0, 1, 1, 0, "%", "") \
  X(lineCurve,    "Channel Fader Curve",    'f', 0, 1, 0.5f, 0, "%", "") \
  X(xfader,       "Crossfader",             'f', 0, 1, 0, 0, "%", "") \
  X(xCurve,       "Crossfader Curve",       'f', 0, 1, 0.8f, 0, "%", "") \
  X(cutLag,       "Cut-In Lag",             'f', 0.1f, 5, 1, 0, "mm", "") \
  X(hamster,      "Hamster Switch",         'b', 0, 1, 0, 0, "", "") \
  X(transform,    "Transform Cut",          'b', 0, 1, 0, 0, "", "") \
  X(phono,        "Phono EQ (RIAA)",        'b', 0, 1, 1, 0, "", "") \
  X(monoMode,     "Mono / Stereo",          'c', 0, 3, 0, 0, "", "Stereo|Mono|Left Only|Right Only") \
  X(msMode,       "Mid / Side",             'c', 0, 2, 0, 0, "", "Stereo|Mid Only|Side Only") \
  X(phaseInv,     "Phase Invert",           'b', 0, 1, 0, 0, "", "") \
  X(reverb,       "Reverb Send",            'f', 0, 1, 0.1f, 0, "%", "") \
  X(fxPost,       "FX Post-Fader",          'b', 0, 1, 0, 0, "", "") \
  X(tone,         "Tone (Air)",             'f', 0, 1, 1, 0, "tone", "") \
  X(limiter,      "Soft Clipper",           'b', 0, 1, 1, 0, "", "") \
  X(master,       "Output Volume",          'f', -48, 12, 0, 0, "dB", "") \
  X(dryWet,       "Dry / Wet",              'f', 0, 1, 1, 0, "%", "") \
  X(bypass,       "Bypass Vinyl",           'b', 0, 1, 0, 0, "", "") \
  /* ---- lo-fi colour ---- */ \
  X(preamp,       "Phono Preamp",           'c', 0, 2, 0, 0, "", "Solid-State DJ|Tube Hi-Fi|70s Home Stereo") \
  X(drive,        "Saturation",             'f', 0, 1, 0.2f, 0, "%", "") \
  X(bassDrive,    "Bass Drive",             'f', 0, 1, 0, 0, "%", "") \
  X(dac,          "Sampler DAC",            'c', 0, 5, 0, 0, "", "Off|SP-1200|MPC60|MPC3000|S950|SP-404") \
  X(bits,         "Bit Depth",              'f', 4, 24, 24, 0, "bits", "") \
  X(srate,        "Sample Rate",            'f', 2000, 48000, 48000, 12000, "Hz", "") \
  X(antiAlias,    "Anti-Alias Filter",      'b', 0, 1, 1, 0, "", "") \
  X(riaaCal,      "RIAA Calibration",       'f', -1, 1, 0, 0, "bi", "") \
  X(cassette,     "Cassette Pass",          'f', 0, 1, 0, 0, "%", "") \
  X(sp404,        "SP-404 Compressor",      'f', 0, 1, 0, 0, "%", "") \
  X(room,         "Speaker Sim",            'c', 0, 3, 0, 0, "", "Off|Boombox|Crate-Shop Portable|Studio Monitors") \
  X(monoBass,     "Sub-Bass Mono",          'f', 0, 300, 0, 0, "monoHz", "") \
  /* ---- pads ---- */ \
  X(chopMode,     "Chop Mode",              'c', 0, 2, 0, 0, "", "Grid (Lazy Chop)|Transients|Tap-Chop") \
  X(gridDiv,      "Grid Slices",            'c', 0, 4, 2, 0, "", "4|8|16|32|64") \
  X(padSource,    "Pad Source",             'c', 0, 1, 0, 0, "", "The Record|Sampler Recording") \
  X(padMode,      "Pad Mode",               'c', 0, 2, 0, 0, "", "One-Shot|Gate|Loop") \
  X(levels,       "16 Levels",              'c', 0, 3, 0, 0, "", "Off|Pitch|Velocity|Filter") \
  X(noteRepeat,   "Note Repeat",            'c', 0, 6, 0, 0, "", "Off|1/4|1/8|1/16|1/32|1/8T|1/16T") \
  X(padBank,      "Pad Bank",               'c', 0, 3, 0, 0, "", "A|B|C|D") \
  X(padPitch,     "Pad Pitch",              'f', -24, 24, 0, 0, "st", "") \
  X(padAttack,    "Pad Attack",             'f', 0, 500, 1, 50, "ms", "") \
  X(padRelease,   "Pad Release",            'f', 5, 2000, 50, 200, "ms", "") \
  X(padFilter,    "Pad Filter",             'f', 0, 1, 1, 0, "%", "") \
  X(swing,        "MPC Swing",              'f', 50, 75, 50, 0, "swing", "") \
  X(padLevel,     "Pad Level",              'f', 0, 1, 0.8f, 0, "%", "") \
  X(choke,        "Choke (Mono)",           'b', 0, 1, 0, 0, "", "") \
  X(padReverse,   "Pad Reverse",            'b', 0, 1, 0, 0, "", "") \
  X(zeroSnap,     "Zero-Crossing Snap",     'b', 0, 1, 1, 0, "", "") \
  X(microFade,    "Micro Fades",            'b', 0, 1, 1, 0, "", "") \
  X(normalize,    "Normalize",              'b', 0, 1, 0, 0, "", "") \
  X(tapArm,       "Tap-Chop Arm",           'b', 0, 1, 0, 0, "", "") \
  /* ---- scratching ---- */ \
  X(pattern,      "Scratch Pattern",        'c', 0, 6, 0, 0, "", "Baby|Chirp|Transformer|2-Click Flare|Tear|Orbit|Crab") \
  X(patternLen,   "Pattern Length",         'c', 0, 2, 1, 0, "", "1/2 Beat|1 Beat|2 Beats") \
  X(autoScratch,  "Auto Scratch",           'b', 0, 1, 0, 0, "", "") \
  X(throwRev,     "Scratch Throw",          'f', 0.05f, 1, 0.25f, 0, "rev", "") \
  X(humanize,     "Humanize",               'f', 0, 1, 0.2f, 0, "%", "") \
  X(dragSens,     "Drag Sensitivity",       'f', 0.25f, 4, 1, 1, "x", "") \
  X(spinback,     "Spinback Power",         'f', 0.5f, 4, 1.5f, 0, "x", "") \
  X(releaseTime,  "Scratch Release",        'f', 5, 500, 60, 80, "ms", "") \
  /* ---- misc ---- */ \
  X(seed,         "Random Seed",            'i', 1, 9999, 1990, 0, "", "") \
  X(trimSilence,  "Trim Silence On Load",   'b', 0, 1, 1, 0, "", "") \
  X(eco,          "CPU Eco Mode",           'b', 0, 1, 0, 0, "", "") \
  X(tooltips,     "Tooltips",               'b', 0, 1, 1, 0, "", "")

namespace pid
{
#define TV_X_ENUM(id, name, t, mn, mx, df, sk, unit, ch) id,
enum : int { TV_PARAMS (TV_X_ENUM) kCount };
#undef TV_X_ENUM
}

struct ParamDef { const char* id; const char* name; char type; float min, max, def, skew; const char* unit; const char* choices; };

inline const ParamDef* paramDefs()
{
#define TV_X_DEF(id, name, t, mn, mx, df, sk, unit, ch) { #id, name, t, (float) (mn), (float) (mx), (float) (df), (float) (sk), unit, ch },
    static const ParamDef defs[] = { TV_PARAMS (TV_X_DEF) };
#undef TV_X_DEF
    return defs;
}

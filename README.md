<!-- © 2026 Danvion Michael Grant — all rights reserved -->
# Tunsicelody Vibes — turntable, vinyl & sampler instrument (VST3 / AU / Standalone)

A virtual turntable for FL Studio built on the Tunsicelody Vibes artwork. Load any WAV, MP3, FLAC, AIFF or OGG and it gets "pressed" onto the record. The record spins, scratches, crackles, warps and wears. A DJ mixer, lo-fi sampler colour and a 16-pad MPC-style chop sampler are built in.

![screenshot](dmgrant-tunsicelody-vibes-screenshot.png)

- **Plugin code:** `Tvib` (add it to your used list: Carp, Ghat, Tvib)
- **Type:** instrument (Channel Rack). It makes sound on its own: a built-in 90 BPM factory break loads automatically.

## Quick use
- **UPLOAD AUDIO FILE**, or drag a file onto the turntable. Drag a .png/.jpg onto it to use it as the centre label.
- **PLAY / PAUSE / STOP / SPIN** are the painted buttons. **BYPASS** plays the raw file. The **TUNK** switch is Quartz Lock.
- **Scratch:** drag the record with the mouse. **Needle drop:** Shift-click (or right-click) the grooves, or click the waveform.
- **Painted controls that work:** INPUT GAIN, PITCH/SPEED (pitch range), SATURATION, BASS DRIVE, the pitch fader, WOW & FLUTTER, VINYL CRACKLE (wear age), OUTPUT (channel fader), TONE, REVERB and OUTPUT VOL.
- **Keys:** Space play/pause, 1-4 hot cues, S spinback, Z/X scratch flicks, hold Left/Right arrows to nudge, hold C to cut. FL may grab some keys for its typing keyboard; turn that off in FL if needed.

## MIDI map (FL note names: C5 = MIDI 60)
| MIDI | FL name | Action |
|---|---|---|
| 36-51 | C3-D#4 | Pads 1-16 |
| 52-55 | E4-G4 | Hot cues 1-4 |
| 56 / 57 / 58 | G#4 / A4 / A#4 | Play-pause / Cue / Spinback |
| 59 | B4 | Transform cut (hold) |
| 60-66 | C5-F#5 | Hold to auto-scratch: Baby, Chirp, Transformer, Flare, Tear, Orbit, Crab |
| Pitch wheel | | Scratches the record |
| Mod wheel | | Crossfader cut |

All 130+ parameters can be automated, or linked to hardware with FL's "Link to controller".

## What's in this version (of the 200-item spec)
**Done:**
- Motor: all 20 drive and platter items.
- Tonearm: needle drop, thump, tracking force, anti-skate, cartridge models, stylus profile, wear, dust bunny with a clean button, IGD, crosstalk, azimuth, VTA, arm resonance, skip, skip-proof and auto-return.
- Vinyl: all 20 items. Custom label supports images, not text.
- Playback: RPM 33/45/78 and the 33+45 combo, pitch fader and ranges, quartz lock, semitone/cents readout, BPM detect, tap tempo, DAW sync with half/double time, play/pause, instant cue and slip mode.
- Scratching: mouse scratching, sensitivity, release curve, cue sticker, 4 hot cues, 7 tempo-synced auto-scratch patterns with humanize, pitch-wheel and mod-wheel control, keyboard flicks, hamster, cut-in lag, crossfader curve, transform and record-to-sampler.
- Mixer: gain, isolator EQ with crossovers and kills, filter with resonance, line fader, phono/line, mono/L/R, mid/side, phase invert, reverb send (pre or post fader), soft clipper, output and dry/wet.
- Sampler: record-to-sampler, 16 pads × 4 banks, chop by grid, transients or taps, zero-crossing snap, choke, one-shot/gate/loop modes, 16 Levels, note repeat with MPC swing, normalize, micro fades and chop export to WAV.
- Lo-fi: everything except the lathe sim. That includes the SP-1200, MPC60, MPC3000, S950 and SP-404 DACs, cassette, SP-404 compressor, hum, speaker sims, noise ducking, tone and sub-bass mono.
- Library: drag-and-drop loading, silence trim, sample-rate handling, one factory break, and state saved in the FL project (file path, cues, taps).
- Interface: DAW transport lock, vinyl colours, colour waveform with cue and chop markers, LED meters, tabbed views, resizable UI (50-200%), eco mode, tooltips on every control, and a standalone app.

**Simplified:**
- Pad pitch, reverse, attack/release and filter are global, not per-pad. Pad colours are fixed by row.
- 4 hot cues instead of 8.
- The waveform is a full overview, not a zoomed, scrolling one.
- No separate MIDI learn: use FL's Link to controller.

**Not yet:**
- Tonearm types, acoustic feedback.
- Key lock / time-stretch, bezier scratch editor, editable fader-cut lane.
- Battle-breaks pool, dual deck and beat juggling, crossfader assign, headphone cue, multi-out, live audio input.
- Waveform zoom/trim editor, per-pad pan, layering, loop braces, randomizer, stem separation, MIDI pattern export.
- Lathe sim, multi-track pressing, Side A/B, crate browser, key detection, .vinyl presets, embedded audio, undo, A/B compare, bounce.
- DVS, MPE, oversampling, latency modes, skins, groove rings, needle-eye view, spectrum analyser.

## Building
GitHub Actions builds it (see `.github/workflows/build.yml`). Locally: `cmake -B build -DCMAKE_BUILD_TYPE=Release` then `cmake --build build --target TunsicelodyVibes_VST3`. Add `-DBUILD_HOST_TEST=ON` to build `EngineTests` and `HostTest` (`HostTest --snapshot out.png [tab]` renders the window).

`Tools/make_assets.py` rebuilds `Assets/` (background, spinning disc, tonearm overlay) from the turntable artwork sheet.

## Notes
- The audio file isn't stored inside the FL project. Keep it where it is, or re-load it if FL reports it missing.
- JUCE 8 is AGPLv3 or commercial (with a free tier for small developers). Check juce.com before selling. VST is a trademark of Steinberg.

<!-- © 2026 Danvion Michael Grant — all rights reserved -->
© 2026 Danvion Michael Grant — all rights reserved

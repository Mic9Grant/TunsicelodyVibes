// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — processor: parameters, MIDI map, transport sync, audio routing, state.
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String valueText (const ParamDef& d, float v)
{
    const juce::String u (d.unit);
    auto sign = [] (float x) { return juce::String (x > 0 ? "+" : ""); };
    if (u == "%")      return juce::String (juce::roundToInt (v * 100.0f)) + "%";
    if (u == "dB")     return sign (v) + juce::String (v, 1) + " dB";
    if (u == "eq")     return v <= -25.9f ? juce::String ("KILL") : sign (v) + juce::String (v, 1) + " dB";
    if (u == "s")      return juce::String (v, 2) + " s";
    if (u == "ms")     return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms";
    if (u == "Hz")     return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, v < 10.0f ? 2 : 0) + " Hz";
    if (u == "monoHz") return v < 20.0f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " Hz";
    if (u == "st")     return sign (v) + juce::String (v, 1) + " st";
    if (u == "x")      return juce::String (v, 2) + "x";
    if (u == "g")      return juce::String (v, 1) + " g";
    if (u == "BPM")    return juce::String (v, 1) + " BPM";
    if (u == "mm")     return juce::String (v, 1) + " mm";
    if (u == "rev")    return juce::String (v, 2) + " rev";
    if (u == "bits")   return juce::String (v, 1) + " bit";
    if (u == "bi")     return sign (v) + juce::String (juce::roundToInt (v * 100.0f)) + "%";
    if (u == "fader")  return sign (v) + juce::String (v * 100.0f, 1) + "% of range";
    if (u == "swing")  return juce::String (juce::roundToInt (v)) + "%";
    if (u == "filter") return std::abs (v) < 0.02f ? juce::String ("Off") : (v < 0 ? "LPF " : "HPF ") + juce::String (juce::roundToInt (std::abs (v) * 100.0f)) + "%";
    if (u == "tone")   return v > 0.995f ? juce::String ("Open") : juce::String (1.5 * std::pow (22.0 / 1.5, (double) v), 1) + " kHz";
    return juce::String (v, 2);
}
constexpr int kDeckEvMax = 128;
struct DeckEv { int offset; int type; double value; };
enum { evHotCue = 100, evPlayPause, evCue, evSpin, evTransform, evPatternOn, evPatternOff, evBend, evMod };
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout TunsicelodyProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const ParamDef* defs = paramDefs();
    for (int i = 0; i < pid::kCount; ++i)
    {
        const ParamDef& d = defs[i];
        const juce::ParameterID id { d.id, 1 };
        if (d.type == 'b')
            layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f));
        else if (d.type == 'c')
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
        else if (d.type == 'i')
            layout.add (std::make_unique<juce::AudioParameterInt> (id, d.name, (int) d.min, (int) d.max, (int) d.def));
        else
        {
            juce::NormalisableRange<float> r (d.min, d.max);
            if (d.skew > 0) r.setSkewForCentre (d.skew);
            auto attr = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([d] (float v, int) { return valueText (d, v); });
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, r, d.def, attr));
        }
    }
    return layout;
}

TunsicelodyProcessor::TunsicelodyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TunsicelodyVibes", createLayout())
{
    const ParamDef* defs = paramDefs();
    for (int i = 0; i < pid::kCount; ++i) raw[(size_t) i] = apvts.getRawParameterValue (defs[i].id);
    for (auto& c : cues) c = -1.0;
    for (auto& t : tapPoints) t = -1;
    for (auto& a : padAct) a = 0.0f;
    loadFactoryRecord();
    startTimerHz (10);
}

TunsicelodyProcessor::~TunsicelodyProcessor() { stopTimer(); }

void TunsicelodyProcessor::setParam (int id, float plainValue)
{
    if (auto* p = apvts.getParameter (paramDefs()[id].id))
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

bool TunsicelodyProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void TunsicelodyProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int blk = std::max (16, samplesPerBlock);
    deck.prepare (sr);
    mixer.prepare (sr, blk);
    sampler.prepare (sr);
    reverbFx.setSampleRate (sr);
    juce::Reverb::Parameters rp; rp.roomSize = 0.72f; rp.damping = 0.45f; rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f;
    reverbFx.setParameters (rp);
    reverbFx.reset();
    work.setSize (8, blk, false, true, false);
    padEvents.assign (512, {});
    capL.assign ((size_t) (60.0 * sr), 0.0f); capR.assign ((size_t) (60.0 * sr), 0.0f);
    capPos = 0; recordingOn = false;
    lastSeed = 0; freePpq = 0; hostWasPlaying = false;
    recordChanged = true;
}

void TunsicelodyProcessor::pushCommand (int type, double value)
{
    const auto scope = cmdFifo.write (1);
    if (scope.blockSize1 > 0) cmdBuf[(size_t) scope.startIndex1] = { type, value };
    else if (scope.blockSize2 > 0) cmdBuf[(size_t) scope.startIndex2] = { type, value };
}

void TunsicelodyProcessor::padFromUI (int pad, bool on, float velocity)
{
    const auto scope = padFifo.write (1);
    tv::PadEvent e; e.offset = 0; e.pad = pad; e.vel = velocity; e.on = on;
    if (scope.blockSize1 > 0) padBuf[(size_t) scope.startIndex1] = e;
    else if (scope.blockSize2 > 0) padBuf[(size_t) scope.startIndex2] = e;
}

double TunsicelodyProcessor::getSecondsPerRev() const
{
    return (int) pv (pid::recordSize) == 3 ? 60.0 / 45.0 : 60.0 / (100.0 / 3.0);
}

void TunsicelodyProcessor::fillDeckParams (tv::DeckParams& d, double hostBpm)
{
    const double rpms[] = { 100.0 / 3.0, 45.0, 78.0, 39.0 };
    d.rpmPlayed = rpms[juce::jlimit (0, 3, (int) pv (pid::rpm))];
    d.rpmCut = (int) pv (pid::recordSize) == 3 ? 45.0 : 100.0 / 3.0;
    const double ranges[] = { 0.08, 0.10, 0.16, 0.50, 1.00 };
    double pitch = pv (pid::quartz) > 0.5f ? 0.0 : pv (pid::pitch) * ranges[juce::jlimit (0, 4, (int) pv (pid::pitchRange))];
    const int sync = (int) pv (pid::syncMode);
    if (sync > 0 && pv (pid::sourceBpm) > 1.0f)
    {
        const double mult[] = { 1.0, 1.0, 0.5, 2.0 };
        const double target = hostBpm * mult[sync] / pv (pid::sourceBpm);
        pitch = juce::jlimit (-1.0, 1.0, target / (d.rpmPlayed / d.rpmCut) - 1.0);
    }
    d.pitch = pitch;
    d.reverse = pv (pid::reverse) > 0.5f;
    d.driveType = (int) pv (pid::driveType); d.torque = pv (pid::torque); d.startTime = pv (pid::startTime);
    d.brakeTime = pv (pid::brakeTime); d.inertia = pv (pid::inertia); d.slipmat = (int) pv (pid::slipmat);
    const float wf = pv (pid::wowFlutter) * 2.0f;
    d.wowDepth = pv (pid::wowDepth) * wf; d.wowRate = pv (pid::wowRate); d.wowSync = pv (pid::wowSync) > 0.5f;
    d.flutterDepth = pv (pid::flutterDepth) * wf; d.flutterRate = pv (pid::flutterRate);
    d.rumble = pv (pid::rumble); d.bearing = pv (pid::bearing); d.offCenter = pv (pid::offCenter);
    d.spinback = pv (pid::spinback); d.releaseTime = pv (pid::releaseTime) * 0.001f; d.power = pv (pid::power) > 0.5f;
    d.cartridge = (int) pv (pid::cartridge); d.stylus = (int) pv (pid::stylus); d.stylusWear = pv (pid::stylusWear);
    d.dustBuild = pv (pid::dustBuild); d.igd = pv (pid::igd); d.trackForce = pv (pid::trackForce); d.antiSkate = pv (pid::antiSkate);
    d.separation = pv (pid::separation); d.azimuth = pv (pid::azimuth); d.vta = pv (pid::vta); d.armRes = pv (pid::armRes);
    d.thump = pv (pid::thump); d.skipSens = pv (pid::skipSens); d.grooveLock = pv (pid::grooveLock) > 0.5f; d.autoReturn = pv (pid::autoReturn) > 0.5f;
    d.recordSize = (int) pv (pid::recordSize); d.pressing = (int) pv (pid::pressing); d.warpProfile = (int) pv (pid::warpProfile);
    d.humType = (int) pv (pid::hum); d.dust = pv (pid::dust); d.dustTone = pv (pid::dustTone); d.pops = pv (pid::pops);
    d.staticPops = pv (pid::staticPops); d.hiss = pv (pid::hiss); d.deepScratch = pv (pid::deepScratch); d.warp = pv (pid::warp);
    d.wear = pv (pid::wear); d.cueBurn = pv (pid::cueBurn); d.crackleWidth = pv (pid::crackleWidth); d.leadIn = pv (pid::leadIn);
    d.humLevel = pv (pid::humLevel); d.noiseDuck = pv (pid::noiseDuck);
    d.pitchFollow = pv (pid::pitchFollow) > 0.5f; d.wetPlay = pv (pid::wetPlay) > 0.5f; d.runOut = pv (pid::runOut) > 0.5f;
    d.lockedGroove = pv (pid::lockedGroove) > 0.5f; d.slip = pv (pid::slip) > 0.5f; d.phono = pv (pid::phono) > 0.5f; d.riaaCal = pv (pid::riaaCal);
    const double lens[] = { 0.5, 1.0, 2.0 };
    d.patternBeats = lens[juce::jlimit (0, 2, (int) pv (pid::patternLen))];
    d.throwRev = pv (pid::throwRev); d.humanize = pv (pid::humanize);
    d.nudge = nudge.load();
}

void TunsicelodyProcessor::fillMixerParams (tv::MixerParams& m)
{
    m.gainDb = pv (pid::gain); m.drive = pv (pid::drive); m.bassDrive = pv (pid::bassDrive); m.preamp = (int) pv (pid::preamp);
    m.eqLowDb = pv (pid::eqLow); m.eqMidDb = pv (pid::eqMid); m.eqHighDb = pv (pid::eqHigh);
    m.killL = pv (pid::killLow) > 0.5f; m.killM = pv (pid::killMid) > 0.5f; m.killH = pv (pid::killHigh) > 0.5f;
    m.xLow = pv (pid::xLow); m.xHigh = pv (pid::xHigh); m.filter = pv (pid::filter); m.filterRes = pv (pid::filterRes);
    m.monoMode = (int) pv (pid::monoMode); m.msMode = (int) pv (pid::msMode); m.phaseInv = pv (pid::phaseInv) > 0.5f;
    m.monoBassHz = pv (pid::monoBass); m.tone = pv (pid::tone); m.room = (int) pv (pid::room);
    m.dac = (int) pv (pid::dac); m.bits = pv (pid::bits); m.rate = pv (pid::srate); m.antiAlias = pv (pid::antiAlias) > 0.5f;
    m.cassette = pv (pid::cassette); m.sp404 = pv (pid::sp404);
    m.lineFader = pv (pid::lineFader); m.lineCurve = pv (pid::lineCurve);
    m.xfader = std::max (pv (pid::xfader), modWheel); m.xCurve = pv (pid::xCurve); m.cutLagMm = pv (pid::cutLag);
    m.hamster = pv (pid::hamster) > 0.5f; m.transform = pv (pid::transform) > 0.5f;
}

void TunsicelodyProcessor::fillSamplerParams (tv::SamplerParams& s)
{
    s.padMode = (int) pv (pid::padMode); s.choke = pv (pid::choke) > 0.5f; s.reverse = pv (pid::padReverse) > 0.5f;
    s.zeroSnap = pv (pid::zeroSnap) > 0.5f; s.microFade = pv (pid::microFade) > 0.5f; s.normalize = pv (pid::normalize) > 0.5f;
    s.pitch = pv (pid::padPitch); s.attackMs = pv (pid::padAttack); s.releaseMs = pv (pid::padRelease); s.filter = pv (pid::padFilter);
    s.swing = pv (pid::swing); s.level = pv (pid::padLevel); s.levels = (int) pv (pid::levels); s.repeat = (int) pv (pid::noteRepeat);
    s.bank = (int) pv (pid::padBank);
}

void TunsicelodyProcessor::applyCommand (int type, double v, double srcSr, int64_t len)
{
    const double dropPos = cues[0].load() >= 0 ? cues[0].load() * srcSr : -(double) pv (pid::leadIn) * srcSr;
    switch (type)
    {
        case cPlay:        deck.play (dropPos); break;
        case cPause:       deck.pause(); break;
        case cPlayPause:   if (deck.motorOn) deck.pause(); else deck.play (dropPos); break;
        case cStop:        deck.stop (dropPos); break;
        case cSpinback:    deck.spinbackStart (pv (pid::spinback)); break;
        case cNeedleDrop:  deck.needleDrop (juce::jlimit (0.0, 1.0, v) * (double) len); break;
        case cCue:
            if (deck.motorOn) { deck.jumpTo (dropPos); deck.haltInstant(); }
            else cues[0] = std::max (0.0, deck.pos) / srcSr;
            break;
        case cHotCue:
        {
            const int i = juce::jlimit (1, 4, (int) v);
            if (cues[(size_t) i].load() >= 0) deck.jumpTo (cues[(size_t) i].load() * srcSr);
            else cues[(size_t) i] = std::max (0.0, deck.pos) / srcSr;
            break;
        }
        case cHotCueClear: cues[(size_t) juce::jlimit (0, 4, (int) v)] = -1.0; break;
        case cCleanStylus: deck.cleanStylus(); break;
        case cBrush:       deck.brushRecord(); break;
        case cRecordToggle:
            if (recordingOn) { recordingOn = false; recordingDone = true; }
            else if (! recordingDone) { capPos = 0; recordingOn = true; }
            break;
        default: break;
    }
}

void TunsicelodyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) return;
    const juce::SpinLock::ScopedTryLockType lock (recLock);
    if (! lock.isLocked()) return;   // a new record is being swapped in right now
    if (n > work.getNumSamples()) work.setSize (8, n, false, true, true);

    tv::AudioData* rec = record.get();
    tv::AudioData* recd = recording.get();
    const double srcSr = rec ? rec->sampleRate : sr;
    const int64_t len = rec ? rec->length() : 0;

    const uint64_t seed = (uint64_t) pv (pid::seed);
    if (seed != lastSeed) { deck.setSeed (seed); mixer.setSeed (seed); lastSeed = seed; }
    if (recordChanged.exchange (false)) { deck.onNewRecord (pv (pid::leadIn), srcSr); sampler.reset(); }

    // ---- host transport (free-runs at the host tempo while FL is stopped)
    double hostBpm = 120.0, ppq = 0.0; bool playing = false, hasPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) hostBpm = *b;
            if (auto p = pos->getPpqPosition()) { ppq = *p; hasPpq = true; }
            playing = pos->getIsPlaying();
        }
    hostBpm = juce::jlimit (20.0, 999.0, hostBpm);
    if (! playing || ! hasPpq) ppq = freePpq;
    freePpq = ppq + n * hostBpm / 60.0 / sr;
    const tv::BeatInfo beat { ppq, hostBpm / 60.0 / sr };
    uiHostBpm = hostBpm;

    if (pv (pid::transportLock) > 0.5f)
    {
        const double dropPos = cues[0].load() >= 0 ? cues[0].load() * srcSr : -(double) pv (pid::leadIn) * srcSr;
        if (playing && ! hostWasPlaying) { deck.needleDrop (dropPos); deck.play (dropPos); }
        if (! playing && hostWasPlaying) deck.pause();
    }
    hostWasPlaying = playing;

    // ---- UI commands
    {
        const auto scope = cmdFifo.read (cmdFifo.getNumReady());
        for (int i = 0; i < scope.blockSize1; ++i) applyCommand (cmdBuf[(size_t) (scope.startIndex1 + i)].type, cmdBuf[(size_t) (scope.startIndex1 + i)].value, srcSr, len);
        for (int i = 0; i < scope.blockSize2; ++i) applyCommand (cmdBuf[(size_t) (scope.startIndex2 + i)].type, cmdBuf[(size_t) (scope.startIndex2 + i)].value, srcSr, len);
    }

    tv::DeckParams dp; fillDeckParams (dp, hostBpm);
    tv::MixerParams mp;
    tv::SamplerParams sp; fillSamplerParams (sp);

    // ---- pad events (UI + MIDI) and deck events (MIDI), all with sample offsets
    int nPad = 0;
    {
        const auto scope = padFifo.read (padFifo.getNumReady());
        for (int i = 0; i < scope.blockSize1 && nPad < 512; ++i) padEvents[(size_t) nPad++] = padBuf[(size_t) (scope.startIndex1 + i)];
        for (int i = 0; i < scope.blockSize2 && nPad < 512; ++i) padEvents[(size_t) nPad++] = padBuf[(size_t) (scope.startIndex2 + i)];
    }
    DeckEv dev[kDeckEvMax]; int nDev = 0;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int off = juce::jlimit (0, n - 1, meta.samplePosition);
        auto addDev = [&] (int t, double v) { if (nDev < kDeckEvMax) dev[nDev++] = { off, t, v }; };
        if (m.isNoteOn() || m.isNoteOff())
        {
            const int note = m.getNoteNumber(); const bool on = m.isNoteOn();
            if (note >= 36 && note <= 51 && nPad < 512) { tv::PadEvent e; e.offset = off; e.pad = note - 36; e.vel = m.getFloatVelocity(); e.on = on; padEvents[(size_t) nPad++] = e; }
            else if (note >= 52 && note <= 55 && on) addDev (evHotCue, note - 51);
            else if (note == 56 && on) addDev (evPlayPause, 0);
            else if (note == 57 && on) addDev (evCue, 0);
            else if (note == 58 && on) addDev (evSpin, 0);
            else if (note == 59) addDev (evTransform, on ? 1 : 0);
            else if (note >= 60 && note <= 66) addDev (on ? evPatternOn : evPatternOff, note - 60);
        }
        else if (m.isPitchWheel()) addDev (evBend, (m.getPitchWheelValue() - 8192) / 8192.0);
        else if (m.isController() && m.getControllerNumber() == 1) addDev (evMod, m.getControllerValue() / 127.0);
    }

    // Tap-Chop: armed pads drop slice markers at the needle position
    if ((int) pv (pid::chopMode) == 2 && pv (pid::tapArm) > 0.5f && (int) pv (pid::padSource) == 0)
        for (int i = 0; i < nPad; ++i)
            if (padEvents[(size_t) i].on)
            {
                const double at = deck.pos + padEvents[(size_t) i].offset * deck.lastSpeed * (srcSr / sr);
                tapPoints[(size_t) (sp.bank * 16 + padEvents[(size_t) i].pad)] = (int64_t) juce::jlimit (0.0, (double) std::max<int64_t> (0, len - 1), at);
            }

    // ---- deck, processed in segments between MIDI events (sample-accurate)
    float* wL = work.getWritePointer (0); float* wR = work.getWritePointer (1);
    float* dL = work.getWritePointer (2); float* dR = work.getWritePointer (3);
    float* g = work.getWritePointer (4); float* fader = work.getWritePointer (5);
    float* sL = work.getWritePointer (6); float* sR = work.getWritePointer (7);
    int cur = 0;
    auto runDeck = [&] (int upto)
    {
        if (upto <= cur) return;
        dp.bend = bend;
        dp.patternActive = pv (pid::autoScratch) > 0.5f || midiPatternHeld;
        dp.pattern = midiPatternHeld ? midiPatternType : (int) pv (pid::pattern);
        deck.setHand (handActive.load(), handRev.load());
        const tv::BeatInfo b { beat.ppqStart + cur * beat.beatsPerSample, beat.beatsPerSample };
        deck.process (rec, dp, b, wL + cur, wR + cur, dL + cur, dR + cur, g + cur, upto - cur);
        if (midiTransform) for (int k = cur; k < upto; ++k) g[k] = 0.0f;
        cur = upto;
    };
    for (int e = 0; e < nDev; ++e)
    {
        runDeck (dev[e].offset);
        switch (dev[e].type)
        {
            case evHotCue:      applyCommand (cHotCue, dev[e].value, srcSr, len); break;
            case evPlayPause:   applyCommand (cPlayPause, 0, srcSr, len); break;
            case evCue:         applyCommand (cCue, 0, srcSr, len); break;
            case evSpin:        applyCommand (cSpinback, 0, srcSr, len); break;
            case evTransform:   midiTransform = dev[e].value > 0.5; break;
            case evPatternOn:   midiPatternHeld = true; midiPatternType = (int) dev[e].value; break;
            case evPatternOff:  if ((int) dev[e].value == midiPatternType) midiPatternHeld = false; break;
            case evBend:        bend = (float) dev[e].value; break;
            case evMod:         modWheel = (float) dev[e].value; break;
            default: break;
        }
    }
    runDeck (n);

    // ---- mixer channel, faders, reverb send
    fillMixerParams (mp);
    mixer.process (wL, wR, g, fader, mp, n);
    const bool byp = pv (pid::bypass) > 0.5f;
    const float dw = byp ? 0.0f : pv (pid::dryWet);
    float rv = byp ? 0.0f : pv (pid::reverb);
    const bool post = pv (pid::fxPost) > 0.5f;
    for (int i = 0; i < n; ++i) { sL[i] = post ? wL[i] * fader[i] : wL[i]; sR[i] = post ? wR[i] * fader[i] : wR[i]; }
    if (rv > 0.001f) reverbFx.processStereo (sL, sR, n); else rv = 0.0f;

    float* oL = buffer.getWritePointer (0);
    float* oR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const int64_t capMax = (int64_t) capL.size();
    for (int i = 0; i < n; ++i)
    {
        const float f = fader[i];
        const float l = (dL[i] * (1.0f - dw) + wL[i] * dw) * f + sL[i] * rv * 0.6f;
        const float r = (dR[i] * (1.0f - dw) + wR[i] * dw) * f + sR[i] * rv * 0.6f;
        wL[i] = l; wR[i] = r;
        if (recordingOn.load (std::memory_order_relaxed))
        {
            int64_t cp = capPos.load (std::memory_order_relaxed);
            if (cp < capMax) { capL[(size_t) cp] = l; capR[(size_t) cp] = r; capPos.store (cp + 1, std::memory_order_relaxed); }
            else { recordingOn = false; recordingDone = true; }
        }
    }

    // ---- pads (sampler) on top
    const tv::AudioData* padSrc = (int) pv (pid::padSource) == 1 ? recd : rec;
    if (padSrc)
    {
        int64_t taps[64];
        for (int i = 0; i < 64; ++i) taps[i] = tapPoints[(size_t) i].load (std::memory_order_relaxed);
        const int divs[] = { 4, 8, 16, 32, 64 };
        tv::computeSlices (*padSrc, (tv::ChopMode) juce::jlimit (0, 2, (int) pv (pid::chopMode)), divs[juce::jlimit (0, 4, (int) pv (pid::gridDiv))], taps, slices);
    }
    else slices.count = 0;
    std::fill (dL, dL + n, 0.0f); std::fill (dR, dR + n, 0.0f);
    sampler.process (padSrc, slices, sp, padEvents.data(), nPad, beat, dL, dR, n);

    // ---- master + soft clipper
    const float mg = tv::dbToGain (pv (pid::master));
    const bool lim = pv (pid::limiter) > 0.5f;
    float pkL = 0, pkR = 0;
    for (int i = 0; i < n; ++i)
    {
        float l = (wL[i] + dL[i]) * mg, r = (wR[i] + dR[i]) * mg;
        if (lim)
        {
            auto sc = [] (float x) { const float a = std::abs (x); return a < 0.8f ? x : std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x); };
            l = sc (l); r = sc (r);
        }
        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        pkL = std::max (pkL, std::abs (l)); pkR = std::max (pkR, std::abs (r));
        if (oR) { oL[i] = l; oR[i] = r; } else oL[i] = 0.5f * (l + r);
    }

    // ---- readouts
    const double spr = getSecondsPerRev() * srcSr;
    uiPosSec = deck.pos / srcSr; uiLenSec = (double) len / srcSr; uiRev = deck.pos / spr;
    uiSpeed = deck.lastSpeed; uiPitchPct = dp.pitch * 100.0;
    uiBpm = pv (pid::sourceBpm) * (dp.rpmPlayed / dp.rpmCut) * (1.0 + dp.pitch);
    uiMotor = deck.motorOn; uiArmUp = deck.armUp; uiDust = deck.dustBunny; uiDirt = deck.dirt; uiSkips = deck.skips;
    meterIn = std::max (meterIn.load() * 0.85f, deck.meterIn);
    meterL = std::max (meterL.load() * 0.85f, pkL); meterR = std::max (meterR.load() * 0.85f, pkR);
    for (int k = 0; k < 16; ++k) padAct[(size_t) k] = sampler.activity[k];
    uiRecording = recordingOn.load();
    uiRecSec = (float) ((double) capPos.load() / sr);
    midi.clear();
}

// ---------------------------------------------------------------- loading & state
std::shared_ptr<const tv::AudioData> TunsicelodyProcessor::getRecord() const
{
    const juce::SpinLock::ScopedLockType l (recLock);
    return record;
}

std::shared_ptr<const tv::AudioData> TunsicelodyProcessor::getRecording() const
{
    const juce::SpinLock::ScopedLockType l (recLock);
    return recording;
}

void TunsicelodyProcessor::publishRecord (std::shared_ptr<tv::AudioData> rec, bool isRecording)
{
    {
        const juce::SpinLock::ScopedLockType l (recLock);
        std::swap (isRecording ? recording : record, rec);
        if (! isRecording) recordChanged = true;
    }
    // the previous record (now in rec) is released here, on the message thread
}

void TunsicelodyProcessor::loadFactoryRecord()
{
    auto a = std::make_shared<tv::AudioData> (tv::makeFactoryBreak (44100.0));
    publishRecord (a, false);
    filePath = {};
    status = "Factory Break - 90 BPM";
    for (auto& c : cues) c = -1.0;
    for (auto& t : tapPoints) t = -1;
    setParam (pid::sourceBpm, 90.0f);
}

bool TunsicelodyProcessor::loadAudioFile (const juce::File& f, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr) { error = "Can't read " + f.getFileName() + " (use WAV, MP3, FLAC, AIFF or OGG)"; return false; }
    const int64_t maxLen = (int64_t) (reader->sampleRate * 60.0 * 20.0);
    const int64_t n64 = std::min<int64_t> ((int64_t) reader->lengthInSamples, maxLen);
    if (n64 <= 0) { error = "The file is empty"; return false; }
    const int n = (int) n64;
    juce::AudioBuffer<float> buf ((int) std::max (1u, std::min (2u, reader->numChannels)), n);
    reader->read (&buf, 0, n, 0, true, true);
    auto a = std::make_shared<tv::AudioData>();
    a->sampleRate = reader->sampleRate;
    a->name = f.getFileNameWithoutExtension().toStdString();
    a->L.assign (buf.getReadPointer (0), buf.getReadPointer (0) + n);
    const float* r = buf.getReadPointer (buf.getNumChannels() > 1 ? 1 : 0);
    a->R.assign (r, r + n);
    if (pv (pid::trimSilence) > 0.5f) tv::analysis::trimSilence (*a);
    tv::analysis::analyse (*a);
    const double bpm = a->bpm;
    publishRecord (a, false);
    filePath = f.getFullPathName();
    for (auto& c : cues) c = -1.0;
    for (auto& t : tapPoints) t = -1;
    if (bpm > 0) setParam (pid::sourceBpm, (float) bpm);
    status = f.getFileName() + (bpm > 0 ? "  |  ~" + juce::String (bpm, 1) + " BPM" : juce::String());
    return true;
}

bool TunsicelodyProcessor::exportChops (const juce::File& folder, int& written)
{
    written = 0;
    auto src = (int) pv (pid::padSource) == 1 ? getRecording() : getRecord();
    if (! src || src->length() <= 0) return false;
    int64_t taps[64];
    for (int i = 0; i < 64; ++i) taps[i] = tapPoints[(size_t) i].load();
    const int divs[] = { 4, 8, 16, 32, 64 };
    tv::SliceMap map;
    tv::computeSlices (*src, (tv::ChopMode) juce::jlimit (0, 2, (int) pv (pid::chopMode)), divs[juce::jlimit (0, 4, (int) pv (pid::gridDiv))], taps, map);
    folder.createDirectory();
    juce::WavAudioFormat wav;
    const char* banks = "ABCD";
    for (int i = 0; i < map.count; ++i)
    {
        const int64_t s = map.start[i], e = map.end[i];
        if (e <= s) continue;
        auto file = folder.getChildFile (juce::String ("dmgrant-chop-") + banks[i / 16] + juce::String (i % 16 + 1).paddedLeft ('0', 2) + ".wav");
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
        if (os == nullptr) continue;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), src->sampleRate, 2, 24, {}, 0));
        if (w == nullptr) continue;
        os.release();
        const float* chans[2] = { src->L.data() + s, src->R.data() + s };
        w->writeFromFloatArrays (chans, 2, (int) (e - s));
        ++written;
    }
    return written > 0;
}

void TunsicelodyProcessor::timerCallback()
{
    if (recordingDone.load())
    {
        const int64_t n = std::min<int64_t> (capPos.load(), (int64_t) capL.size());
        if (n > 256)
        {
            auto a = std::make_shared<tv::AudioData>();
            a->sampleRate = sr; a->name = "Sampler Recording";
            a->L.assign (capL.begin(), capL.begin() + n); a->R.assign (capR.begin(), capR.begin() + n);
            tv::analysis::analyse (*a);
            publishRecord (a, true);
            status = "Recorded " + juce::String ((double) n / sr, 1) + " s into the sampler";
        }
        recordingDone = false;
    }
}

void TunsicelodyProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree extra ("Extra");
    extra.setProperty ("file", filePath, nullptr);
    extra.setProperty ("label", labelPath, nullptr);
    for (int i = 0; i < 5; ++i) extra.setProperty ("cue" + juce::String (i), cues[(size_t) i].load(), nullptr);
    juce::StringArray t;
    for (auto& tp : tapPoints) t.add (juce::String ((juce::int64) tp.load()));
    extra.setProperty ("taps", t.joinIntoString (" "), nullptr);
    state.appendChild (extra, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void TunsicelodyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.isValid()) return;
    auto extra = tree.getChildWithName ("Extra");
    if (extra.isValid()) tree.removeChild (extra, nullptr);
    apvts.replaceState (tree);
    const float savedBpm = pv (pid::sourceBpm);
    if (extra.isValid())
    {
        const juce::String path = extra.getProperty ("file").toString();
        if (path.isNotEmpty())
        {
            juce::String err;
            const juce::File f (path);
            if (! f.existsAsFile() || ! loadAudioFile (f, err))
                status = "Missing file: " + f.getFileName() + " - re-load it with UPLOAD AUDIO FILE";
        }
        labelPath = extra.getProperty ("label").toString();
        for (int i = 0; i < 5; ++i) cues[(size_t) i] = (double) extra.getProperty ("cue" + juce::String (i), -1.0);
        auto toks = juce::StringArray::fromTokens (extra.getProperty ("taps").toString(), " ", "");
        for (int i = 0; i < 64; ++i) tapPoints[(size_t) i] = i < toks.size() ? (int64_t) toks[i].getLargeIntValue() : -1;
        setParam (pid::sourceBpm, savedBpm);
    }
}

juce::AudioProcessorEditor* TunsicelodyProcessor::createEditor() { return new TunsicelodyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TunsicelodyProcessor(); }

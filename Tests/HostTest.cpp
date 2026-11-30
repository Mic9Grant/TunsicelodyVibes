// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — host test: drives the real processor like a DAW would.
// Usage: HostTest            run the checks
//        HostTest --snapshot out.png   render the editor at 2x
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

struct FakePlayHead : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

struct Rig
{
    TunsicelodyProcessor proc; FakePlayHead head; double sr = 48000.0; int block = 512;
    juce::AudioBuffer<float> buf { 2, 512 };
    Rig() { proc.setPlayHead (&head); proc.prepareToPlay (sr, block); }
    void set (int id, float v) { proc.setParam (id, v); }
    // renders `samples`, MIDI events given as (absolute sample, message)
    std::vector<float> render (int samples, std::vector<std::pair<int, juce::MidiMessage>> events = {})
    {
        std::vector<float> out; out.reserve ((size_t) samples * 2);
        int done = 0;
        while (done < samples)
        {
            const int n = std::min (block, samples - done);
            buf.setSize (2, n, false, false, true);
            juce::MidiBuffer mb;
            for (auto& e : events) if (e.first >= done && e.first < done + n) mb.addEvent (e.second, e.first - done);
            proc.processBlock (buf, mb);
            for (int i = 0; i < n; ++i) { out.push_back (buf.getSample (0, i)); out.push_back (buf.getSample (1, i)); }
            if (head.playing) head.ppq += n * head.bpm / 60.0 / sr;
            done += n;
        }
        return out;
    }
};

static double rms (const std::vector<float>& v, size_t from = 0)
{
    double s = 0; size_t n = 0;
    for (size_t i = from; i < v.size(); ++i) { s += v[i] * v[i]; ++n; }
    return n ? std::sqrt (s / (double) n) : 0.0;
}
static bool allFinite (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x)) return false; return true; }

static int runTests()
{
    std::printf ("Playback\n");
    {
        Rig r;
        r.proc.pushCommand (TunsicelodyProcessor::cPlay);
        auto out = r.render (96000);
        check (allFinite (out), "output is finite");
        check (rms (out, 48000) > 0.02, "factory record is audible after PLAY (rms " + juce::String (rms (out, 48000), 3) + ")");
        check (r.proc.uiMotor.load() && ! r.proc.uiArmUp.load(), "motor on, needle down");
        check (std::abs (r.proc.uiPosSec.load() - 0.8) < 0.01, "needle at 0.8 s after 2 s (1 s lead-in, 0.4 s linear spin-up costs 0.2 s) (" + juce::String (r.proc.uiPosSec.load(), 3) + " s)");
    }
    std::printf ("Pads: exact sample timing\n");
    {
        Rig r;
        r.set (pid::zeroSnap, 0); r.set (pid::microFade, 0); r.set (pid::reverb, 0); r.set (pid::hum, 0);
        r.render (1024);
        auto out = r.render (4096, { { 300, juce::MidiMessage::noteOn (1, 40, (juce::uint8) 120) } });   // pad 5 (note 40)
        int first = -1;
        for (int i = 0; i < 4096; ++i) if (std::abs (out[(size_t) i * 2]) > 1e-7f) { first = i; break; }
        check (first == 300, "MIDI pad note at sample 300 sounds at sample " + juce::String (first));
    }
    std::printf ("Note repeat at 120 BPM (1/16 = 0.125 s = 6000 samples)\n");
    {
        auto renderWith = [] (int repeat) {
            Rig r; r.head.playing = true; r.head.ppq = 0.0;
            r.set (pid::zeroSnap, 0); r.set (pid::microFade, 0); r.set (pid::reverb, 0); r.set (pid::noteRepeat, (float) repeat);
            r.set (pid::padMode, 0);
            r.set (pid::gridDiv, 0);   // 4 long slices so a single hit keeps sounding
            return r.render (12000, { { 0, juce::MidiMessage::noteOn (1, 36, (juce::uint8) 120) } });
        };
        auto a = renderWith (0), b = renderWith (3);
        int firstDiff = -1;
        for (size_t i = 0; i < a.size(); i += 2) if (std::abs (a[i] - b[i]) > 1e-6f) { firstDiff = (int) (i / 2); break; }
        check (firstDiff == 6000, "the first repeat retrigger lands on sample " + juce::String (firstDiff) + " (6000)");
    }
    std::printf ("Host sync\n");
    {
        Rig r; r.set (pid::syncMode, 1); r.set (pid::sourceBpm, 90.0f); r.head.bpm = 120;
        r.render (2048);
        check (std::abs (r.proc.uiPitchPct.load() - 33.333) < 0.05, "tempo sync 90 -> 120 BPM sets pitch +" + juce::String (r.proc.uiPitchPct.load(), 3) + "%");
        check (std::abs (r.proc.uiBpm.load() - 120.0) < 0.05, "displayed BPM follows FL (" + juce::String (r.proc.uiBpm.load(), 2) + ")");
        Rig t; t.set (pid::transportLock, 1); t.render (1024);
        check (! t.proc.uiMotor.load(), "DAW lock: deck waits while FL is stopped");
        t.head.playing = true; t.render (1024);
        check (t.proc.uiMotor.load(), "DAW lock: deck starts with FL's play");
        t.head.playing = false; t.render (1024);
        check (! t.proc.uiMotor.load(), "DAW lock: deck stops with FL's stop");
    }
    std::printf ("Scratch, cues, spinback\n");
    {
        Rig r; r.proc.pushCommand (TunsicelodyProcessor::cPlay); r.render (96000);
        const double rev0 = r.proc.uiRev.load();
        r.proc.handRev = rev0 + 0.25; r.proc.handActive = true; r.render (12000);
        check (std::abs (r.proc.uiRev.load() - (rev0 + 0.25)) < 0.01, "mouse scratch moves the record a quarter turn");
        r.proc.handActive = false; r.render (24000);
        check (r.proc.uiSpeed.load() > 0.9, "record picks back up after release");
        r.proc.pushCommand (TunsicelodyProcessor::cHotCue, 1); r.render (512);
        const double hc = r.proc.cues[1].load();
        check (hc > 0, "hot cue 1 set at " + juce::String (hc, 3) + " s");
        r.render (48000);
        r.proc.pushCommand (TunsicelodyProcessor::cHotCue, 1); r.render (512);
        check (std::abs (r.proc.uiPosSec.load() - hc) < 0.03, "hot cue 1 jumps back");
        r.proc.pushCommand (TunsicelodyProcessor::cSpinback); r.render (4800);
        check (r.proc.uiSpeed.load() < 0, "spinback throws the record backwards");
        auto out = r.render (96000);
        check (std::abs (r.proc.uiSpeed.load()) < 1e-6, "and it comes to rest");
        check (allFinite (out), "spinback output finite");
    }
    std::printf ("Determinism\n");
    {
        auto take = [] (int seed) { Rig r; r.set (pid::seed, (float) seed); r.set (pid::dust, 1.0f); r.set (pid::pops, 1.0f); r.proc.pushCommand (TunsicelodyProcessor::cPlay); return r.render (48000); };
        auto a = take (1990), b = take (1990), c = take (7);
        check (a == b, "same seed gives identical output");
        check (a != c, "different seed changes the crackle");
    }
    std::printf ("Lo-fi + mixer stress\n");
    {
        Rig r;
        r.set (pid::dac, 1); r.set (pid::cassette, 1); r.set (pid::sp404, 1); r.set (pid::wear, 1); r.set (pid::warp, 1);
        r.set (pid::filter, -0.7f); r.set (pid::filterRes, 1); r.set (pid::drive, 1); r.set (pid::bassDrive, 1); r.set (pid::room, 2);
        r.set (pid::rpm, 2); r.set (pid::pitch, 1); r.set (pid::pitchRange, 4); r.set (pid::autoScratch, 1);
        r.head.playing = true;
        r.proc.pushCommand (TunsicelodyProcessor::cPlay);
        auto out = r.render (96000, { { 1000, juce::MidiMessage::noteOn (1, 44, (juce::uint8) 100) } });
        float pk = 0; for (float v : out) pk = std::max (pk, std::abs (v));
        check (allFinite (out) && pk <= 1.0001f, "everything at max stays finite and under the clipper (peak " + juce::String (pk, 3) + ")");
        check (rms (out) > 0.005, "and still makes sound");
    }
    std::printf ("Record-to-sampler\n");
    {
        Rig r; r.proc.pushCommand (TunsicelodyProcessor::cPlay); r.render (48000);
        r.proc.pushCommand (TunsicelodyProcessor::cRecordToggle); r.render (48000);
        check (r.proc.uiRecording.load(), "recording");
        r.proc.pushCommand (TunsicelodyProcessor::cRecordToggle); r.render (512);
        // the processor's timer finishes the recording on the message thread
        r.proc.pollRecording();
        auto recd = r.proc.getRecording();
        check (recd != nullptr && std::abs (recd->seconds() - 1.0) < 0.05, "captured about 1 s into the sampler");
    }
    std::printf ("State save / restore\n");
    {
        Rig a;
        a.set (pid::cartridge, 2); a.set (pid::dust, 0.77f); a.set (pid::pitch, -0.4f); a.set (pid::padBank, 3); a.set (pid::sourceBpm, 93.5f);
        a.proc.cues[2] = 3.25; a.proc.tapPoints[5] = 12345;
        juce::MemoryBlock mb; a.proc.getStateInformation (mb);
        Rig b; b.proc.setStateInformation (mb.getData(), (int) mb.getSize());
        check ((int) b.proc.pv (pid::cartridge) == 2 && std::abs (b.proc.pv (pid::dust) - 0.77f) < 1e-4f && std::abs (b.proc.pv (pid::pitch) + 0.4f) < 1e-4f
               && (int) b.proc.pv (pid::padBank) == 3, "parameters restored");
        check (std::abs (b.proc.pv (pid::sourceBpm) - 93.5f) < 0.01f, "record BPM restored");
        check (std::abs (b.proc.cues[2].load() - 3.25) < 1e-9 && b.proc.tapPoints[5].load() == 12345, "cue points and tap-chop markers restored");
    }
    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL HOST TESTS PASSED" : "HOST TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}

static int snapshot (const juce::String& path, int tab)
{
    Rig r;
    r.set (pid::dust, 0.5f);
    r.proc.cues[0] = 2.0; r.proc.cues[1] = 6.0; r.proc.cues[3] = 12.0;
    r.proc.pushCommand (TunsicelodyProcessor::cPlay);
    r.render (48000 * 3);
    std::unique_ptr<juce::AudioProcessorEditor> ed (r.proc.createEditor());
    auto* e = dynamic_cast<TunsicelodyEditor*> (ed.get());
    e->setSize (TunsicelodyEditor::baseW, TunsicelodyEditor::baseH);
    e->getContent().showTab (tab);
    e->getContent().refreshNow();
    auto img = e->getContent().createComponentSnapshot (e->getContent().getLocalBounds(), true, 2.0f);
    juce::File f (path); f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    const bool ok = os.openedOk() && png.writeImageToStream (img, os);
    std::printf ("snapshot %s -> %s\n", ok ? "written" : "FAILED", path.toRawUTF8());
    return ok ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc >= 3 && juce::String (argv[1]) == "--snapshot") return snapshot (argv[2], argc >= 4 ? juce::String (argv[3]).getIntValue() : 0);
    return runTests();
}

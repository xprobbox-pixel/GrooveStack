#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <iostream>
#include <stdexcept>
using namespace juce;
static int checks = 0;
static void check(bool value, const char *message)
{
    ++checks;
    if (!value)
        throw std::runtime_error(message);
}
static void settle(GrooveStackProcessor &processor)
{
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    for (int i = 0; i < 2000 && processor.busy; ++i)
        MessageManager::getInstance()->runDispatchLoopUntil(10);
    check(!processor.busy, "worker completes");
}

struct FixtureFolder
{
    File root = File::getSpecialLocation(File::tempDirectory)
                    .getChildFile("GrooveStack-regression-" + Uuid().toString());
    FixtureFolder()
    {
        check(root.createDirectory().wasOk(), "create regression directory");
    }
    ~FixtureFolder()
    {
        root.deleteRecursively();
    }
};
static void writeLoop(const File &file, double frequency, double bpm = 127., int swingTicks = -1)
{
    check(file.getParentDirectory().createDirectory().wasOk(), "create nested fixture directory");
    WavAudioFormat wav;
    auto stream = file.createOutputStream();
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(), 22050, 1, 24, {}, 0));
    check(writer != nullptr, "create fixture writer");
    stream.release();
    AudioBuffer<float> audio(1, gs::frameCount(1, bpm, 22050));
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const double tick = std::fmod(i * bpm * 48 / (60 * 22050.), 48.);
        const bool on = swingTicks < 0 || tick < 4 || (tick >= 24 + swingTicks && tick < 28 + swingTicks);
        audio.setSample(0, i,
                        (on ? .3f : 0.f) * static_cast<float>(std::sin(2 * MathConstants<double>::pi *
                                                                       frequency * i / 22050.)));
    }
    check(writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples()),
          "write original audio fixture");
}
static void importChecks()
{
    FixtureFolder fixture;
    const auto pack = fixture.root.getChildFile("Nested Pack");
    writeLoop(pack.getChildFile("Kick_127_Loop.wav"), 55);
    writeLoop(pack.getChildFile("Bass/127BPM/A minor/001.wav"), 220);
    writeLoop(pack.getChildFile("Lead/127BPM/C minor/Takes/Deep/002.wav"), 261.6256);
    writeLoop(pack.getChildFile("Unknown/003.wav"), 330);
    writeLoop(pack.getChildFile(".hidden/Kick_127_Ignore.wav"), 440);
    pack.getChildFile("Corrupt.wav").replaceWithText("broken audio");
    pack.getChildFile("README.txt").replaceWithText("not a sample");
    std::atomic<bool> cancel{false};
    auto imported = gs::importPaths({pack.getFullPathName()}, cancel);
    check(imported.assets.size() == 4, "top-level folder imports root and every nested visible audio file");
    check(imported.unclassified == 1 && imported.skipped == 2,
          "unclassified retained and corrupt/non-audio diagnosed");
    bool bass = false, lead = false;
    for (const auto &a : imported.assets)
    {
        check(a->pack == "Nested Pack", "nested assets retain selected top-level pack name");
        if (a->metadata.role == 1)
            bass = a->metadata.bpm == 127 && a->metadata.root == 9 && a->metadata.mode == 0 &&
                   a->metadata.eligible;
        if (a->metadata.role == 7)
            lead = a->metadata.bpm == 127 && a->metadata.root == 0 && a->metadata.mode == 0 &&
                   a->metadata.eligible;
    }
    check(bass && lead, "generic nested filenames inherit role tempo and key from folders");
    const auto explicitTags = gs::classifyInContext("Bass_130_Dmin_Loop", "Bass 127BPM A minor", 240. / 130);
    check(explicitTags.bpm == 130 && explicitTags.root == 2 && explicitTags.mode == 0,
          "explicit filename tags beat folder tags");
    check(gs::classifyInContext("001", "Bass 127BPM C major", 240. / 127).mode == 1,
          "separated folder major tag");
    check(gs::classifyInContext("001", "Bass 127BPM C", 240. / 127).mode == -1,
          "folder root alone does not invent a mode");
    GrooveStackProcessor processor;
    processor.import({pack.getChildFile("Bass/127BPM/A minor/001.wav").getFullPathName()});
    settle(processor);
    check(processor.assets.size() == 1 && !processor.assets[0]->metadata.eligible,
          "unclassified existing sample starts without folder metadata");
    processor.import({pack.getFullPathName()});
    settle(processor);
    check(processor.assets.size() == 4 && processor.state.lanes[1].asset && processor.state.lanes[7].asset,
          "nested import makes first usable groove");
    check(processor.state.lanes[7].pitch == -3, "folder-tagged C minor lead transposes to selected A minor");
    const auto selected = processor.state.lanes[1].asset->id;
    const auto second = fixture.root.getChildFile("Second Pack");
    writeLoop(second.getChildFile("Hats_127_Loop.wav"), 880);
    processor.import({second.getFullPathName()});
    settle(processor);
    check(processor.assets.size() == 5 && processor.state.lanes[1].asset->id == selected,
          "additional root folder merges without changing current selections");
    MemoryBlock saved;
    processor.getStateInformation(saved);
    GrooveStackProcessor recalled;
    recalled.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    settle(recalled);
    check(recalled.state.lanes[1].asset && recalled.state.lanes[1].asset->id == selected &&
              recalled.state.lanes[1].asset->metadata.root == 9,
          "recall preserves inherited folder metadata");
    check(recalled.state.lanes[1].asset->pack == "Nested Pack" && recalled.state.lanes[7].pitch == -3,
          "recall preserves root grouping and transposition");
    check(recalled.assets.size() == 5, "recall restores only the imported pool without adding demo samples");
}
static void grooveChecks()
{
    check(gs::classify("Lead_A_127_Cmin").root == 0, "take letter cannot override a complete key");
    check(gs::classify(String::fromUTF8("Lead_127_B♭min")).root == 10, "unicode flat key");
    FixtureFolder fixture;
    auto pack = fixture.root.getChildFile("Fit");
    writeLoop(pack.getChildFile("Bass_127_Am.wav"), 220.);
    writeLoop(pack.getChildFile("Lead_127_Am_tension.wav"), 246.94); // B against A
    writeLoop(pack.getChildFile("Lead_127_Cm_fifth.wav"), 392.);     // G becomes E
    writeLoop(pack.getChildFile("Vocal_127_Am_bad.wav"), 233.08);    // Bb
    writeLoop(pack.getChildFile("Clap_90BPM_far.wav"), 300., 90.);
    writeLoop(pack.getChildFile("Clap_127_close.wav"), 301.);
    writeLoop(pack.getChildFile("Perc_127_single.wav"), 330.);
    writeLoop(pack.getChildFile("Kick_127_anchor.wav"), 110., 127., 0);
    writeLoop(pack.getChildFile("Hats_127_straight.wav"), 900., 127., 0);
    writeLoop(pack.getChildFile("Hats_127_swung.wav"), 910., 127., 7);
    GrooveStackProcessor p;
    p.import({pack.getFullPathName()});
    settle(p);
    for (int i = 0; i < 3; ++i)
    {
        const auto &lanes = p.state.lanes;
        check(lanes[7].asset && lanes[7].asset->path.contains("fifth") && lanes[7].pitch == -3,
              "aligned transposed fifth outranks a sustained second in the same tagged key");
        check(!lanes[8].asset, "strong sustained out-of-scale note blocked despite matching tag");
        check(lanes[2].asset && lanes[2].asset->path.contains("straight"),
              "choose hats with the kick's offbeat timing");
        check(lanes[3].asset && lanes[3].asset->metadata.bpm == 127, "avoid excessive stretching");
        check(lanes[4].asset && !lanes[5].asset, "one percussion loop does not double itself");
        p.generate(i == 0 ? -1 : 7);
        settle(p);
    }
    p.edit([](auto &s) { s.key = false; });
    settle(p);
    p.generate(8);
    settle(p);
    check(p.state.lanes[8].asset && p.state.lanes[8].asset->metadata.scaleConflict,
          "key off explicitly allows flagged sample");
    p.edit([](auto &s) { s.key = true; });
    settle(p);
    check(!p.state.lanes[8].asset, "relocking removes incompatible selection");
}

static void keyChecks()
{
    auto a = gs::classify("Bass_127_Am_Loop");
    check(gs::matchKey(a, 1, 0, 0, true).allowed && gs::pitchFor(a, 1, 0, 0, true) == 3,
          "A minor can transpose three semitones to C minor");
    check(gs::pitchFor(gs::classify("Lead_127_Bmin"), 7, 0, 0, true) == 1, "B to C uses shortest wrap");
    check(!gs::matchKey(a, 1, 0, 1, true).allowed, "minor source cannot pretend to be major");
    check(!gs::matchKey(gs::classify("Bass_127_Loop"), 1, 0, 0, true).allowed,
          "unknown tonal keys excluded when locked");
    check(!gs::matchKey(gs::classify("Lead_127_C_Loop"), 7, 0, 0, true).allowed,
          "unknown mode excluded when locked");
    check(gs::pitchFor(a, 8, 0, 0, true) == 3, "tagged vocal follows selected key");
    check(gs::pitchFor(a, 0, 0, 0, true) == 0 && gs::pitchFor(a, 2, 0, 0, true) == 0,
          "untuned drums remain unpitched");
    check(gs::matchKey(gs::classify("Bass_127_Loop"), 1, 0, 0, false).allowed,
          "key off admits unresolved tonal keys unshifted");
    check(gs::classify("Bass_127_8A_Loop").root == 9 && gs::classify("Bass_127_8A_Loop").mode == 0,
          "Camelot 8A means A minor");
    check(gs::classify("Lead_127_8B_Loop").root == 0 && gs::classify("Lead_127_8B_Loop").mode == 1,
          "Camelot 8B means C major");
    FixtureFolder fixture;
    const auto pack = fixture.root.getChildFile("Tonal Pack");
    writeLoop(pack.getChildFile("Bass_127_Am_Loop.wav"), 220);
    writeLoop(pack.getChildFile("Bass_127_Cmin_Loop.wav"), 261.6256);
    writeLoop(pack.getChildFile("Bass_127_Cmajor_Loop.wav"), 262);
    writeLoop(pack.getChildFile("Bass_127_Unknown_Loop.wav"), 200);
    GrooveStackProcessor p;
    p.import({pack.getFullPathName()});
    settle(p);
    check(p.state.lanes[1].asset && p.state.lanes[1].asset->metadata.root == 9 && p.state.lanes[1].pitch == 0,
          "default lock chooses exact A minor");
    const auto original = p.state.lanes[1].asset;
    p.edit(
        [](auto &s)
        {
            s.lanes[1].held = true;
            s.lanes[1].nudge = 2;
        });
    settle(p);
    p.edit([](auto &s) { s.root = 0; });
    settle(p);
    check(p.state.lanes[1].asset->id == original->id && p.state.lanes[1].pitch == 0 &&
              p.state.lanes[1].nudge == 2,
          "held lane preserves pitch and edit on key change");
    check(gs::render(p.state, 22050)->audio[1].getNumSamples() == 0,
          "held mismatch excluded from playback and stems");
    check(p.status.contains("held unchanged"), "held key mismatch is reported");
    p.edit([](auto &s) { s.lanes[1].held = false; });
    settle(p);
    check(p.state.lanes[1].asset->metadata.root == 0 && p.state.lanes[1].asset->metadata.mode == 0 &&
              p.state.lanes[1].pitch == 0,
          "release hold selects exact target key");
    for (int i = 0; i < 4; ++i)
    {
        p.generate(1);
        settle(p);
        check((p.state.lanes[1].asset->metadata.root + p.state.lanes[1].pitch + 12) % 12 == 0 &&
                  p.state.lanes[1].asset->metadata.mode == 0,
              "generation never falls back to incompatible or unknown key");
    }
    p.edit([](auto &s) { s.root = 11; });
    settle(p);
    check(p.state.lanes[1].asset->metadata.root == 0 && p.state.lanes[1].pitch == -1,
          "key change retunes nearest compatible loop");
    p.edit([](auto &s) { s.key = false; });
    settle(p);
    check(p.state.lanes[1].pitch == 0, "key off returns clip to original pitch");
    p.edit([](auto &s) { s.key = true; });
    settle(p);
    check(p.state.lanes[1].pitch == -1, "key lock on retunes existing clip");
    p.edit([](auto &s) { s.mode = 1; });
    settle(p);
    check(p.state.lanes[1].asset->metadata.mode == 1 && p.state.lanes[1].pitch == -1,
          "mode change replaces minor with major source");
    p.undo();
    settle(p);
    check(p.state.mode == 0 && p.state.lanes[1].asset->metadata.mode == 0 && p.state.lanes[1].pitch == -1,
          "undo restores exact key selection and pitch");
    p.assets = {original};
    p.edit([](auto &s) { s.mode = 1; });
    settle(p);
    check(!p.state.lanes[1].asset && p.status.contains("no compatible loops"),
          "no compatible mode clears unheld tonal lane with visible status");
    p.edit(
        [](auto &s)
        {
            s.root = 0;
            s.mode = 0;
        });
    settle(p);
    check(p.state.lanes[1].asset && p.state.lanes[1].pitch == 3,
          "same-mode sample transposes when no exact key exists");
    const auto rendered = gs::render(p.state, 22050);
    const auto &audio = rendered->audio[1];
    int crossings = 0;
    const int start = 6615, end = 28665;
    for (int i = start; i < end; ++i)
        if (audio.getSample(0, i) <= 0 && audio.getSample(0, i + 1) > 0)
            ++crossings;
    check(std::abs(crossings - 261.6256) < 2,
          "rendered audio actually shifts A to C without changing loop length");
    check(audio.getNumSamples() == gs::frameCount(1, 127, 22050), "pitch shift preserves musical duration");
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    MessageManager::getInstance()->runDispatchLoopUntil(100);
    check(p.state.root == 0 && p.state.mode == 0 && p.state.lanes[1].pitch == 3 && !p.busy,
          "opening the editor preserves the selected key and does not queue a default-key edit");
    MemoryBlock saved;
    p.getStateInformation(saved);
    GrooveStackProcessor recalled;
    recalled.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    settle(recalled);
    check(recalled.state.lanes[1].pitch == 3, "recall retains shifts greater than two semitones");
}
int main(int argc, char **argv)
{
    ScopedJuceInitialiser_GUI init;
    try
    {
        if (argc == 2 && String(argv[1]) == "--import-checks")
        {
            importChecks();
            std::cout << "PASS: " << checks << " recursive import checks\n";
            return 0;
        }
        if (argc == 2 && String(argv[1]) == "--key-checks")
        {
            keyChecks();
            grooveChecks();
            std::cout << "PASS: " << checks << " key matching checks\n";
            return 0;
        }
        if (argc == 3 && String(argv[1]) == "--snapshot")
        {
            GrooveStackProcessor processor;
            processor.prepareToPlay(44100, 512);
            settle(processor);
            processor.loadDemo();
            settle(processor);
            processor.edit([](auto &s) { s.lanes[0].held = s.lanes[1].held = true; });
            settle(processor);
            processor.audition = true;
            AudioBuffer<float> audio(2, 512);
            MidiBuffer midi;
            for (int i = 0; i < 385; ++i)
                processor.processBlock(audio, midi);
            std::unique_ptr<AudioProcessorEditor> editor(processor.createEditor());
            editor->setSize(String(argv[2]).contains("minimum") ? 1000 : 1536,
                            String(argv[2]).contains("minimum") ? 667 : 1024);
            MessageManager::getInstance()->runDispatchLoopUntil(100);
            auto image = editor->createComponentSnapshot(editor->getLocalBounds());
            File output(argv[2]);
            output.deleteFile();
            auto stream = output.createOutputStream();
            PNGImageFormat png;
            check(stream && png.writeImageToStream(image, *stream), "snapshot write");
            std::cout << "Snapshot: " << output.getFullPathName() << "\n";
            return 0;
        }
        auto m = gs::classify("Bass_126_Am_Loop", 240. / 126 * 4);
        check(m.role == 1 && m.bpm == 126 && m.root == 9 && m.mode == 0 && m.bars == 4 && m.eligible,
              "bass metadata");
        check(!gs::classify("Full_Drum_Mix_Kick_127").eligible, "mix precedence");
        check(!gs::classify("Kick_Oneshot_127").eligible, "oneshot exclusion");
        check(gs::classify("Open_Hat_130_loop").role == 2, "open hat alias");
        check(gs::classify("Conga_126_Loop").role == 4, "conga alias");
        check(gs::classify("Lead_127_C_Loop").mode == -1, "unknown mode retained");
        check(gs::classify("Bass_127_Cbmin_Loop").root == 11, "flat wrap");
        check(!gs::classify("Kick_catalog_10342_Loop_04").eligible, "catalog not tempo");
        check(!gs::classify("Kick_127_Loop", 1.234).eligible, "duration contradiction");
        auto b = gs::classify("Bass_126_Bmin_Loop");
        check(gs::pitchFor(b, 1, 0, 0, true) == 1, "C wrap pitch");
        check(gs::pitchFor(b, 1, 2, 0, true) == 3, "tonal pitch across three semitones");
        check(gs::pitchFor(b, 8, 0, 0, true) == 1, "tonal vocal pitch");
        check(gs::pitchFor(b, 1, 0, 1, true) == 0, "mode mismatch");
        check(gs::frameCount(8, 127, 48000) == 725669, "eight bar frame count");
        auto assets = gs::demoAssets();
        check(assets.size() == 18, "original demo fixtures");
        gs::State state;
        state.lanes[0].asset = assets[0];
        state.lanes[0].bars = 4;
        auto plan = gs::render(state, 22050);
        check(plan->audio[0].getNumSamples() == gs::frameCount(4, 127, 22050), "render length");
        check(plan->audio[0].getMagnitude(0, plan->audio[0].getNumSamples()) > .1f, "audible fixture");
        state.lanes[0].nudge = 2;
        auto nudged = gs::render(state, 22050);
        check(std::isfinite(nudged->audio[0].getSample(0, 100)), "nudge finite");
        state.bpm = 130;
        auto stretched = gs::render(state, 22050);
        check(stretched->audio[0].getNumSamples() == gs::frameCount(4, 130, 22050),
              "independent stretch length");
        check(stretched->audio[0].getMagnitude(0, stretched->audio[0].getNumSamples()) > .05f,
              "stretch audible");
        auto json = gs::serialise(state, assets);
        check(static_cast<int>(json["version"]) == 1 && json["lanes"].size() == 9, "versioned session");
        GrooveStackProcessor p;
        p.prepareToPlay(48000, 512);
        AudioBuffer<float> buffer(2, 512);
        MidiBuffer midi;
        p.processBlock(buffer, midi);
        check(buffer.getMagnitude(0, 512) == 0, "empty plugin silent");
        settle(p);
        p.loadDemo();
        settle(p);
        const auto kick = p.state.lanes[0].asset->id;
        p.edit(
            [](auto &s)
            {
                s.lanes[0].held = true;
                s.lanes[0].nudge = 3;
            });
        settle(p);
        p.generate();
        settle(p);
        check(p.state.lanes[0].asset->id == kick && p.state.lanes[0].nudge == 3,
              "held selection and edit survive generation");
        const auto bass = p.state.lanes[1].asset->id;
        p.generate(1);
        settle(p);
        check(p.state.lanes[1].asset->id != bass, "reroll avoids immediate repeat");
        p.undo();
        settle(p);
        check(p.state.lanes[1].asset->id == bass, "undo restores exact selection");
        p.redo();
        settle(p);
        check(p.state.lanes[1].asset->id != bass, "redo restores exact selection");
        MemoryBlock memory;
        p.getStateInformation(memory);
        GrooveStackProcessor recalled;
        recalled.setStateInformation(memory.getData(), static_cast<int>(memory.getSize()));
        settle(recalled);
        check(recalled.state.lanes[0].asset->id == kick && recalled.state.lanes[0].held &&
                  recalled.state.lanes[0].nudge == 3,
              "fresh processor recall");
        check(recalled.state.lanes[1].asset->id == p.state.lanes[1].asset->id, "recall does not reroll");
        const auto temp = File::getSpecialLocation(File::tempDirectory)
                              .getChildFile("GrooveStack-tests-" + Uuid().toString());
        check(temp.createDirectory().wasOk(), "fixture directory");
        p.exportDirectory = temp;
        p.exportStems();
        settle(p);
        check(p.exportFiles.size() == 9, "exports all nine populated lanes");
        AudioFormatManager manager;
        manager.registerBasicFormats();
        for (const auto &path : p.exportFiles)
        {
            std::unique_ptr<AudioFormatReader> reader(manager.createReaderFor(File(path)));
            check(reader && reader->lengthInSamples == gs::frameCount(4, 127, 48000) &&
                      reader->bitsPerSample == 24,
                  "aligned 24 bit WAV stem");
        }
        for (int lane = 1; lane < gs::laneCount; ++lane)
            p.parameters.getParameter("mute" + String(lane))->setValueNotifyingHost(1);
        std::unique_ptr<AudioFormatReader> stem(manager.createReaderFor(File(p.exportFiles[0])));
        AudioBuffer<float> reference(2, static_cast<int>(stem->lengthInSamples));
        stem->read(&reference, 0, reference.getNumSamples(), 0, true, true);
        p.audition = true;
        double error = 0;
        int compared = 0;
        for (int offset = 0; offset < reference.getNumSamples(); offset += 512)
        {
            AudioBuffer<float> capture(2, std::min(512, reference.getNumSamples() - offset));
            p.processBlock(capture, midi);
            for (int i = 0; i < capture.getNumSamples(); ++i)
                if (offset + i > 4096)
                {
                    error += std::abs(capture.getSample(0, i) - reference.getSample(0, offset + i));
                    ++compared;
                }
        }
        check(error / compared < .002, "captured playback agrees with offline stem after gain ramp");
        p.audition = false;
        const auto fixture = temp.getChildFile("Kick_127_Loop.wav");
        check(File(p.exportFiles[0]).copyFileTo(fixture), "import fixture copy");
        temp.getChildFile("Bass_127_Am_Corrupt.wav").replaceWithText("not audio");
        std::atomic<bool> cancelled{false};
        const auto imported = gs::importPaths(
            {fixture.getFullPathName(), temp.getChildFile("Bass_127_Am_Corrupt.wav").getFullPathName()},
            cancelled);
        check(imported.assets.size() == 1 && imported.skipped == 1 && imported.assets[0]->metadata.eligible,
              "mixed valid and corrupt import");
        cancelled = true;
        check(gs::importPaths({fixture.getFullPathName()}, cancelled).assets.empty(),
              "cancelled import commits no assets");
        check(temp.deleteRecursively(), "remove generated test audio");
        std::cout << "PASS: " << checks << " checks\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
}

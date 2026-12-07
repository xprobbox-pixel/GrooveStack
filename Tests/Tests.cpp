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
int main(int argc, char **argv)
{
    ScopedJuceInitialiser_GUI init;
    try
    {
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
        check(gs::pitchFor(b, 1, 2, 0, true) == 0, "tonal pitch cap");
        check(gs::pitchFor(b, 8, 0, 0, true) == 0, "no vocal pitch");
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

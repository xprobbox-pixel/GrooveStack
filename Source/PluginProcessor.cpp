#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <sstream>
using namespace juce;
AudioProcessorValueTreeState::ParameterLayout GrooveStackProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout p;
    for (int l = 0; l < gs::laneCount; ++l)
    {
        const auto id = String(l);
        const auto name = gs::roles[static_cast<size_t>(l)];
        p.add(std::make_unique<AudioParameterFloat>(ParameterID{"gain" + id, 1}, name + " gain",
                                                    NormalisableRange<float>(-60, 12), 0));
        p.add(std::make_unique<AudioParameterFloat>(ParameterID{"pan" + id, 1}, name + " pan",
                                                    NormalisableRange<float>(-1, 1), 0));
        p.add(std::make_unique<AudioParameterBool>(ParameterID{"mute" + id, 1}, name + " mute", false));
        p.add(std::make_unique<AudioParameterBool>(ParameterID{"solo" + id, 1}, name + " solo", false));
        p.add(std::make_unique<AudioParameterFloat>(ParameterID{"hp" + id, 1}, name + " high pass",
                                                    NormalisableRange<float>(20, 2000, .1f, .3f), 20));
        p.add(std::make_unique<AudioParameterFloat>(ParameterID{"lp" + id, 1}, name + " low pass",
                                                    NormalisableRange<float>(1000, 20000, .1f, .3f), 20000));
    }
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"mono", 1}, "Mono monitoring", false));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"master", 1}, "Master trim",
                                                NormalisableRange<float>(-60, 12), 0));
    return p;
}
GrooveStackProcessor::GrooveStackProcessor()
    : AudioProcessor(BusesProperties().withOutput("Stereo", AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", layout())
{
    for (int l = 0; l < gs::laneCount; ++l)
    {
        auto i = static_cast<size_t>(l);
        auto id = String(l);
        gains[i] = parameters.getRawParameterValue("gain" + id);
        pans[i] = parameters.getRawParameterValue("pan" + id);
        mutes[i] = parameters.getRawParameterValue("mute" + id);
        solos[i] = parameters.getRawParameterValue("solo" + id);
        hps[i] = parameters.getRawParameterValue("hp" + id);
        lps[i] = parameters.getRawParameterValue("lp" + id);
    }
    master = parameters.getRawParameterValue("master");
    mono = parameters.getRawParameterValue("mono");
    updateSavedState();
    startTimerHz(4);
}
GrooveStackProcessor::~GrooveStackProcessor()
{
    stopTimer();
    cancel = true;
    ++revision;
    workers.removeAllJobs(true, -1);
    cancelPendingUpdate();
}
void GrooveStackProcessor::prepareToPlay(double rate, int)
{
    engineRate = rate;
    for (auto &s : smoothGains)
    {
        s.reset(rate, .02);
        s.setCurrentAndTargetValue(0);
    }
    smoothMaster.reset(rate, .02);
    smoothMaster.setCurrentAndTargetValue(1);
    localBeat = 0;
    lastBeat = -1;
    for (auto &m : hpMemory)
        m = {};
    for (auto &m : lpMemory)
        m = {};
    for (auto &m : inputMemory)
        m = {};
    deliver([this] { rebuild(state, false); });
}
void GrooveStackProcessor::processBlock(AudioBuffer<float> &buffer, MidiBuffer &midi)
{
    ScopedNoDenormals guard;
    midi.clear();
    buffer.clear();
    const auto rate = engineRate.load();
    const int next = pending.exchange(-1);
    if (next >= 0)
    {
        if (previous >= 0)
            slots[static_cast<size_t>(previous)].usage = 0;
        previous = active;
        active = next;
        slots[static_cast<size_t>(active)].usage = 3;
        transition = 128;
    }
    auto *plan = active >= 0 ? slots[static_cast<size_t>(active)].plan.get() : nullptr;
    double bpm = hostBpm.load(), beat = localBeat;
    bool playing = audition.load();
    if (auto *playhead = getPlayHead())
        if (auto p = playhead->getPosition())
        {
            if (auto tempo = p->getBpm())
                bpm = jlimit(40., 240., *tempo);
            if (p->getIsPlaying())
            {
                playing = true;
                if (auto ppq = p->getPpqPosition())
                    beat = *ppq;
                else if (auto seconds = p->getTimeInSeconds())
                    beat = *seconds * bpm / 60.;
            }
        }
    hostBpm = bpm;
    bool anySolo = false;
    for (auto *s : solos)
        anySolo |= s->load() > .5f;
    std::array<float, gs::laneCount> panL{}, panR{}, hp{}, lp{};
    for (int l = 0; l < gs::laneCount; ++l)
    {
        auto i = static_cast<size_t>(l);
        const bool silent = mutes[i]->load() > .5f || (anySolo && solos[i]->load() < .5f);
        smoothGains[i].setTargetValue(silent ? 0 : Decibels::decibelsToGain(gains[i]->load()));
        const auto p = pans[i]->load();
        panL[i] = std::sqrt((1 - p) * .5f);
        panR[i] = std::sqrt((1 + p) * .5f);
        hp[i] = static_cast<float>(std::exp(-2 * MathConstants<double>::pi * hps[i]->load() / rate));
        lp[i] = static_cast<float>(1 - std::exp(-2 * MathConstants<double>::pi * lps[i]->load() / rate));
    }
    smoothMaster.setTargetValue(Decibels::decibelsToGain(master->load()));
    std::array<float, 2> peaks{};
    const bool seek = lastBeat >= 0 && std::abs(beat - lastBeat) > .05;
    int seekFade = seek ? 128 : 0;
    for (int n = 0; n < buffer.getNumSamples(); ++n)
    {
        float left = 0, right = 0;
        auto read = [&](gs::Plan *p, int l, int c) -> float
        {
            if (!p)
                return 0;
            const auto &a = p->audio[static_cast<size_t>(l)];
            const int count = a.getNumSamples();
            if (count < 1)
                return 0;
            double pos = std::fmod(beat / (p->bars[static_cast<size_t>(l)] * 4.), 1.);
            if (pos < 0)
                pos += 1;
            pos *= count;
            const int k = static_cast<int>(pos);
            const float f = static_cast<float>(pos - k);
            return a.getSample(c, k) * (1 - f) + a.getSample(c, (k + 1) % count) * f;
        };
        for (int l = 0; l < gs::laneCount; ++l)
        {
            auto i = static_cast<size_t>(l);
            const float gain = smoothGains[i].getNextValue();
            if (!playing)
                continue;
            float values[2]{};
            for (int c = 0; c < 2; ++c)
            {
                float v = read(plan, l, c);
                if (previous >= 0 && transition > 0)
                {
                    const float t = 1 - transition / 128.f;
                    v = t * v + (1 - t) * read(slots[static_cast<size_t>(previous)].plan.get(), l, c);
                }
                const auto ci = static_cast<size_t>(c);
                const float h = hp[i] * (hpMemory[i][ci] + v - inputMemory[i][ci]);
                inputMemory[i][ci] = v;
                hpMemory[i][ci] = h;
                lpMemory[i][ci] += lp[i] * (h - lpMemory[i][ci]);
                values[c] = lpMemory[i][ci] * gain;
            }
            left += values[0] * panL[i];
            right += values[1] * panR[i];
        }
        if (transition > 0)
            --transition;
        if (seekFade > 0)
        {
            const float t = 1 - seekFade / 128.f;
            left = lastL * (1 - t) + left * t;
            right = lastR * (1 - t) + right * t;
            --seekFade;
        }
        if (mono->load() > .5f)
        {
            const float mono = (left + right) * .5f;
            left = right = mono;
        }
        const auto trim = smoothMaster.getNextValue();
        left *= trim;
        right *= trim;
        buffer.setSample(0, n, left);
        buffer.setSample(1, n, right);
        peaks[0] = std::max(peaks[0], std::abs(left));
        peaks[1] = std::max(peaks[1], std::abs(right));
        lastL = left;
        lastR = right;
        if (playing)
            beat += bpm / (rate * 60.);
    }
    if (previous >= 0 && transition == 0)
    {
        slots[static_cast<size_t>(previous)].usage = 0;
        previous = -1;
    }
    lastBeat = playing ? beat : -1;
    localBeat = beat;
    phase = std::fmod(beat / (viewBars.load() * 4.), 1.);
    for (size_t c = 0; c < 2; ++c)
        meters[c] = std::max(peaks[c], meters[c].load() * .92f);
}
void GrooveStackProcessor::timerCallback()
{
    if (!busy && std::abs(hostBpm.load() - state.bpm) > .01)
    {
        auto next = state;
        next.bpm = hostBpm.load();
        rebuild(std::move(next), false);
    }
}
void GrooveStackProcessor::deliver(std::function<void()> fn)
{
    {
        const ScopedLock lock(completionLock);
        completions.push_back(std::move(fn));
    }
    triggerAsyncUpdate();
}
void GrooveStackProcessor::handleAsyncUpdate()
{
    std::vector<std::function<void()>> queue;
    {
        const ScopedLock lock(completionLock);
        queue.swap(completions);
    }
    for (auto &fn : queue)
        fn();
}
void GrooveStackProcessor::rebuild(gs::State next, bool history, String readyStatus)
{
    const int token = ++revision;
    busy = true;
    status = "Preparing groove...";
    exportFiles.clear();
    const double rate = engineRate.load();
    workers.addJob(
        [this, next = std::move(next), history, token, rate, readyStatus]() mutable
        {
            if (token != revision.load())
                return;
            auto plan = gs::render(next, rate);
            if (token != revision.load())
                return;
            int slot = -1;
            for (size_t i = 0; i < slots.size(); ++i)
            {
                int expected = 0;
                if (slots[i].usage.compare_exchange_strong(expected, 1))
                {
                    slot = static_cast<int>(i);
                    break;
                }
            }
            if (slot < 0)
            {
                deliver(
                    [this, token]
                    {
                        if (token == revision.load())
                        {
                            busy = false;
                            status = "Playback handoff busy: try again";
                        }
                    });
                return;
            }
            slots[static_cast<size_t>(slot)].plan = std::move(plan);
            deliver(
                [this, next = std::move(next), history, token, slot, readyStatus]() mutable
                {
                    if (token != revision.load())
                    {
                        slots[static_cast<size_t>(slot)].usage = 0;
                        return;
                    }
                    if (history)
                    {
                        past.push_back(state);
                        if (past.size() > 64)
                            past.erase(past.begin());
                        future.clear();
                    }
                    state = std::move(next);
                    hostBpm = state.bpm;
                    viewBars = state.bars;
                    slots[static_cast<size_t>(slot)].usage = 2;
                    const int old = pending.exchange(slot);
                    if (old >= 0)
                        slots[static_cast<size_t>(old)].usage = 0;
                    busy = false;
                    status = readyStatus;
                    updateSavedState();
                });
        });
}
namespace
{
struct Candidate
{
    std::shared_ptr<const gs::Asset> asset;
    int pitch = 0;
    double cost = 0;
};
int soundingNote(const gs::Lane &lane, int step, int bars)
{
    const auto &notes = lane.asset->notes;
    if (notes.empty())
        return -1;
    const int count = static_cast<int>(notes.size());
    const int period = std::min({bars, lane.bars, lane.asset->metadata.bars}) * 8;
    const int pos = (lane.cropBar * 8 + lane.nudge * 2 + step % period) % count;
    const int note = notes[static_cast<size_t>((pos + count) % count)];
    return note < 0 ? -1 : (note + lane.pitch + 12) % 12;
}

// Compare against the lanes that will actually remain in this groove.
double fitCost(const gs::State &state, int index, const gs::Lane &candidate, bool fullRoll)
{
    const auto &a = *candidate.asset;
    double cost = 8 * std::abs(std::log(a.metadata.bpm / state.bpm)) + .18 * std::abs(candidate.pitch);
    if (state.bars % std::min(candidate.bars, state.bars) != 0)
        cost += .9;
    double timing = 0, harmony = 0;
    int clocks = 0, pairs = 0;
    for (int i = 0; i < gs::laneCount; ++i)
    {
        const auto &lane = state.lanes[static_cast<size_t>(i)];
        if (!lane.asset || i == index || (fullRoll && i > index && !lane.held))
            continue;
        const auto &b = *lane.asset;
        const auto fit = gs::matchKey(b.metadata, i, state.root, state.mode, state.key);
        if (!fit.allowed || lane.pitch != fit.semitones)
            continue;
        if (a.hasSwing && b.hasSwing)
        {
            timing += std::abs(a.swing - b.swing);
            ++clocks;
        }
        if (!state.key || a.notes.empty() || b.notes.empty())
            continue;
        int compared = 0;
        double tension = 0;
        for (int step = 0; step < state.bars * 8; ++step)
        {
            const int x = soundingNote(candidate, step, state.bars);
            const int y = soundingNote(lane, step, state.bars);
            if (x < 0 || y < 0)
                continue;
            const int distance = std::abs(x - y);
            const int interval = std::min(distance, 12 - distance);
            if (interval == 1 || interval == 6)
                tension += 1;
            else if (interval == 2)
                tension += .55;
            ++compared;
        }
        if (compared >= 2)
        {
            harmony += tension / compared;
            ++pairs;
        }
    }
    return cost + (clocks ? .35 * timing / clocks : .22 * a.gridError) + (pairs ? 2.5 * harmony / pairs : 0.);
}

// One eligibility rule is shared by generation and key-driven replacement.
bool chooseLane(gs::State &next, const std::vector<std::shared_ptr<const gs::Asset>> &assets, int index,
                bool keepCompatible, StringArray &unavailable, bool fullRoll = false)
{
    auto &lane = next.lanes[static_cast<size_t>(index)];
    if (lane.held)
        return false;
    std::vector<Candidate> candidates;
    for (const auto &asset : assets)
    {
        if (!asset->metadata.eligible || asset->metadata.role != (index == 5 ? 4 : index))
            continue;
        const auto fit = gs::matchKey(asset->metadata, index, next.root, next.mode, next.key);
        if (fit.allowed)
            candidates.push_back({asset, fit.semitones});
    }
    if (candidates.empty())
    {
        if (next.key && (index == 1 || index == 7 || index == 8 || index == 4 || index == 5))
            unavailable.add(gs::roles[static_cast<size_t>(index)]);
        if (lane.asset && !gs::matchKey(lane.asset->metadata, index, next.root, next.mode, next.key).allowed)
        {
            lane.asset.reset();
            lane.pitch = lane.cropBar = lane.nudge = 0;
            return true;
        }
        return false;
    }
    if (index == 4 || index == 5)
    {
        const auto &other = next.lanes[index == 4 ? 5 : 4].asset;
        if (other && (!fullRoll || index == 5 || next.lanes[5].held))
            std::erase_if(candidates, [&](const auto &c) { return c.asset->id == other->id; });
    }
    if (candidates.empty())
    {
        const bool wasActive = lane.asset != nullptr;
        lane = {};
        return wasActive;
    }
    double best = std::numeric_limits<double>::max();
    for (auto &c : candidates)
    {
        gs::Lane proposed;
        if (lane.asset && lane.asset->id == c.asset->id)
            proposed = lane;
        else
            proposed.bars = jlimit(1, 8, c.asset->metadata.bars);
        proposed.asset = c.asset;
        proposed.pitch = c.pitch;
        c.cost = fitCost(next, index, proposed, fullRoll);
        best = std::min(best, c.cost);
    }
    // Keep variety within a close group. Never force a poor match just to avoid a repeat.
    const double limit = best + (keepCompatible ? .01 : .65);
    std::erase_if(candidates, [limit](const auto &c) { return c.cost > limit; });
    if (keepCompatible && lane.asset)
        for (const auto &c : candidates)
            if (c.asset->id == lane.asset->id)
            {
                const bool changed = lane.pitch != c.pitch || lane.asset != c.asset;
                lane.asset = c.asset;
                lane.pitch = c.pitch;
                return changed;
            }
    if (lane.asset && candidates.size() > 1)
        std::erase_if(candidates, [&](const auto &c) { return c.asset->id == lane.asset->id; });
    int closest = 12;
    for (const auto &c : candidates)
        closest = std::min(closest, std::abs(c.pitch));
    std::erase_if(candidates, [closest](const auto &c) { return std::abs(c.pitch) != closest; });
    std::vector<double> weights;
    for (const auto &c : candidates)
        weights.push_back(std::exp(-4 * (c.cost - best)));
    std::discrete_distribution<size_t> distribution(weights.begin(), weights.end());
    const auto &selected = candidates[distribution(next.rng)];
    const bool replaced = !lane.asset || lane.asset->id != selected.asset->id;
    const bool changed = replaced || lane.pitch != selected.pitch || lane.asset != selected.asset;
    lane.asset = selected.asset;
    lane.pitch = selected.pitch;
    if (replaced)
    {
        lane.cropBar = lane.nudge = 0;
        lane.bars = std::min(8, std::max(1, lane.asset->metadata.bars));
    }
    return changed;
}
String keyStatus(const gs::State &state, const StringArray &unavailable)
{
    if (!state.key)
        return "Key Lock OFF / original sample pitch";
    String message = "Key Lock ON / exact matches or transposed loops";
    if (!unavailable.isEmpty())
        message += " / no compatible loops: " + unavailable.joinIntoString(", ");
    StringArray held;
    for (int l = 0; l < gs::laneCount; ++l)
    {
        const auto &lane = state.lanes[static_cast<size_t>(l)];
        if (!lane.held || !lane.asset)
            continue;
        const auto fit = gs::matchKey(lane.asset->metadata, l, state.root, state.mode, true);
        if (!fit.allowed || fit.semitones != lane.pitch)
            held.add(gs::roles[static_cast<size_t>(l)]);
    }
    if (!held.isEmpty())
        message += " / held unchanged, silenced by KEY: " + held.joinIntoString(", ");
    return message;
}
} // namespace
void GrooveStackProcessor::edit(std::function<void(gs::State &)> fn, bool history)
{
    if (busy)
        return;
    auto next = state;
    fn(next);
    const bool changedKey = next.key != state.key || next.root != state.root || next.mode != state.mode;
    StringArray unavailable;
    if (!next.key)
        for (auto &lane : next.lanes)
            lane.pitch = 0;
    else if (changedKey)
        for (int l : {1, 4, 5, 7, 8})
            chooseLane(next, assets, l, true, unavailable);
    else
        for (int l = 0; l < gs::laneCount; ++l)
            if (state.lanes[static_cast<size_t>(l)].held && !next.lanes[static_cast<size_t>(l)].held)
                chooseLane(next, assets, l, true, unavailable);
    const auto message =
        changedKey || !unavailable.isEmpty() ? keyStatus(next, unavailable) : "Ready / 4/4 source grid";
    rebuild(std::move(next), history, message);
}
void GrooveStackProcessor::generate(int only)
{
    if (busy)
        return;
    auto next = state;
    bool changed = false;
    StringArray unavailable;
    for (int l = 0; l < gs::laneCount; ++l)
        if (only < 0 || only == l)
            changed = chooseLane(next, assets, l, false, unavailable, only < 0) || changed;
    const auto message = keyStatus(next, unavailable);
    if (changed)
        rebuild(std::move(next), true, message);
    else
        status = unavailable.isEmpty() ? "No closer match / current groove retained" : message;
}
void GrooveStackProcessor::undo()
{
    if (busy || past.empty())
        return;
    future.push_back(state);
    auto next = past.back();
    past.pop_back();
    rebuild(std::move(next), false);
}
void GrooveStackProcessor::redo()
{
    if (busy || future.empty())
        return;
    past.push_back(state);
    auto next = future.back();
    future.pop_back();
    rebuild(std::move(next), false);
}
void GrooveStackProcessor::loadDemo()
{
    if (busy)
        return;
    busy = true;
    workers.addJob(
        [this]
        {
            auto demo = gs::demoAssets();
            deliver(
                [this, demo = std::move(demo)]() mutable
                {
                    assets = std::move(demo);
                    busy = false;
                    generate();
                });
        });
}
void GrooveStackProcessor::import(const StringArray &paths)
{
    if (busy)
        return;
    busy = true;
    cancel = false;
    const int token = ++revision;
    status = "Scanning pack...";
    workers.addJob(
        [this, paths, token]
        {
            auto result = gs::importPaths(paths, cancel);
            deliver(
                [this, token, result = std::move(result)]() mutable
                {
                    if (token != revision.load())
                        return;
                    busy = false;
                    if (cancel)
                    {
                        status = "Import cancelled";
                        return;
                    }
                    const bool first = std::none_of(state.lanes.begin(), state.lanes.end(),
                                                    [](const auto &lane) { return lane.asset != nullptr; });
                    for (auto &a : result.assets)
                    {
                        const auto existing = std::find_if(assets.begin(), assets.end(),
                                                           [&](const auto &b) { return a->id == b->id; });
                        if (existing == assets.end())
                            assets.push_back(a);
                        else if ((a->metadata.eligible && !(*existing)->metadata.eligible) ||
                                 (a->metadata.root >= 0 && (*existing)->metadata.root < 0) ||
                                 (a->metadata.mode >= 0 && (*existing)->metadata.mode < 0) ||
                                 (a->metadata.eligible && a->metadataContext.isNotEmpty() &&
                                  (*existing)->metadataContext.isEmpty()))
                            *existing = a;
                    }
                    status = String(result.assets.size()) + " files / " + String(result.unclassified) +
                             " need metadata / " + String(result.skipped) + " skipped";
                    if (!result.diagnostics.isEmpty())
                        status += " / " + result.diagnostics[0];
                    updateSavedState();
                    if (first && std::any_of(assets.begin(), assets.end(),
                                             [](const auto &a) { return a->metadata.eligible; }))
                        generate();
                });
        });
}
void GrooveStackProcessor::updateSavedState()
{
    auto root = gs::serialise(state, assets);
    auto *o = root.getDynamicObject();
    o->setProperty("parameters", parameters.copyState().toXmlString());
    o->setProperty("exportDirectory", exportDirectory.getFullPathName());
    const auto json = JSON::toString(root);
    const ScopedLock lock(savedLock);
    savedState.replaceAll(json.toRawUTF8(), json.getNumBytesAsUTF8());
}
void GrooveStackProcessor::getStateInformation(MemoryBlock &dest)
{
    MemoryBlock copy;
    {
        const ScopedLock lock(savedLock);
        copy = savedState;
    }
    auto json = JSON::parse(
        String::fromUTF8(static_cast<const char *>(copy.getData()), static_cast<int>(copy.getSize())));
    if (auto *o = json.getDynamicObject())
        o->setProperty("parameters", parameters.copyState().toXmlString());
    const auto encoded = JSON::toString(json);
    dest.replaceAll(encoded.toRawUTF8(), encoded.getNumBytesAsUTF8());
}
void GrooveStackProcessor::setStateInformation(const void *data, int size)
{
    const auto json = JSON::parse(String::fromUTF8(static_cast<const char *>(data), size));
    deliver([this, json] { restore(json); });
}
void GrooveStackProcessor::restore(var json)
{
    if (static_cast<int>(json["version"]) != 1)
    {
        status = "Unsupported session version";
        return;
    }
    const int token = ++revision;
    cancel = true;
    busy = true;
    StringArray paths;
    if (auto *a = json["paths"].getArray())
        for (auto &p : *a)
            paths.add(p.toString());
    workers.addJob(
        [this, json, paths, token]
        {
            std::atomic<bool> stop{false};
            gs::ImportResult imported;
            if (auto *records = json["sources"].getArray())
            {
                std::vector<gs::ImportSource> sources;
                for (const auto &record : *records)
                    sources.push_back(
                        {record["path"].toString(), record["pack"].toString(), record["context"].toString()});
                imported = gs::importSources(sources, stop);
            }
            else
                imported = gs::importPaths(paths, stop);
            bool includeDemo = static_cast<bool>(json["demo"]);
            if (auto *lanes = json["lanes"].getArray())
                for (const auto &lane : *lanes)
                    includeDemo = includeDemo || lane["asset"].toString().startsWith("demo-");
            auto all = includeDemo ? gs::demoAssets() : std::vector<std::shared_ptr<const gs::Asset>>{};
            all.insert(all.end(), imported.assets.begin(), imported.assets.end());
            deliver(
                [this, json, token, all = std::move(all)]() mutable
                {
                    if (token != revision.load())
                        return;
                    assets = std::move(all);
                    if (File::isAbsolutePath(json["exportDirectory"].toString()))
                        exportDirectory = File(json["exportDirectory"].toString());
                    gs::State next;
                    next.bpm = jlimit(40., 240., static_cast<double>(json["bpm"]));
                    next.bars = jlimit(1, 8, static_cast<int>(json["bars"]));
                    next.root = jlimit(0, 11, static_cast<int>(json["root"]));
                    next.mode = jlimit(0, 1, static_cast<int>(json["mode"]));
                    next.key = json["key"];
                    next.transient = jlimit(0, 3, static_cast<int>(json["transient"]));
                    std::istringstream rng(json["rng"].toString().toStdString());
                    rng >> next.rng;
                    if (auto *lanes = json["lanes"].getArray())
                        for (int i = 0; i < std::min(gs::laneCount, lanes->size()); ++i)
                        {
                            const auto &v = lanes->getReference(i);
                            auto &l = next.lanes[static_cast<size_t>(i)];
                            for (auto &a : assets)
                                if (a->id == v["asset"].toString())
                                    l.asset = a;
                            l.held = v["held"];
                            l.bars = jlimit(1, 8, static_cast<int>(v["bars"]));
                            l.cropBar = jlimit(0, 1024, static_cast<int>(v["crop"]));
                            l.nudge = jlimit(-128, 128, static_cast<int>(v["nudge"]));
                            l.pitch = jlimit(-6, 6, static_cast<int>(v["pitch"]));
                        }
                    for (int i = 0; i < gs::laneCount; ++i)
                    {
                        auto &lane = next.lanes[static_cast<size_t>(i)];
                        if (!lane.asset || lane.held)
                            continue;
                        const auto fit =
                            gs::matchKey(lane.asset->metadata, i, next.root, next.mode, next.key);
                        if (!fit.allowed)
                            lane = {};
                        else
                            lane.pitch = fit.semitones;
                    }
                    if (auto xml = XmlDocument::parse(json["parameters"].toString()))
                        parameters.replaceState(ValueTree::fromXml(*xml));
                    past.clear();
                    future.clear();
                    rebuild(std::move(next), false);
                });
        });
}
void GrooveStackProcessor::saveSession(const File &file)
{
    updateSavedState();
    MemoryBlock copy;
    {
        const ScopedLock lock(savedLock);
        copy = savedState;
    }
    TemporaryFile tmp(file);
    if (tmp.getFile().replaceWithData(copy.getData(), copy.getSize()) &&
        tmp.overwriteTargetFileWithTemporary())
        status = "Session saved";
    else
        status = "Session write failed";
}
void GrooveStackProcessor::openSession(const File &f)
{
    restore(JSON::parse(f));
}
void GrooveStackProcessor::exportStems(int only)
{
    if (busy)
        return;
    busy = true;
    exportFiles.clear();
    status = "Rendering aligned 24-bit stems...";
    auto snapshot = state;
    snapshot.bpm = hostBpm.load();
    const auto rate = engineRate.load();
    std::array<float, gs::laneCount> levels{}, pan{}, high{}, low{};
    for (size_t i = 0; i < levels.size(); ++i)
    {
        levels[i] = gains[i]->load();
        pan[i] = pans[i]->load();
        high[i] = hps[i]->load();
        low[i] = lps[i]->load();
    }
    const auto destination = exportDirectory;
    workers.addJob(
        [this, snapshot, rate, only, levels, pan, high, low, destination]
        {
            auto plan = gs::render(snapshot, rate);
            StringArray files;
            auto folder = destination.getChildFile(Time::getCurrentTime().formatted("%Y%m%d-%H%M%S") + "-" +
                                                   Uuid().toString().substring(0, 6));
            auto error = folder.createDirectory().getErrorMessage();
            for (int l = 0; l < gs::laneCount && error.isEmpty(); ++l)
            {
                if (only >= 0 && only != l)
                    continue;
                auto &source = plan->audio[static_cast<size_t>(l)];
                if (source.getNumSamples() == 0)
                    continue;
                const int count =
                    only >= 0 ? source.getNumSamples() : gs::frameCount(snapshot.bars, snapshot.bpm, rate);
                AudioBuffer<float> output(2, count);
                const auto idx = static_cast<size_t>(l);
                float h[2]{}, previousSample[2]{}, lowState[2]{};
                const float hc = static_cast<float>(
                                std::exp(-2 * MathConstants<double>::pi * high[idx] / rate)),
                            lc = static_cast<float>(
                                1 - std::exp(-2 * MathConstants<double>::pi * low[idx] / rate));
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < count; ++i)
                    {
                        const float x = source.getSample(c, i % source.getNumSamples());
                        h[c] = hc * (h[c] + x - previousSample[c]);
                        previousSample[c] = x;
                        lowState[c] += lc * (h[c] - lowState[c]);
                        output.setSample(c, i,
                                         lowState[c] * Decibels::decibelsToGain(levels[idx]) *
                                             std::sqrt((1 + (c ? pan[idx] : -pan[idx])) * .5f));
                    }
                auto file = folder.getChildFile(gs::roles[idx].replaceCharacter(' ', '_') + "_" +
                                                String(snapshot.bpm, 2) + "BPM.wav");
                TemporaryFile tmp(file);
                WavAudioFormat wav;
                std::unique_ptr<FileOutputStream> stream(tmp.getFile().createOutputStream());
                std::unique_ptr<AudioFormatWriter> writer(
                    stream ? wav.createWriterFor(stream.get(), rate, 2, 24, {}, 0) : nullptr);
                if (writer)
                {
                    stream.release();
                    if (!writer->writeFromAudioSampleBuffer(output, 0, count))
                        error = "Audio write failed";
                    writer.reset();
                    if (error.isEmpty() && !tmp.overwriteTargetFileWithTemporary())
                        error = "Cannot commit export";
                }
                else
                    error = "Cannot create WAV";
                if (error.isEmpty())
                    files.add(file.getFullPathName());
            }
            deliver(
                [this, files, error]
                {
                    busy = false;
                    exportFiles = files;
                    status = error.isNotEmpty() ? error
                             : files.isEmpty()  ? "No audio to export"
                                                : "Stems ready / drag again to your DAW";
                });
        });
}
AudioProcessorEditor *GrooveStackProcessor::createEditor()
{
    return new GrooveStackEditor(*this);
}
AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new GrooveStackProcessor();
}

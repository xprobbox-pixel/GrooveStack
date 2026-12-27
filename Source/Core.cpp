#include "Core.h"
#include <juce_dsp/juce_dsp.h>
#include <regex>
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <sstream>
namespace gs
{
static bool match(const std::string &s, const char *r)
{
    return std::regex_search(s, std::regex(r, std::regex::icase));
}
Metadata classify(const juce::String &filename, double duration)
{
    Metadata m;
    const auto s = filename.replace(juce::String::fromUTF8("♯"), "#")
                       .replace(juce::String::fromUTF8("♭"), "b")
                       .toLowerCase()
                       .toStdString();
    if (match(
            s,
            R"((^|[^a-z])(one.?shot|oneshot|hit|fill|pad|texture|fx|full.?drum|drum.?mix|full.?mix|multitrack)([^a-z]|$))"))
    {
        m.reason = "Excluded mix, one-shot or non-loop material";
        return m;
    }
    const std::array<const char *, 8> tokens{"kick|bd",
                                             "bass|bs",
                                             "hats?|hihat|hi.?hat|oh|ch|open.?hat|closed.?hat",
                                             "clap|cp",
                                             "perc|percussion|conga|bongo|shaker",
                                             "tops?|top.?loop",
                                             "lead|synth|melody",
                                             "vocal|vox|vocal.?hook"};
    const std::array<int, 8> indices{0, 1, 2, 3, 4, 6, 7, 8};
    for (size_t i = 0; i < tokens.size(); ++i)
        if (match(s, ("(^|[^a-z])(" + std::string(tokens[i]) + ")([^a-z]|$)").c_str()))
        {
            m.role = indices[i];
            break;
        }
    std::smatch hit;
    if (std::regex_search(s, hit, std::regex(R"((^|[^0-9])([0-9]{2,3})[ _-]*bpm([^a-z0-9]|$))")))
        m.bpm = std::stod(hit[2]);
    else if (m.role >= 0 &&
             std::regex_search(s, hit,
                               std::regex(R"((^|[_ -])(1[01][0-9]|12[0-9]|13[0-9]|14[0-9])([_ .-]|$))")))
        m.bpm = std::stod(hit[2]);
    if (m.bpm < 60 || m.bpm > 200)
        m.bpm = 0;
    // A complete key wins over a take letter such as the A in Lead_A_127_Cmin.
    static const std::regex fullKey(R"((^|[_ -])([a-g])([#b]?)([ _-]*(minor|min|major|maj|m))([_ .-]|$))");
    static const std::regex rootOnly(R"((^|[_ -])([a-g])([#b]?)([_ .-]|$))");
    if (std::regex_search(s, hit, fullKey) || std::regex_search(s, hit, rootOnly))
    {
        const std::array<int, 7> notes{9, 11, 0, 2, 4, 5, 7};
        m.root = notes[static_cast<size_t>(hit[2].str()[0] - 'a')];
        if (hit[3] == "#")
            ++m.root;
        if (hit[3] == "b")
            --m.root;
        m.root = (m.root + 12) % 12;
        const auto mode = hit[5].str();
        if (!mode.empty())
            m.mode = (mode == "major" || mode == "maj") ? 1 : 0;
    }
    if (m.mode < 0 && std::regex_search(s, hit, std::regex(R"((^|[_ -])(minor|min|major|maj)([_ .-]|$))")))
        m.mode = (hit[2] == "major" || hit[2] == "maj") ? 1 : 0;
    if (m.root < 0 && std::regex_search(s, hit, std::regex(R"((^|[_ -])(1[0-2]|[1-9])([ab])([_ .-]|$))")))
    {
        const std::array<int, 12> minor{8, 3, 10, 5, 0, 7, 2, 9, 4, 11, 6, 1};
        const std::array<int, 12> major{11, 6, 1, 8, 3, 10, 5, 0, 7, 2, 9, 4};
        m.mode = hit[3] == "a" ? 0 : 1;
        m.root = (m.mode == 0 ? minor : major)[static_cast<size_t>(std::stoi(hit[2]) - 1)];
    }
    if (m.bpm > 0 && duration > 0)
    {
        const double b = duration * m.bpm / 240.;
        m.bars = juce::roundToInt(b);
        if (m.bars < 1 || std::abs(b - m.bars) > .08)
        {
            m.reason = "Tempo/duration conflict: set source BPM and bars";
            return m;
        }
    }
    m.eligible = m.role >= 0 && m.bpm > 0;
    m.reason = m.role < 0   ? "Unclassified: assign a lane role"
               : m.bpm == 0 ? "Missing tempo: automatic selection disabled"
                            : "Filename role and tempo tags";
    return m;
}
Metadata classifyInContext(const juce::String &name, const juce::String &folderTags, double duration)
{
    auto file = classify(name);
    const auto folder = classify(folderTags);
    if (file.reason.startsWith("Excluded"))
        return file;
    if (folder.reason.startsWith("Excluded"))
        return folder;
    if (file.role < 0 && folder.role >= 0)
        file = classify(name + " " + roles[static_cast<size_t>(folder.role)]);
    bool inherited = false;
    if (file.bpm == 0 && folder.bpm > 0)
    {
        file.bpm = folder.bpm;
        inherited = true;
    }
    if (file.root < 0 && folder.root >= 0)
    {
        file.root = folder.root;
        if (file.mode < 0)
            file.mode = folder.mode;
        inherited = true;
    }
    else if (file.mode < 0 && folder.mode >= 0 && (folder.root < 0 || folder.root == file.root))
    {
        file.mode = folder.mode;
        inherited = true;
    }
    if (file.role < 0 && folder.role >= 0)
    {
        file.role = folder.role;
        inherited = true;
    }
    if (file.bpm > 0 && duration > 0)
    {
        const double bars = duration * file.bpm / 240.;
        file.bars = juce::roundToInt(bars);
        if (file.bars < 1 || std::abs(bars - file.bars) > .08)
        {
            file.eligible = false;
            file.reason = "Tempo/duration conflict: set source BPM and bars";
            return file;
        }
    }
    file.eligible = file.role >= 0 && file.bpm > 0;
    file.reason = file.role < 0                   ? "Unclassified: assign a lane role"
                  : file.bpm == 0                 ? "Missing tempo: automatic selection disabled"
                  : inherited || folder.role >= 0 ? "Filename and folder tags"
                                                  : "Filename role and tempo tags";
    return file;
}
KeyMatch matchKey(const Metadata &m, int role, int root, int mode, bool enabled)
{
    if (!enabled)
        return {};
    // Full tonal loops need both a root and a mode. Semitone transposition preserves mode.
    if (role == 1 || role == 7 || role == 8)
    {
        if (m.scaleConflict || m.root < 0 || m.mode < 0 || m.mode != mode)
            return {false, 0};
        return {true, (root - m.root + 18) % 12 - 6};
    }
    // Only explicitly tuned percussion is constrained. Untuned drums remain unchanged.
    if ((role == 4 || role == 5) && m.root >= 0)
    {
        int distance = (root - m.root + 18) % 12 - 6;
        const int fifth = (root + 7 - m.root + 18) % 12 - 6;
        if (std::abs(fifth) < std::abs(distance))
            distance = fifth;
        return {std::abs(distance) <= 2, std::abs(distance) <= 2 ? distance : 0};
    }
    return {};
}
int pitchFor(const Metadata &m, int role, int root, int mode, bool enabled)
{
    return matchKey(m, role, root, mode, enabled).semitones;
}
int frameCount(int bars, double bpm, double rate)
{
    return static_cast<int>(std::llround(bars * 240. * rate / juce::jlimit(40., 240., bpm)));
}
static float sample(const Asset &a, int c, double p)
{
    const auto n = a.audio.getNumSamples();
    const auto base = static_cast<int64_t>(std::floor(p));
    const int i = static_cast<int>((base % n + n) % n), j = (i + 1) % n;
    const float f = static_cast<float>(p - std::floor(p));
    const auto *data = a.audio.getReadPointer(std::min(c, a.audio.getNumChannels() - 1));
    return data[i] + f * (data[j] - data[i]);
}
std::unique_ptr<Plan> render(const State &s, double rate)
{
    auto plan = std::make_unique<Plan>();
    plan->bpm = s.bpm;
    plan->rate = rate;
    for (int l = 0; l < laneCount; ++l)
    {
        const auto &lane = s.lanes[static_cast<size_t>(l)];
        if (!lane.asset)
            continue;
        const auto &a = *lane.asset;
        const auto fit = matchKey(a.metadata, l, s.root, s.mode, s.key);
        if (!fit.allowed || lane.pitch != fit.semitones)
            continue;
        const int bars = std::min({lane.bars, s.bars, std::max(1, a.metadata.bars)});
        plan->bars[static_cast<size_t>(l)] = bars;
        const int frames = frameCount(bars, s.bpm, rate);
        auto &out = plan->audio[static_cast<size_t>(l)];
        out.setSize(2, frames);
        out.clear();
        const int inFrames = frameCount(bars, a.metadata.bpm, rate);
        // Repeated periods provide spectral warm-up and cyclic boundaries. Keep the middle period.
        juce::AudioBuffer<float> input(2, inFrames * 3), output(2, frames * 3 + 8192);
        const double offset = (lane.cropBar * 4. + lane.nudge) * 60. / a.metadata.bpm * a.rate;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < input.getNumSamples(); ++i)
                input.setSample(c, i, sample(a, c, offset + (i % inFrames) * a.rate / rate));
        if (std::abs(s.bpm - a.metadata.bpm) < .001 && lane.pitch == 0)
        {
            for (int c = 0; c < 2; ++c)
                out.copyFrom(c, 0, input, c, 0, frames);
        }
        else
        {
            signalsmith::stretch::SignalsmithStretch<float> stretch;
            stretch.presetDefault(2, rate);
            stretch.setTransposeSemitones(lane.pitch);
            const int latency =
                stretch.outputLatency() +
                juce::roundToInt(stretch.inputLatency() * static_cast<double>(frames) / inFrames);
            stretch.process(input.getArrayOfReadPointers(), input.getNumSamples(),
                            output.getArrayOfWritePointers(), frames * 3);
            for (int c = 0; c < 2; ++c)
                out.copyFrom(c, 0, output, c, frames + latency, frames);
        }
        // Five millisecond loop-edge fades. No temporal shortening of kick or tonal lanes.
        const int fade = std::min(frames / 2, static_cast<int>(rate * .005));
        for (int c = 0; c < 2; ++c)
        {
            out.applyGainRamp(c, 0, fade, 0, 1);
            out.applyGainRamp(c, frames - fade, fade, 1, 0);
        }
        if (s.transient > 0 && (l == 2 || l == 3 || l == 4 || l == 5 || l == 6))
        {
            const double decay = std::array<double, 4>{0, .045, .09, .16}[static_cast<size_t>(s.transient)];
            float envelope = 0;
            int since = 0;
            const float coef = static_cast<float>(std::exp(-1. / (rate * .003)));
            for (int i = 0; i < frames; ++i)
            {
                const float v = std::max(std::abs(out.getSample(0, i)), std::abs(out.getSample(1, i)));
                if (v > envelope * 2.0f && v > .04f && since > rate * .025)
                    since = 0;
                envelope = coef * envelope + (1 - coef) * v;
                const float gain = static_cast<float>(std::exp(-std::max(0., since / rate - .008) / decay));
                ++since;
                for (int c = 0; c < 2; ++c)
                    out.setSample(c, i, out.getSample(c, i) * gain);
            }
        }
    }
    return plan;
}
// Import worker only. Cache dominant notes per eighth and attack timing within a beat.
static void analyse(Asset &a)
{
    auto &m = a.metadata;
    if (!m.eligible || m.bars < 1)
        return;
    const int length = a.audio.getNumSamples();
    int channel = 0;
    if (a.audio.getNumChannels() == 2 &&
        a.audio.getMagnitude(1, 0, length) > a.audio.getMagnitude(0, 0, length))
        channel = 1;
    const float *samples = a.audio.getReadPointer(channel);
    const double beat = a.rate * 60 / m.bpm;
    constexpr int ticks = 48;
    float previous = 0, largest = 0;
    std::array<float, ticks> attacks{};
    for (int tick = 0; tick < m.bars * 4 * ticks; ++tick)
    {
        const int start = juce::roundToInt(tick * beat / ticks);
        const int end = std::min(length, juce::roundToInt((tick + 1) * beat / ticks));
        if (start >= end)
            break;
        const float level = a.audio.getRMSLevel(channel, start, end - start);
        largest = std::max(largest, level);
        attacks[tick % ticks] += std::max(0.f, level - previous * 1.35f);
        previous = level;
    }
    if (largest < 1.e-6f)
    {
        m.eligible = false;
        m.reason = "Silent loop";
        return;
    }
    float mass = 0, offbeat = 0;
    for (int i = 0; i < ticks; ++i)
    {
        const int offset = (i + 6) % 12 - 6;
        mass += attacks[i];
        a.gridError += attacks[i] * std::abs(offset);
        if (i >= 18 && i <= 32)
        {
            a.swing += attacks[i] * (i - 24);
            offbeat += attacks[i];
        }
    }
    if (mass > 0)
        a.gridError /= mass;
    if (offbeat > 0)
        a.swing /= offbeat;
    a.hasSwing = offbeat > mass * .12f;

    if (m.role != 1 && m.role != 7 && m.role != 8)
        return;
    constexpr int size = 2048;
    juce::dsp::FFT fft(11);
    juce::dsp::WindowingFunction<float> window(size, juce::dsp::WindowingFunction<float>::hann);
    const int stride = std::max(1, juce::roundToInt(a.rate / 8000.));
    const double hz = a.rate / (stride * size);
    std::array<float, 2 * size> data{};
    int known = 0, outside = 0;
    for (int step = 0; step < m.bars * 8; ++step)
    {
        const int start = juce::roundToInt((step + .5) * beat / 2) - size * stride / 2;
        data.fill(0);
        for (int i = 0; i < size; ++i)
        {
            const int pos = start + i * stride;
            if (pos >= 0 && pos + stride <= length)
                for (int j = 0; j < stride; ++j)
                    data[i] += samples[pos + j] / stride;
        }
        window.multiplyWithWindowingTable(data.data(), size);
        fft.performFrequencyOnlyForwardTransform(data.data(), true);
        int peak = 1;
        double energy = 0;
        for (int i = 1; i < size / 2; ++i)
        {
            energy += data[i] * data[i];
            if (data[i] > data[peak])
                peak = i;
        }
        int note = -1;
        const float y = data[peak];
        if (peak * hz >= 35 && peak * hz <= 1500 && y > largest * 12 && y * y > .32 * energy)
        {
            const double delta = .5 * (data[peak + 1] - data[peak - 1]) /
                                 std::max(1.e-9f, 2 * y - data[peak - 1] - data[peak + 1]);
            const double midi = 69 + 12 * std::log2((peak + delta) * hz / 440.);
            if (std::abs(midi - std::round(midi)) < .38)
            {
                note = juce::roundToInt(midi) % 12;
                ++known;
                // Include the raised seventh in minor.
                const char *scale = m.mode == 1 ? "101011010101" : "101101011011";
                if (scale[(note - m.root + 12) % 12] == '0')
                    ++outside;
            }
        }
        a.notes.push_back(note);
    }
    m.scaleConflict =
        m.root >= 0 && m.mode >= 0 && known >= 4 && known * 2 >= m.bars * 8 && outside * 4 >= known * 3;
}

static void makePeaks(Asset &a)
{
    for (size_t x = 0; x < a.peaks.size(); ++x)
    {
        float peak = 0;
        const int start = static_cast<int>(x * a.audio.getNumSamples() / a.peaks.size()),
                  end = static_cast<int>((x + 1) * a.audio.getNumSamples() / a.peaks.size());
        for (int i = start; i < end; ++i)
            for (int c = 0; c < a.audio.getNumChannels(); ++c)
                peak = std::max(peak, std::abs(a.audio.getSample(c, i)));
        a.peaks[x] = peak;
    }
}
std::vector<std::shared_ptr<const Asset>> demoAssets()
{
    std::vector<std::shared_ptr<const Asset>> result;
    for (int variant = 0; variant < 2; ++variant)
        for (int l = 0; l < laneCount; ++l)
        {
            auto a = std::make_shared<Asset>();
            a->id = "demo-" + juce::String(l) + "-" + juce::String(variant);
            a->pack = variant ? "Garage Grooves" : "Disco Tools";
            a->metadata = {l == 5 ? 4 : l,
                           (l == 1 || l == 7 || l == 8) ? 9 : -1,
                           (l == 1 || l == 7 || l == 8) ? 0 : -1,
                           4,
                           127,
                           true,
                           "Original synthesised demo loop"};
            a->rate = 22050;
            const int n = frameCount(4, 127, a->rate);
            a->audio.setSize(1, n);
            juce::Random random(l + 19 * variant + 1);
            for (int i = 0; i < n; ++i)
            {
                const double beat = i / a->rate * 127 / 60.,
                             t = std::fmod(beat, (l == 2 || l == 6) ? .5 : 1.) * 60 / 127;
                float v = 0;
                if (l == 0)
                    v = static_cast<float>(std::sin(juce::MathConstants<double>::twoPi *
                                                    (48 * t + 6 * (1 - std::exp(-t * 35)))) *
                                           std::exp(-t * 22)) *
                        .7f;
                else if (l == 1)
                    v = static_cast<float>(
                            (std::sin(2 * juce::MathConstants<double>::pi * 55 * (variant ? 1.5 : 1) * i /
                                      a->rate) +
                             .25 * std::sin(2 * juce::MathConstants<double>::pi * 110 * i / a->rate)) *
                            std::exp(-t * 9)) *
                        .28f;
                else if (l == 7)
                    v = static_cast<float>(std::sin(2 * juce::MathConstants<double>::pi * 440 * i / a->rate) *
                                           std::exp(-t * 35)) *
                        .12f;
                else if (l == 8)
                    v = static_cast<float>(std::sin(2 * juce::MathConstants<double>::pi * 220 * i / a->rate) *
                                           std::sin(2 * juce::MathConstants<double>::pi * 3 * i / a->rate) *
                                           std::exp(-t * 12)) *
                        .12f;
                else
                {
                    v = (random.nextFloat() * 2 - 1) * static_cast<float>(std::exp(-t * (l == 3 ? 35 : 90))) *
                        .23f;
                    if (l == 3 && static_cast<int>(beat) % 2 == 0)
                        v = 0;
                }
                a->audio.setSample(0, i, v);
            }
            makePeaks(*a);
            result.push_back(a);
        }
    return result;
}
ImportResult importPaths(const juce::StringArray &paths, std::atomic<bool> &cancel)
{
    ImportResult result;
    std::vector<ImportSource> files;
    bool limited = false;
    auto appendDirectory = [&](const juce::File &directory, const juce::String &pack)
    {
        for (const auto &entry : juce::RangedDirectoryIterator(
                 directory, true, "*", juce::File::findFiles | juce::File::ignoreHiddenFiles,
                 juce::File::FollowSymlinks::no))
        {
            if (cancel)
                break;
            if (files.size() >= 10000)
            {
                limited = true;
                break;
            }
            const auto file = entry.getFile();
            const auto parts = juce::StringArray::fromTokens(
                file.getRelativePathFrom(directory).replaceCharacter('\\', '/'), "/", "");
            if (std::any_of(parts.begin(), parts.end(),
                            [](const auto &part) { return part.startsWithChar('.') || part == "__MACOSX"; }))
                continue;
            juce::String context;
            auto parent = file.getParentDirectory();
            while (parent != directory && parent.isAChildOf(directory))
            {
                context += parent.getFileName() + " ";
                parent = parent.getParentDirectory();
            }
            context += pack;
            files.push_back({file.getFullPathName(), pack, context});
        }
    };
    const auto store = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                           .getChildFile("GrooveStack/Assets");
    for (const auto &path : paths)
    {
        if (cancel)
            return result;
        juce::File f(path);
        if (f.hasFileExtension("zip"))
        {
            juce::ZipFile zip(f);
            int64_t expanded = 0;
            bool safe = zip.getNumEntries() > 0 && zip.getNumEntries() <= 10000;
            for (int i = 0; i < zip.getNumEntries() && safe; ++i)
            {
                const auto *e = zip.getEntry(i);
                if (e->uncompressedSize < 0 || e->uncompressedSize > 1024LL * 1024 * 1024 - expanded)
                {
                    safe = false;
                    break;
                }
                expanded += e->uncompressedSize;
                auto name = e->filename.replaceCharacter('\\', '/');
                safe = !e->isSymbolicLink && !name.startsWithChar('/') && !name.contains(":") &&
                       !juce::StringArray::fromTokens(name, "/", "").contains("..") &&
                       e->uncompressedSize >= 0 && expanded < 1024LL * 1024 * 1024;
            }
            if (!safe)
            {
                result.diagnostics.add(f.getFileName() + ": unsafe/oversized archive rejected");
                ++result.skipped;
                continue;
            }
            auto destination = store.getChildFile(juce::Uuid().toString());
            auto status = destination.createDirectory();
            if (status.wasOk())
                status = zip.uncompressTo(destination, false);
            if (status.failed())
            {
                result.diagnostics.add(status.getErrorMessage());
                destination.deleteRecursively();
                continue;
            }
            appendDirectory(destination, f.getFileNameWithoutExtension());
        }
        else if (f.isDirectory())
            appendDirectory(f, f.getFileName());
        else
            files.push_back({f.getFullPathName(), f.getParentDirectory().getFileName(), {}});
    }
    auto decoded = importSources(files, cancel);
    decoded.skipped += result.skipped;
    decoded.diagnostics.addArray(result.diagnostics);
    if (limited)
        decoded.diagnostics.add("Import stopped at 10,000 files; import additional folders separately");
    return decoded;
}
ImportResult importSources(const std::vector<ImportSource> &sources, std::atomic<bool> &cancel)
{
    ImportResult result;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    int64_t decodedBytes = 0;
    for (const auto &source : sources)
    {
        const juce::File file(source.path);
        if (cancel)
            break;
        if (file.isHidden() || file.getFileName().startsWithChar('.') ||
            file.getFullPathName().contains("__MACOSX"))
            continue;
        if (!file.hasFileExtension("wav;aif;aiff;flac;ogg;mp3"))
        {
            ++result.skipped;
            continue;
        }
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (!reader || reader->lengthInSamples <= 0 || reader->lengthInSamples > reader->sampleRate * 120 ||
            reader->numChannels < 1 || reader->numChannels > 2 || reader->sampleRate < 8000 ||
            reader->sampleRate > 192000 || !std::isfinite(reader->sampleRate))
        {
            ++result.skipped;
            result.diagnostics.add(file.getFileName() + ": corrupt, unsupported, >120s or >2 channels");
            continue;
        }
        const auto bytes =
            reader->lengthInSamples * reader->numChannels * static_cast<int64_t>(sizeof(float));
        if (decodedBytes + bytes > 512LL * 1024 * 1024)
        {
            ++result.skipped;
            result.diagnostics.add(file.getFileName() + ": 512 MiB decoded import limit reached");
            continue;
        }
        decodedBytes += bytes;
        auto a = std::make_shared<Asset>();
        a->path = file.getFullPathName();
        a->pack = source.pack;
        a->metadataContext = source.metadataContext;
        a->rate = reader->sampleRate;
        a->metadata = classifyInContext(file.getFileNameWithoutExtension(), source.metadataContext,
                                        reader->lengthInSamples / a->rate);
        a->audio.setSize(static_cast<int>(reader->numChannels), static_cast<int>(reader->lengthInSamples));
        if (!reader->read(&a->audio, 0, a->audio.getNumSamples(), 0, true, true))
        {
            ++result.skipped;
            continue;
        }
        juce::SHA256 hash(file);
        a->id = hash.toHexString();
        analyse(*a);
        makePeaks(*a);
        if (!a->metadata.eligible)
            ++result.unclassified;
        result.assets.push_back(a);
    }
    return result;
}
juce::var serialise(const State &s, const std::vector<std::shared_ptr<const Asset>> &assets)
{
    auto *o = new juce::DynamicObject();
    o->setProperty("version", 1);
    o->setProperty("bpm", s.bpm);
    o->setProperty("bars", s.bars);
    o->setProperty("root", s.root);
    o->setProperty("mode", s.mode);
    o->setProperty("key", s.key);
    o->setProperty("transient", s.transient);
    o->setProperty("demo", std::any_of(assets.begin(), assets.end(),
                                       [](const auto &a) { return a->id.startsWith("demo-"); }));
    std::ostringstream rng;
    rng << s.rng;
    o->setProperty("rng", juce::String(rng.str()));
    juce::Array<juce::var> paths;
    for (auto &a : assets)
        if (a->path.isNotEmpty())
            paths.add(a->path);
    o->setProperty("paths", paths);
    juce::Array<juce::var> sources;
    for (const auto &a : assets)
        if (a->path.isNotEmpty())
        {
            auto *source = new juce::DynamicObject();
            source->setProperty("path", a->path);
            source->setProperty("pack", a->pack);
            source->setProperty("context", a->metadataContext);
            sources.add(juce::var(source));
        }
    o->setProperty("sources", sources);
    juce::Array<juce::var> lanes;
    for (auto &l : s.lanes)
    {
        auto *v = new juce::DynamicObject();
        v->setProperty("asset", l.asset ? l.asset->id : "");
        v->setProperty("held", l.held);
        v->setProperty("crop", l.cropBar);
        v->setProperty("bars", l.bars);
        v->setProperty("nudge", l.nudge);
        v->setProperty("pitch", l.pitch);
        lanes.add(juce::var(v));
    }
    o->setProperty("lanes", lanes);
    return juce::var(o);
}
} // namespace gs

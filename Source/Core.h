#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_cryptography/juce_cryptography.h>

#include <array>
#include <random>
namespace gs
{
constexpr int laneCount = 9;
inline const std::array<juce::String, laneCount> roles{"KICK",   "BASS", "HATS", "CLAP", "PERC 1",
                                                       "PERC 2", "TOPS", "LEAD", "VOCAL"};
inline constexpr std::array<juce::uint32, laneCount> colours{0xffff4b78, 0xffab78ff, 0xff00d9ff,
                                                             0xffffc337, 0xffff8c42, 0xffe9dca6,
                                                             0xff40e6bb, 0xffc3ed37, 0xfff347a9};
struct Metadata
{
    int role = -1, root = -1, mode = -1, bars = 0;
    double bpm = 0;
    bool eligible = false;
    juce::String reason;
    bool scaleConflict = false;
};
Metadata classify(const juce::String &name, double duration = 0);
Metadata classifyInContext(const juce::String &name, const juce::String &folderTags, double duration);
struct KeyMatch
{
    bool allowed = true;
    int semitones = 0;
};
KeyMatch matchKey(const Metadata &, int role, int root, int mode, bool enabled);
int pitchFor(const Metadata &, int role, int root, int mode, bool enabled);
int frameCount(int bars, double bpm, double rate);
struct Asset
{
    juce::String id, pack, path, metadataContext;
    Metadata metadata;
    double rate = 44100;
    juce::AudioBuffer<float> audio;
    std::array<float, 640> peaks{};
    std::vector<int> notes;
    float gridError = 0, swing = 0;
    bool hasSwing = false;
};
struct Lane
{
    std::shared_ptr<const Asset> asset;
    bool held = false;
    int cropBar = 0, bars = 4, nudge = 0, pitch = 0;
};
struct State
{
    std::array<Lane, laneCount> lanes;
    int bars = 4, root = 9, mode = 0, transient = 0;
    bool key = true;
    double bpm = 127;
    std::mt19937 rng{std::random_device{}()};
};
struct Plan
{
    std::array<juce::AudioBuffer<float>, laneCount> audio;
    std::array<int, laneCount> bars{};
    double bpm = 127, rate = 44100;
};
std::unique_ptr<Plan> render(const State &, double rate);
std::vector<std::shared_ptr<const Asset>> demoAssets();
struct ImportResult
{
    std::vector<std::shared_ptr<const Asset>> assets;
    juce::StringArray diagnostics;
    int skipped = 0, unclassified = 0;
};
struct ImportSource
{
    juce::String path, pack, metadataContext;
};
ImportResult importPaths(const juce::StringArray &, std::atomic<bool> &cancel);
ImportResult importSources(const std::vector<ImportSource> &, std::atomic<bool> &cancel);
juce::var serialise(const State &, const std::vector<std::shared_ptr<const Asset>> &);
} // namespace gs

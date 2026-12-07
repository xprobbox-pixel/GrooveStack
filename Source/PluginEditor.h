#pragma once
#include "PluginProcessor.h"
struct SteelLook final : juce::LookAndFeel_V4
{
    void drawComboBox(juce::Graphics &, int, int, bool, int, int, int, int, juce::ComboBox &) override;
    juce::Font getComboBoxFont(juce::ComboBox &box) override;
    void drawButtonBackground(juce::Graphics &, juce::Button &, const juce::Colour &, bool, bool) override;
    void drawButtonText(juce::Graphics &, juce::TextButton &, bool, bool) override;
    void drawRotarySlider(juce::Graphics &, int, int, int, int, float, float, float, juce::Slider &) override;
};
class GrooveStackEditor final : public juce::AudioProcessorEditor,
                                public juce::FileDragAndDropTarget,
                                private juce::Timer
{
  public:
    explicit GrooveStackEditor(GrooveStackProcessor &);
    ~GrooveStackEditor() override;
    void paint(juce::Graphics &) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray &) override
    {
        return true;
    }
    void filesDropped(const juce::StringArray &f, int, int) override
    {
        processor.import(f);
    }
    bool keyPressed(const juce::KeyPress &) override;

  private:
    GrooveStackProcessor &processor;
    SteelLook look;
    juce::TooltipWindow tooltips{this, 600};
    struct Control
    {
        std::unique_ptr<juce::TextButton> button;
        juce::Rectangle<int> box;
    };
    std::vector<Control> buttons;
    std::array<std::unique_ptr<juce::Slider>, gs::laneCount> gain;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> gainAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
    juce::Slider trim;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> trimAttachment;
    int preparedLane = -999;
    juce::String preparedParameters;
    juce::ComboBox root, mode;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<juce::TextButton *, gs::laneCount> holds{};
    juce::TextButton *key = nullptr, *play = nullptr;
    struct Wave : juce::Component
    {
        GrooveStackEditor &editor;
        int lane;
        Wave(GrooveStackEditor &e, int l) : editor(e), lane(l) {}
        void mouseDown(const juce::MouseEvent &) override;
        void mouseDrag(const juce::MouseEvent &) override;
    };
    std::array<std::unique_ptr<Wave>, gs::laneCount> waves;
    juce::TextButton &add(const juce::String &, juce::Rectangle<int>, std::function<void()>,
                          juce::Colour accent = juce::Colour(0xff05d8f6));
    juce::Rectangle<int> scaled(juce::Rectangle<int>) const;
    void timerCallback() override;
    void pickPack();
    void sessionMenu();
    void laneMenu(int);
    void fxMenu(int);
    void startDrag(int);
    void packMenu(int);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GrooveStackEditor)
};

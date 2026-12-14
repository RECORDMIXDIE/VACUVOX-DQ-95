#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/DQ95LookAndFeel.h"
#include "UI/DQ95Components.h"

class VacuvoxDQ95AudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit VacuvoxDQ95AudioProcessorEditor (VacuvoxDQ95AudioProcessor&);
    ~VacuvoxDQ95AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawRackEarsAndFaceplate (juce::Graphics& g, juce::Rectangle<int> faceplateBounds);

    VacuvoxDQ95AudioProcessor& processor_;
    dq95ui::DQ95LookAndFeel lnf_;

    struct BandControls
    {
        std::unique_ptr<dq95ui::SteppedDialControl> freqDial;
        std::unique_ptr<dq95ui::SteppedDialControl> gainDial;
        std::unique_ptr<dq95ui::SteppedDialControl> funcDial;
        std::unique_ptr<dq95ui::HardwareToggle>     bypassToggle;

        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> freqAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> funcAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
    };

    struct ChannelControls
    {
        std::array<BandControls, 4> bands;

        std::unique_ptr<dq95ui::SteppedDialControl> highShelfDial;
        std::unique_ptr<dq95ui::HardwareToggle>     highShelfToggle;
        std::unique_ptr<dq95ui::SteppedDialControl> lowShelfDial;
        std::unique_ptr<dq95ui::HardwareToggle>     lowShelfToggle;
        std::unique_ptr<dq95ui::SteppedDialControl> outLevelDial;

        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> highShelfFreqAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> highShelfSelAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lowShelfFreqAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lowShelfSelAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outLevelAtt;
    };

    std::array<ChannelControls, 2> chControls_;

    // Center & Pilot Controls
    dq95ui::EmeraldPilotLamp pilotLamp_;
    dq95ui::ThreeWayHardwareSwitch matrixSwitch_  { "L/R", "Byp", "M/S" };
    dq95ui::ThreeWayHardwareSwitch monitorSwitch_ { "Ch. 1", "Both", "Ch. 2" };

    // Discrete Bottom Mastering Utility Bar
    juce::ToggleButton linkBtn_     { "LINK" };
    juce::ToggleButton tolBtn_      { "ANALOG TOL" };
    juce::ToggleButton autoGainBtn_ { "AUTO GAIN" };
    juce::ComboBox osBox_;
    juce::ComboBox presetBox_;
    juce::Slider inputTrimSlider_;
    juce::Slider tubeDriveSlider_;
    juce::Label inputTrimLabel_, tubeDriveLabel_, osLabel_, presetLabel_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tolAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputTrimAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tubeDriveAtt_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VacuvoxDQ95AudioProcessorEditor)
};

#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class BackverbLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BackverbLookAndFeel();
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override;
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class BackverbAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::DragAndDropContainer,
                                     private juce::Timer
{
public:
    explicit BackverbAudioProcessorEditor (BackverbAudioProcessor&);
    ~BackverbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDrag (const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider& s);

    BackverbAudioProcessor& audioProcessor;
    BackverbLookAndFeel lnf;

    juce::ComboBox sourceBox, lengthBox, tremRateBox;
    juce::TextButton captureBtn { "CAPTURE" };
    juce::TextButton playBtn    { "PLAY" };
    juce::TextButton previewBtn { "PREVIEW" };
    juce::TextButton dragBtn    { "DRAG TO DAW" };

    juce::Slider sizeKnob, toneKnob, widthKnob, tremKnob, outputKnob;
    juce::ToggleButton tremToggle, lowCutToggle;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sourceAtt, lengthAtt, tremRateAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sizeAtt, toneAtt, widthAtt, tremAtt, outputAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tremOnAtt, lowCutAtt;

    bool isDraggingDaw = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BackverbAudioProcessorEditor)
};
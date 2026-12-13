#include "PluginEditor.h"

BackverbLookAndFeel::BackverbLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1c1429));
    setColour (juce::ComboBox::outlineColourId,    juce::Colour (0xff4a336d));
    setColour (juce::ComboBox::textColourId,       juce::Colours::white);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff181024));
    setColour (juce::PopupMenu::textColourId,       juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff7b2cbf));
}

void BackverbLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                            juce::Slider& slider)
{
    juce::ignoreUnused (slider);
    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centre = bounds.getCentre();
    auto angle  = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    g.setColour (juce::Colour (0xff160f22));
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    juce::Path bgArc;
    bgArc.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f,
                         rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xff2e2142));
    g.strokePath (bgArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valArc;
    valArc.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f,
                          rotaryStartAngle, angle, true);
    g.setColour (juce::Colour (0xffd896ff));
    g.strokePath (valArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path pointer;
    auto pLen = radius * 0.65f;
    pointer.addRoundedRectangle (-1.5f, -pLen, 3.0f, pLen * 0.55f, 1.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (juce::Colours::white);
    g.fillPath (pointer);
}

void BackverbLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                            bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    juce::ignoreUnused (shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    auto bounds = button.getLocalBounds().toFloat().reduced (4.0f, 6.0f);
    bool on = button.getToggleState();

    g.setColour (on ? juce::Colour (0xff9d4edd) : juce::Colour (0xff241a35));
    g.fillRoundedRectangle (bounds, bounds.getHeight() * 0.5f);

    g.setColour (juce::Colour (0xff5a3e85));
    g.drawRoundedRectangle (bounds, bounds.getHeight() * 0.5f, 1.0f);

    float knobSize = bounds.getHeight() - 4.0f;
    float knobX = on ? (bounds.getRight() - knobSize - 2.0f) : (bounds.getX() + 2.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (knobX, bounds.getY() + 2.0f, knobSize, knobSize);
}

// ==============================================================================

BackverbAudioProcessorEditor::BackverbAudioProcessorEditor (BackverbAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lnf);
    setSize (620, 620);

    sourceBox.addItemList ({ "VOCAL", "INSTRUMENT" }, 1);
    addAndMakeVisible (sourceBox);
    sourceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "source", sourceBox);

    lengthBox.addItemList ({ "1/2 BAR", "1 BAR", "2 BARS", "4 BARS" }, 1);
    addAndMakeVisible (lengthBox);
    lengthAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "length", lengthBox);

    tremRateBox.addItemList ({ "1/4", "1/8", "1/16", "1/32" }, 1);
    addAndMakeVisible (tremRateBox);
    tremRateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "tremRate", tremRateBox);

    auto styleTransport = [] (juce::TextButton& b, juce::Colour bg, juce::Colour fg)
    {
        b.setColour (juce::TextButton::buttonColourId, bg);
        b.setColour (juce::TextButton::textColourOffId, fg);
    };

    styleTransport (captureBtn, juce::Colour (0xffe0c3fc), juce::Colour (0xff120a1f));
    styleTransport (playBtn,    juce::Colour (0xff1e152e), juce::Colours::white);
    styleTransport (previewBtn, juce::Colour (0xff1e152e), juce::Colours::white);
    styleTransport (dragBtn,    juce::Colour (0xff1a1229), juce::Colour (0xff6e588c));

    captureBtn.onClick = [this] { audioProcessor.triggerCapture(); };
    playBtn.onClick    = [this] { audioProcessor.togglePlay(); };
    previewBtn.onClick = [this] { audioProcessor.triggerPreview(); };

    addAndMakeVisible (captureBtn);
    addAndMakeVisible (playBtn);
    addAndMakeVisible (previewBtn);
    addAndMakeVisible (dragBtn);
    dragBtn.addMouseListener (this, false);

    setupKnob (sizeKnob);
    setupKnob (toneKnob);
    setupKnob (widthKnob);
    setupKnob (tremKnob);
    setupKnob (outputKnob);

    sizeAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "size", sizeKnob);
    toneAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "tone", toneKnob);
    widthAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "width", widthKnob);
    tremAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "tremolo", tremKnob);
    outputAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "output", outputKnob);

    addAndMakeVisible (tremToggle);
    addAndMakeVisible (lowCutToggle);
    tremOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "tremOn", tremToggle);
    lowCutAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "lowCut", lowCutToggle);

    startTimerHz (30);
}

BackverbAudioProcessorEditor::~BackverbAudioProcessorEditor()
{
    dragBtn.removeMouseListener (this);
    stopTimer();
    setLookAndFeel (nullptr);
}

void BackverbAudioProcessorEditor::setupKnob (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffd8c8f0));
    addAndMakeVisible (s);
}

void BackverbAudioProcessorEditor::timerCallback()
{
    if (audioProcessor.needsReprocess.exchange (false))
        audioProcessor.renderReverseReverb();

    if (audioProcessor.isCapturing.load())
    {
        captureBtn.setButtonText ("CAPTURING...");
        captureBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffff4d6d));
    }
    else
    {
        captureBtn.setButtonText ("CAPTURE");
        captureBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffe0c3fc));
    }

    playBtn.setColour (juce::TextButton::buttonColourId,
                       (audioProcessor.isPlaying.load() && audioProcessor.isLooping.load())
                       ? juce::Colour (0xff7b2cbf) : juce::Colour (0xff1e152e));

    if (audioProcessor.hasCapture.load())
    {
        dragBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff7b2cbf));
        dragBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        dragBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1a1229));
        dragBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff6e588c));
    }

    repaint();
}

void BackverbAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (e.eventComponent == &dragBtn && ! isDraggingDaw && e.getDistanceFromDragStart() > 4)
    {
        if (audioProcessor.hasCapture.load())
        {
            isDraggingDaw = true;
            auto wavFile = audioProcessor.exportWavToTempFile();
            if (wavFile.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles ({ wavFile.getFullPathName() }, false, &dragBtn);
            isDraggingDaw = false;
        }
    }
}

void BackverbAudioProcessorEditor::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    juce::ColourGradient bgGrad (juce::Colour (0xff1a0f2e), area.getCentreX(), 80.0f,
                                 juce::Colour (0xff090510), area.getCentreX(), area.getBottom(), true);
    g.setGradientFill (bgGrad);
    g.fillRoundedRectangle (area, 16.0f);

    g.setColour (juce::Colour (0xff6a359c).withAlpha (0.65f));
    g.drawRoundedRectangle (area.reduced (1.0f), 16.0f, 1.5f);

    int barHeights[] = { 12, 22, 32, 24, 14 };
    for (int i = 0; i < 5; ++i)
    {
        int bh = barHeights[i];
        g.setColour (juce::Colour (0xffc77dff));
        g.fillRoundedRectangle (28.0f + i * 6.0f, 42.0f - bh * 0.5f, 3.5f, static_cast<float> (bh), 1.8f);
    }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("B A C K V E R B", 68, 22, 260, 26, juce::Justification::left);

    g.setColour (juce::Colour (0xffb185db));
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("BY EFE  |  REVERSE REVERB. FASTER.", 69, 46, 280, 16, juce::Justification::left);

    g.setColour (juce::Colour (0xff191028));
    g.fillRoundedRectangle (420.0f, 26.0f, 75.0f, 30.0f, 8.0f);
    g.fillRoundedRectangle (505.0f, 26.0f, 85.0f, 30.0f, 8.0f);
    g.setColour (juce::Colour (0xff48316b));
    g.drawRoundedRectangle (420.0f, 26.0f, 75.0f, 30.0f, 8.0f, 1.0f);
    g.drawRoundedRectangle (505.0f, 26.0f, 85.0f, 30.0f, 8.0f, 1.0f);

    g.setColour (juce::Colour (0xff9d84bf));
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.drawText ("BPM", 420, 14, 75, 12, juce::Justification::centred);
    g.drawText ("TIME SIG", 505, 14, 85, 12, juce::Justification::centred);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (juce::String (static_cast<int> (audioProcessor.currentBpm.load())), 420, 26, 75, 30, juce::Justification::centred);
    g.drawText (juce::String (audioProcessor.timeSigNum.load()) + "/" + juce::String (audioProcessor.timeSigDen.load()),
                505, 26, 85, 30, juce::Justification::centred);

    g.setColour (juce::Colour (0xffa890c9));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("SOURCE", 28, 76, 65, 24, juce::Justification::left);

    auto waveBox = juce::Rectangle<float> (28.0f, 112.0f, 564.0f, 175.0f);
    g.setColour (juce::Colour (0xff120b1f));
    g.fillRoundedRectangle (waveBox, 14.0f);
    g.setColour (juce::Colour (0xff583887).withAlpha (0.7f));
    g.drawRoundedRectangle (waveBox, 14.0f, 1.2f);

    juce::String statusText = "NO CAPTURE";
    juce::Colour statusCol  = juce::Colour (0xff8a75a8);
    if (audioProcessor.isCapturing.load())
    {
        statusText = "CAPTURING...";
        statusCol  = juce::Colour (0xffff4d6d);
    }
    else if (audioProcessor.hasCapture.load())
    {
        statusText = "READY  (DRAG TO DAW)";
        statusCol  = juce::Colour (0xffc77dff);
    }

    g.setColour (juce::Colour (0xff1e1430));
    g.fillRoundedRectangle (42.0f, 124.0f, 165.0f, 22.0f, 11.0f);
    g.setColour (statusCol);
    g.fillEllipse (50.0f, 132.0f, 6.0f, 6.0f);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText (statusText, 62, 124, 140, 22, juce::Justification::left);

    if (! audioProcessor.hasCapture.load() && ! audioProcessor.isCapturing.load())
    {
        g.setColour (juce::Colour (0xffb89fd6));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("Press CAPTURE, then play the sound", waveBox.toNearestInt(), juce::Justification::centred);
    }
    else
    {
        auto peaks = audioProcessor.getWaveformPeaks (96);
        float barW = (waveBox.getWidth() - 40.0f) / static_cast<float> (peaks.size());
        float midY = waveBox.getCentreY() + 8.0f;

        for (size_t i = 0; i < peaks.size(); ++i)
        {
            float h = juce::jlimit (3.0f, 65.0f, peaks[i] * 130.0f);
            float bx = waveBox.getX() + 20.0f + static_cast<float> (i) * barW;
            g.setColour (juce::Colour (0xffc77dff).withAlpha (0.85f));
            g.fillRoundedRectangle (bx, midY - h, barW * 0.65f, h * 2.0f, 1.5f);
        }

        float prog = audioProcessor.isCapturing.load() ? audioProcessor.getCaptureProgress()
                                                       : (audioProcessor.isPlaying.load() ? audioProcessor.getPlaybackProgress() : -1.0f);
        if (prog >= 0.0f)
        {
            float cx = waveBox.getX() + 20.0f + prog * (waveBox.getWidth() - 40.0f);
            g.setColour (juce::Colours::white);
            g.drawLine (cx, waveBox.getY() + 34.0f, cx, waveBox.getBottom() - 12.0f, 1.8f);
        }
    }

    g.setColour (juce::Colour (0xffb69ed6));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("LENGTH",  32,  362, 95, 16, juce::Justification::centred);
    g.drawText ("SIZE",    140, 362, 76, 16, juce::Justification::centred);
    g.drawText ("TONE",    228, 362, 76, 16, juce::Justification::centred);
    g.drawText ("WIDTH",   316, 362, 76, 16, juce::Justification::centred);
    g.drawText ("TREMOLO", 408, 362, 84, 16, juce::Justification::centred);
    g.drawText ("LOW CUT", 512, 362, 76, 16, juce::Justification::centred);

    auto outPod = juce::Rectangle<float> (210.0f, 502.0f, 200.0f, 108.0f);
    g.setColour (juce::Colour (0xff150d24));
    g.fillRoundedRectangle (outPod, 18.0f);
    g.setColour (juce::Colour (0xff6a359c).withAlpha (0.7f));
    g.drawRoundedRectangle (outPod, 18.0f, 1.2f);

    g.setColour (juce::Colour (0xffd8c8f0));
    g.drawText ("OUTPUT", 210, 508, 200, 16, juce::Justification::centred);

    g.setColour (juce::Colour (0xff6e588c));
    g.setFont (juce::FontOptions (9.5f));
    g.drawText ("v1.1.0", 28, 592, 80, 16, juce::Justification::left);
    g.drawText ("AUDIO MOVES DIFFERENT HERE.", 390, 592, 202, 16, juce::Justification::right);
}

void BackverbAudioProcessorEditor::resized()
{
    sourceBox.setBounds (95, 74, 130, 26);

    captureBtn.setBounds (28,  304, 148, 40);
    playBtn.setBounds    (186, 304, 120, 40);
    previewBtn.setBounds (316, 304, 120, 40);
    dragBtn.setBounds    (446, 304, 146, 40);

    lengthBox.setBounds  (32,  394, 95, 32);
    sizeKnob.setBounds   (140, 380, 76, 84);
    toneKnob.setBounds   (228, 380, 76, 84);
    widthKnob.setBounds  (316, 380, 76, 84);

    tremKnob.setBounds   (412, 376, 76, 68);
    tremRateBox.setBounds(415, 446, 70, 22);
    tremToggle.setBounds (425, 470, 50, 26);

    lowCutToggle.setBounds (522, 396, 56, 30);

    outputKnob.setBounds (268, 524, 84, 82);
}

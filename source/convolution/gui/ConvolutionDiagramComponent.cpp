#include "ConvolutionDiagramComponent.h"
#include "../ConvolutionParameters.h"
#include <algorithm>
#include <cmath>

namespace
{
    const juce::Colour backgroundColour { 0xff1e1e24 };
    const juce::Colour panelColour { 0xff292a33 };
    const juce::Colour activeColour { 0xff65d6ad };
    const juce::Colour traceColour { 0xffaeb5c2 };

    constexpr std::array<const char*, 4> sliderParameterIDs {
        ConvolutionParameterIDs::predelayMs,
        ConvolutionParameterIDs::irLength,
        ConvolutionParameterIDs::dampingFreq,
        ConvolutionParameterIDs::dryWet
    };

    void addRoomNames (juce::ComboBox& box)
    {
        for (size_t index = 0; index < conv_reverb::roomNames.size(); ++index)
            box.addItem (conv_reverb::roomNames[index], static_cast<int> (index + 1));
    }

    float parameterValue (const ConvolutionAudioProcessor& processor,
                          const char* parameterID,
                          float fallback)
    {
        const auto* parameter = processor.apvts.getRawParameterValue (parameterID);
        return parameter != nullptr ? parameter->load() : fallback;
    }
}

ConvolutionDiagramComponent::ConvolutionDiagramComponent (ConvolutionAudioProcessor& processor)
    : audioProcessor (processor)
{
    addRoomNames (roomPresetBox);
    addAndMakeVisible (roomPresetBox);
    roomPresetAttachment = std::make_unique<ComboBoxAttachment> (
        audioProcessor.apvts, ConvolutionParameterIDs::roomPreset, roomPresetBox);

    reverseButton.setClickingTogglesState (true);
    reverseButton.setColour (juce::TextButton::buttonOnColourId, activeColour);
    addAndMakeVisible (reverseButton);
    reverseAttachment = std::make_unique<ButtonAttachment> (
        audioProcessor.apvts, ConvolutionParameterIDs::reverseIR, reverseButton);

    configureSlider (0, "Predelay", " ms");
    configureSlider (1, "IR Length / Gate", "%");
    configureSlider (2, "High Cut", " Hz");
    configureSlider (3, "Dry / Wet", "%");

    sliders[0].setRange (0.0, 150.0, 0.1);
    sliders[1].setRange (0.1, 1.0, 0.01);
    sliders[1].textFromValueFunction = [] (double value)
    {
        return juce::String (juce::roundToInt (value * 100.0)) + "%";
    };
    sliders[1].valueFromTextFunction = [] (const juce::String& text)
    {
        return text.getDoubleValue() * 0.01;
    };
    sliders[2].setRange (1500.0, 20000.0, 1.0);
    sliders[3].setRange (0.0, 1.0, 0.01);
    sliders[3].textFromValueFunction = [] (double value)
    {
        return juce::String (juce::roundToInt (value * 100.0)) + "%";
    };
    sliders[3].valueFromTextFunction = [] (const juce::String& text)
    {
        return text.getDoubleValue() * 0.01;
    };

    for (size_t index = 0; index < sliders.size(); ++index)
        sliderAttachments[index] = std::make_unique<SliderAttachment> (
            audioProcessor.apvts, sliderParameterIDs[index], sliders[index]);

    startTimerHz (12);
}

void ConvolutionDiagramComponent::configureSlider (size_t index,
                                                  const juce::String& name,
                                                  const juce::String& suffix)
{
    sliders[index].setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    sliders[index].setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    sliders[index].setNumDecimalPlacesToDisplay (index == 2 ? 0 : 1);
    sliders[index].setTextValueSuffix (suffix);
    labels[index].setText (name, juce::dontSendNotification);
    labels[index].setJustificationType (juce::Justification::centred);
    addAndMakeVisible (sliders[index]);
    addAndMakeVisible (labels[index]);
}

void ConvolutionDiagramComponent::drawArrow (juce::Graphics& graphics,
                                              juce::Point<float> start,
                                              juce::Point<float> end) const
{
    graphics.drawLine ({ start, end }, 2.0f);
    const float angle = std::atan2 (end.y - start.y, end.x - start.x);
    juce::Path arrow;
    arrow.startNewSubPath (end);
    arrow.lineTo (end.x - 9.0f * std::cos (angle - 0.45f),
                  end.y - 9.0f * std::sin (angle - 0.45f));
    arrow.lineTo (end.x - 9.0f * std::cos (angle + 0.45f),
                  end.y - 9.0f * std::sin (angle + 0.45f));
    arrow.closeSubPath();
    graphics.fillPath (arrow);
}

void ConvolutionDiagramComponent::paint (juce::Graphics& graphics)
{
    graphics.fillAll (backgroundColour);
    graphics.setColour (juce::Colours::white);
    graphics.setFont (16.0f);
    graphics.drawText ("CONVOLUTIONAL REVERB", getLocalBounds().removeFromTop (30),
                       juce::Justification::centred, true);

    auto content = getLocalBounds().reduced (16).withTrimmedTop (34);
    auto leftPanel = content.removeFromLeft (content.getWidth() / 5);
    content.removeFromLeft (12);
    auto rightPanel = content.removeFromRight (content.getWidth() / 4);
    content.removeFromRight (12);
    auto convolutionPanel = content;

    const auto drawPanel = [&graphics] (juce::Rectangle<int> bounds,
                                        const juce::String& title)
    {
        graphics.setColour (panelColour);
        graphics.fillRoundedRectangle (bounds.toFloat(), 9.0f);
        graphics.setColour (juce::Colour (0xff555965));
        graphics.drawRoundedRectangle (bounds.toFloat(), 9.0f, 1.2f);
        graphics.setColour (juce::Colours::white);
        graphics.setFont (12.0f);
        graphics.drawText (title, bounds.removeFromTop (28), juce::Justification::centred, true);
    };
    drawPanel (leftPanel, "PREDELAY");
    drawPanel (convolutionPanel, "CONVOLUTION h[n]");
    drawPanel (rightPanel, "DAMPING / MIX");

    const float signalY = static_cast<float> (leftPanel.getY() + leftPanel.getHeight() / 3);
    const float leftX = static_cast<float> (leftPanel.getX() + leftPanel.getWidth() - 3);
    const float convX = static_cast<float> (convolutionPanel.getX() + 2);
    const float convRight = static_cast<float> (convolutionPanel.getRight() - 2);
    const float rightX = static_cast<float> (rightPanel.getX() + 2);
    const float rightY = signalY;
    graphics.setColour (traceColour);
    drawArrow (graphics, { 8.0f, signalY }, { static_cast<float> (leftPanel.getX()), signalY });
    graphics.setColour (juce::Colours::white);
    graphics.setFont (10.0f);
    graphics.drawText ("INPUT", 0, juce::roundToInt (signalY - 18.0f),
                       leftPanel.getX(), 16, juce::Justification::centred, true);
    graphics.setColour (traceColour);
    drawArrow (graphics, { leftX, signalY }, { convX, signalY });
    drawArrow (graphics, { convRight, signalY }, { rightX, rightY });
    drawArrow (graphics, { static_cast<float> (rightPanel.getRight()), signalY },
               { static_cast<float> (getWidth() - 8), signalY });
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("OUTPUT", rightPanel.getRight(), juce::roundToInt (signalY - 18.0f),
                       getWidth() - rightPanel.getRight(), 16, juce::Justification::centred, true);

    const int room = juce::jlimit (0, 3, static_cast<int> (
        parameterValue (audioProcessor, ConvolutionParameterIDs::roomPreset, 2.0f)));
    const bool reverse = parameterValue (
        audioProcessor, ConvolutionParameterIDs::reverseIR, 0.0f) >= 0.5f;
    const size_t count = audioProcessor.getIrPreviewLength();
    const float waveformLeft = static_cast<float> (convolutionPanel.getX() + 18);
    const float waveformRight = static_cast<float> (convolutionPanel.getRight() - 18);
    const float waveformTop = static_cast<float> (convolutionPanel.getY() + 104);
    const float waveformBottom = static_cast<float> (convolutionPanel.getY()
                                                    + convolutionPanel.getHeight() / 2 - 18);
    const float waveformHeight = juce::jmax (10.0f, waveformBottom - waveformTop);
    const float baseline = waveformBottom;
    graphics.setColour (juce::Colour (0xff202129));
    graphics.fillRoundedRectangle (waveformLeft, waveformTop,
                                   waveformRight - waveformLeft, waveformHeight, 5.0f);
    graphics.setColour (activeColour);
    juce::Path envelope;
    envelope.startNewSubPath (waveformLeft, baseline);
    for (size_t index = 0; index < conv_reverb::ConvolutionReverb::previewSize; ++index)
    {
        const float x = waveformLeft + static_cast<float> (index)
                      * (waveformRight - waveformLeft)
                      / static_cast<float> (conv_reverb::ConvolutionReverb::previewSize - 1);
        const float magnitude = count > 0 ? audioProcessor.getIrPreviewSample (index) : 0.0f;
        const float y = baseline - magnitude * waveformHeight * 1.8f;
        envelope.lineTo (x, juce::jmax (waveformTop + 1.0f, y));
    }
    envelope.lineTo (waveformRight, baseline);
    graphics.strokePath (envelope, juce::PathStrokeType (1.6f));
    graphics.setColour (juce::Colours::white.withAlpha (0.75f));
    graphics.setFont (10.0f);
    graphics.drawText (reverse ? "REVERSED IR" : "ROOM IMPULSE RESPONSE",
                       juce::roundToInt (waveformLeft), juce::roundToInt (waveformTop - 18.0f),
                       juce::roundToInt (waveformRight - waveformLeft), 16,
                       juce::Justification::centred, true);
    graphics.drawText (conv_reverb::roomNames[static_cast<size_t> (room)],
                       convolutionPanel.getX() + 10, convolutionPanel.getY() + 36,
                       convolutionPanel.getWidth() - 20, 20, juce::Justification::centred, true);

    const float dryWet = parameterValue (audioProcessor, ConvolutionParameterIDs::dryWet, 0.35f);
    const int mixNodeX = rightPanel.getX() + rightPanel.getWidth() / 2;
    const int mixNodeY = rightPanel.getY() + rightPanel.getHeight() / 3;
    graphics.setColour (activeColour);
    graphics.drawEllipse (static_cast<float> (mixNodeX - 10), static_cast<float> (mixNodeY - 10),
                          20.0f, 20.0f, 1.5f);
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("+", mixNodeX - 9, mixNodeY - 10, 18, 20,
                       juce::Justification::centred, true);
    graphics.setFont (9.0f);
    graphics.drawText ("Wet " + juce::String (juce::roundToInt (dryWet * 100.0f)) + "%",
                       rightPanel.getX() + 4, mixNodeY + 18, rightPanel.getWidth() - 8, 15,
                       juce::Justification::centred, true);

    juce::Path dryPath;
    const float dryY = static_cast<float> (leftPanel.getBottom() - 16);
    dryPath.startNewSubPath (8.0f, signalY);
    dryPath.lineTo (8.0f, dryY);
    dryPath.lineTo (static_cast<float> (mixNodeX), dryY);
    dryPath.lineTo (static_cast<float> (mixNodeX), static_cast<float> (mixNodeY + 11));
    graphics.setColour (traceColour.withAlpha (0.75f));
    graphics.strokePath (dryPath, juce::PathStrokeType (1.4f));
    graphics.setColour (juce::Colours::white.withAlpha (0.75f));
    graphics.drawText ("DRY BYPASS", 14, juce::roundToInt (dryY - 18.0f), 90, 14,
                       juce::Justification::left, true);
}

void ConvolutionDiagramComponent::resized()
{
    auto content = getLocalBounds().reduced (16).withTrimmedTop (34);
    auto leftPanel = content.removeFromLeft (content.getWidth() / 5);
    content.removeFromLeft (12);
    auto rightPanel = content.removeFromRight (content.getWidth() / 4);
    content.removeFromRight (12);
    auto convolutionPanel = content;

    auto leftControls = leftPanel.reduced (8).withTrimmedTop (leftPanel.getHeight() / 2);
    labels[0].setBounds (leftControls.removeFromTop (20));
    sliders[0].setBounds (leftControls);

    roomPresetBox.setBounds (convolutionPanel.getX() + 12, convolutionPanel.getY() + 58,
                             convolutionPanel.getWidth() - 120, 26);
    reverseButton.setBounds (convolutionPanel.getRight() - 100, convolutionPanel.getY() + 58,
                             88, 26);
    const int lengthLabelY = convolutionPanel.getBottom() - 96;
    labels[1].setBounds (convolutionPanel.getCentreX() - 100, lengthLabelY, 200, 20);
    sliders[1].setBounds (convolutionPanel.getCentreX() - 56, lengthLabelY + 20, 112, 68);

    auto rightControls = rightPanel.reduced (8).withTrimmedTop (28);
    const int columnWidth = rightControls.getWidth() / 2;
    auto highCut = rightControls.removeFromLeft (columnWidth);
    labels[2].setBounds (highCut.removeFromTop (20));
    sliders[2].setBounds (highCut);
    auto mix = rightControls;
    labels[3].setBounds (mix.removeFromTop (20));
    sliders[3].setBounds (mix);
}

void ConvolutionDiagramComponent::timerCallback()
{
    repaint();
}

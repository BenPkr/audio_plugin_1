#include "MoorerDiagramComponent.h"
#include "../MoorerParameters.h"
#include <dsp/MoorerFilters.h>
#include <algorithm>
#include <cmath>

namespace
{
    const juce::Colour backgroundColour { 0xff1e1e24 };
    const juce::Colour panelColour { 0xff292a33 };
    const juce::Colour activeColour { 0xff65d6ad };
    const juce::Colour traceColour { 0xffaeb5c2 };

    constexpr std::array<const char*, 8> sliderParameterIDs {
        MoorerParameterIDs::earlyScale,
        MoorerParameterIDs::combScale,
        MoorerParameterIDs::combDecay,
        MoorerParameterIDs::dampingFreq,
        MoorerParameterIDs::allpassGain,
        MoorerParameterIDs::dryLevel,
        MoorerParameterIDs::earlyLevel,
        MoorerParameterIDs::lateLevel
    };

    void addComboItems (juce::ComboBox& box, const juce::StringArray& items)
    {
        for (int index = 0; index < items.size(); ++index)
            box.addItem (items[index], index + 1);
    }

    float parameterValue (const MoorerAudioProcessor& processor,
                          const char* parameterID,
                          float fallback)
    {
        const auto* parameter = processor.apvts.getRawParameterValue (parameterID);
        return parameter != nullptr ? parameter->load() : fallback;
    }
}

MoorerDiagramComponent::MoorerDiagramComponent (MoorerAudioProcessor& processor)
    : audioProcessor (processor)
{
    earlyPresetLabel.setText ("Early Tap Preset", juce::dontSendNotification);
    earlyPresetLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (earlyPresetLabel);
    addComboItems (earlyPresetBox, {
        "Concert Hall (Moorer 1979)", "Medium Chamber", "Small Studio Room"
    });
    addAndMakeVisible (earlyPresetBox);
    earlyPresetAttachment = std::make_unique<ComboBoxAttachment> (
        audioProcessor.apvts, MoorerParameterIDs::earlyPreset, earlyPresetBox);

    combPresetLabel.setText ("Comb Delay Preset", juce::dontSendNotification);
    combPresetLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (combPresetLabel);
    addComboItems (combPresetBox, {
        "Moorer Classic (50-78 ms)", "Tight Ensemble (30-48 ms)",
        "Cathedral Span (65-95 ms)"
    });
    addAndMakeVisible (combPresetBox);
    combPresetAttachment = std::make_unique<ComboBoxAttachment> (
        audioProcessor.apvts, MoorerParameterIDs::combPreset, combPresetBox);

    configureSlider (0, "Early Size", "x");
    configureSlider (1, "Comb Size", "x");
    configureSlider (2, "Decay (T60)", " s");
    configureSlider (3, "Room Damping", " Hz");
    configureSlider (4, "Diffusion (g)", {});
    configureSlider (5, "Dry", {});
    configureSlider (6, "Early", {});
    configureSlider (7, "Late", {});

    sliders[0].setRange (0.5, 1.5, 0.01);
    sliders[1].setRange (0.5, 1.5, 0.01);
    sliders[2].setRange (0.2, 6.0, 0.01);
    sliders[3].setRange (1000.0, 16000.0, 1.0);
    sliders[4].setRange (0.0, 0.85, 0.01);
    for (size_t index = 5; index < sliders.size(); ++index)
    {
        sliders[index].setRange (0.0, 1.0, 0.01);
        sliders[index].setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 18);
    }

    for (size_t index = 0; index < sliders.size(); ++index)
        sliderAttachments[index] = std::make_unique<SliderAttachment> (
            audioProcessor.apvts, sliderParameterIDs[index], sliders[index]);

    startTimerHz (10);
}

void MoorerDiagramComponent::configureSlider (size_t index,
                                              const juce::String& labelText,
                                              const juce::String& suffix)
{
    auto& slider = sliders[index];
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    slider.setNumDecimalPlacesToDisplay (index == 3 ? 0 : 2);
    slider.setTextValueSuffix (suffix);
    sliderLabels[index].setText (labelText, juce::dontSendNotification);
    sliderLabels[index].setJustificationType (juce::Justification::centred);
    addAndMakeVisible (slider);
    addAndMakeVisible (sliderLabels[index]);
}

juce::Rectangle<int> MoorerDiagramComponent::earlyPanelBounds() const
{
    const auto area = getLocalBounds().reduced (14).withTrimmedTop (34);
    const int usableWidth = area.getWidth() - 24;
    const int earlyWidth = usableWidth * 25 / 100;
    return { area.getX(), area.getY(), earlyWidth, area.getHeight() };
}

juce::Rectangle<int> MoorerDiagramComponent::latePanelBounds() const
{
    const auto early = earlyPanelBounds();
    const int gap = 12;
    const int remaining = getLocalBounds().reduced (14).getWidth() - early.getWidth() - 2 * gap;
    const int lateWidth = remaining * 67 / 100;
    return { early.getRight() + gap, early.getY(), lateWidth, early.getHeight() };
}

juce::Rectangle<int> MoorerDiagramComponent::mixerPanelBounds() const
{
    const auto late = latePanelBounds();
    const int right = getLocalBounds().getRight() - 14;
    return { late.getRight() + 12, late.getY(), right - late.getRight() - 12, late.getHeight() };
}

void MoorerDiagramComponent::drawArrow (juce::Graphics& graphics,
                                        juce::Point<float> start,
                                        juce::Point<float> end) const
{
    graphics.drawLine ({ start, end }, 1.8f);
    const float angle = std::atan2 (end.y - start.y, end.x - start.x);
    juce::Path arrow;
    arrow.startNewSubPath (end);
    arrow.lineTo (end.x - 8.0f * std::cos (angle - 0.45f),
                  end.y - 8.0f * std::sin (angle - 0.45f));
    arrow.lineTo (end.x - 8.0f * std::cos (angle + 0.45f),
                  end.y - 8.0f * std::sin (angle + 0.45f));
    arrow.closeSubPath();
    graphics.fillPath (arrow);
}

void MoorerDiagramComponent::paint (juce::Graphics& graphics)
{
    graphics.fillAll (backgroundColour);
    graphics.setColour (juce::Colours::white);
    graphics.setFont (16.0f);
    graphics.drawText ("MOORER REVERBERATOR", getLocalBounds().removeFromTop (30),
                       juce::Justification::centred, true);

    const auto earlyPanel = earlyPanelBounds();
    const auto latePanel = latePanelBounds();
    const auto mixerPanel = mixerPanelBounds();
    const auto drawPanel = [&graphics] (juce::Rectangle<int> bounds, const juce::String& title)
    {
        graphics.setColour (panelColour);
        graphics.fillRoundedRectangle (bounds.toFloat(), 9.0f);
        graphics.setColour (juce::Colour (0xff555965));
        graphics.drawRoundedRectangle (bounds.toFloat(), 9.0f, 1.2f);
        graphics.setColour (juce::Colours::white);
        graphics.setFont (12.0f);
        graphics.drawText (title, bounds.removeFromTop (28), juce::Justification::centred, true);
    };
    drawPanel (earlyPanel, "EARLY REFLECTIONS (FIR)");
    drawPanel (latePanel, "LATE REFLECTIONS (6 LP COMBS + AP)");
    drawPanel (mixerPanel, "OUTPUT MIXER");

    const int earlyPreset = juce::jlimit (0, 2, static_cast<int> (
        parameterValue (audioProcessor, MoorerParameterIDs::earlyPreset, 0.0f)));
    const float earlyScale = parameterValue (audioProcessor, MoorerParameterIDs::earlyScale, 1.0f);
    const float sampleRate = static_cast<float> (
        audioProcessor.getSampleRate() > 0.0 ? audioProcessor.getSampleRate() : 44100.0);
    const float sampleRateScale = sampleRate / 44100.0f;
    const auto& taps = moorer::earlyTapPresets[static_cast<size_t> (earlyPreset)];
    const float firstTapMs = static_cast<float> (taps.front().delaySamples)
                           * earlyScale * 1000.0f / 44100.0f;
    const float lastTapMs = static_cast<float> (taps.back().delaySamples)
                          * earlyScale * 1000.0f / 44100.0f;

    auto earlyGraph = earlyPanel.withTrimmedTop (36).withHeight (juce::jmin (
        150, earlyPanel.getHeight() / 3));
    const float inputY = static_cast<float> (earlyGraph.getY() + earlyGraph.getHeight() / 2);
    const float inputX = static_cast<float> (earlyGraph.getX() + 12);
    const float outputX = static_cast<float> (earlyGraph.getRight() - 15);
    graphics.setColour (traceColour);
    drawArrow (graphics, { inputX, inputY }, { outputX, inputY });
    graphics.setFont (7.0f);
    graphics.setColour (juce::Colours::white.withAlpha (0.85f));
    for (size_t index = 0; index < taps.size(); ++index)
    {
        const float x = inputX + 16.0f + static_cast<float> (index)
                      * (outputX - inputX - 32.0f) / 7.0f;
        const float tapMs = static_cast<float> (taps[index].delaySamples)
                          * earlyScale * 1000.0f / 44100.0f;
        graphics.setColour (activeColour);
        graphics.drawLine (x, inputY - 1.0f, x, inputY - 29.0f, 1.2f);
        graphics.fillEllipse (x - 2.5f, inputY - 3.5f, 5.0f, 5.0f);
        graphics.setColour (juce::Colours::white.withAlpha (0.85f));
        graphics.drawText (juce::String (tapMs, 1), juce::roundToInt (x - 14),
                           juce::roundToInt (inputY - 48.0f), 24, 12,
                           juce::Justification::centred, true);
        graphics.drawText ("g" + juce::String (taps[index].gain, 2).substring (1),
                           juce::roundToInt (x - 14), juce::roundToInt (inputY + 9.0f),
                           28, 12, juce::Justification::centred, true);
    }
    graphics.setFont (9.0f);
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("L " + juce::String (firstTapMs, 1) + "-"
                           + juce::String (lastTapMs, 1) + " ms | R +"
                           + juce::String (7.0f * sampleRateScale * 1000.0f / sampleRate, 2)
                           + " ms",
                       earlyPanel.getX() + 5, earlyGraph.getBottom() + 2,
                       earlyPanel.getWidth() - 10, 16, juce::Justification::centred, true);

    const int combPreset = juce::jlimit (0, 2, static_cast<int> (
        parameterValue (audioProcessor, MoorerParameterIDs::combPreset, 0.0f)));
    const float combScale = parameterValue (audioProcessor, MoorerParameterIDs::combScale, 1.0f);
    const float combDecay = parameterValue (audioProcessor, MoorerParameterIDs::combDecay, 1.8f);
    const auto& combDelays = moorer::combDelayPresets[static_cast<size_t> (combPreset)];
    const int rowTop = latePanel.getY() + 40;
    const int rowBottom = latePanel.getY()
                        + juce::jmax (180, latePanel.getHeight() / 2 - 12);
    const int rowHeight = juce::jmax (18, (rowBottom - rowTop) / 6);
    const int rowX = latePanel.getX() + 12;
    const int rowWidth = latePanel.getWidth() * 60 / 100;
    const int sumNodeX = rowX + rowWidth + 20;
    const int firstRowCentreY = rowTop + rowHeight / 2;
    const int lastRowCentreY = rowTop + 5 * rowHeight + rowHeight / 2;
    const int sumNodeY = (firstRowCentreY + lastRowCentreY) / 2;
    const int allpassX = sumNodeX + 16;
    const int allpassWidth = latePanel.getRight() - 12 - allpassX;
    graphics.setColour (traceColour);
    graphics.drawVerticalLine (sumNodeX, static_cast<float> (firstRowCentreY),
                               static_cast<float> (lastRowCentreY));
    graphics.setFont (9.0f);
    for (size_t index = 0; index < combDelays.size(); ++index)
    {
        const int y = rowTop + static_cast<int> (index) * rowHeight;
        const float leftSamples = static_cast<float> (combDelays[index]) * combScale
                                * sampleRateScale;
        const float rightSamples = leftSamples + 23.0f * sampleRateScale;
        const float leftFeedback = std::pow (
            10.0f, -3.0f * leftSamples / (sampleRate * combDecay));
        const float rightFeedback = std::pow (
            10.0f, -3.0f * rightSamples / (sampleRate * combDecay));
        auto row = juce::Rectangle<float> (static_cast<float> (rowX), static_cast<float> (y),
                                           static_cast<float> (rowWidth),
                                           static_cast<float> (rowHeight - 2));
        graphics.setColour (juce::Colour (0xff343742));
        graphics.fillRoundedRectangle (row, 3.0f);
        graphics.setColour (activeColour);
        graphics.drawRoundedRectangle (row, 3.0f, 1.0f);
        graphics.setColour (juce::Colours::white);
        const juce::String label = "LP Comb " + juce::String (index + 1)
            + "   L " + juce::String (leftSamples * 1000.0f / sampleRate, 1)
            + " ms  g" + juce::String (leftFeedback, 3)
            + "   R " + juce::String (rightSamples * 1000.0f / sampleRate, 1)
            + " ms  g" + juce::String (rightFeedback, 3);
        graphics.drawText (label, row.toNearestInt().reduced (4, 0),
                           juce::Justification::centredLeft, true);
        const float rowCentreY = static_cast<float> (y) + row.getHeight() / 2.0f;
        graphics.setColour (traceColour);
        graphics.drawLine (row.getRight(), rowCentreY,
                           static_cast<float> (sumNodeX), rowCentreY, 1.0f);
    }

    const float sumY = static_cast<float> (sumNodeY);
    graphics.setColour (panelColour);
    graphics.fillEllipse (static_cast<float> (sumNodeX - 9), sumY - 9.0f, 18.0f, 18.0f);
    graphics.setColour (activeColour);
    graphics.drawEllipse (static_cast<float> (sumNodeX - 9), sumY - 9.0f, 18.0f, 18.0f, 1.3f);
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("+", sumNodeX - 8, sumNodeY - 9, 16, 18,
                       juce::Justification::centred, true);

    const float allpassY = sumY;
    drawArrow (graphics, { static_cast<float> (sumNodeX + 9), allpassY },
               { static_cast<float> (allpassX), allpassY });
    auto allpassBox = juce::Rectangle<float> (static_cast<float> (allpassX), allpassY - 14.0f,
                                              static_cast<float> (allpassWidth), 28.0f);
    const float allpassLeftMs = static_cast<float> (moorer::allpassDelayAt44100)
                              * sampleRateScale * 1000.0f / sampleRate;
    const float allpassRightMs = allpassLeftMs
                               + 11.0f * sampleRateScale * 1000.0f / sampleRate;
    graphics.setColour (juce::Colour (0xff343742));
    graphics.fillRoundedRectangle (allpassBox, 4.0f);
    graphics.setColour (activeColour);
    graphics.drawRoundedRectangle (allpassBox, 4.0f, 1.0f);
    graphics.setColour (juce::Colours::white);
    graphics.setFont (9.0f);
    graphics.drawText ("Allpass\nL" + juce::String (allpassLeftMs, 1)
                           + " R" + juce::String (allpassRightMs, 1) + " ms",
                       allpassBox.toNearestInt(),
                       juce::Justification::centred, true);

    const auto mixer = mixerPanel;
    const float nodeX = static_cast<float> (mixer.getCentreX());
    const float nodeY = static_cast<float> (mixer.getY() + mixer.getHeight() / 3);
    const float sourceLeft = static_cast<float> (mixer.getX() + 16);
    const float sourceRight = static_cast<float> (mixer.getRight() - 16);
    const float sourceWidth = sourceRight - sourceLeft;
    graphics.setColour (traceColour);
    for (int branch = 0; branch < 3; ++branch)
    {
        const float x = sourceLeft + (static_cast<float> (branch) + 0.5f)
                      * sourceWidth / 3.0f;
        drawArrow (graphics, { x, static_cast<float> (mixer.getY() + 52) },
                   { nodeX, nodeY - 10.0f });
        graphics.setColour (juce::Colours::white.withAlpha (0.85f));
        const juce::String names[] { "DRY", "EARLY", "LATE" };
        graphics.drawText (names[branch], juce::roundToInt (x - 28.0f),
                           mixer.getY() + 38, 56, 13, juce::Justification::centred, true);
        graphics.setColour (traceColour);
    }
    graphics.setColour (panelColour);
    graphics.fillEllipse (nodeX - 11.0f, nodeY - 11.0f, 22.0f, 22.0f);
    graphics.setColour (activeColour);
    graphics.drawEllipse (nodeX - 11.0f, nodeY - 11.0f, 22.0f, 22.0f, 1.5f);
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("+", juce::roundToInt (nodeX - 10.0f), juce::roundToInt (nodeY - 11.0f),
                       20, 22, juce::Justification::centred, true);
    drawArrow (graphics, { nodeX + 11.0f, nodeY },
               { static_cast<float> (mixer.getRight() - 6), nodeY });
    graphics.drawText ("OUT", mixer.getRight() - 38, juce::roundToInt (nodeY + 5.0f),
                       36, 14, juce::Justification::centred, true);
}

void MoorerDiagramComponent::resized()
{
    auto early = earlyPanelBounds().reduced (8);
    auto earlyControls = early.withTrimmedTop (early.getHeight() * 2 / 3);
    const int earlyHalf = earlyControls.getWidth() / 2;
    earlyPresetLabel.setBounds (earlyControls.removeFromLeft (earlyHalf).removeFromTop (18));
    auto presetBounds = juce::Rectangle<int> (early.getX() + 2,
                                               early.getY() + early.getHeight() * 2 / 3 + 18,
                                               earlyHalf - 4, 26);
    earlyPresetBox.setBounds (presetBounds);
    auto earlyKnobBounds = juce::Rectangle<int> (
        early.getX() + earlyHalf, early.getY() + early.getHeight() * 2 / 3,
        early.getWidth() - earlyHalf, early.getHeight() / 3);
    sliderLabels[0].setBounds (earlyKnobBounds.removeFromTop (18));
    sliders[0].setBounds (earlyKnobBounds);

    auto late = latePanelBounds().reduced (8);
    const int controlsY = late.getY() + late.getHeight() / 2 + 8;
    combPresetLabel.setBounds (late.getX(), controlsY, late.getWidth(), 18);
    combPresetBox.setBounds (late.getX() + 4, controlsY + 18, late.getWidth() - 8, 24);
    const int knobTop = controlsY + 45;
    const int knobHeight = juce::jmax (70, late.getBottom() - knobTop);
    const int columnWidth = late.getWidth() / 4;
    for (size_t index = 1; index <= 4; ++index)
    {
        const int x = late.getX() + static_cast<int> (index - 1) * columnWidth;
        sliderLabels[index].setBounds (x, knobTop, columnWidth, 20);
        sliders[index].setBounds (x, knobTop + 20, columnWidth, knobHeight - 20);
    }

    auto mixer = mixerPanelBounds().reduced (6);
    const int mixerKnobTop = mixer.getY() + mixer.getHeight() / 2 + 12;
    const int mixerColumn = mixer.getWidth() / 3;
    for (size_t index = 5; index < 8; ++index)
    {
        const int x = mixer.getX() + static_cast<int> (index - 5) * mixerColumn;
        sliderLabels[index].setBounds (x, mixerKnobTop, mixerColumn, 20);
        sliders[index].setBounds (x, mixerKnobTop + 20, mixerColumn,
                                   mixer.getBottom() - mixerKnobTop - 20);
    }
}

void MoorerDiagramComponent::timerCallback()
{
    repaint();
}

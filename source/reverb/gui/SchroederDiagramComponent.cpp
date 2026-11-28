#include "SchroederDiagramComponent.h"
#include "../ReverbParameters.h"
#include <array>
#include <cmath>

namespace
{
    const juce::Colour backgroundColour { 0xff1e1e24 };
    const juce::Colour panelColour { 0xff292a33 };
    const juce::Colour activeColour { 0xff65d6ad };
    const juce::Colour inactiveColour { 0xff666873 };
    const juce::Colour traceColour { 0xffaeb5c2 };

    void drawArrow (juce::Graphics& graphics, juce::Point<float> start, juce::Point<float> end)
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

    void addComboItems (juce::ComboBox& box, const juce::StringArray& items)
    {
        for (int index = 0; index < items.size(); ++index)
            box.addItem (items[index], index + 1);
    }
}

SchroederDiagramComponent::SchroederDiagramComponent (SchroederAudioProcessor& processor)
    : audioProcessor (processor)
{
    combPresetLabel.setText ("Comb Delay Preset", juce::dontSendNotification);
    combPresetLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (combPresetLabel);
    addComboItems (combPresetBox, {
        "Classic Schroeder (30-45 ms)", "Tight Room (15-25 ms)", "Large Hall (45-65 ms)"
    });
    addAndMakeVisible (combPresetBox);
    combPresetAttachment = std::make_unique<ComboBoxAttachment> (
        audioProcessor.apvts, SchroederParameterIDs::combPreset, combPresetBox);

    configureSlider (combScaleSlider, combScaleLabel, "Delay Scale", "x");
    combScaleSlider.setRange (0.5, 1.5, 0.01);
    combScaleAttachment = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, SchroederParameterIDs::combScale, combScaleSlider);

    configureSlider (combDecaySlider, combDecayLabel, "Feedback / T60", " s");
    combDecaySlider.setRange (0.2, 5.0, 0.01);
    combDecayAttachment = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, SchroederParameterIDs::combDecay, combDecaySlider);

    allpassPresetLabel.setText ("Allpass Delay Preset", juce::dontSendNotification);
    allpassPresetLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (allpassPresetLabel);
    addComboItems (allpassPresetBox, {
        "Schroeder Geometric (100/3^i ms)",
        "Classic Prime Pair (2-Stage)",
        "Dense Diffusion (4-Stage)"
    });
    addAndMakeVisible (allpassPresetBox);
    allpassPresetAttachment = std::make_unique<ComboBoxAttachment> (
        audioProcessor.apvts, SchroederParameterIDs::allpassPreset, allpassPresetBox);

    configureSlider (allpassScaleSlider, allpassScaleLabel, "Delay Scale", "x");
    allpassScaleSlider.setRange (0.5, 1.5, 0.01);
    allpassScaleAttachment = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, SchroederParameterIDs::allpassScale, allpassScaleSlider);

    configureSlider (allpassGainSlider, allpassGainLabel, "Diffusion (g)", {});
    allpassGainSlider.setRange (0.0, 0.85, 0.01);
    allpassGainAttachment = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, SchroederParameterIDs::allpassGain, allpassGainSlider);

    configureSlider (dryWetSlider, dryWetLabel, "Dry / Wet", {});
    dryWetSlider.setRange (0.0, 1.0, 0.01);
    dryWetSlider.textFromValueFunction = [] (double value)
    {
        return juce::String (juce::roundToInt (value * 100.0)) + "%";
    };
    dryWetSlider.valueFromTextFunction = [] (const juce::String& text)
    {
        return text.getDoubleValue() * 0.01;
    };
    dryWetAttachment = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, SchroederParameterIDs::dryWet, dryWetSlider);

    startTimerHz (10);
}

void SchroederDiagramComponent::configureSlider (juce::Slider& slider,
                                                 juce::Label& label,
                                                 const juce::String& labelText,
                                                 const juce::String& suffix)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    slider.setNumDecimalPlacesToDisplay (2);
    slider.setTextValueSuffix (suffix);
    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

SchroederDiagramComponent::DiagramLayout SchroederDiagramComponent::getDiagramLayout() const
{
    auto content = getLocalBounds().reduced (14);
    content.removeFromTop (34);
    const int inputWidth = 45;
    const int outputWidth = 45;
    const int gaps = 3 * 12;
    const int usable = juce::jmax (0, content.getWidth() - inputWidth - outputWidth - gaps);
    const int mixWidth = juce::jlimit (100, 145, usable / 7);
    const int stageWidth = (usable - mixWidth) / 2;
    const int stageHeight = content.getHeight();
    const int x = content.getX() + inputWidth + 12;
    const int y = content.getY();

    return {
        { x, y, stageWidth, stageHeight },
        { x + stageWidth + 12, y, stageWidth, stageHeight },
        { x + 2 * stageWidth + 24, y, mixWidth, stageHeight }
    };
}

void SchroederDiagramComponent::paint (juce::Graphics& graphics)
{
    graphics.fillAll (backgroundColour);
    graphics.setFont (15.0f);
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("SCHROEDER REVERBERATOR", getLocalBounds().removeFromTop (30),
                       juce::Justification::centred, true);

    const auto layout = getDiagramLayout();
    const auto drawStage = [&graphics] (juce::Rectangle<int> bounds, const juce::String& title)
    {
        graphics.setColour (panelColour);
        graphics.fillRoundedRectangle (bounds.toFloat(), 9.0f);
        graphics.setColour (juce::Colour (0xff555965));
        graphics.drawRoundedRectangle (bounds.toFloat(), 9.0f, 1.2f);
        graphics.setColour (juce::Colours::white);
        graphics.setFont (13.0f);
        graphics.drawText (title, bounds.removeFromTop (27), juce::Justification::centred, true);
    };

    drawStage (layout.combStage, "PARALLEL COMB BANK");
    drawStage (layout.allpassStage, "SERIES ALLPASS CHAIN");
    drawStage (layout.mixStage, "DRY / WET");

    const auto comb = layout.combStage;
    const int diagramTop = comb.getY() + 42;
    const int diagramBottom = comb.getY() + 168;
    const int branchX = comb.getX() + 13;
    const int combBoxX = branchX + 30;
    const int sumX = comb.getRight() - 24;
    const int rowHeight = (diagramBottom - diagramTop) / 4;

    graphics.setColour (juce::Colours::white);
    graphics.setFont (12.0f);
    graphics.drawText ("INPUT", 0, diagramTop + rowHeight, branchX, 26,
                       juce::Justification::centred);
    drawArrow (graphics, { static_cast<float> (branchX + 3),
                           static_cast<float> (diagramTop + rowHeight * 2) },
               { static_cast<float> (branchX + 17),
                           static_cast<float> (diagramTop + rowHeight * 2) });
    graphics.setColour (traceColour);
    graphics.drawVerticalLine (branchX + 18, static_cast<float> (diagramTop + rowHeight / 2),
                               static_cast<float> (diagramBottom - rowHeight / 2));
    const auto* combPresetParameter = audioProcessor.apvts.getRawParameterValue (
        SchroederParameterIDs::combPreset);
    const auto* combScaleParameter = audioProcessor.apvts.getRawParameterValue (
        SchroederParameterIDs::combScale);
    const auto* combDecayParameter = audioProcessor.apvts.getRawParameterValue (
        SchroederParameterIDs::combDecay);
    const int selectedCombPreset = combPresetParameter != nullptr
                                 ? juce::jlimit (0, 2, static_cast<int> (combPresetParameter->load()))
                                 : 0;
    const float combScale = combScaleParameter != nullptr ? combScaleParameter->load() : 1.0f;
    const float combDecay = combDecayParameter != nullptr ? combDecayParameter->load() : 1.5f;
    const float sampleRateScale = static_cast<float> (
        audioProcessor.getSampleRate() > 0.0 ? audioProcessor.getSampleRate() / 44100.0 : 1.0);
    const float sampleRate = static_cast<float> (
        audioProcessor.getSampleRate() > 0.0 ? audioProcessor.getSampleRate() : 44100.0);
    graphics.setFont (9.0f);
    for (int row = 0; row < 4; ++row)
    {
        const int centerY = diagramTop + rowHeight * row + rowHeight / 2;
        graphics.drawLine (static_cast<float> (branchX + 18), static_cast<float> (centerY),
                           static_cast<float> (combBoxX), static_cast<float> (centerY), 1.5f);
        auto box = juce::Rectangle<float> (static_cast<float> (combBoxX),
                                           static_cast<float> (centerY - 16),
                                           static_cast<float> (sumX - combBoxX - 18), 31.0f);
        graphics.setColour (juce::Colour (0xff343742));
        graphics.fillRoundedRectangle (box, 4.0f);
        graphics.setColour (activeColour);
        graphics.drawRoundedRectangle (box, 4.0f, 1.0f);
        graphics.setColour (juce::Colours::white);
        auto textBounds = box.toNearestInt().reduced (3, 0);
        graphics.setFont (9.0f);
        graphics.drawText ("Comb " + juce::String (row + 1),
                           textBounds.removeFromTop (10), juce::Justification::centred, true);
        const float combDelaySamples = static_cast<float> (
            schroeder::combDelayPresets[static_cast<size_t> (selectedCombPreset)]
                                       [static_cast<size_t> (row)])
                                     * combScale * sampleRateScale;
        const float leftFeedback = std::pow (
            10.0f, -3.0f * combDelaySamples / (sampleRate * combDecay));
        const float rightDelaySamples = combDelaySamples + 23.0f * sampleRateScale;
        const float rightFeedback = std::pow (
            10.0f, -3.0f * rightDelaySamples / (sampleRate * combDecay));
        graphics.setFont (8.0f);
        graphics.drawText ("L " + juce::String (combDelaySamples * 1000.0f / sampleRate, 1)
                               + "ms  g" + juce::String (leftFeedback, 3),
                           textBounds.removeFromTop (10), juce::Justification::centred, true);
        graphics.drawText ("R " + juce::String (rightDelaySamples * 1000.0f / sampleRate, 1)
                               + "ms  g" + juce::String (rightFeedback, 3),
                           textBounds, juce::Justification::centred, true);
        graphics.setColour (traceColour);
        graphics.drawLine (box.getRight(), static_cast<float> (centerY),
                           static_cast<float> (sumX), static_cast<float> (centerY), 1.5f);
    }

    const int sumY = diagramTop + rowHeight * 2;
    graphics.setColour (panelColour);
    graphics.fillEllipse (static_cast<float> (sumX - 10), static_cast<float> (sumY - 10),
                          20.0f, 20.0f);
    graphics.setColour (activeColour);
    graphics.drawEllipse (static_cast<float> (sumX - 10), static_cast<float> (sumY - 10),
                          20.0f, 20.0f, 1.5f);
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("+", sumX - 9, sumY - 10, 18, 20, juce::Justification::centred);

    const auto ap = layout.allpassStage;
    const int apY = diagramTop + 43;
    const int apWidth = juce::jmax (34, (ap.getWidth() - 70) / 4);
    const int apGap = 9;
    const int apStartX = ap.getX() + (ap.getWidth() - (4 * apWidth + 3 * apGap)) / 2;
    const auto* presetParameter = audioProcessor.apvts.getRawParameterValue (
        SchroederParameterIDs::allpassPreset);
    const auto* allpassScaleParameter = audioProcessor.apvts.getRawParameterValue (
        SchroederParameterIDs::allpassScale);
    const auto* allpassGainParameter = audioProcessor.apvts.getRawParameterValue (
        SchroederParameterIDs::allpassGain);
    const int selectedPreset = presetParameter != nullptr
                             ? juce::jlimit (0, 2, static_cast<int> (presetParameter->load()))
                             : 0;
    const float allpassScale = allpassScaleParameter != nullptr
                             ? allpassScaleParameter->load() : 1.0f;
    const float allpassGain = allpassGainParameter != nullptr
                            ? allpassGainParameter->load() : 0.7f;
    const auto& delaySet = schroeder::allpassDelayPresets[static_cast<size_t> (selectedPreset)];
    graphics.setColour (juce::Colours::white.withAlpha (0.8f));
    graphics.setFont (9.0f);
    graphics.drawText ("Diffusion g = " + juce::String (allpassGain, 2),
                       ap.getX(), apY - 17, ap.getWidth(), 14, juce::Justification::centred);
    for (int index = 0; index < 4; ++index)
    {
        const int boxX = apStartX + index * (apWidth + apGap);
        const bool active = delaySet[static_cast<size_t> (index)] != 0;
        auto box = juce::Rectangle<float> (static_cast<float> (boxX),
                                           static_cast<float> (apY),
                                           static_cast<float> (apWidth), 34.0f);
        graphics.setColour (active ? juce::Colour (0xff343742) : juce::Colour (0xff25262d));
        graphics.fillRoundedRectangle (box, 4.0f);
        graphics.setColour (active ? activeColour : inactiveColour);
        graphics.drawRoundedRectangle (box, 4.0f, 1.0f);
        graphics.setColour (active ? juce::Colours::white : inactiveColour);
        graphics.setFont (11.0f);
        graphics.drawText (active ? "AP " + juce::String (index + 1) : "BYPASS",
                           box.toNearestInt(),
                           juce::Justification::centred, true);
        if (active)
        {
            const float leftDelayMs = static_cast<float> (delaySet[static_cast<size_t> (index)])
                                    * allpassScale * sampleRateScale * 1000.0f / sampleRate;
            const float rightDelayMs = leftDelayMs + 11.0f * sampleRateScale
                                                   * 1000.0f / sampleRate;
            auto delayBounds = juce::Rectangle<int> (boxX - 4, apY + 36, apWidth + 8, 24);
            graphics.setColour (juce::Colours::white.withAlpha (0.9f));
            graphics.setFont (8.0f);
            graphics.drawText ("L " + juce::String (leftDelayMs, 1),
                               delayBounds.removeFromTop (11), juce::Justification::centred, true);
            graphics.drawText ("R " + juce::String (rightDelayMs, 1) + " ms",
                               delayBounds, juce::Justification::centred, true);
        }
        else
        {
            graphics.setColour (inactiveColour);
            graphics.setFont (8.0f);
            graphics.drawText ("0 ms", boxX - 4, apY + 36, apWidth + 8, 22,
                               juce::Justification::centred, true);
        }
        if (index < 3)
            drawArrow (graphics, { box.getRight() + 1.0f, box.getCentreY() },
                       { box.getRight() + apGap - 1.0f, box.getCentreY() });
    }

    const float signalY = static_cast<float> (apY + 21);
    drawArrow (graphics, { static_cast<float> (sumX + 11), static_cast<float> (sumY) },
               { static_cast<float> (apStartX - 8), signalY });
    const auto mix = layout.mixStage;
    const float mixNodeX = static_cast<float> (mix.getX() + mix.getWidth() / 2);
    const float mixNodeY = static_cast<float> (apY + 21);
    drawArrow (graphics, { static_cast<float> (apStartX + 4 * apWidth + 3 * apGap),
                           signalY },
               { mixNodeX - 11.0f, mixNodeY });

    auto mixNode = juce::Rectangle<float> (mixNodeX - 11.0f, mixNodeY - 11.0f, 22.0f, 22.0f);
    graphics.setColour (panelColour);
    graphics.fillEllipse (mixNode);
    graphics.setColour (activeColour);
    graphics.drawEllipse (mixNode, 1.5f);
    graphics.setColour (juce::Colours::white);
    graphics.drawText ("+", mixNode.toNearestInt(), juce::Justification::centred, true);
    drawArrow (graphics, { mixNodeX + 11.0f, mixNodeY },
               { static_cast<float> (mix.getRight() + 10), mixNodeY });
    graphics.drawText ("OUTPUT", mix.getRight() + 9, static_cast<int> (mixNodeY - 13.0f),
                       getWidth() - mix.getRight() - 9, 26, juce::Justification::centred);

    juce::Path dryPath;
    const float dryY = static_cast<float> (comb.getBottom() - 13);
    dryPath.startNewSubPath (static_cast<float> (branchX + 3), static_cast<float> (diagramTop + rowHeight * 2));
    dryPath.lineTo (static_cast<float> (branchX + 3), dryY);
    dryPath.lineTo (mixNodeX, dryY);
    dryPath.lineTo (mixNodeX, mixNodeY + 12.0f);
    graphics.setColour (traceColour.withAlpha (0.75f));
    graphics.strokePath (dryPath, juce::PathStrokeType (1.5f));
    graphics.setColour (juce::Colours::white.withAlpha (0.7f));
    graphics.setFont (10.0f);
    graphics.drawText ("DRY BYPASS", branchX + 20, static_cast<int> (dryY - 18.0f), 90, 15,
                       juce::Justification::left);
}

void SchroederDiagramComponent::resized()
{
    const auto layout = getDiagramLayout();

    auto combControls = layout.combStage.withTrimmedTop (184).reduced (10, 0);
    combPresetLabel.setBounds (combControls.removeFromTop (18));
    combPresetBox.setBounds (combControls.removeFromTop (25));
    combControls.removeFromTop (3);
    const int combKnobWidth = combControls.getWidth() / 2;
    auto combFirst = combControls.removeFromLeft (combKnobWidth);
    combScaleLabel.setBounds (combFirst.removeFromTop (18));
    combScaleSlider.setBounds (combFirst);
    auto combSecond = layout.combStage.withTrimmedTop (230).reduced (10, 0)
                                      .withX (layout.combStage.getX() + 10 + combKnobWidth)
                                      .withWidth (combKnobWidth);
    combDecayLabel.setBounds (combSecond.removeFromTop (18));
    combDecaySlider.setBounds (combSecond);

    auto allpassControls = layout.allpassStage.withTrimmedTop (184).reduced (10, 0);
    allpassPresetLabel.setBounds (allpassControls.removeFromTop (18));
    allpassPresetBox.setBounds (allpassControls.removeFromTop (25));
    allpassControls.removeFromTop (3);
    const int apKnobWidth = allpassControls.getWidth() / 2;
    auto apFirst = allpassControls.removeFromLeft (apKnobWidth);
    allpassScaleLabel.setBounds (apFirst.removeFromTop (18));
    allpassScaleSlider.setBounds (apFirst);
    auto apSecond = layout.allpassStage.withTrimmedTop (230).reduced (10, 0)
                                       .withX (layout.allpassStage.getX() + 10 + apKnobWidth)
                                       .withWidth (apKnobWidth);
    allpassGainLabel.setBounds (apSecond.removeFromTop (18));
    allpassGainSlider.setBounds (apSecond);

    auto mixControls = layout.mixStage.withTrimmedTop (184).reduced (7, 0);
    dryWetLabel.setBounds (mixControls.removeFromTop (18));
    dryWetSlider.setBounds (mixControls);
}

void SchroederDiagramComponent::timerCallback()
{
    repaint();
}

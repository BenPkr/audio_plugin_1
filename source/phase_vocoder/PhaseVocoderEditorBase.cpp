#include "PhaseVocoderEditorBase.h"

#include <algorithm>

PhaseVocoderEditorBase::PhaseVocoderEditorBase (
    PhaseVocoderProcessorBase& processorToEdit,
    const juce::String& title,
    std::vector<juce::String> parameterIDs,
    std::function<void (const juce::File&)> fileDrop)
    : AudioProcessorEditor (&processorToEdit),
      audioProcessor (processorToEdit),
      spectrumPlot (processorToEdit.spectrumFifo, 4097),
      fileDropHandler (std::move (fileDrop))
{
    setName (title);
    addAndMakeVisible (spectrumPlot);

    for (const auto& parameterID : parameterIDs)
    {
        auto* parameter = audioProcessor.apvts.getParameter (parameterID);
        if (parameter == nullptr)
            continue;

        auto control = std::make_unique<Control>();
        control->label.setText (parameter->getName (32), juce::dontSendNotification);
        control->label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (control->label);

        if (dynamic_cast<juce::AudioParameterFloat*> (parameter) != nullptr)
        {
            control->type = Control::Type::slider;
            auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
            const auto range = ranged->getNormalisableRange();
            control->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            control->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 18);
            control->slider.setRange (range.start, range.end, range.interval);
            control->slider.setTextValueSuffix (" " + parameter->getLabel());
            addAndMakeVisible (control->slider);
            control->sliderAttachment =
                std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                    audioProcessor.apvts, parameterID, control->slider);
        }
        else if (dynamic_cast<juce::AudioParameterChoice*> (parameter) != nullptr)
        {
            control->type = Control::Type::combo;
            auto* choice = dynamic_cast<juce::AudioParameterChoice*> (parameter);
            control->comboBox.addItemList (choice->choices, 1);
            addAndMakeVisible (control->comboBox);
            control->comboAttachment =
                std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
                    audioProcessor.apvts, parameterID, control->comboBox);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (parameter) != nullptr)
        {
            control->type = Control::Type::toggle;
            control->toggle.setButtonText (parameter->getName (32));
            addAndMakeVisible (control->toggle);
            control->buttonAttachment =
                std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                    audioProcessor.apvts, parameterID, control->toggle);
        }
        else
        {
            controls.push_back (std::move (control));
            continue;
        }

        controls.push_back (std::move (control));
    }

    setSize (820, 560);
    startTimerHz (30);
}

void PhaseVocoderEditorBase::paint (juce::Graphics& graphics)
{
    graphics.fillAll (juce::Colour (0xff1e2229));
    graphics.setColour (juce::Colours::white);
    graphics.setFont (juce::FontOptions (19.0f));
    graphics.drawText (getName(), getLocalBounds().removeFromTop (34),
                       juce::Justification::centred, true);
}

void PhaseVocoderEditorBase::resized()
{
    auto bounds = getLocalBounds().reduced (16);
    bounds.removeFromTop (38);
    spectrumPlot.setBounds (bounds.removeFromTop (300));
    bounds.removeFromTop (12);

    if (controls.empty())
        return;

    const auto columnWidth = bounds.getWidth() / static_cast<int> (controls.size());
    for (auto& control : controls)
    {
        auto column = bounds.removeFromLeft (columnWidth);
        control->label.setBounds (column.removeFromTop (22));
        if (control->type == Control::Type::slider)
            control->slider.setBounds (column);
        else if (control->type == Control::Type::combo)
            control->comboBox.setBounds (column.removeFromTop (30));
        else
            control->toggle.setBounds (column.removeFromTop (30));
    }
}

void PhaseVocoderEditorBase::timerCallback()
{
    spectrumPlot.poll();
}

bool PhaseVocoderEditorBase::isInterestedInFileDrag (const juce::StringArray& files)
{
    return static_cast<bool> (fileDropHandler)
        && std::any_of (files.begin(), files.end(), [] (const juce::String& path)
        {
            const auto extension = juce::File (path).getFileExtension().toLowerCase();
            return extension == ".wav" || extension == ".aif" || extension == ".aiff";
        });
}

void PhaseVocoderEditorBase::filesDropped (const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused (x, y);
    if (fileDropHandler && ! files.isEmpty())
        fileDropHandler (juce::File (files[0]));
}

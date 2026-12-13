#include "TimeStretcherEditor.h"

TimeStretcherAudioProcessorEditor::TimeStretcherAudioProcessorEditor (
    TimeStretcherAudioProcessor& processorToEdit)
    : PhaseVocoderEditorBase (processorToEdit, "Time Stretcher",
        { TimeStretcherParameterIDs::stretchRatio, TimeStretcherParameterIDs::freeze,
          TimeStretcherParameterIDs::scrubPosition, TimeStretcherParameterIDs::phaseLock,
          TimeStretcherParameterIDs::capture },
        [&processorToEdit] (const juce::File& file)
        {
            juce::String error;
            if (! processorToEdit.loadAudioFile (file, error))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                         "Audio Load Failed", error);
        })
{
}

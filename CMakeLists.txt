# Example Audio Plugin CMakeLists.txt

# To get started on a new plugin, copy this entire folder (containing this file and C++ sources) to
# a convenient location, and then start making modifications.

# The first line of any CMake project should be a call to `cmake_minimum_required`, which checks
# that the installed CMake will be able to understand the following CMakeLists, and ensures that
# CMake's behaviour is compatible with the named version. This is a standard CMake command, so more
# information can be found in the CMake docs.

cmake_minimum_required(VERSION 3.22)

# The top-level CMakeLists.txt file for a project must contain a literal, direct call to the
# `project()` command. `project()` sets up some helpful variables that describe source/binary
# directories, and the current project version. This is a standard CMake command.

project(UNIVERSAL_COMB_FILTER VERSION 0.0.1)

include(CTest)

# If you've installed JUCE somehow (via a package manager, or directly using the CMake install
# target), you'll need to tell this project that it depends on the installed copy of JUCE. If you've
# included JUCE directly in your source tree (perhaps as a submodule), you'll need to tell CMake to
# include that subdirectory as part of the build.

# find_package(JUCE CONFIG REQUIRED)        # If you've installed JUCE to your system
# or
add_subdirectory(modules/JUCE)             # If you've put JUCE in a subdirectory called JUCE

# JUCE ships a graphical plug-in host in extras/. Adding it here gives us an `AudioPluginHost`
# target we can run straight from the IDE to load and test the plugin built by this project.
# If JUCE_BUILD_EXTRAS is ON, JUCE has already added this directory (along with the Projucer and
# the other extras) and adding it a second time is an error, so only add it ourselves if needed.

if(NOT TARGET AudioPluginHost)
    add_subdirectory(modules/JUCE/extras/AudioPluginHost)
endif()

juce_add_module(modules/phase_vocoder_core)
juce_add_module(modules/phase_vocoder_ui)

# If you are building a VST2, CMake needs to be told where to find the SDK on your
# system. This setup should be done before calling `juce_add_plugin`.

# juce_set_vst2_sdk_path(...)

# `juce_add_plugin` adds a static library target with the name passed as the first argument
# (UniversalCombFilter here). This target is a normal CMake target, but has a lot of extra properties set
# up by default. As well as this shared code static library, this function adds targets for each of
# the formats specified by the FORMATS arguments. This function accepts many optional arguments.
# Check the readme at `docs/CMake API.md` in the JUCE repo for the full list.

juce_add_plugin(UniversalCombFilter
        COMPANY_NAME "Parker_Audio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE pAud
        PLUGIN_CODE Ucbf
        FORMATS VST3 Standalone
        PRODUCT_NAME "Universal Comb Filter"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
)

target_include_directories(UniversalCombFilter PRIVATE source)

# `juce_generate_juce_header` will create a JuceHeader.h for a given target, which will be generated
# into your build tree. This should be included with `#include <JuceHeader.h>`. The include path for
# this header will be automatically added to the target. The main function of the JuceHeader is to
# include all your JUCE module headers; if you're happy to include module headers directly, you
# probably don't need to call this.

# juce_generate_juce_header(UniversalCombFilter)

# `target_sources` adds source files to a target. We pass the target that needs the sources as the
# first argument, then a visibility parameter for the sources which should normally be PRIVATE.
# Finally, we supply a list of source files that will be built into the target. This is a standard
# CMake command.

target_sources(UniversalCombFilter
    PRIVATE
        source/Parameters.h
        source/PluginProcessor.h
        source/PluginProcessor.cpp
        source/PluginEditor.h
        source/PluginEditor.cpp
        source/dsp/CombMath.h
        source/dsp/CombFilter.h
        source/dsp/CombFilter.cpp
        source/dsp/Modulator.h
        source/dsp/RingModulator.h
        source/dsp/RingModulator.cpp
        source/dsp/Tremolo.h
        source/dsp/Tremolo.cpp
        source/dsp/Phaser.h
        source/dsp/Phaser.cpp
        source/dsp/PhaserMath.h
        source/gui/AudioScopePlot.h
        source/gui/AudioScopePlot.cpp
        source/gui/FrequencyResponsePlot.h
        source/gui/FrequencyResponsePlot.cpp
        source/gui/PhaseResponsePlot.h
        source/gui/PhaseResponsePlot.cpp
        source/gui/PoleZeroPlot.h
        source/gui/PoleZeroPlot.cpp
        source/gui/ModulationSignalPlot.h
        source/gui/ModulationSignalPlot.cpp
        source/gui/PresetPanel.h
        source/gui/PresetPanel.cpp
)

# `target_compile_definitions` adds some preprocessor definitions to our target. In a Projucer
# project, these might be passed in the 'Preprocessor Definitions' field. JUCE modules also make use
# of compile definitions to switch certain features on/off, so if there's a particular feature you
# need that's not on by default, check the module header for the correct flag to set here. These
# definitions will be visible both to your code, and also the JUCE module code, so for new
# definitions, pick unique names that are unlikely to collide! This is a standard CMake command.

target_compile_definitions(UniversalCombFilter
    PUBLIC
        # JUCE_WEB_BROWSER and JUCE_USE_CURL would be on by default, but you might not need them.
        JUCE_WEB_BROWSER=0  # If you remove this, add `NEEDS_WEB_BROWSER TRUE` to the `juce_add_plugin` call
        JUCE_USE_CURL=0     # If you remove this, add `NEEDS_CURL TRUE` to the `juce_add_plugin` call
        JUCE_VST3_CAN_REPLACE_VST2=0)
# If your target needs extra binary assets, you can add them here. The first argument is the name of
# a new static library target that will include all the binary resources. There is an optional
# `NAMESPACE` argument that can specify the namespace of the generated binary data class. Finally,
# the SOURCES argument should be followed by a list of source files that should be built into the
# static library. These source files can be of any kind (wav data, images, fonts, icons etc.).
# Conversion to binary-data will happen when your target is built.

# juce_add_binary_data(AudioPluginData SOURCES ...)

# `target_link_libraries` links libraries and JUCE modules to other libraries or executables. Here,
# we're linking our executable target to the `juce::juce_audio_utils` module. Inter-module
# dependencies are resolved automatically, so `juce_core`, `juce_events` and so on will also be
# linked automatically. If we'd generated a binary data target above, we would need to link to it
# here too. This is a standard CMake command.

target_link_libraries(UniversalCombFilter
    PRIVATE
        # AudioPluginData           # If we'd created a binary data target, we'd link to it here
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

juce_add_plugin(FeedforwardCompressor
        COMPANY_NAME "Parker_Audio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE pAud
        PLUGIN_CODE Ffcp
        FORMATS VST3 Standalone
        PRODUCT_NAME "Feedforward Compressor"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
)

target_include_directories(FeedforwardCompressor PRIVATE source/compressor)

target_sources(FeedforwardCompressor
    PRIVATE
        source/compressor/CompressorParameters.h
        source/compressor/CompressorProcessor.h
        source/compressor/CompressorProcessor.cpp
        source/compressor/CompressorEditor.h
        source/compressor/CompressorEditor.cpp
        source/compressor/dsp/Compressor.h
        source/compressor/dsp/Compressor.cpp
        source/compressor/dsp/CompressorMath.h
        source/compressor/gui/CompressorTransferCurve.h
        source/compressor/gui/CompressorTransferCurve.cpp
)

target_compile_definitions(FeedforwardCompressor
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(FeedforwardCompressor
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

juce_add_plugin(DownwardExpander
        COMPANY_NAME "Parker_Audio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE pAud
        PLUGIN_CODE Dwex
        FORMATS VST3 Standalone
        PRODUCT_NAME "Downward Expander"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
)

target_include_directories(DownwardExpander PRIVATE source/expander)

target_sources(DownwardExpander
    PRIVATE
        source/expander/ExpanderParameters.h
        source/expander/ExpanderProcessor.h
        source/expander/ExpanderProcessor.cpp
        source/expander/ExpanderEditor.h
        source/expander/ExpanderEditor.cpp
        source/expander/dsp/Expander.h
        source/expander/dsp/Expander.cpp
        source/expander/gui/ExpanderTransferCurve.h
        source/expander/gui/ExpanderTransferCurve.cpp
)

target_compile_definitions(DownwardExpander
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(DownwardExpander
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

juce_add_plugin(SchroederReverb
        COMPANY_NAME "Parker_Audio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE pAud
        PLUGIN_CODE Schr
        FORMATS VST3 Standalone
        PRODUCT_NAME "Schroeder Reverb"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
)

target_include_directories(SchroederReverb
    PRIVATE
        source/reverb
        modules/schroeder_reverb
)

target_sources(SchroederReverb
    PRIVATE
        modules/schroeder_reverb/schroeder_reverb.h
        modules/schroeder_reverb/schroeder_reverb.cpp
        modules/schroeder_reverb/dsp/SchroederFilters.h
        modules/schroeder_reverb/dsp/SchroederReverb.h
        source/reverb/ReverbParameters.h
        source/reverb/SchroederProcessor.h
        source/reverb/SchroederProcessor.cpp
        source/reverb/SchroederEditor.h
        source/reverb/SchroederEditor.cpp
        source/reverb/gui/SchroederDiagramComponent.h
        source/reverb/gui/SchroederDiagramComponent.cpp
)

target_compile_definitions(SchroederReverb
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SchroederReverb
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

juce_add_plugin(MoorerReverb
        COMPANY_NAME "Parker_Audio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE pAud
        PLUGIN_CODE Moor
        FORMATS VST3 Standalone
        PRODUCT_NAME "Moorer Reverb"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
)

target_include_directories(MoorerReverb
    PRIVATE
        source/moorer
        modules/moorer_reverb
)

target_sources(MoorerReverb
    PRIVATE
        modules/moorer_reverb/moorer_reverb.h
        modules/moorer_reverb/moorer_reverb.cpp
        modules/moorer_reverb/dsp/MoorerFilters.h
        modules/moorer_reverb/dsp/MoorerReverb.h
        source/moorer/MoorerParameters.h
        source/moorer/MoorerProcessor.h
        source/moorer/MoorerProcessor.cpp
        source/moorer/MoorerEditor.h
        source/moorer/MoorerEditor.cpp
        source/moorer/gui/MoorerDiagramComponent.h
        source/moorer/gui/MoorerDiagramComponent.cpp
)

target_compile_definitions(MoorerReverb
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MoorerReverb
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

juce_add_plugin(ConvolutionReverb
        COMPANY_NAME "Parker_Audio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE pAud
        PLUGIN_CODE Conv
        FORMATS VST3 Standalone
        PRODUCT_NAME "Convolution Reverb"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
)

target_include_directories(ConvolutionReverb
    PRIVATE
        source/convolution
        modules/convolution_reverb
)

target_sources(ConvolutionReverb
    PRIVATE
        modules/convolution_reverb/convolution_reverb.h
        modules/convolution_reverb/convolution_reverb.cpp
        modules/convolution_reverb/dsp/ConvolutionReverb.h
        source/convolution/ConvolutionParameters.h
        source/convolution/ConvolutionProcessor.h
        source/convolution/ConvolutionProcessor.cpp
        source/convolution/ConvolutionEditor.h
        source/convolution/ConvolutionEditor.cpp
        source/convolution/gui/ConvolutionDiagramComponent.h
        source/convolution/gui/ConvolutionDiagramComponent.cpp
)

target_compile_definitions(ConvolutionReverb
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ConvolutionReverb
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)


add_library(phase_vocoder_common STATIC
    source/phase_vocoder/PhaseVocoderProcessorBase.cpp
    source/phase_vocoder/PhaseVocoderEditorBase.cpp)
target_include_directories(phase_vocoder_common
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        source/phase_vocoder)
target_link_libraries(phase_vocoder_common
    PUBLIC
        juce::juce_audio_utils
        juce::juce_gui_extra
        phase_vocoder_core
        phase_vocoder_ui
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
target_compile_definitions(phase_vocoder_common
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

function(add_phase_vocoder_plugin target plugin_code product_name needs_midi plugin_dir source_stem)
    juce_add_plugin(${target}
        COMPANY_NAME "Parker_Audio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT ${needs_midi}
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE pAud
        PLUGIN_CODE ${plugin_code}
        FORMATS VST3 Standalone
        PRODUCT_NAME "${product_name}"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_include_directories(${target} PRIVATE
        source/phase_vocoder
        source/phase_vocoder/${plugin_dir})
    target_sources(${target} PRIVATE
        source/phase_vocoder/${plugin_dir}/${source_stem}Parameters.h
        source/phase_vocoder/${plugin_dir}/${source_stem}Processor.h
        source/phase_vocoder/${plugin_dir}/${source_stem}Processor.cpp
        source/phase_vocoder/${plugin_dir}/${source_stem}Editor.h
        source/phase_vocoder/${plugin_dir}/${source_stem}Editor.cpp)
    target_link_libraries(${target}
        PRIVATE
            phase_vocoder_common
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
    target_compile_definitions(${target}
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0)
endfunction()

add_phase_vocoder_plugin(PitchShifter PtSh "Pitch Shifter" FALSE pitch_shifter PitchShifter)
add_phase_vocoder_plugin(Robotizer Rbtz "Robotizer" TRUE robotizer Robotizer)
add_phase_vocoder_plugin(Whisperizer Whsp "Whisperizer" FALSE whisperizer Whisperizer)
add_phase_vocoder_plugin(SpectralDenoiser Denz "Spectral Denoiser" FALSE spectral_denoiser SpectralDenoiser)
add_phase_vocoder_plugin(SpectralMutator Mutr "Spectral Mutator" FALSE spectral_mutator SpectralMutator)

juce_add_plugin(TimeStretcher
    COMPANY_NAME "Parker Audio"
    BUNDLE_ID com.parkeraudio.phasevocoder.timestretcher
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE pAud
    PLUGIN_CODE TmSt
    FORMATS VST3 Standalone
    PRODUCT_NAME "Phase Vocoder Time Stretcher"
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)
target_include_directories(TimeStretcher PRIVATE
    source/phase_vocoder
    source/phase_vocoder/time_stretcher)
target_sources(TimeStretcher PRIVATE
    source/phase_vocoder/time_stretcher/TimeStretcherParameters.h
    source/phase_vocoder/time_stretcher/TimeStretcherProcessor.h
    source/phase_vocoder/time_stretcher/TimeStretcherProcessor.cpp
    source/phase_vocoder/time_stretcher/TimeStretcherEditor.h
    source/phase_vocoder/time_stretcher/TimeStretcherEditor.cpp)
target_link_libraries(TimeStretcher
    PRIVATE
        phase_vocoder_common
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
target_compile_definitions(TimeStretcher
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

juce_add_gui_app(PhaseVocoderWavStretcher
    COMPANY_NAME "Parker Audio"
    BUNDLE_ID com.parkeraudio.phasevocoderwavstretcher
    PRODUCT_NAME "Phase Vocoder WAV Stretcher"
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)
target_sources(PhaseVocoderWavStretcher
    PRIVATE
        source/phase_vocoder_renderer/Main.cpp
        source/phase_vocoder_renderer/MainComponent.h
        source/phase_vocoder_renderer/MainComponent.cpp)
target_link_libraries(PhaseVocoderWavStretcher
    PRIVATE
        phase_vocoder_core
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
target_compile_definitions(PhaseVocoderWavStretcher
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:PhaseVocoderWavStretcher,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:PhaseVocoderWavStretcher,JUCE_VERSION>")

juce_add_console_app(PhaseVocoderWavStretcherCli
    PRODUCT_NAME "Phase Vocoder WAV Stretcher CLI"
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)
target_sources(PhaseVocoderWavStretcherCli
    PRIVATE
        source/phase_vocoder_renderer/CommandLine.cpp)
target_link_libraries(PhaseVocoderWavStretcherCli
    PRIVATE
        phase_vocoder_core
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
target_compile_definitions(PhaseVocoderWavStretcherCli
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

if(BUILD_TESTING)
    add_executable(PhaseVocoderOfflineTests testing/test_offline_time_stretch.cpp)
    target_link_libraries(PhaseVocoderOfflineTests
        PRIVATE
            phase_vocoder_core
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME phase_vocoder_offline_time_stretch COMMAND PhaseVocoderOfflineTests)
endif()

if(APPLE)
    option(POTLAB_COPY_AFTER_BUILD "Copy built plugins to system plug-in folders" ON)
else()
    option(POTLAB_COPY_AFTER_BUILD "Copy built plugins to system plug-in folders" OFF)
endif()

juce_add_plugin(GuitarPot
    PRODUCT_NAME "GuitarPot"
    COMPANY_NAME "Syko"
    BUNDLE_ID "com.syko.guitarpot"
    PLUGIN_MANUFACTURER_CODE Syko
    PLUGIN_CODE GtPt
    FORMATS VST3 AU Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "GuitarPot needs audio input access to process DI guitar signals in Standalone mode."
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD ${POTLAB_COPY_AFTER_BUILD})

# The hover-help texts (a spreadsheet: key, place, ja, en, zh) are embedded into the plugin.
juce_add_binary_data(GuitarPotHelpData
    HEADER_NAME PotLabHelpData.h
    NAMESPACE BinaryData
    SOURCES help/help.csv)
set_target_properties(GuitarPotHelpData PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(GuitarPot PRIVATE
    ABState.cpp
    SkinSettings.cpp
    UpdateCheck.cpp
    ParamHistory.cpp
    Parameters.cpp
    Presets.cpp
    PluginProcessor.cpp
    PluginEditor.cpp
    gui/PotLabLookAndFeel.cpp
    gui/PotKnob.cpp
    gui/StratKnob.cpp
    gui/TeleKnob.cpp
    gui/SpeedKnob.cpp
    gui/TopHatKnob.cpp
    gui/GretschKnob.cpp
    gui/PositionSelector.cpp
    gui/ToneSwitch.cpp
    gui/SettingsTabs.cpp
    gui/GearSettingsPage.cpp
    gui/GearOverlay.cpp
    gui/GearInfoPages.cpp
    gui/GearHistoryPage.cpp
    gui/Help.cpp
    gui/ResponseData.cpp
    gui/ResponseGraph.cpp
    gui/WoodGrain.cpp
    gui/Tortoise.cpp
    gui/JazzmasterPlate.cpp
    gui/IoStrip.cpp)

target_compile_definitions(GuitarPot PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# Project warning level on our own sources only (the JUCE module sources compile into this target too).
set_source_files_properties(ABState.cpp SkinSettings.cpp UpdateCheck.cpp ParamHistory.cpp Presets.cpp Parameters.cpp PluginProcessor.cpp PluginEditor.cpp
    gui/PotLabLookAndFeel.cpp gui/PotKnob.cpp gui/StratKnob.cpp gui/TeleKnob.cpp gui/SpeedKnob.cpp gui/TopHatKnob.cpp gui/GretschKnob.cpp gui/PositionSelector.cpp gui/ToneSwitch.cpp gui/SettingsTabs.cpp gui/GearSettingsPage.cpp gui/GearOverlay.cpp gui/GearInfoPages.cpp gui/GearHistoryPage.cpp gui/Help.cpp gui/WoodGrain.cpp gui/Tortoise.cpp gui/JazzmasterPlate.cpp gui/ResponseData.cpp gui/ResponseGraph.cpp gui/IoStrip.cpp
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")

target_link_libraries(GuitarPot
    PRIVATE
        potlab_dsp
        GuitarPotHelpData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags)

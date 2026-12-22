# Mod8 VST3 plugin (JUCE 8, AGPLv3).
# Local compile checks only; release builds come later (with permission).

set(MOD8_PLUGIN_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/source/ParameterLayout.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/PluginState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/GlobalDefaults.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/FactoryLibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/PluginEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/Mod8LookAndFeel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/ParamKnob.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/Mappings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/MainPage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/LfoStrip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/EditPage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/OtherPages.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/ParamChoice.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/PatternEditors.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/SlotMenus.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/gui/PresetBrowser.cpp)

set(MOD8_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    MOD8_VERSION_STRING="${PROJECT_VERSION}")

juce_add_plugin(Mod8
    COMPANY_NAME "AATM"
    PLUGIN_MANUFACTURER_CODE Aatm
    PLUGIN_CODE Mod8
    PRODUCT_NAME "Mod8"
    VERSION ${PROJECT_VERSION}
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx)

target_sources(Mod8 PRIVATE ${MOD8_PLUGIN_SOURCES})
target_include_directories(Mod8 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source)
target_compile_definitions(Mod8 PUBLIC ${MOD8_JUCE_DEFINITIONS})
# Inter (SIL Open Font License 1.1, see resources/fonts/Inter-OFL.txt).
juce_add_binary_data(Mod8Fonts
    NAMESPACE Mod8Fonts
    HEADER_NAME Mod8Fonts.h
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/Inter-Regular.ttf
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/Inter-SemiBold.ttf)
set_target_properties(Mod8Fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)
# Factory presets and banks (round 20), made by tools/factory/make_factory.py.
juce_add_binary_data(Mod8Factory
    NAMESPACE Mod8Factory
    HEADER_NAME Mod8Factory.h
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/factory/global.json
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/factory/effect.json
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/factory/banks.json)
set_target_properties(Mod8Factory PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(Mod8
    PRIVATE mod8_dsp Mod8Fonts Mod8Factory juce::juce_audio_processors juce::juce_gui_basics juce::juce_data_structures juce::juce_opengl
    PUBLIC juce::juce_recommended_config_flags)
# (JUCE's warning preset is left out: it flags the DSP's deliberate exact
# float comparisons, e.g. "knob exactly 0 = bypass". mod8_dsp has its own
# strict warning set.)

# Offline tests of the plugin layer (state, presets, undo, MIDI, random).
if(MOD8_BUILD_TESTS)
    juce_add_console_app(mod8_plugin_tests PRODUCT_NAME "mod8_plugin_tests")
    target_sources(mod8_plugin_tests PRIVATE ${MOD8_PLUGIN_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/tests/PluginTests.cpp)
    target_include_directories(mod8_plugin_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source ${CMAKE_SOURCE_DIR}/tests)
    target_compile_definitions(mod8_plugin_tests PRIVATE ${MOD8_JUCE_DEFINITIONS} JucePlugin_Build_Standalone=0)
    target_link_libraries(mod8_plugin_tests
        PRIVATE mod8_dsp Mod8Fonts Mod8Factory juce::juce_audio_processors juce::juce_gui_basics juce::juce_data_structures juce::juce_opengl
        PUBLIC juce::juce_recommended_config_flags)
    add_test(NAME mod8_plugin_tests COMMAND mod8_plugin_tests)
endif()

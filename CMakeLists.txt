# Octo Punch: AU, VST3, CLAP and Standalone. Set up like Grid Theory and Again and Again. See BUILDING.md.
cmake_minimum_required(VERSION 3.22)
# Before project(), which otherwise fills these in with this machine's own and quietly drops the other half.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
endif()
# The one place the version lives. PATCH for fixes, MINOR for features, 1.0.0 only when released.
project(OctoPunch VERSION 0.1.0 LANGUAGES C CXX)   # C as well: juce_graphics has a C library in it

# Off in tools/package-macos.sh, so a release build never leaves copies that hide the installed plugin.
option(OP_COPY_PLUGIN_AFTER_BUILD "Copy the plugins to ~/Library/Audio/Plug-Ins after building" ON)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(FATAL_ERROR "JUCE 8 not found: link or clone it to ./JUCE")
endif()
add_subdirectory(JUCE EXCLUDE_FROM_ALL)

set(OP_FORMATS VST3 Standalone)
if(APPLE)
    list(PREPEND OP_FORMATS AU)
endif()

juce_add_plugin(OctoPunch
    COMPANY_NAME                "AMFAS"
    COMPANY_WEBSITE             "https://allmyfriendsaresynths.com"
    PRODUCT_NAME                "Octo Punch"
    DESCRIPTION                 "Eight samples. Eight arms. One drummer."
    BUNDLE_ID                   "com.amfas.octopunch"
    PLUGIN_MANUFACTURER_CODE    Amfs
    PLUGIN_CODE                 OctP
    FORMATS                     ${OP_FORMATS}
    IS_SYNTH                    TRUE
    IS_MIDI_EFFECT              FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    VST3_CATEGORIES             Instrument Drum Sampler
    COPY_PLUGIN_AFTER_BUILD     ${OP_COPY_PLUGIN_AFTER_BUILD})

target_sources(OctoPunch PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Mixer.cpp Source/Stage.cpp
    Source/Skin.cpp Source/Sheet.cpp Source/Fight.cpp Source/Engine.cpp
    Source/Launchpad.cpp Source/Builder.cpp Source/Sample.cpp Source/KitFile.cpp Source/Crate.cpp Source/FactoryKits.cpp
    Source/Chop.cpp Source/Chopper.cpp)
target_include_directories(OctoPunch PRIVATE Source)
juce_generate_juce_header(OctoPunch)
target_compile_features(OctoPunch PUBLIC cxx_std_17)
target_compile_definitions(OctoPunch PUBLIC JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(OctoPunch
    PRIVATE juce::juce_audio_utils juce::juce_cryptography
    PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

# CLAP, pinned to the commit Grid Theory uses.
include(FetchContent)
FetchContent_Declare(clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG        16e9d4ca7b1e86c76e04584b2c08e85a764bcda8)
FetchContent_MakeAvailable(clap-juce-extensions)
clap_juce_extensions_plugin(TARGET OctoPunch CLAP_ID "com.amfas.octopunch" CLAP_FEATURES instrument drum sampler stereo)

# JUCE signs the AU and VST3 for local use; the CLAP wrapper signs nothing.
if(APPLE)
    add_custom_command(TARGET OctoPunch_CLAP POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:OctoPunch_CLAP>" VERBATIM)
    if(OP_COPY_PLUGIN_AFTER_BUILD)
        add_custom_command(TARGET OctoPunch_CLAP POST_BUILD
            COMMAND /usr/bin/codesign --force --sign - "$ENV{HOME}/Library/Audio/Plug-Ins/CLAP/Octo Punch.clap" VERBATIM)
    endif()
endif()

# ---------- on demand: cmake --build build --target EngineTests ProcessorTests Snapshot ----------
foreach(tool IN ITEMS EngineTests:Tests/EngineTests.cpp ProcessorTests:Tests/ProcessorTests.cpp Snapshot:tools/ui-snapshot/Snapshot.cpp)
    string(REPLACE ":" ";" pair ${tool})
    list(GET pair 0 name)
    list(GET pair 1 file)
    add_executable(${name} EXCLUDE_FROM_ALL ${file})
    # links the very code the plugins link, so it must see it the same way
    target_include_directories(${name} PRIVATE Source $<TARGET_PROPERTY:OctoPunch,INCLUDE_DIRECTORIES>)
    target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:OctoPunch,COMPILE_DEFINITIONS>)
    target_link_libraries(${name} PRIVATE OctoPunch)
endforeach()

# Opens the built VST3 the way a DAW would: HostTests "build/OctoPunch_artefacts/Release/VST3/Octo Punch.vst3"
juce_add_console_app(HostTests PRODUCT_NAME HostTests)
set_target_properties(HostTests PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(HostTests PRIVATE Tests/HostTests.cpp)
juce_generate_juce_header(HostTests)
target_compile_features(HostTests PRIVATE cxx_std_17)
target_compile_definitions(HostTests PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(HostTests PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)

# Grid Theory's own sequencer playing Octo Punch, when its source is next door (or wherever OP_GRID_THEORY says).
set(OP_GRID_THEORY "${CMAKE_CURRENT_SOURCE_DIR}/../grid-theory" CACHE PATH "Grid Theory checkout, for GridTheoryTests")
if(EXISTS "${OP_GRID_THEORY}/Source/Sequencer.cpp")
    add_executable(GridTheoryTests EXCLUDE_FROM_ALL Tests/GridTheoryTests.cpp)
    foreach(f IN ITEMS Sequencer LFOEngine PatternHelpers MidiExport MidiTake SongTools InstrumentProfiles MidiImport AsHeard Generators NewMaterial Progression Breakery)
        target_sources(GridTheoryTests PRIVATE "${OP_GRID_THEORY}/Source/${f}.cpp")
    endforeach()
    target_include_directories(GridTheoryTests PRIVATE Source "${OP_GRID_THEORY}/Source" $<TARGET_PROPERTY:OctoPunch,INCLUDE_DIRECTORIES>)
    target_compile_definitions(GridTheoryTests PRIVATE $<TARGET_PROPERTY:OctoPunch,COMPILE_DEFINITIONS>)
    target_link_libraries(GridTheoryTests PRIVATE OctoPunch)
    target_compile_definitions(GridTheoryTests PRIVATE OP_GRID_THEORY_SOURCE="${OP_GRID_THEORY}/Source")
endif()

# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
# on a Mac: for Apple's own processors and Intel ones in the same file, from macOS 11 on. Nobody else looks at these two
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(Kickback VERSION 0.2.0)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")      # everything it needs is inside: nothing else to install
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# The bench, the drawing and the boxes around them are Deadbug's: the same files, built here with Source/Rig.h in place of its own
set(DEADBUG ${CMAKE_CURRENT_SOURCE_DIR}/../../deadbug/plugin/Source)
# The plain files also run on a computer without AVX2, which gets as far as a window that says what is missing. They come first, so that
# whatever they share with the fast ones (a string, a list) is taken from here
set(ENGINE ../../spice/Deck.cpp Source/Kit.cpp Source/Kits.cpp)
set(FAST ../../spice/Board.cpp Source/Engine.cpp)
if(MSVC)
    set_source_files_properties(${FAST} PROPERTIES COMPILE_OPTIONS "/O2;/arch:AVX2;/fp:precise;/fp:contract")
    set_source_files_properties(../../spice/Board.cpp PROPERTIES COMPILE_OPTIONS "/O2;/arch:AVX2;/fp:fast")      # the solver itself: no scalar checks for bad numbers in it
endif()
list(APPEND ENGINE ${FAST})
function(rosin_fast target)      # the other compilers want to be told for every file that sees a vector
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -fno-math-errno -ffp-contract=fast)
        if(APPLE)
            target_compile_options(${target} PRIVATE "SHELL:-Xarch_x86_64 -mavx2" "SHELL:-Xarch_x86_64 -mfma")
        elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
            target_compile_options(${target} PRIVATE -mavx2 -mfma)
        endif()
    endif()
endfunction()

file(GLOB DECKS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../decks/*.cir ${CMAKE_CURRENT_SOURCE_DIR}/../decks/places.txt)
foreach(pedal fuzz drive valve phase)
    list(APPEND DECKS ${CMAKE_CURRENT_SOURCE_DIR}/../../deadbug/decks/${pedal}.cir)
endforeach()
juce_add_binary_data(KickbackDecks HEADER_NAME Decks.h NAMESPACE Decks SOURCES ${DECKS})
set_target_properties(KickbackDecks PROPERTIES POSITION_INDEPENDENT_CODE ON)

# AU is Apple-only (Logic Pro needs it); VST3 everywhere else
if(APPLE)
    set(PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(PLUGIN_FORMATS VST3 Standalone)
endif()
set(WINDOW Source/PluginProcessor.cpp Source/PluginEditor.cpp ${DEADBUG}/Ui.cpp ${DEADBUG}/CircuitText.cpp ${DEADBUG}/Bench.cpp ${DEADBUG}/Bench3.cpp ${DEADBUG}/Drawing.cpp
    ../../drawing/Tidy.cpp ../../drawing/Schema.cpp ../../solid/Shapes.cpp ../../solid/Render.cpp)

juce_add_plugin(Kickback
    COMPANY_NAME "Rosin"
    PRODUCT_NAME "Kickback"
    PLUGIN_MANUFACTURER_CODE Rosn
    PLUGIN_CODE Kick
    FORMATS ${PLUGIN_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum)
target_sources(Kickback PRIVATE ${ENGINE} ${WINDOW})
rosin_fast(Kickback)
target_include_directories(Kickback PRIVATE Source)      # for Rig.h
target_compile_definitions(Kickback PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
# No juce_recommended_lto_flags here: with whole program optimisation, Microsoft's compiler makes the solver four times slower
target_link_libraries(Kickback
    PRIVATE KickbackDecks juce::juce_audio_utils juce::juce_opengl
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Offline check of the drums: pitch, length, level and speed
add_executable(DrumTest Tools/DrumTest.cpp ${ENGINE})
target_link_libraries(DrumTest PRIVATE KickbackDecks)
rosin_fast(DrumTest)

# Where the parts go on the bench (decks/places.txt is what it wrote)
add_executable(PlaceParts Tools/PlaceParts.cpp ../../spice/Deck.cpp)

# Offline check of the real plugin: a pretend host and mouse, patterns, saving, undo, and pictures of the window
juce_add_console_app(WindowTest PRODUCT_NAME "WindowTest")
target_sources(WindowTest PRIVATE Tools/WindowTest.cpp ${ENGINE} ${WINDOW})
rosin_fast(WindowTest)
target_include_directories(WindowTest PRIVATE Source)
target_compile_definitions(WindowTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Kickback" JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(WindowTest
    PRIVATE KickbackDecks juce::juce_audio_utils juce::juce_opengl
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The finished plugin file, loaded as a music program does it, against the same engine built in here
juce_add_console_app(HostTest PRODUCT_NAME "HostTest")
target_sources(HostTest PRIVATE Tools/HostTest.cpp ${ENGINE})
rosin_fast(HostTest)
target_compile_definitions(HostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(HostTest PRIVATE KickbackDecks juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags)

# The drums against ngspice, which has to be there already (see SpiceDrums.cpp)
add_executable(SpiceDrums Tools/SpiceDrums.cpp ${ENGINE})
target_link_libraries(SpiceDrums PRIVATE KickbackDecks)
rosin_fast(SpiceDrums)

# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
# on a Mac: for Apple's own processors and Intel ones in the same file, from macOS 11 on. Nobody else looks at these two
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(Deadbug VERSION 0.4.0)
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

# AU is Apple-only (Logic Pro needs it); VST3 everywhere else
if(APPLE)
    set(PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(PLUGIN_FORMATS VST3 Standalone)
endif()

set(DRAWING ../../drawing/Tidy.cpp ../../drawing/Schema.cpp)
# The plain files also run on a computer without AVX2, which gets as far as a window that says what is missing. They come first, so that
# whatever they share with the fast ones (a string, a list) is taken from here
set(ENGINE ../../spice/Deck.cpp Source/Boards.cpp Source/Presets.cpp)
set(FAST ../../spice/Board.cpp Source/Live.cpp Source/Engine.cpp)
set(SOLID ../../solid/Shapes.cpp ../../solid/Render.cpp)
set(WINDOW Source/Ui.cpp Source/CircuitText.cpp Source/Bench.cpp Source/Bench3.cpp Source/Drawing.cpp Source/Instruments.cpp Source/Curve.cpp ${DRAWING} ${SOLID})

# The solver works on four voices at once: with AVX2, which every PC since about 2014 has, or NEON, which is in every 64-bit ARM processor
if(MSVC)
    set_source_files_properties(${FAST} Source/Curve.cpp PROPERTIES COMPILE_OPTIONS "/O2;/arch:AVX2;/fp:precise;/fp:contract")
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
juce_add_binary_data(DeadbugDecks HEADER_NAME Decks.h NAMESPACE Decks SOURCES ${DECKS})
set_target_properties(DeadbugDecks PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(Deadbug
    COMPANY_NAME "Rosin"
    PRODUCT_NAME "Deadbug"
    PLUGIN_MANUFACTURER_CODE Rosn
    PLUGIN_CODE Dbug
    FORMATS ${PLUGIN_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

target_sources(Deadbug PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp ${ENGINE} ${WINDOW})
rosin_fast(Deadbug)
target_include_directories(Deadbug PRIVATE Source)      # for Rig.h: the bench asks for <Rig.h>, and every plugin has its own

target_compile_definitions(Deadbug PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# No juce_recommended_lto_flags here: with whole program optimisation, Microsoft's compiler makes the solver four times slower
target_link_libraries(Deadbug
    PRIVATE DeadbugDecks juce::juce_audio_utils juce::juce_opengl
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Offline check of the solver against sums done another way, and of the engine: tuning, false tones, bends, wild settings and speed
add_executable(RenderTest Tools/RenderTest.cpp ${ENGINE})
target_link_libraries(RenderTest PRIVATE DeadbugDecks)
rosin_fast(RenderTest)

# Offline check of the real plugin: a pretend host and mouse, saving, undo, levels, and pictures of the window
juce_add_console_app(ShotTest PRODUCT_NAME "ShotTest")
target_sources(ShotTest PRIVATE Tools/ShotTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp ${ENGINE} ${WINDOW})
rosin_fast(ShotTest)
target_include_directories(ShotTest PRIVATE Source)
target_compile_definitions(ShotTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Deadbug" JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ShotTest
    PRIVATE DeadbugDecks juce::juce_audio_utils juce::juce_opengl
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The finished plugin file, loaded the way a music program does it: is it as fast as the engine by itself?
juce_add_console_app(HostTest PRODUCT_NAME "HostTest")
target_sources(HostTest PRIVATE Tools/HostTest.cpp ${ENGINE})
rosin_fast(HostTest)
target_compile_definitions(HostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(HostTest PRIVATE DeadbugDecks juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags)

# The solver against ngspice, and against itself done with care. Only on Windows so far: it counts the processor's own ticks
if(MSVC)
    add_executable(SpiceCheck Tools/SpiceCheck.cpp ${ENGINE})
    target_link_libraries(SpiceCheck PRIVATE DeadbugDecks)
    target_compile_definitions(SpiceCheck PRIVATE SPICE_CLOCK)
endif()

# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
# on a Mac: for Apple's own processors and Intel ones in the same file, from macOS 11 on. Nobody else looks at these two
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(Kickback VERSION 0.1.0)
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

# Offline check of the drums: pitch, length, level and speed
add_executable(DrumTest Tools/DrumTest.cpp ${ENGINE})
target_link_libraries(DrumTest PRIVATE KickbackDecks)
rosin_fast(DrumTest)

# Where the parts go on the bench (decks/places.txt is what it wrote)
add_executable(PlaceParts Tools/PlaceParts.cpp ../../spice/Deck.cpp)

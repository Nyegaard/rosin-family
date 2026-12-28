// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Presets.h"
#include "Levels.h"
#include "Decks.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace db
{
enum { Saw, Square, Triangle, Sine }; enum { kLadder, kRubber, kScream, kHothouse, kUnrest, kOwnBoard, kHowl, kRasp, kSilk, kTide, kFrost, kPrism, kBriefcase, kQuake, kWalnut, kHalo, kCathedral, kCrossroads, kOrigami, kConcertina, kFirefly, kStinger, kVenetian, kBobbin, kLighthouse, kPendulum, kCarillon, kVesper, kTreadle, kGnat, kHoneycomb, kCarousel }; enum { Many, One, Sliding, Stack }; enum { NoPedal, Fuzz, Green, Valve, Phases }; enum { LTri, LSine, LSquare, LSawDown, LChance };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> all
    {
        // ---- the ladder
        { "Fresh Board", "The transistor ladder as drawn, with one saw. Start here, then solder something", BassLine,
            { { FineB, 6 }, { LevelB, 0.55 }, { Cutoff, 520 }, { Res, 0.38 }, { EnvCut, 2.6 }, { DecayF, 0.45 }, { SustainF, 0.18 }, { Drive, 0.5 } } },
        { "Copper Bass", "Two saws and a sub pushed hard into ten transistors. They lean, and that is the sound", BassLine,
            { { LevelA, 0.85 }, { LevelB, 0.75 }, { FineB, 8 }, { SubP, 0.7 }, { Drive, 0.85 }, { Cutoff, 210 }, { Res, 0.3 }, { EnvCut, 3.4 }, { DecayF, 0.28 }, { SustainF, 0.1 }, { DecayA, 0.5 }, { SustainA, 0.7 }, { ReleaseA, 0.12 }, { Mode, One }, { Tolerance, 0.3 }, { Room, 0.04 } } },
        { "Brass Tacks", "The filter opens a little after the note. Every voice has its own parts, so no two open alike", Chords,
            { { LevelB, 0.8 }, { FineB, 9 }, { Drive, 0.55 }, { Cutoff, 380 }, { Res, 0.16 }, { EnvCut, 3.1 }, { AttackF, 0.07 }, { DecayF, 0.7 }, { SustainF, 0.45 }, { AttackA, 0.02 }, { SustainA, 0.9 }, { ReleaseA, 0.3 }, { ReleaseF, 0.3 }, { Tolerance, 0.45 }, { Chorus, 0.25 }, { Room, 0.22 }, { VelCut, 1.4 } } },
        { "Solder Lead", "Saw against square, sliding, with the ladder close to singing along", Lead,
            { { WaveB, Square }, { LevelB, 0.7 }, { FineB, -7 }, { Drive, 0.8 }, { Cutoff, 900 }, { Res, 0.62 }, { EnvCut, 1.9 }, { DecayF, 0.8 }, { SustainF, 0.4 }, { Track, 0.7 }, { Mode, Sliding }, { Glide, 0.09 }, { LfoWave, LSine }, { LfoRate, 5.2 }, { LfoPitch, 0.12 }, { Echo, 0.28 }, { EchoBack, 0.35 }, { Room, 0.2 } } },
        { "Kettle", "No oscillator at all: a little noise wakes the filter, and its own howl is the note", Lead,
            { { LevelA, 0 }, { NoiseP, 0.24 }, { Cutoff, 261.63 }, { Track, 1 }, { Res, 0.97 }, { EnvCut, 0 }, { VelCut, 0 }, { Drive, 0.35 }, { AttackA, 0.03 }, { ReleaseA, 0.5 }, { Mode, Sliding }, { Glide, 0.07 }, { LfoWave, LSine }, { LfoRate, 4.6 }, { LfoCut, 0.02 }, { Echo, 0.35 }, { EchoTime, 0 }, { Room, 0.4 }, { RoomSize, 3 } } },
        { "Four Boards Wide", "One note on four boards that were never quite the same", Riff,
            { { LevelB, 0.7 }, { SemiB, -12 }, { Mode, Stack }, { Detune, 21 }, { Spread, 0.9 }, { Tolerance, 0.7 }, { Drive, 0.65 }, { Cutoff, 700 }, { Res, 0.28 }, { EnvCut, 2.4 }, { DecayF, 0.5 }, { SustainF, 0.3 }, { Room, 0.15 } } },
        { "Slow Dawn", "A pad that takes its time. The ladder opens over two seconds, each voice at its own pace", Chords,
            { { WaveB, Square }, { LevelB, 0.6 }, { FineB, 11 }, { LfoWidth, 0.5 }, { LfoRate, 0.35 }, { Cutoff, 260 }, { Res, 0.3 }, { EnvCut, 3 }, { AttackF, 2.2 }, { DecayF, 4 }, { SustainF, 0.6 }, { AttackA, 0.7 }, { SustainA, 0.9 }, { ReleaseA, 1.8 }, { ReleaseF, 1.8 }, { Tolerance, 0.6 }, { Chorus, 0.5 }, { Room, 0.45 }, { RoomSize, 4.5 } } },
        // ---- rubber
        { "Rubber Band", "The diode ladder and one saw, sliding. Turn Resonance and Cutoff while it plays; you know this one", BassLine,
            { { BoardP, kRubber }, { Drive, 0.45 }, { Cutoff, 330 }, { Res, 0.94 }, { EnvCut, 3.2 }, { DecayF, 0.24 }, { SustainF, 0 }, { ReleaseF, 0.1 }, { SustainA, 0.75 }, { ReleaseA, 0.05 }, { Track, 0.1 }, { VelCut, 1.8 }, { Mode, Sliding }, { Glide, 0.06 }, { Tolerance, 0.1 }, { Room, 0 } } },
        { "Rubber Burning", "The same with a square wave and two germanium transistors behind it", BassLine,
            { { BoardP, kRubber }, { WaveA, Square }, { Drive, 0.55 }, { Cutoff, 420 }, { Res, 1 }, { Shape, 0.7 }, { EnvCut, 3 }, { DecayF, 0.3 }, { SustainF, 0.05 }, { ReleaseA, 0.05 }, { VelCut, 2.2 }, { Mode, Sliding }, { Glide, 0.06 }, { PedalP, Fuzz }, { Amount, 0.7 }, { Tone, 0.7 }, { Echo, 0.16 }, { EchoTime, 3 }, { Room, 0.05 } } },
        { "Bounce House", "Short, round and springy: diodes pulling on each other's capacitors", Chords,
            { { BoardP, kRubber }, { WaveB, Triangle }, { LevelB, 0.6 }, { SemiB, 12 }, { Drive, 0.35 }, { Cutoff, 520 }, { Res, 0.72 }, { Shape, 0.4 }, { EnvCut, 2.8 }, { DecayF, 0.3 }, { SustainF, 0.02 }, { DecayA, 0.9 }, { SustainA, 0 }, { ReleaseA, 0.5 }, { Tolerance, 0.4 }, { Echo, 0.3 }, { Room, 0.22 } } },
        // ---- scream
        { "Scream Test", "Two bridges of diodes that can't keep up. Play softly and it hums, play hard and it doesn't", Lead,
            { { BoardP, kScream }, { Drive, 0.85 }, { LevelB, 0.5 }, { SemiB, -12 }, { Cutoff, 1100 }, { Res, 0.92 }, { EnvCut, 1.6 }, { DecayF, 0.6 }, { SustainF, 0.45 }, { Track, 0.6 }, { VelCut, 2 }, { VelAmp, 0.3 }, { Mode, Sliding }, { Glide, 0.05 }, { LfoWave, LSine }, { LfoRate, 5.6 }, { LfoPitch, 0.15 }, { Echo, 0.25 }, { Room, 0.18 } } },
        { "Tin Mouth", "The sound goes in between the two bridges, so only the middle comes out. A slow hand makes it talk", Riff,
            { { BoardP, kScream }, { WaveA, Square }, { Width, 0.3 }, { Shape, 0.5 }, { Drive, 0.7 }, { Cutoff, 800 }, { Res, 0.8 }, { EnvCut, 1 }, { LfoWave, LTri }, { LfoSync, 4 }, { LfoCut, 1.4 }, { Mode, One }, { Echo, 0.2 }, { Room, 0.12 } } },
        { "Frost on Wires", "Everything low is gone. What is left is thin, bright and a little sharp at the edges", Chords,
            { { BoardP, kScream }, { LevelB, 0.8 }, { FineB, 12 }, { Shape, 1 }, { Drive, 0.55 }, { Cutoff, 900 }, { Res, 0.45 }, { EnvCut, -0.8 }, { AttackA, 0.35 }, { SustainA, 1 }, { ReleaseA, 1.2 }, { Tolerance, 0.5 }, { Chorus, 0.6 }, { Room, 0.4 }, { RoomSize, 3.5 } } },
        // ---- hothouse
        { "Hothouse", "Ten radio valves on twelve hundred volts, warm and slow to give in", Chords,
            { { BoardP, kHothouse }, { LevelB, 0.75 }, { FineB, 7 }, { Drive, 0.6 }, { Cutoff, 620 }, { Res, 0.3 }, { EnvCut, 1.8 }, { AttackF, 0.03 }, { DecayF, 1.2 }, { SustainF, 0.4 }, { AttackA, 0.02 }, { ReleaseA, 0.5 }, { Tolerance, 0.5 }, { Room, 0.25 } } },
        { "Twelve Hundred Volts", "The same valves with everything turned up, and one more behind them", BassLine,
            { { BoardP, kHothouse }, { LevelB, 0.8 }, { SemiB, -12 }, { FineB, 4 }, { SubP, 0.5 }, { Drive, 1 }, { Cutoff, 260 }, { Res, 0.45 }, { EnvCut, 3 }, { DecayF, 0.35 }, { SustainF, 0.15 }, { Mode, One }, { PedalP, Valve }, { Amount, 0.6 }, { Tone, 0.5 }, { Room, 0.06 } } },
        { "Glass Flute", "A triangle and some breath through warm glass", Lead,
            { { BoardP, kHothouse }, { WaveA, Triangle }, { NoiseP, 0.26 }, { Drive, 0.5 }, { Cutoff, 700 }, { Track, 0.9 }, { Res, 0.5 }, { EnvCut, 0.6 }, { AttackA, 0.05 }, { ReleaseA, 0.25 }, { LfoWave, LSine }, { LfoRate, 4.9 }, { LfoPitch, 0.14 }, { LfoCut, 0.15 }, { Mode, Sliding }, { Glide, 0.04 }, { Echo, 0.22 }, { Room, 0.35 }, { RoomSize, 2.8 } } },
        { "Chapel Organ", "Squares an octave and a fifth apart, valves that hum along, a slow orange box", Chords,
            { { BoardP, kHothouse }, { WaveA, Square }, { WaveB, Square }, { SemiB, 19 }, { FineB, 2 }, { LevelB, 0.5 }, { SubP, 0.6 }, { Drive, 0.4 }, { Cutoff, 1500 }, { Res, 0.1 }, { EnvCut, 0 }, { SustainA, 1 }, { AttackA, 0.01 }, { ReleaseA, 0.15 }, { VelAmp, 0.1 }, { PedalP, Phases }, { Amount, 0.3 }, { PedalRate, 0.6 }, { Room, 0.4 }, { RoomSize, 3 } } },
        // ---- unrest
        { "One Clear Tone", "A circuit from 1983 that was built to be unpredictable, held just below the point where it is", Lead,
            { { BoardP, kUnrest }, { LevelA, 0 }, { Cutoff, 60 }, { Track, 0 }, { EnvCut, 0.6 }, { DecayF, 0.4 }, { SustainF, 0 }, { VelCut, 0.4 }, { Res, 0.9 }, { Drive, 0.4 }, { AttackA, 0.01 }, { ReleaseA, 0.4 }, { Mode, Sliding }, { Glide, 0.05 }, { WheelCut, 5 }, { Echo, 0.3 }, { Room, 0.3 } } },
        { "Growl Below", "Every note falls from weather into an octave below itself, and then into tune", BassLine,
            { { BoardP, kUnrest }, { LevelA, 0 }, { Octave, 1 }, { Cutoff, 70 }, { Track, 0 }, { EnvCut, 5.5 }, { DecayF, 0.4 }, { SustainF, 0.1 }, { VelCut, 1 }, { Res, 0.95 }, { Drive, 0.6 }, { SustainA, 0.8 }, { ReleaseA, 0.1 }, { Mode, One }, { Room, 0.08 } } },
        { "Double Scroll", "The circuit goes round one of two centres and changes its mind for no reason at all. Look at the scope", LongNote,
            { { BoardP, kUnrest }, { LevelA, 0 }, { Octave, 2 }, { Cutoff, 1300 }, { Track, 0 }, { EnvCut, 0 }, { Res, 0.9 }, { Drive, 0.5 }, { SustainA, 1 }, { AttackA, 0.05 }, { ReleaseA, 1 }, { LfoRate, 0.08 }, { LfoCut, 1.5 }, { WheelCut, 4 }, { PedalP, Green }, { Amount, 0.3 }, { Tone, 0.3 }, { Room, 0.35 }, { RoomSize, 4 } } },
        { "Taken by the Hand", "Chaos with a saw pulling at it: sometimes it follows, sometimes it doesn't", Riff,
            { { BoardP, kUnrest }, { LevelA, 0.9 }, { Shape, 0.35 }, { Octave, 1 }, { Cutoff, 300 }, { Track, 0 }, { EnvCut, 2.5 }, { DecayF, 0.5 }, { SustainF, 0.2 }, { Res, 0.9 }, { Drive, 0.5 }, { Mode, One }, { Echo, 0.2 }, { Room, 0.15 } } },
        // ---- power, weather, wear
        { "Nearly Flat", "Eight boards on one tired battery. Play a chord and hear it sink", Chords,
            { { LevelB, 0.75 }, { FineB, 7 }, { Drive, 0.5 }, { Cutoff, 1100 }, { Res, 0.35 }, { EnvCut, 1.6 }, { DecayF, 0.8 }, { SustainF, 0.4 }, { Battery, 0.62 }, { Supply, 0.85 }, { AttackA, 0.01 }, { ReleaseA, 0.5 }, { Echo, 0.2 }, { Room, 0.2 } } },
        { "Left in the Snow", "Minus thirty-five degrees. Germanium likes it, silicon goes stiff", Lead,
            { { WaveA, Square }, { LevelB, 0.7 }, { SemiB, 7 }, { FineB, 0 }, { Celsius, -35 }, { Drive, 0.7 }, { Cutoff, 1500 }, { Res, 0.4 }, { EnvCut, 1.2 }, { Mode, Sliding }, { Glide, 0.06 }, { PedalP, Fuzz }, { Amount, 0.85 }, { Tone, 0.45 }, { Echo, 0.25 }, { Room, 0.3 } } },
        { "Box of Leftovers", "Every part is up to a fifth off what it says. Turn the serial number for another box", Chords,
            { { LevelB, 0.7 }, { SemiB, 12 }, { FineB, 3 }, { Tolerance, 1 }, { Serial, 2203 }, { Drive, 0.55 }, { Cutoff, 750 }, { Res, 0.45 }, { EnvCut, 2 }, { DecayF, 0.5 }, { SustainF, 0.15 }, { DecayA, 1.4 }, { SustainA, 0.3 }, { ReleaseA, 0.8 }, { Chorus, 0.2 }, { Echo, 0.25 }, { Room, 0.25 } } },
        // ---- soldered
        { "Wire to the Pitch", "Wire 1 runs from the output to the pitch of oscillator A, so the sound tunes itself. Turn it slowly", Riff,
            { { Cutoff, 1400 }, { Res, 0.4 }, { EnvCut, 1.5 }, { DecayF, 0.5 }, { SustainF, 0.2 }, { Drive, 0.6 }, { Bend1, 0.72 }, { Mode, One }, { Echo, 0.18 }, { Room, 0.12 } }, "bend 1 R out cva 47k\n" },
        { "Light in the Loop", "An LED across the amplifier. It lights up on the loud parts, and holding them back is what you hear", BassLine,
            { { LevelB, 0.7 }, { FineB, 8 }, { SubP, 0.5 }, { Drive, 0.9 }, { Cutoff, 480 }, { Res, 0.75 }, { EnvCut, 2.6 }, { DecayF, 0.4 }, { SustainF, 0.2 }, { Mode, One }, { Bend1, 1 }, { Bend2, 0.8 }, { Room, 0.06 } }, "bend 1 D vcc p1 RED\nbend 2 C d1 mix 100n\n" },
        { "Crossed Wires", "The amplifier leaks back into the cutoff. Four voices disagree about it", Chords,
            { { LevelB, 0.7 }, { FineB, 10 }, { Drive, 0.5 }, { Cutoff, 900 }, { Res, 0.6 }, { EnvCut, 1.4 }, { DecayF, 1 }, { SustainF, 0.4 }, { Tolerance, 0.6 }, { ReleaseA, 0.9 }, { Bend1, 0.7 }, { LfoRate, 0.25 }, { LfoBend, 0.5 }, { Chorus, 0.3 }, { Room, 0.3 } }, "bend 1 R out cvf 47k\n" },
        { "Wheel of Misfortune", "Calm, until you raise the mod wheel: three wires come closer and closer", Sweep,
            { { BoardP, kScream }, { LevelB, 0.7 }, { FineB, 9 }, { Drive, 0.6 }, { Cutoff, 700 }, { Res, 0.5 }, { EnvCut, 0.5 }, { SustainA, 1 }, { AttackA, 0.05 }, { WheelBend, 1 }, { WheelCut, 1.5 }, { Echo, 0.2 }, { Room, 0.25 } }, "bend 1 R tap cva 33k\nbend 2 R y cvf 22k\nbend 3 C tap k 100n\n" },
        { "Bad Contact", "A wire that comes and goes, sixteen times a bar", Riff,
            { { BoardP, kRubber }, { WaveB, Square }, { LevelB, 0.6 }, { SemiB, -12 }, { Drive, 0.6 }, { Cutoff, 900 }, { Res, 0.7 }, { EnvCut, 1.5 }, { SustainF, 0.3 }, { Mode, One }, { LfoWave, LChance }, { LfoSync, 11 }, { LfoBend, 1 }, { Bend1, 0.8 }, { Bend2, 0.7 }, { Echo, 0.15 }, { Room, 0.08 } }, "bend 1 R out cvf 10k\nbend 2 R c1 0 220\n" },
        // ---- pedals
        { "Orange Box Keys", "A square wave, four field-effect transistors and a slow hand", Chords,
            { { WaveA, Square }, { Width, 0.42 }, { LevelB, 0.4 }, { SemiB, 12 }, { Cutoff, 1300 }, { Res, 0.12 }, { EnvCut, 1.6 }, { DecayF, 0.6 }, { SustainF, 0.1 }, { DecayA, 1.6 }, { SustainA, 0.25 }, { ReleaseA, 0.4 }, { PedalP, Phases }, { Amount, 0.55 }, { Tone, 0.9 }, { PedalRate, 0.4 }, { Room, 0.15 } } },
        { "Two Transistors, London", "A plain saw into the fuzz of 1966, and nothing else", Riff,
            { { Cutoff, 3500 }, { Res, 0.1 }, { EnvCut, 0.5 }, { Drive, 0.5 }, { Mode, Sliding }, { Glide, 0.04 }, { PedalP, Fuzz }, { Amount, 1 }, { Tone, 0.6 }, { Room, 0.12 } } },
        // ---- your own
        { "Ring of Diodes", "Not one of the ready boards but a text of forty lines. Press Circuit text to read it, or change it", Lead,
            { { BoardP, kOwnBoard }, { WaveA, Sine }, { WaveB, Sine }, { LevelB, 0.9 }, { SemiB, 7 }, { FineB, 0 }, { Shape, 0.7 }, { Drive, 0.7 }, { Cutoff, 2600 }, { Res, 0.2 }, { EnvCut, 0.8 }, { DecayA, 2 }, { SustainA, 0.35 }, { ReleaseA, 0.9 }, { Echo, 0.3 }, { EchoTime, 0 }, { Room, 0.4 }, { RoomSize, 3.5 } }, "", 1 },
        { "Your First Circuit", "Twenty parts of your own to start from. Press Circuit text, change a number, power on", BassLine,
            { { BoardP, kOwnBoard }, { LevelB, 0.6 }, { FineB, 6 }, { Drive, 0.5 }, { Shape, 0.8 }, { Cutoff, 420 }, { Res, 0.5 }, { EnvCut, 2.4 }, { DecayF, 0.35 }, { SustainF, 0.1 }, { Mode, One }, { Room, 0.06 } } },
        // ---- after real synths. The menu writes what each one is after beside its name
        { "Teeth of the Wolf", "Two saws into the later MS-20 filter, held just where its diodes start to bite", BassLine,
            { { BoardP, kHowl }, { LevelB, 0.7 }, { FineB, 7 }, { SubP, 0.4 }, { Drive, 0.7 }, { Cutoff, 260 }, { Res, 0.82 }, { EnvCut, 3 }, { DecayF, 0.3 }, { SustainF, 0.08 }, { ReleaseA, 0.08 }, { VelCut, 1.6 }, { Mode, One }, { Tolerance, 0.2 }, { Room, 0.05 } } },
        { "Patch Cord Lasso", "The howl itself, swung round by a slow hand. Turn Low to high while it goes", Lead,
            { { BoardP, kHowl }, { WaveA, Square }, { Width, 0.35 }, { Drive, 0.5 }, { Cutoff, 900 }, { Res, 0.95 }, { Shape, 0.3 }, { EnvCut, 1.8 }, { DecayF, 0.7 }, { SustainF, 0.35 }, { Track, 0.6 }, { Mode, Sliding }, { Glide, 0.07 }, { LfoWave, LSine }, { LfoRate, 0.6 }, { LfoCut, 0.7 }, { Echo, 0.28 }, { Room, 0.2 } } },
        { "Gravel Road", "The very first MS-20 filter, pushed until two transistors can no longer pretend to be resistors", Riff,
            { { BoardP, kRasp }, { LevelB, 0.8 }, { SemiB, -12 }, { FineB, 5 }, { Drive, 0.8 }, { Cutoff, 520 }, { Res, 0.72 }, { EnvCut, 2.4 }, { DecayF, 0.35 }, { SustainF, 0.15 }, { VelCut, 1.4 }, { Mode, One }, { Tolerance, 0.3 }, { Room, 0.1 } } },
        { "Grit and Glass", "The same filter from underneath: only the top gets through, and it scrapes", Chords,
            { { BoardP, kRasp }, { LevelB, 0.7 }, { FineB, 10 }, { Shape, 0.85 }, { Drive, 0.45 }, { Cutoff, 700 }, { Res, 0.6 }, { EnvCut, -1 }, { AttackA, 0.2 }, { SustainA, 1 }, { ReleaseA, 0.9 }, { Tolerance, 0.5 }, { Chorus, 0.4 }, { Room, 0.35 }, { RoomSize, 3 } } },
        { "Silk Thread", "One saw, one square, a little glide, and the 4072 all the way through", Lead,
            { { BoardP, kSilk }, { WaveB, Square }, { LevelB, 0.55 }, { FineB, -6 }, { Drive, 0.45 }, { Cutoff, 800 }, { Res, 0.6 }, { EnvCut, 2 }, { DecayF, 0.7 }, { SustainF, 0.4 }, { Track, 0.7 }, { Mode, Sliding }, { Glide, 0.06 }, { LfoWave, LSine }, { LfoRate, 5.4 }, { LfoPitch, 0.1 }, { Echo, 0.26 }, { Room, 0.22 } } },
        { "Odd Voyage", "The second oscillator starts over with the first and is pulled up a fifth: a hard, clear edge", Riff,
            { { BoardP, kSilk }, { WaveB, Saw }, { Sync, 1 }, { LevelA, 0.35 }, { LevelB, 0.9 }, { SemiB, 19 }, { Drive, 0.5 }, { Cutoff, 1100 }, { Res, 0.5 }, { EnvCut, 2.2 }, { DecayF, 0.4 }, { SustainF, 0.2 }, { Mode, One }, { Echo, 0.18 }, { Room, 0.12 } } },
        { "Tide Table", "Wide, slow chords through four even stages, with the sea behind them", Chords,
            { { BoardP, kTide }, { WaveB, Square }, { LevelB, 0.6 }, { SubP, 0.35 }, { FineB, 4 }, { LfoRate, 0.5 }, { LfoWidth, 0.45 }, { Drive, 0.4 }, { Cutoff, 480 }, { Res, 0.22 }, { EnvCut, 2 }, { AttackF, 0.5 }, { DecayF, 2 }, { SustainF, 0.5 }, { AttackA, 0.25 }, { SustainA, 0.95 }, { ReleaseA, 1.4 }, { ReleaseF, 1.4 }, { Tolerance, 0.4 }, { Chorus, 0.7 }, { Room, 0.35 }, { RoomSize, 3.5 } } },
        { "Low Water", "A square and its octave below, short and round", BassLine,
            { { BoardP, kTide }, { WaveA, Square }, { SubP, 0.8 }, { LevelA, 0.7 }, { Drive, 0.55 }, { Cutoff, 180 }, { Res, 0.45 }, { EnvCut, 3.2 }, { DecayF, 0.22 }, { SustainF, 0.05 }, { SustainA, 0.8 }, { ReleaseA, 0.07 }, { VelCut, 1.2 }, { Mode, One }, { Room, 0.03 } } },
        { "Minus Forty", "Two op-amps too slow for anything else, and a bass that doesn't mind the cold", BassLine,
            { { BoardP, kFrost }, { WaveB, Square }, { LevelB, 0.7 }, { FineB, -9 }, { Drive, 0.75 }, { Cutoff, 230 }, { Res, 0.8 }, { EnvCut, 3.3 }, { DecayF, 0.26 }, { SustainF, 0.1 }, { ReleaseA, 0.06 }, { VelCut, 1.8 }, { Mode, One }, { Tolerance, 0.4 }, { Celsius, -20 }, { Room, 0.06 } } },
        { "Breath on the Window", "The middle of the sound only, and a filter that has begun to sing over it", Lead,
            { { BoardP, kFrost }, { NoiseP, 0.15 }, { Shape, 0.8 }, { Drive, 0.4 }, { Cutoff, 1046.5 }, { Track, 1 }, { Res, 0.93 }, { EnvCut, 0.4 }, { DecayF, 0.6 }, { SustainF, 0 }, { AttackA, 0.04 }, { ReleaseA, 0.5 }, { Mode, Sliding }, { Glide, 0.05 }, { Echo, 0.32 }, { EchoTime, 0 }, { Room, 0.38 }, { RoomSize, 3 } } },
        { "Three Ways In", "Low, band and high from the same two strings of diodes. The mod wheel opens it, Low band high turns it", Riff,
            { { BoardP, kPrism }, { LevelB, 0.7 }, { FineB, 8 }, { Shape, 0.5 }, { Drive, 0.55 }, { Cutoff, 700 }, { Res, 0.7 }, { EnvCut, 1.8 }, { DecayF, 0.35 }, { SustainF, 0.2 }, { LfoWave, LTri }, { LfoSync, 4 }, { LfoCut, 0.8 }, { Mode, One }, { Echo, 0.2 }, { Room, 0.14 } } },
        { "Red Shift", "The low way in, two saws a fifth apart, leaving slowly", Chords,
            { { BoardP, kPrism }, { LevelB, 0.6 }, { SemiB, 7 }, { FineB, 3 }, { Drive, 0.45 }, { Cutoff, 886 }, { Track, 1 }, { Res, 0.45 }, { EnvCut, 1.6 }, { AttackF, 0.02 }, { DecayF, 1.6 }, { SustainF, 0.15 }, { AttackA, 0.01 }, { DecayA, 2.5 }, { SustainA, 0.5 }, { ReleaseA, 1.1 }, { Tolerance, 0.45 }, { Chorus, 0.3 }, { Room, 0.3 } } },
        { "Numbers Station", "A lonely sine, a ladder of diodes and somebody reading out figures far away", Lead,
            { { BoardP, kBriefcase }, { WaveA, Sine }, { WaveB, Square }, { LevelB, 0.3 }, { SemiB, 12 }, { NoiseP, 0.12 }, { Drive, 0.4 }, { Cutoff, 1200 }, { Res, 0.72 }, { Track, 0.5 }, { EnvCut, 0.8 }, { DecayF, 0.5 }, { SustainF, 0.2 }, { LfoWave, LChance }, { LfoRate, 6 }, { LfoCut, 0.5 }, { Mode, Sliding }, { Glide, 0.03 }, { AttackA, 0.02 }, { ReleaseA, 0.2 }, { Echo, 0.34 }, { Room, 0.4 }, { RoomSize, 4 } } },
        { "Laboratory Bubbles", "Every rung leans on the next, so it doesn't sweep: it bubbles", Riff,
            { { BoardP, kBriefcase }, { WaveA, Saw }, { Drive, 0.5 }, { Cutoff, 420 }, { Res, 0.78 }, { EnvCut, 2.6 }, { DecayF, 0.16 }, { SustainF, 0.05 }, { VelCut, 1.8 }, { SustainA, 0.6 }, { ReleaseA, 0.2 }, { Mode, One }, { Echo, 0.24 }, { EchoTime, 3 }, { Room, 0.12 } } },
        { "Under the Floor", "The 808 bass drum, struck by every key and tuned to it. Decay is how long it rings", BassLine,
            { { BoardP, kQuake }, { LevelA, 0 }, { Cutoff, 60 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0 }, { Res, 0.8 }, { Shape, 0.4 }, { Drive, 0.6 }, { AttackA, 0.001 }, { DecayA, 4 }, { SustainA, 1 }, { ReleaseA, 0.12 }, { Mode, One }, { Room, 0 } } },
        { "Neighbours at Two", "The same drum left to ring for as long as it likes, with the click turned up", Riff,
            { { BoardP, kQuake }, { LevelA, 0 }, { Octave, -1 }, { Cutoff, 900 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0 }, { Res, 1 }, { Shape, 0.7 }, { Drive, 1 }, { AttackA, 0.001 }, { DecayA, 5 }, { SustainA, 1 }, { ReleaseA, 0.5 }, { Mode, One }, { PedalP, Valve }, { Amount, 0.4 }, { Tone, 0.5 }, { Room, 0.08 } } },
        { "Good Furniture", "Two saws and a square below, into the filter of the Minimoog. The bass that started it", BassLine,
            { { BoardP, kWalnut }, { LevelA, 0.8 }, { LevelB, 0.75 }, { FineB, 6 }, { SubP, 0.6 }, { Drive, 0.55 }, { Cutoff, 170 }, { Res, 0.36 }, { EnvCut, 3.3 }, { DecayF, 0.3 }, { SustainF, 0.1 }, { DecayA, 0.6 }, { SustainA, 0.75 }, { ReleaseA, 0.09 }, { VelCut, 1.2 }, { Mode, One }, { Tolerance, 0.2 }, { Room, 0.04 } } },
        { "Headphones in the Input", "The old trick: the way out patched back into the way in, until the filter growls at itself", Lead,
            { { BoardP, kWalnut }, { WaveB, Square }, { LevelB, 0.6 }, { FineB, -7 }, { Shape, 0.75 }, { Drive, 0.6 }, { Cutoff, 760 }, { Res, 0.55 }, { EnvCut, 1.8 }, { DecayF, 0.8 }, { SustainF, 0.45 }, { Track, 0.7 }, { Mode, Sliding }, { Glide, 0.08 }, { LfoWave, LSine }, { LfoRate, 5.3 }, { LfoPitch, 0.12 }, { Echo, 0.27 }, { Room, 0.2 } } },
        { "Ring Road", "The diode ring of the MS-50, round and round. Peak is where it starts to squeal", Riff,
            { { BoardP, kHalo }, { WaveB, Square }, { LevelB, 0.7 }, { SemiB, -12 }, { FineB, 4 }, { Drive, 0.6 }, { Cutoff, 480 }, { Res, 0.8 }, { EnvCut, 2.6 }, { DecayF, 0.28 }, { SustainF, 0.12 }, { VelCut, 1.6 }, { LfoWave, LTri }, { LfoSync, 4 }, { LfoCut, 0.7 }, { Mode, One }, { Echo, 0.18 }, { Room, 0.1 } } },
        { "Saint Elmo", "A blue flame at the top of the mast: the ring sings two octaves above every note of a soft chord", Chords,
            { { BoardP, kHalo }, { LevelB, 0.6 }, { FineB, 9 }, { Shape, 1 }, { Drive, 0.4 }, { Cutoff, 1046.5 }, { Track, 1 }, { Res, 0.82 }, { EnvCut, 0 }, { VelCut, 0 }, { LfoWave, LSine }, { LfoRate, 4.4 }, { LfoCut, 0.02 }, { AttackA, 0.18 }, { SustainA, 0.9 }, { ReleaseA, 1.2 }, { Tolerance, 0.1 }, { Chorus, 0.4 }, { Room, 0.38 }, { RoomSize, 3.5 } } },
        { "Rose Window", "Slow strings with three peaks wandering through them like coloured light over a floor", Chords,
            { { BoardP, kCathedral }, { LevelB, 0.8 }, { FineB, 9 }, { SemiB, 0 }, { SubP, 0.25 }, { Shape, 0.35 }, { Drive, 0.45 }, { Cutoff, 420 }, { Res, 0.55 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0.4 }, { LfoWave, LSine }, { LfoRate, 0.16 }, { LfoCut, 2.2 }, { AttackA, 0.5 }, { SustainA, 1 }, { ReleaseA, 1.8 }, { Tolerance, 0.5 }, { Chorus, 0.5 }, { Room, 0.5 }, { RoomSize, 5 } } },
        { "Talking Stones", "Every key flashes three lamps at once, and the peaks fall back only as fast as the light does", Riff,
            { { BoardP, kCathedral }, { WaveB, Square }, { LevelB, 0.7 }, { SemiB, -12 }, { FineB, 3 }, { Drive, 0.65 }, { Cutoff, 130 }, { Res, 0.7 }, { Track, 0.2 }, { EnvCut, 4.6 }, { DecayF, 0.12 }, { SustainF, 0.02 }, { VelCut, 1.8 }, { Mode, One }, { Echo, 0.22 }, { EchoTime, 3 }, { Room, 0.2 }, { RoomSize, 2.5 } } },
        { "Tuning Fork", "A little noise, and the state-variable filter whistling the tune by itself. Nothing cleaner on the bench", Lead,
            { { BoardP, kCrossroads }, { LevelA, 0 }, { NoiseP, 0.12 }, { Cutoff, 261.63 }, { Track, 1 }, { Res, 0.98 }, { EnvCut, 0 }, { VelCut, 0 }, { Drive, 0.4 }, { AttackA, 0.02 }, { ReleaseA, 0.7 }, { Mode, Sliding }, { Glide, 0.05 }, { LfoWave, LSine }, { LfoRate, 4.8 }, { LfoCut, 0.02 }, { Echo, 0.32 }, { EchoTime, 0 }, { Room, 0.42 }, { RoomSize, 3.5 } } },
        { "Hole in the Middle", "Both ends of the sound and none of what is between, with the gap moving slowly", Chords,
            { { BoardP, kCrossroads }, { WaveB, Square }, { LevelB, 0.7 }, { FineB, 10 }, { Shape, 0.5 }, { Drive, 0.5 }, { Cutoff, 900 }, { Res, 0.45 }, { Track, 0.3 }, { EnvCut, 0 }, { LfoWave, LTri }, { LfoRate, 0.22 }, { LfoCut, 1.8 }, { AttackA, 0.08 }, { SustainA, 0.95 }, { ReleaseA, 0.9 }, { Tolerance, 0.4 }, { Chorus, 0.25 }, { Room, 0.32 }, { RoomSize, 3 } } },
        { "Paper Crane", "A triangle folded six times, and unfolded again by the envelope. No filter anywhere", Lead,
            { { BoardP, kOrigami }, { WaveA, Triangle }, { Drive, 0.5 }, { Cutoff, 900 }, { Res, 0.15 }, { Track, 0 }, { EnvCut, 3.2 }, { AttackF, 0.01 }, { DecayF, 0.9 }, { SustainF, 0.25 }, { AttackA, 0.005 }, { DecayA, 1.6 }, { SustainA, 0.6 }, { ReleaseA, 0.35 }, { VelCut, 1.6 }, { Mode, Sliding }, { Glide, 0.04 }, { LfoWave, LSine }, { LfoRate, 5 }, { LfoPitch, 0.08 }, { Echo, 0.26 }, { Room, 0.24 } } },
        { "Fourteen Creases", "A sine on a slope, so that one side folds before the other. The lean is what makes it growl", BassLine,
            { { BoardP, kOrigami }, { WaveA, Sine }, { WaveB, Triangle }, { LevelB, 0.35 }, { SemiB, 12 }, { FineB, 0 }, { Drive, 0.6 }, { Cutoff, 260 }, { Res, 0.5 }, { Track, 0 }, { EnvCut, 4.6 }, { DecayF, 0.34 }, { SustainF, 0.12 }, { VelCut, 2 }, { SustainA, 0.85 }, { ReleaseA, 0.08 }, { Mode, One }, { Room, 0.04 } } },
        { "Squeezebox", "Two sines a fifth apart in the folds of eight transistors. Breathes in, breathes out", Chords,
            { { BoardP, kConcertina }, { WaveA, Sine }, { WaveB, Sine }, { LevelB, 0.5 }, { SemiB, 12 }, { FineB, 2 }, { Drive, 0.45 }, { Cutoff, 700 }, { Res, 0.25 }, { Track, 0 }, { EnvCut, 1.6 }, { AttackF, 0.5 }, { DecayF, 1.8 }, { SustainF, 0.5 }, { AttackA, 0.09 }, { SustainA, 0.9 }, { ReleaseA, 0.6 }, { LfoWave, LSine }, { LfoRate, 0.4 }, { LfoCut, 0.6 }, { Tolerance, 0.3 }, { Chorus, 0.35 }, { Room, 0.3 } } },
        { "Bent Spoon", "One sine, four folds and a hard touch: it talks back when you play louder", Riff,
            { { BoardP, kConcertina }, { WaveA, Sine }, { SubP, 0.15 }, { Drive, 0.6 }, { Cutoff, 420 }, { Res, 0.6 }, { Track, 0 }, { EnvCut, 3.8 }, { DecayF, 0.3 }, { SustainF, 0.1 }, { VelCut, 2.6 }, { SustainA, 0.8 }, { ReleaseA, 0.12 }, { Mode, One }, { Echo, 0.2 }, { Room, 0.12 } } },
        { "Struck Glass", "A flash of light and nothing else: the lamp goes out at once, the resistors take their time", Riff,
            { { BoardP, kFirefly }, { WaveA, Triangle }, { WaveB, Sine }, { LevelB, 0.7 }, { SemiB, 19 }, { FineB, 3 }, { Drive, 0.45 }, { Shape, 0.25 }, { Cutoff, 70 }, { Res, 0.35 }, { Track, 0.35 }, { EnvCut, 6.6 }, { DecayF, 0.16 }, { SustainF, 0 }, { ReleaseF, 0.05 }, { VelCut, 1.8 }, { DecayA, 2 }, { SustainA, 1 }, { ReleaseA, 0.9 }, { Echo, 0.3 }, { EchoTime, 3 }, { Room, 0.34 }, { RoomSize, 3 } } },
        { "Lamps in a Garden", "Soft chords behind a bulb that breathes. The quieter it gets, the darker it gets", Chords,
            { { BoardP, kFirefly }, { WaveB, Square }, { LevelB, 0.5 }, { FineB, 8 }, { SubP, 0.2 }, { Drive, 0.4 }, { Shape, 0.15 }, { Cutoff, 210 }, { Res, 0.55 }, { Track, 0.3 }, { EnvCut, 2.6 }, { AttackF, 0.25 }, { DecayF, 1.4 }, { SustainF, 0.45 }, { VelCut, 1.4 }, { LfoWave, LSine }, { LfoRate, 0.3 }, { LfoCut, 0.9 }, { AttackA, 0.05 }, { SustainA, 1 }, { ReleaseA, 1.6 }, { Tolerance, 0.5 }, { Chorus, 0.3 }, { Room, 0.42 }, { RoomSize, 4 } } },
        { "Black and Yellow", "The cheapest synth of its day in a very bad mood. It costs nothing to be this rude", BassLine,
            { { BoardP, kStinger }, { WaveB, Square }, { LevelB, 0.8 }, { SemiB, -12 }, { FineB, 5 }, { Drive, 0.75 }, { Cutoff, 210 }, { Res, 0.72 }, { EnvCut, 3.4 }, { DecayF, 0.22 }, { SustainF, 0.1 }, { VelCut, 1.6 }, { SustainA, 0.85 }, { ReleaseA, 0.07 }, { Mode, One }, { Room, 0.04 } } },
        { "Jam Jar", "The middle way out of the Wasp, buzzing against the glass", Lead,
            { { BoardP, kStinger }, { WaveA, Square }, { LevelB, 0.6 }, { FineB, -8 }, { Shape, 0.42 }, { Drive, 0.6 }, { Cutoff, 880 }, { Res, 0.8 }, { Track, 0.8 }, { EnvCut, 1.4 }, { DecayF, 0.5 }, { SustainF, 0.4 }, { Mode, Sliding }, { Glide, 0.05 }, { LfoWave, LTri }, { LfoRate, 6.2 }, { LfoPitch, 0.14 }, { LfoCut, 0.15 }, { Echo, 0.28 }, { Room, 0.2 } } },
        { "Slats", "One sine and five steps. As the envelope opens, they tip over one by one", Riff,
            { { BoardP, kVenetian }, { WaveA, Sine }, { Drive, 0.5 }, { Cutoff, 180 }, { Res, 0.25 }, { Track, 0 }, { EnvCut, 5 }, { DecayF, 0.4 }, { SustainF, 0.08 }, { VelCut, 2.2 }, { SustainA, 0.8 }, { ReleaseA, 0.15 }, { Mode, One }, { Echo, 0.24 }, { Room, 0.16 } } },
        { "West Coast Evening", "A slow tide through the blinds, into the lower of the two amplifiers and back", Lead,
            { { BoardP, kVenetian }, { WaveA, Sine }, { WaveB, Triangle }, { LevelB, 0.25 }, { SemiB, 12 }, { FineB, 2 }, { Shape, 0.3 }, { Drive, 0.4 }, { Cutoff, 520 }, { Res, 0.45 }, { Track, 0 }, { EnvCut, 1.4 }, { AttackF, 0.15 }, { DecayF, 1.2 }, { SustainF, 0.4 }, { LfoWave, LSine }, { LfoRate, 0.23 }, { LfoCut, 1.5 }, { AttackA, 0.02 }, { SustainA, 0.85 }, { ReleaseA, 0.5 }, { Mode, Sliding }, { Glide, 0.07 }, { Echo, 0.3 }, { Room, 0.35 }, { RoomSize, 3.5 } } },
        { "Copper Wire", "Two coils that would rather ring than behave. Low notes make them mutter", BassLine,
            { { BoardP, kBobbin }, { LevelB, 0.7 }, { FineB, 7 }, { SubP, 0.4 }, { Drive, 0.55 }, { Cutoff, 408 }, { Track, 1 }, { Res, 0.66 }, { EnvCut, 3 }, { DecayF, 0.26 }, { SustainF, 0.12 }, { VelCut, 1.4 }, { SustainA, 0.85 }, { ReleaseA, 0.08 }, { Mode, One }, { Room, 0.05 } } },
        { "Upstairs", "The lower half of the wave folded over the line, an octave up, and the coils singing along", Lead,
            { { BoardP, kBobbin }, { WaveA, Triangle }, { LevelB, 0.35 }, { SemiB, 7 }, { FineB, 0 }, { Shape, 0.85 }, { Drive, 0.65 }, { Cutoff, 1500 }, { Res, 0.825 }, { Track, 0.8 }, { EnvCut, 1.2 }, { DecayF, 0.7 }, { SustainF, 0.4 }, { Mode, Sliding }, { Glide, 0.06 }, { LfoWave, LSine }, { LfoRate, 5.1 }, { LfoPitch, 0.1 }, { Echo, 0.28 }, { Room, 0.25 } } },
        { "Lamp Room", "Slow chords in a clear light. The peak goes round once in seven seconds and never dazzles", Chords,
            { { BoardP, kLighthouse }, { LevelB, 0.75 }, { FineB, 8 }, { SubP, 0.15 }, { Shape, 0.18 }, { Drive, 0.45 }, { Cutoff, 720 }, { Res, 0.62 }, { Track, 0.4 }, { EnvCut, 0.8 }, { AttackF, 0.5 }, { DecayF, 1.6 }, { SustainF, 0.5 }, { LfoWave, LSine }, { LfoRate, 0.143 }, { LfoCut, 1.5 }, { AttackA, 0.09 }, { SustainA, 0.95 }, { ReleaseA, 1.2 }, { Tolerance, 0.4 }, { Chorus, 0.25 }, { Room, 0.34 }, { RoomSize, 3.5 } } },
        { "Keeper's Boots", "Down the iron stairs, two at a time: a saw and a square into the filter of the small Oberheim box", BassLine,
            { { BoardP, kLighthouse }, { WaveB, Square }, { LevelB, 0.7 }, { SemiB, -12 }, { FineB, 4 }, { Drive, 0.65 }, { Cutoff, 180 }, { Res, 0.58 }, { EnvCut, 3.6 }, { DecayF, 0.2 }, { SustainF, 0.08 }, { VelCut, 1.6 }, { DecayA, 0.5 }, { SustainA, 0.75 }, { ReleaseA, 0.08 }, { Mode, One }, { Room, 0.05 } } },
        { "Grandfather's Clock", "Little more than hiss goes in. The pendulum picks the note out of it and swings along", Riff,
            { { BoardP, kPendulum }, { Octave, 1 }, { LevelA, 0.12 }, { WaveA, Triangle }, { NoiseP, 0.9 }, { Drive, 0.55 }, { Cutoff, 261.63 }, { Track, 1 }, { Res, 0.9 }, { EnvCut, 0 }, { VelCut, 0 }, { DecayA, 0.9 }, { SustainA, 0 }, { ReleaseA, 0.7 }, { Tolerance, 0.1 }, { Echo, 0.26 }, { EchoTime, 3 }, { Room, 0.3 }, { RoomSize, 3 } } },
        { "Long Way Down", "A lead that leans over the edge, looks, and comes back. All of it is one peak on its way through the overtones", Lead,
            { { BoardP, kPendulum }, { LevelB, 0.65 }, { FineB, -7 }, { Shape, 0.35 }, { Drive, 0.5 }, { Cutoff, 1046.5 }, { Track, 1 }, { Res, 0.6 }, { EnvCut, 1 }, { AttackF, 0.02 }, { DecayF, 0.9 }, { SustainF, 0.2 }, { VelCut, 0.4 }, { Mode, Sliding }, { Glide, 0.07 }, { LfoWave, LSine }, { LfoRate, 5.2 }, { LfoPitch, 0.1 }, { SustainA, 0.9 }, { ReleaseA, 0.35 }, { Echo, 0.3 }, { Room, 0.26 }, { RoomSize, 2.6 } } },
        { "Six in the Evening", "Two sines, multiplied: the sum and the difference of them ring over the first one, and that is a bell. No filter anywhere", Riff,
            { { BoardP, kCarillon }, { WaveA, Sine }, { WaveB, Sine }, { LevelA, 0.8 }, { LevelB, 0.9 }, { SemiB, 22 }, { FineB, -31 }, { Drive, 0.4 }, { Cutoff, 260 }, { Res, 0.85 }, { Track, 0 }, { EnvCut, 5 }, { DecayF, 1.1 }, { SustainF, 0 }, { ReleaseF, 1 }, { VelCut, 1 }, { DecayA, 2.6 }, { SustainA, 0 }, { ReleaseA, 1.8 }, { Tolerance, 0.1 }, { Echo, 0.2 }, { EchoTime, 0 }, { Room, 0.42 }, { RoomSize, 4.5 } } },
        { "Rust", "A saw and a square that can't stand each other. The harder you play, the less is left of either", BassLine,
            { { BoardP, kCarillon }, { WaveA, Saw }, { WaveB, Square }, { LevelB, 0.85 }, { SemiB, 7 }, { FineB, 12 }, { SubP, 0.5 }, { Drive, 0.6 }, { Cutoff, 260 }, { Res, 0.85 }, { Track, 0 }, { EnvCut, 5 }, { DecayF, 0.3 }, { SustainF, 0.1 }, { VelCut, 2.4 }, { SustainA, 0.85 }, { ReleaseA, 0.08 }, { Mode, One }, { Echo, 0.14 }, { Room, 0.1 } } },
        { "Evening Service", "A choir made of two saws and fourteen peaks. Nobody is singing, and still they breathe", Chords,
            { { BoardP, kVesper }, { LevelB, 0.75 }, { SemiB, 12 }, { FineB, 5 }, { Drive, 0.3 }, { Cutoff, 1000 }, { Res, 0.55 }, { Shape, 0.5 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0 }, { AttackA, 0.28 }, { SustainA, 0.95 }, { ReleaseA, 1.3 }, { LfoWave, LSine }, { LfoRate, 5.4 }, { LfoPitch, 0.09 }, { Tolerance, 0.5 }, { Chorus, 0.55 }, { Room, 0.5 }, { RoomSize, 4.8 } } },
        { "Tall Men", "The same throat, twice as long, on the lower half of the keyboard. They hum while they carry something heavy", Riff,
            { { BoardP, kVesper }, { WaveB, Square }, { LevelB, 0.4 }, { SemiB, 12 }, { FineB, -4 }, { Drive, 0.45 }, { Cutoff, 620 }, { Res, 0.62 }, { Shape, 0 }, { Track, 0 }, { EnvCut, 0.5 }, { AttackF, 0.09 }, { DecayF, 0.5 }, { SustainF, 0.3 }, { VelCut, 0.5 }, { AttackA, 0.05 }, { SustainA, 0.9 }, { ReleaseA, 0.3 }, { Mode, Sliding }, { Glide, 0.08 }, { Tolerance, 0.4 }, { Chorus, 0.3 }, { Room, 0.34 }, { RoomSize, 3.6 } } },
        { "Heel and Toe", "The envelope has its foot on the pedal: every note says wah, the hard ones louder", Riff,
            { { BoardP, kTreadle }, { WaveA, Square }, { LevelB, 0.45 }, { WaveB, Saw }, { FineB, 4 }, { Drive, 0.4 }, { Cutoff, 460 }, { Res, 0.6 }, { Track, 0 }, { EnvCut, 2.1 }, { AttackF, 0.02 }, { DecayF, 0.24 }, { SustainF, 0.05 }, { VelCut, 1.2 }, { DecayA, 0.6 }, { SustainA, 0.55 }, { ReleaseA, 0.07 }, { Mode, One }, { Room, 0.08 } } },
        { "Lazy Foot", "Chords through a pedal that somebody rocks without thinking about it", Chords,
            { { BoardP, kTreadle }, { LevelB, 0.7 }, { FineB, 9 }, { Drive, 0.35 }, { Cutoff, 920 }, { Res, 0.5 }, { Track, 0 }, { EnvCut, 0.3 }, { VelCut, 0.4 }, { LfoWave, LSine }, { LfoRate, 0.9 }, { LfoCut, 1.0 }, { AttackA, 0.02 }, { SustainA, 0.9 }, { ReleaseA, 0.35 }, { Tolerance, 0.4 }, { Chorus, 0.3 }, { Room, 0.24 } } },
        { "Losing the Thread", "One long note. The mod wheel walks it from a clear tone over the edge, and out on the other side", Sweep,
            { { BoardP, kGnat }, { LevelA, 0.4 }, { Shape, 0 }, { Drive, 0.5 }, { Cutoff, 900 }, { Res, 0.5 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0 }, { WheelCut, 3.2 }, { AttackA, 0.02 }, { SustainA, 1 }, { ReleaseA, 0.6 }, { Echo, 0.24 }, { Room, 0.28 }, { RoomSize, 3 } } },
        { "Swatted", "A bass that starts every note in a rage and has calmed down before the next one", BassLine,
            { { BoardP, kGnat }, { LevelA, 0.7 }, { Shape, 0.1 }, { Drive, 0.65 }, { Cutoff, 420 }, { Res, 0.5 }, { Track, 0 }, { EnvCut, 1.9 }, { DecayF, 0.16 }, { SustainF, 0 }, { VelCut, 1.1 }, { SustainA, 0.85 }, { ReleaseA, 0.06 }, { Mode, One }, { Room, 0.05 } } },
        { "Fourteen Windows", "Somebody walks past them with a lamp. Slow chords, and only a few filters open at a time", Chords,
            { { BoardP, kHoneycomb }, { LevelB, 0.8 }, { FineB, 10 }, { SubP, 0.3 }, { Drive, 0.45 }, { Cutoff, 900 }, { Res, 0.62 }, { Shape, 0.45 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0 }, { LfoWave, LSine }, { LfoRate, 0.16 }, { LfoCut, 2.2 }, { AttackA, 0.12 }, { SustainA, 0.95 }, { ReleaseA, 1.1 }, { Tolerance, 0.4 }, { Chorus, 0.35 }, { Room, 0.36 }, { RoomSize, 3.8 } } },
        { "Bee Line", "Straight through the bank from the top to the bottom, one filter after the other, and it stings on the way", BassLine,
            { { BoardP, kHoneycomb }, { WaveB, Square }, { LevelB, 0.7 }, { SemiB, -12 }, { FineB, 5 }, { Drive, 0.7 }, { Cutoff, 130 }, { Res, 0.8 }, { Shape, 0.3 }, { Track, 0 }, { EnvCut, 4.6 }, { DecayF, 0.26 }, { SustainF, 0.06 }, { VelCut, 1.4 }, { SustainA, 0.85 }, { ReleaseA, 0.07 }, { Mode, One }, { Room, 0.06 } } },
        { "Sunday Organ", "Three plain waves, and the scanner at its deepest with the chorus on, as every organist leaves it", Chords,
            { { BoardP, kCarousel }, { WaveA, Triangle }, { LevelA, 0.8 }, { WaveB, Sine }, { LevelB, 0.75 }, { SemiB, 19 }, { FineB, 0 }, { SubP, 0.4 }, { Drive, 0.45 }, { Cutoff, 20000 }, { Res, 1 }, { Shape, 0.5 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0 }, { LfoWave, LSine }, { LfoRate, 6.87 }, { AttackA, 0.004 }, { SustainA, 1 }, { ReleaseA, 0.05 }, { Tolerance, 0.2 }, { Room, 0.3 }, { RoomSize, 2.8 } } },
        { "Last Ride Home", "A lead that sways like the seat you are on. The line is longer than Hammond's, and the arm goes slower", Lead,
            { { BoardP, kCarousel }, { LevelB, 0.6 }, { FineB, 6 }, { Drive, 0.6 }, { Cutoff, 9000 }, { Res, 0.35 }, { Shape, 0.85 }, { Track, 0 }, { EnvCut, 0 }, { VelCut, 0 }, { LfoWave, LSine }, { LfoRate, 4.3 }, { Mode, Sliding }, { Glide, 0.07 }, { AttackA, 0.01 }, { SustainA, 0.9 }, { ReleaseA, 0.3 }, { Echo, 0.3 }, { Room, 0.26 } } },
    };
    return all;
}
double levelOf (int i) { return i >= 0 && i < (int) std::size (kLevels) ? kLevels[i] : 0.0; }
Values valuesOf (int i) { Values v = defaults(); for (const auto& [p, x] : presets()[(size_t) i].values) v[(size_t) p] = (float) x; v[Volume] = (float) levelOf (i); return v; }
const char* ownText (int which) { static const std::string first (Decks::first_cir, (size_t) Decks::first_cirSize), ring (Decks::ring_cir, (size_t) Decks::ring_cirSize); return which == 1 ? ring.c_str() : first.c_str(); }

const std::vector<Note>& phraseOf (int p)
{
    static const auto all = []
    {
        std::array<std::vector<Note>, kPhrases> a;
        // four chords that lean on each other: Dm9, Bbmaj7, Fadd9, C over E
        const int chords[4][5] = { { 38, 57, 60, 64, 65 }, { 34, 57, 62, 65, 69 }, { 41, 55, 57, 60, 65 }, { 40, 55, 60, 62, 67 } };
        for (int c = 0; c < 4; ++c) for (int i = 0; i < 5; ++i) a[Chords].push_back ({ c * 4.0 + i * 0.02, 3.5, chords[c][i], i == 0 ? 0.85f : 0.68f + 0.04f * (float) (i % 3) });
        // sixteenths in D, with ties (they slide) and accents
        const struct { double at, len; int n; float v; } b[] { { 0, 0.4, 26, 0.95f }, { 0.5, 0.2, 26, 0.6f }, { 0.75, 0.3, 38, 0.8f }, { 1, 0.2, 26, 0.6f }, { 1.5, 0.3, 29, 0.75f }, { 1.75, 0.55, 31, 0.9f }, { 2.25, 0.2, 26, 0.6f }, { 2.5, 0.4, 38, 0.95f }, { 3, 0.3, 36, 0.7f }, { 3.25, 0.3, 33, 0.65f }, { 3.5, 0.55, 31, 0.8f } };
        const int down[4] { 0, 0, -4, -2 }; for (int bar = 0; bar < 4; ++bar) for (const auto& x : b) a[BassLine].push_back ({ bar * 4 + x.at, x.len, x.n + 12 + down[bar] + (x.n < 28 && bar == 3 && x.at > 3 ? 12 : 0), x.v });
        const struct { double at, len; int n; float v; } l[] { { 0, 1.55, 62, 0.85f }, { 1.5, 0.55, 65, 0.7f }, { 2, 1.55, 69, 0.9f }, { 3.5, 0.45, 67, 0.65f }, { 4, 1.05, 65, 0.8f }, { 5, 0.55, 64, 0.7f }, { 5.5, 2.2, 62, 0.8f }, { 8, 1.05, 60, 0.75f }, { 9, 0.55, 62, 0.7f }, { 9.5, 1.55, 65, 0.85f }, { 11, 0.95, 72, 0.95f }, { 12, 1.55, 70, 0.9f }, { 13.5, 0.55, 69, 0.75f }, { 14, 1.7, 67, 0.8f } };
        for (const auto& x : l) a[Lead].push_back ({ x.at, x.len, x.n, x.v });
        const struct { double at, len; int n; float v; } r[] { { 0, 0.6, 38, 0.95f }, { 0.75, 0.25, 38, 0.6f }, { 1.5, 0.45, 41, 0.85f }, { 2, 0.25, 43, 0.7f }, { 2.5, 0.25, 38, 0.6f }, { 3, 0.8, 45, 0.95f }, { 4, 0.6, 38, 0.9f }, { 4.75, 0.25, 50, 0.7f }, { 5.5, 0.45, 48, 0.8f }, { 6, 0.25, 45, 0.7f }, { 6.5, 0.9, 43, 0.9f } };
        for (int half = 0; half < 2; ++half) for (const auto& x : r) a[Riff].push_back ({ half * 8 + x.at, x.len, x.n - (half == 1 && x.at < 4 ? 4 : 0), x.v });
        a[LongNote].push_back ({ 0, 13.5, 38, 0.85f }); a[Sweep].push_back ({ 0, 14, 38, 0.85f }); a[Sweep].push_back ({ 0, 14, 45, 0.7f }); return a;
    }();
    return all[(size_t) std::clamp (p, 0, kPhrases - 1)];
}
float wheelAt (int phrase, double beat) { if (phrase != Sweep) return -1; const double b = std::fmod (beat, 16.0); return (float) (b < 2 ? 0 : b < 10 ? (b - 2) / 8 : b < 13 ? 1 - (b - 10) / 3 : 0); }
} // namespace db

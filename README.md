# Rosin

Instruments made of circuits. Not models of how a circuit sounds: the circuit itself, part by part, solved many thousand times a second
while you play. Take a resistor out and you hear what happens when that resistor is out.

[![Deadbug, with a filter after the MS-20 on its bench](deadbug/window3d.png)](deadbug/README.md)

[![Kickback, with the circuit of its bass drum](kickback/bench3d.png)](kickback/README.md)

| | |
|---|---|
| [Deadbug](deadbug/README.md) | An eight-voice synth soldered together in the air over a sheet of copper. Five boards of its own, twenty-six after circuits from real instruments, four pedals, and one you write yourself |
| [Kickback](kickback/README.md) | A drum machine: sixteen drums after the TR-808, seventy-seven after the Side Man, TR-77, CR-78, MFB-501, TR-606, TR-909, DR-110 and a Soviet drum synth, the Lell' UDS, each a circuit of its own, with wires between them if you like |
| [spice](spice) | The solver they share, and a bin of 86 real parts. Plain C++, no JUCE |
| [solid](solid) | Parts, wires and glass with depth, drawn by the graphics card. The shapes are after [Kelvin](https://github.com/hridaya423/kelvin). Needs JUCE only to reach OpenGL |
| [drawing](drawing) | Lays out and wires a circuit the way an engineer draws it, and edits it with your hands. Built on [Kelvin](https://github.com/hridaya423/kelvin). Plain C++, no JUCE |

## Get it

**[Releases](https://github.com/Nyegaard/rosin-family/releases)** has ready-made files of both instruments for Windows (VST3) and Mac (AU and VST3), and each as a program of its own, with a short text on where to put them.
The very newest is under [Actions](https://github.com/Nyegaard/rosin-family/actions/workflows/build.yml): open the top run with a green mark and scroll down to Artifacts. That needs a GitHub login.
Everything there is built and tested by GitHub from the code you see here. To build it yourself, see [Deadbug](deadbug/README.md#build-and-check) and [Kickback](kickback/README.md#build-and-check).

## Where the method comes from

SPICE was written at Berkeley around 1970 to check circuits before anyone soldered them. The solver here is new code, not Berkeley's,
but it works the same way and reads the same kind of text:

- every joint is an unknown voltage, and what flows in must flow out (nodal analysis)
- a capacitor or a coil becomes, for one short step, a resistor and a source (companion models, trapezoidal)
- transistors, diodes and valves are bent, so it guesses, straightens them at the guess, solves, and guesses again until nothing moves (Newton)
- the filter screen is what SPICE calls `.AC`

What is different: it only ever plays in time. It takes four voices at once (AVX2 on a PC, NEON on a newer Mac), and works out the parts that never change beforehand.
Circuits have been solved in real time in effects before (LiveSPICE for one). An instrument you can solder in while you play is the fun part here.

It has been checked against arithmetic (dividers, filters and resonances with a known answer) and against ngspice 47, the free modern SPICE, with the
same parts and the same model numbers. With the steps the synth plays with, the tone colour of all 36 steady circuits is within 0.4 dB of ngspice, and
with steps sixteen times finer the two waves lie 57 to 111 dB apart. Close to the point where a filter sings by itself, the last decimals decide: there
the colour is up to 6 dB off, and in Ladder and Briefcase a faint tone far below the rest is in one and not in the other. Two places couldn't be laid side by side,
because ngspice doesn't get through them: Concertina driven hard, and Rasp when it sings. The chaotic
board follows ngspice for the first moments and then goes its own way, as chaos does. Its tone colour over a longer stretch is as close to ngspice as ngspice
is to itself after a nudge of a thousandth when Cutoff is high; at low Cutoff it differs more (2.8 dB on average against 0.9).

Every part in the bin has been laid next to ngspice too, in a circuit of its own.

Left out on purpose: the transistors' own capacitance below 20 pF. Never done: laying it next to a real circuit on a real bench.

## Licence and thanks

Free software: the [GNU AGPL, version 3 or later](LICENSE), as is the open-source edition of [JUCE](https://juce.com), which it is built on.
The files in [drawing](drawing), and the shapes in [solid](solid), are under the [GNU GPL, version 3 or later](LICENSES/GPL-3.0-or-later.txt), because they stand on
[Kelvin](https://github.com/hridaya423/kelvin) by hridaya423, which in turn grew out of [KiCad](https://www.kicad.org). [NOTICE.md](NOTICE.md) says exactly
what comes from where. The music you make with it is yours.

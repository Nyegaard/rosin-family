# Kickback

A drum machine where all sixteen drums are real circuits, solved part by part while they play. They follow the drums of Roland's TR-808 from 1980,
and for every one of them you can choose the circuit of another machine instead: the Side Man (1959), the TR-77 (1972), the CR-78 (1978), the MFB-501 (around 1980), the TR-606 (1981), the TR-909 (1983), the DR-110 (1983) or the Lell' UDS (1987).
There are no samples in it: a hit pulls a transistor down for a thousandth of a second, or a radio valve for a fiftieth, and what you hear is what the rest of the board does about it.

![The bass drum, with two wires to other drums](bench.png)

## Try this first

- Press **Play**, and step through the kits with the arrows.
- **Click a drum's name** to hear it and to see its circuit. Everything on the bench can be dragged, swapped, cut and soldered, as on [Deadbug](../deadbug/README.md).
- On the bass drum, drag an orange capacitor by the big chip up or down: that is the pitch.
- **Right-click a joint** and choose *Take a wire from here to another drum*. Click the other drum, right-click a joint there and solder it. The kits **Crossed Wires** and **Sympathy** begin with a few.
- **Machines** puts up to four of them side by side, each with its own slightly wrong parts. **Serial no.** picks which ones.
- **Supply** and **Celsius** are for all the drums at once. Try half the voltage, or minus forty.

![The same board in 3D, while the kit plays](bench3d.png)

## The grid

- **Click** a step for a hit, drag to paint. **Shift-click** makes it accented, **Alt-click** soft.
- The **wheel** over a hit tunes that one hit, in semitones. **Right-click** it for how often it plays and how many hits are in it.
- **M** silences a drum, **Shift** and **M** all the others. **Right-click a drum's name** to fill, shift, copy or clear its steps.
- **A** to **H** are eight patterns, of up to 32 steps. **Keep these** holds on to them while you change kits.
- **Drag as notes** takes the pattern to your music program as MIDI.
- **Record** writes what you play on the keys into the pattern.
- Keys: **space** plays and stops, **up** and **down** choose a drum, **Ctrl+Z** and **Ctrl+Y** undo and redo, **Esc** drops a wire you are holding.

**Keys** says what notes mean: the General MIDI drum map, sixteen in a row, or one drum played by pitch. **Outputs** gives each drum a channel of its own.

## The drums

| Drum | What makes the sound |
|---|---|
| Bass drum, toms, congas | A bell: a few resistors and capacitors round an amplifier that is always about to sing |
| Snare | Two bells, and hiss through a gate |
| Rim shot, claves | Two short bells, cut off by a transistor |
| Hand clap | Hiss through a gate that opens three times in a row, and once more slowly for the room |
| Hats, cymbal, cow bell | Six square waves that never agree, through filters and gates. The six are shared, as on the original |
| Maracas | Hiss with everything low taken out |

**Next to a drum's name** you choose whose circuit it is. The TR-606 has a bass drum, snare, two toms, hats and a cymbal here; the TR-909 a bass drum, snare, three toms, rim shot and hand clap;
the little DR-110, which ran on four batteries, a bass drum, snare, hand clap, two hats and a cymbal.
The hats and cymbals of the TR-909 were recordings, not circuits, so they aren't here. The kits **Little Silver Box**, **Warehouse**, **Three Generations**, **Four Batteries** and **Night Bus** use them.

Three are older or odder. The **TR-77** makes nearly everything with a coil and a capacitor that are given a push: soft, dark and wooden. The **CR-78** has transistors that are a hair short of humming, and its metallic beat.
In the **MFB-501**, from Berlin, every drum is a sixth of a cheap chip that was meant to turn yes into no. What those machines had and the TR-808 didn't lives where there was room: tambourine under Hand Clap,
guiro and metallic beat under Open Hat, two pieces of wood under Rim Shot and Claves. The kits **Hotel Lounge**, **Slow Weather**, **Mirror Ball**, **Berlin Basement** and **Family Reunion** use them.

The oldest is the **Side Man**, a cabinet from 1959 and the first drum machine you could buy. Ten drums, all radio valves at 300 volts: seven are held a hair short of humming and get a push,
and brush, maracas and cymbal let hiss into a coil that another valve pulls at some fifteen times a second. The brush lives under Snare Drum and the temple blocks under the congas. The kits **Music Room, 1959** and **Grandfather Clock** use it.

The youngest is the **Lell' UDS**, the Soviet answer to the drum synths with the hexagons: a triangle that falls with its own loudness, let through by a pair of transistors. Two drawings of it exist, so it is in the menu twice, for the bass drum, the snare and the toms.
In the one built from single parts a resistor empties the envelopes and the drum fades in a curve; in the one with chips a transistor does it, and the drum fades in a straight line and stays longer. The kits **Discotheque, 1987** and **Palace of Culture** use them. Each of these drums keeps about a third of a core busy while it sounds, the snare close to half.

![The low tom of the Lell' UDS in 3D](lell.png)

The toms and the snare of the TR-909 are the most work: each keeps close to half a core busy while it sounds.

A **red dot** marks a knob the original doesn't have. The ones without a dot are its own, with the names they had.
**Dirt** is how much of a drum goes through the pedal, **Send** how much goes to echo and room.

![The snare drum as a drawing you can edit](drawing.png)

The closed hat stops the open one, as on the original. Here it does so a chunk of 32 samples late, so that the two can be worked out side by side.

## How close is it?

- Against **ngspice**, the free modern SPICE, with the same parts, the same hit and the same hiss: loudness is within 0.2 dB for twelve of the drums. As it plays, the closed hat is 0.7, the maracas 0.9
  and the hand clap 1.3 dB louder, and the claves 0.6 dB softer; with steps eight times finer all sixteen are within 0.2 dB. The waves then lie 26 to 64 dB apart, once the few op-amps the plugin takes for plain amplifiers are solved in full as well.
- The circuits after the **TR-606 and TR-909**, the same way: the TR-606's drums and the rim shot of the TR-909 lie 37 to 63 dB from ngspice with finer steps. In the
  bass drum, snare and toms of the TR-909 our oscillators run 0.5 to 1% higher than ngspice's, whose comparator is slower to turn round; the loudness is within 0.1 dB. The hand clap is 0.7 dB louder as it plays.
- The circuits after the **DR-110**: the bass drum lies 99 dB from ngspice with finer steps, the others, which are chopped up by hiss, 31 to 58 dB; the loudness is within 0.1 dB. Its drawing doesn't say how far apart
  the three claps are; ten milliseconds is a guess.
- The circuits after the **TR-77, CR-78 and MFB-501**: the drums that ring lie 40 to 89 dB from ngspice with finer steps and those made of hiss 29 to 54 dB, all but one within 0.1 dB in loudness. As it plays, a hat or a cymbal is up to 2 dB off.
  The CR-78's cow bell and the two guiros hum by themselves and are somewhere else in their round, so only their loudness can be compared: within 1.2 dB. Pitches and lengths of the TR-77 and the CR-78 were set against the tables in Roland's service notes.
- The circuits after the **Side Man**: the seven drums that ring lie 45 to 77 dB from ngspice with finer steps, brush and maracas 42 dB, and the cymbal, once both have been switched on for equally long, 43 dB; all within 0.1 dB in loudness.
- The circuits after the **Lell' UDS**: their oscillator never stops and slides all the time, so the waves drift apart, and pitch and loudness are compared instead: from 30 to 200 ms after a hit they are within 5 cents and 0.3 dB of ngspice's, which finds no way to begin with one of the ten, the high tom with chips.
- Against **a real one of any of these machines**: never done. The circuits are from published studies and values, and the loudness of the drums against each other was set by measurements.

## Build and check

`build.ps1` builds the VST3 and a program that runs by itself. The tests are built along with them:

| | |
|---|---|
| `DrumTest all` | Pitch, length, level and speed of each drum. `kits` does the kits, `sweep` how hard to soft sounds, `join bd.bt:lc.t:68k` what a wire does |
| `WindowTest <part>` | The plugin with a pretend host and mouse: `beat saving steps solder across outputs export storm pictures drawings round kits` |
| `HostTest <Kickback.vst3>` | The finished file, loaded as a music program does, and timed |
| `SpiceDrums <ngspice_con.exe> <folder>` | The drums against ngspice |

It needs a processor with AVX2 (most since 2013), or one of Apple's. On an eight-core PC from 2018 the busiest kit keeps up to three cores at work for about 40% of the time, a plain one for 20%.

What comes from where is in [NOTICE](../NOTICE.md). Roland and TR-808 are the names of their owner, who has nothing to do with this.

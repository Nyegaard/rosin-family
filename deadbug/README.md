# Deadbug

A synth where the filter, the mixer and the amplifier are real circuits: each voice is a board of its own with its own slightly wrong parts,
and you can put your hands in it. "Dead bug" is what people call a circuit soldered together in the air with the chips on their backs.
No board is etched for it: the whole sheet of copper underneath is ground, and only what belongs to ground is soldered down to it.

![The bench, with three wires soldered in](bench.png)

## Try this first

- Press **Play**. Then **drag a part up or down** on the bench. An orange capacitor is a good one.
- **Drag from one joint to another** and choose what to solder in. It gets a knob under **Your wires**, so the song can automate it.
- **Turn a potentiometer** on the bench: it is the same knob as the one on the panel, and both move. Right-click it for a larger or a smaller one.
- **Hold a joint** to put a finger on it. There is some hum in a finger.
- **Click a transistor, diode, valve or op-amp** for others from the bin. Germanium in the ladder, for instance.
- **Right-click a part** to cut it out. **Right-click a joint** to put the probe there, or to listen there instead of at the output.
- **As drawn** takes everything off again. **Undo** works for all of it.
- **3D** shows the bench with depth. Drag the copper to turn it, right-drag to move it, use the wheel to go closer. Valves glow, and the rings on a resistor change while you drag its value.
- **Drawing** shows the same circuit as a schematic you can rebuild.

The glow at every joint is its voltage: red above the copper, blue below, wider when it moves more.

![The same bench with depth: radio valves on twelve hundred volts](bench3d.png)

## The drawing

![The Scream board as a drawing](drawing.png)

Press **Drawing** and the board becomes a schematic, still playing. It lays itself out and leads its own wires.

- **Drag a part** and its wires follow. **R** turns it, **X** flips it, **Delete** takes it out.
- **Drag from the end of a wire or a leg** to another one to connect them. Let go in the open for a new part on the end.
- **Drag a part out of the tray** on the left. Dropped on a wire it goes into the wire; dropped anywhere else it waits with loose legs.
- **Drag a number** up or down, or double-click it and type. **Click a type** (2N3904, say) for the others in the bin.
- **Right-click** a wire to cut it. The yellow probe and the loudspeaker can be dragged to any wire.
- The wheel zooms, dragging the paper moves it, **Fit** shows all of it, **Tidy** lays it out afresh, **Volts** writes the voltages on, **Bigger** takes the whole window.

A change to one of the built-in boards becomes your own board, so the built-in ones stay as they are. The layout is kept with the circuit, as comments that start with `*~`.

## The bin

86 parts: 28 bipolar transistors (silicon and germanium), 17 field-effect transistors, 11 diodes, 6 LEDs, 8 valves, 11 op-amps, 3 amplifiers with a throttle (OTAs), one that compares currents, and a lamp that shines on a resistor (a vactrol). Their numbers are typical ones; [NOTICE](../NOTICE.md) says where they are from.

## The boards

| Board | What it is |
|---|---|
| Ladder | Ten transistors, four capacitors: the big modular sound of the late sixties |
| Rubber | The same idea with diodes: the small silver bass machine of 1982. Its resonance squelches and hardly ever sings by itself, as it should |
| Scream | Two bridges of diodes that can't keep up |
| Hothouse | The ladder built from radio valves on twelve hundred volts. As far as I know nobody has made one, and nobody should at home |
| Unrest | Chua's circuit, made in 1983 to be unpredictable. Cutoff takes it from a clear tone through octaves below it into chaos. Look at the scope as a **loop** |
| Your own | Text. Press **Circuit text**, change a number, **Power on**. Or drop in a `.cir` file |

Under **Real synths** are twenty-six more, after circuits out of real instruments. Each has a name of its own with the real one beside it, in this list and in the list of sounds:

![Howl, after the later MS-20 filter, in 3D](window3d.png)

| Board | After | What it is |
|---|---|---|
| Howl | KORG MS-20 filter, later version | Two transconductance amplifiers and six diodes that hold the howl back |
| Rasp | KORG MS-20 filter, first version | Two transistors that stand in as resistors. Its knob goes from low through a notch to high |
| Silk | ARP 4072 filter, 2600 and Odyssey | Four stages that work with currents instead of voltages |
| Tide | Roland's four-stage filters | Four transconductance amplifiers with a buffer each |
| Frostbite | Formanta Polivoks filter | Two op-amps so slow that they are the filter themselves |
| Prism | Steiner-Parker Synthacon filter | Two strings of diodes with three ways in: low, middle or high |
| Briefcase | EMS VCS3 and Synthi filter | A ladder of diodes where every rung leans on the next |
| Quake | Roland TR-808 bass drum | No oscillator: a click hits a filter that is always about to sing, and the key says how high |
| Walnut | Moog Minimoog filter | Ten transistors stacked in pairs, and a cable from the headphones back to the way in |
| Halo | KORG MS-50 filter | A ring of diodes that two amplifiers squeeze |
| Cathedral | KORG PS-3100 resonators | Three peaks moved by a lamp. They hurry up and stroll down |
| Crossroads | Shruthi's state-variable filter | Low, middle and top at once, each on its own wire |
| Origami | Serge wave multiplier, middle part | No filter: it folds the wave, six times in a row |
| Concertina | Lockhart's wave folder, 1973 | Two transistors a fold, four folds |
| Firefly | Buchla 292 lowpass gate | Two resistors in the dark with a lamp |
| Stinger | EDP Wasp filter | Logic chips bent into amplifiers because they were cheap |
| Venetian | Buchla 259 timbre circuit | Five amplifiers that tip over their rails one after the other |
| Bobbin | North Coast Synthesis Coiler | A filter with two real coils in it |
| Lighthouse | Oberheim SEM filter | One knob walks from the low end over the notch to the top. It rings for a long time and never whistles by itself |
| Pendulum | Aries AR-314 filter | Two integrators that swing for a long time once pushed |
| Carillon | Aries AR-315 balanced modulator | No filter: it multiplies oscillator A by oscillator B, which is how a bell is made. Turn up Level B |
| Vesper | Roland VP-330 choir | Seven pairs of peaks that never move, and a plain wave turns into people. Keep oscillator B an octave up |
| Treadle | Vox wah pedal | A coil, two transistors and a foot. Cutoff is the foot |
| Gnat | Two-transistor chaos circuit, 2015 | From a clear tone to no pattern at all, on one knob |
| Honeycomb | Moog 914 filter bank | Fourteen filters side by side that never move, and one hand that walks over their knobs |
| Carousel | Hammond vibrato scanner | Eighteen coils in a row and an arm that wanders along them. The LFO turns it |

**Their knobs** have the names they have on the original where those are different: on Quake, Cutoff is **Tone** and Resonance is **Decay**, on Howl it is **Peak**, on
Briefcase **Frequency** and **Response**. A red dot marks a knob the original doesn't have. **Drive** is one on every board but Quake, where it does what the accent did.
Your host still uses the names it always had, so nothing you automated moves.

| Quake | On the original | Here |
|---|---|---|
| Tone, Decay | The same two knobs | The potentiometers RV5 and RV6 |
| Level | A knob | Volume |
| Accent | One for all the drums | Drive |
| Pitch sinking as it dies | A fixed resistor | Sigh |
| Pitch | Fixed | The key |

They follow one circuit, not the whole synth: the oscillators, the mixer and the amplifier are Deadbug's. Their makers have nothing to do with them. [NOTICE](../NOTICE.md) says where every circuit comes from.

Behind them is one of four pedals, solved the same way: a germanium fuzz, a green overdrive, a valve stage and a four-stage phaser.

## Power and weather

**Supply** is the voltage they all run on: less of it and everything has less room. **Battery** makes it give in when much is played.
**Celsius** goes from the freezer to the oven. **Tolerance** is how far each part may be off what is printed on it, and **Serial no.** is which
parts you got: the same number is always the same instrument.

## What is solved and what isn't

Mixer, filter, resonance, amplifier and pedals are solved part by part. The oscillators, the noise, the envelopes, the chorus, the echo and the room are
ordinary sound code. The blue epoxy bricks on the bench are ideal amplifiers: they do one thing perfectly, which no real part does.

If a circuit blows up it is replaced with a fresh one, and the window counts them.

It needs a processor with AVX2 (made since about 2014). On an i7-9700K eight notes cost about 14 to 42% of one core, depending on the board. From the fifth voice on, a second core takes half of the work.
**Steps: Fine** is cleaner at the very top and costs nearly twice that.

## Writing a circuit

Start from **Your own** and change it. One part per line: name, joints, value. The first letter says what it is, and joint `0` is the copper.

```
Ra   osca a   10k                 a resistor from joint osca to joint a
C1   a    0   22n                 a capacitor     (p n u m k meg)
L1   a    b   100m                a coil
D1   a    0   1N4148              a diode
Q1   c b e    2N3904              a transistor: collector, base, emitter
J1   d g s    J201                a field-effect transistor (M1 the same)
X1   p g k    12AX7               a valve: plate, grid, cathode
X2   in+ in- v+ v- out  TL072     an op-amp
X3   in+ in- control v+ v- out  LM13700    one with a throttle: the current into control says how strongly it pushes
X4   in+ in- v+ v- out  LM3900    one that compares currents
E1   out 0  a b  10               ten times the voltage from a to b   (LIM= RO=)
G1   0 out  a b  1m               the same, but a current comes out
V1   vcc 0  12                    a voltage; I1 is a current
```

- **What the synth plugs in**: a V or an I whose value starts with `OSCA OSCB SUB NOISE` (sound), `AMP` (loudness envelope),
  `CUT` (cutoff, as a current), `KEY` (a push when a key goes down), `SUPPLY`, `LFO` (from -1 to 1, as fast as **LFO speed** says) or `HUM`
  (50 Hz from the mains). For example `Vosca osca 0 OSCA 5`.
- **Knobs** go in curly brackets: `{100+20k*(1-shape)}`. There are `cut res drive shape wheel`, and `amount tone` for pedals.
  A resistor with one of them in its value is a potentiometer on the bench. Two that share a joint, where one grows as the other shrinks, are its two halves.
- **`.out p n 0.25`** is where the sound comes out: between those two joints, a quarter as strong.
- **`.sense A joint`** makes that joint pitch: one volt is an octave. Also `B` and `CUT`. **`.tap Gout`** is the part whose lead **Listen here** moves.
- **`.tune 0.05u 1.2m`** says which currents `CUT` may carry. Deadbug tries them out and finds the one for each cutoff. Without it: 0.05u to 2m.
- **`.clock 62 30u`** makes the whole circuit run faster or slower with the key. As written it goes round 62 times a second, and no step is longer than 30u.
- **`.knob "Name" what it does`** names the Shape knob, and `.knob cut "Tone"` the others. **`.ours drive shape`** puts a red dot on those two: the original has none. `.model`, `.param` and `.subckt` work as in SPICE. `.tran` and the like are left out.
- **`;@ 40 20 1`** after a part puts it at that place on the bench (113 wide, 56 high), turned a quarter.

A mistake is answered with the line it is in and what is wrong with it. The boards themselves are in [decks](decks), written the same way.

## Sounds

85 of them, each about as loud as the others. Yours are saved in Documents/Rosin family/Deadbug presets.
Everything was tuned by measuring, not by listening. Ears outrank the numbers.

## Build and check

Windows, with Visual Studio 2022 or its build tools:

```powershell
.\plugin\build.ps1
```

Mac, with Xcode's free command line tools and CMake (VST3, AU and a program of its own, for Apple's processors and Intel in one):

```bash
cmake -S plugin -B plugin/build && cmake --build plugin/build --parallel
```

`RenderTest` checks the solver and the engine (`sums tuning clean bends rest hiss wild speed`), `SpiceCheck` lays every circuit next to ngspice (`SpiceCheck ngspice <ngspice_con.exe> <work folder>`, or `bin` for every part in the bin), and `ShotTest` the plugin and its window
(`playing storm jumps saving bench drawing hands text window shapes round pictures sheets boards`). `HostTest <Deadbug.vst3>` loads the finished file and checks that it is as fast as the engine by itself. All are built with `cmake --build plugin\build --config Release --target RenderTest` (or `ShotTest`, `HostTest`).

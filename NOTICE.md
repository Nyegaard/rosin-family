# Whose work is in here

Rosin is Copyright (C) 2026 Nyegaard, and free software. Unless a file says otherwise at its top it is under the
[GNU Affero General Public License, version 3 or later](LICENSE).

## Kelvin, and KiCad behind it

The files in [drawing](drawing), and `Shapes.h` and `Shapes.cpp` in [solid](solid), are under the
[GNU General Public License, version 3 or later](LICENSES/GPL-3.0-or-later.txt), because they stand on [Kelvin](https://github.com/hridaya423/kelvin), Copyright (C) 2026 the Kelvin authors:

| Here | Comes from Kelvin, at commit 8db0db8d386928904eb5a286b69a5334e600c4b8 |
|---|---|
| `drawing/Tidy.h`, `drawing/Tidy.cpp` | `crates/engine/src/core/sch_tidy/world.rs`, `layout.rs`, `layout/flank.rs`: how parts are placed and wires are led |
| `labelMarks` and `powerMarks` in `drawing/Schema.cpp` | `crates/engine/src/core/sch_tidy/shapes.rs`: how a name or a power symbol may stand on its wire |
| `solid/Shapes.h`, `solid/Shapes.cpp` | `crates/render/src/model3d/synth`: how resistors, capacitors, diodes, transistors and chips are built up, their measurements and colours, and the rings that tell a resistor's value. The radio valves, metal cans, sockets, blue bricks, solder and the probe are our own |
| The look of Deadbug's Drawing view | Its "Cold" colours, the small arcs where wires cross, and the "Connects" sign at the end of a wire |

They were translated from Rust to C++ on 25 December 2026 and changed since; the top of each file says what is new. Anything wrong with them
is ours, not theirs.

Kelvin is itself a derivative work of [KiCad](https://www.kicad.org) 10.0.8, Copyright (C) The KiCad Developers. None of the files used here is
one that Kelvin marks as translated from KiCad, but Kelvin would not exist without it, and neither would this.

KiCad is a registered trademark of LF Projects, LLC. Rosin and Deadbug are not affiliated with or endorsed by Kelvin, the KiCad project or LF Projects.

## What it is built with

- [JUCE](https://juce.com) 8.0.4, used under the GNU AGPL, version 3. It is downloaded when you build, and brings Steinberg's VST3 SDK, used under the GNU GPL, version 3.
  VST is a trademark of Steinberg Media Technologies GmbH.

## Where numbers and methods come from

- The method is that of SPICE, from the University of California, Berkeley. The solver in [spice](spice) is new code, not theirs.
- The valves follow Norman Koren's formula ("Improved vacuum tube models for SPICE simulations", 1996), and so do his numbers for the 12AX7, 12AU7 and 6DJ8.
- The OC44 is as measured by Holmes, Holters and van Walstijn ("Comparison of germanium bipolar junction transistor models for real-time circuit simulation", DAFx 2017).
- The other transistors, diodes, valves and op-amps have typical data-sheet numbers. Only some were looked up one by one, so corrections are welcome. A part from a drawer will differ anyway, and Tolerance is there for that.
- The chaotic board is Leon Chua's circuit.

### The boards after real synths

Twenty-six boards follow circuits from real instruments and studies: filters, wave folders, a ring modulator, a lowpass gate, resonators, a choir, a vibrato and one drum. The drawings are new: only what is connected to what, and the values, were taken over, and
each deck says at its top where from, and what in it is our own. The input mixer and the amplifier at the end are Deadbug's own, and here and there a value was
changed so that it plays in tune.

| Board | After | Source |
|---|---|---|
| Howl, Rasp | KORG MS-20, the later and the first filter | Tim Stinchcombe, [A Study of the Korg MS10 & MS20 Filters](http://www.timstinchcombe.co.uk/index.php?pge=korg), 2006 |
| Silk | ARP 4072, in the 2600 and the Odyssey | ARP's patent [US 4,011,466](https://patents.google.com/patent/US4011466A/en), long run out. What it leaves open is our own |
| Tide | The four-stage filters in Roland's polysynths | The SMR4 board by Émilie Gillet, [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/), in the [DIY archive](https://pichenettes.github.io/mutable-instruments-diy-archive/) |
| Frostbite | Formanta Polivoks, by Vladimir Kuzmin | The Polivoks board by Émilie Gillet, CC BY-SA 3.0, in the same place |
| Prism | Steiner-Parker Synthacon, by Nyle Steiner | Nyle Steiner's [own article](https://analoguerealities.com/wp-content/uploads/2014/12/N-Steiner-VCF-1974.pdf), Electronic Design 25, 6 December 1974 |
| Briefcase | EMS VCS3 and Synthi, by David Cockerell | The ladder: Tim Stinchcombe, [Analysis of the Moog Transistor Ladder and Derivative Filters](https://www.timstinchcombe.co.uk/synth/Moog_ladder_tf.pdf), 2008. What is round it is our own |
| Quake | Roland TR-808, the bass drum | Kurt James Werner, Jonathan S. Abel and Julius O. Smith, [A Physically-Informed, Circuit-Bendable, Digital Model of the Roland TR-808 Bass Drum Circuit](https://www.dafx14.fau.de/papers/dafx14_kurt_james_werner_a_physically_informed,_ci.pdf), DAFx 2014 |
| Walnut | Moog Minimoog | Moog's service manual, kept at [E-Music DIY](https://www.emusic-diy.org/schematics:filters). Facts only: no drawing or text from it is in here |
| Halo | KORG MS-50 | Korg's service drawing, in the same place. Facts only |
| Cathedral | KORG PS-3100, the resonators | Korg's service drawing, in the same place. Facts only |
| Crossroads | The state-variable filter for the Shruthi | The SVF board by Émilie Gillet, CC BY-SA 3.0, in the DIY archive above. OTAs stand in for its SSM2164 |
| Origami | Serge Wave Multipliers, the middle part, by Serge Tcherepnin | Fabián Esqueda, Henri Pöntynen, Julian D. Parker and Stefan Bilbao, [Virtual Analog Models of the Lockhart and Serge Wavefolders](https://www.mdpi.com/2076-3417/7/12/1328), Applied Sciences 7(12), 2017, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Concertina | R. Lockhart's frequency tripler of 1973, as a wave folder | The same study |
| Firefly | Buchla 292, by Don Buchla | Julian Parker and Stefano D'Angelo, [A Digital Model of the Buchla Lowpass-Gate](http://research.spa.aalto.fi/publications/papers/dafx13-lpg/DAFx2013-LPG.pdf), DAFx 2013. Facts only |
| Stinger | EDP Wasp | Lasse Köper, Martin Holters, Fabián Esqueda and Julian D. Parker, [A Virtual Analog Model of the EDP Wasp VCF](https://dafx2020.mdw.ac.at/proceedings/papers/DAFx20in22_paper_34.pdf), DAFx20in22, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Venetian | Buchla 259, the timbre circuit, by Don Buchla | Fabián Esqueda, Henri Pöntynen, Vesa Välimäki and Julian D. Parker, [Virtual Analog Buchla 259 Wavefolder](https://dafx.de/paper-archive/details/zmNQ8s5sZVhM_ObMB_D8tg), DAFx 2017. Facts only |
| Bobbin | MSK 009 Coiler, by Matthew Skala of [North Coast Synthesis](https://northcoastsynthesis.com) | [His manual](https://files.northcoastsynthesis.com/msk-009.pdf), Copyright Matthew Skala, GNU GPL version 3. So `deadbug/decks/bobbin.cir` is under the [GNU GPL, version 3](LICENSES/GPL-3.0-or-later.txt) and no later one |
| Lighthouse | Oberheim SEM, the filter | The circuit notes in [Highstead](https://github.com/idlefoundry/highstead) 0.1.3 by Idle Foundry, Apache License 2.0, which read Oberheim's drawings part by part. Facts only: none of its code or text is in here |
| Pendulum | Aries AR-314, a filter | Aries' [own drawing](https://www.emusic-diy.org/_media/schematics:filters:ar314.gif), kept at E-Music DIY. Facts only |
| Carillon | Aries AR-315, a balanced modulator | Aries' [own drawing](https://www.emusic-diy.org/_media/schematics:effects:ar315.gif), in the same place. The chip in it, the MC1595, is opened up after Motorola's data sheet. Facts only |
| Vesper | Roland VP-330, the human voice section | Roland's [service notes](https://www.synfo.nl/servicemanuals/Roland/VP-330_SERVICE_NOTES_2nd.pdf), second edition, 1980, kept at Synfo. Facts only: no drawing or text from it is in here |
| Treadle | The wah pedal of Vox | The factory's [drawing](https://www.synfo.nl/servicemanuals/Vox/VOX_WAHWAH-93_SCHEMATICS.pdf) of 1993, in the same place. Facts only |
| Gnat | A chaotic circuit of two transistors by Lars Keuninckx, Guy Van der Sande and Jan Danckaert, 2015 | [Chaotic-Circuits](https://github.com/Sariel-Hodisan/Chaotic-Circuits) by Sariel Hodisan, whose values these are, [CERN-OHL-P 2.0](https://ohwr.org/cern_ohl_p_v2.txt). The capacitors were made two hundred times bigger |
| Honeycomb | Moog 914 fixed filter bank | Moog's drawing, and the capacitors and resistors it leaves out as the author of [Analogue Realities](https://analoguerealities.com/projects/fixed-filter-bank-914/) worked them out. Facts only |
| Carousel | The vibrato scanner of the Hammond organs | Kurt James Werner, W. Ross Dunkel and François G. Germain, [A Computational Model of the Hammond Organ Vibrato/Chorus using Wave Digital Filters](https://dafx16.vutbr.cz/dafxpapers/38-DAFx-16_paper_54-PN.pdf), DAFx-16, 2016. Facts only |

### The drums in Kickback

Sixteen follow the drums of the Roland TR-808, seven those of the TR-606, seven those of the TR-909, six those of the Boss DR-110, thirteen those of the TR-77, fourteen those of the CompuRhythm CR-78, ten those of the MFB-501, ten those of the Wurlitzer Side Man and ten those of the Lell' UDS. The drawings are new here too: what is connected to what, and the values, were taken over, and the knobs with a red dot, the wires between
drums and the layout on the bench are our own.

| Drums of the TR-808 | Source |
|---|---|
| All | Connections, values and the pitches to aim for: Roland's TR-808 Service Notes, 15 June 1981. Facts only: no drawing or text from it is in here |
| All | Reiner Prokein, [yocto_tr808_ngspice](https://github.com/ReinerBforartists/yocto_tr808_ngspice), a netlist of the voices for ngspice, under the [MIT License](LICENSES/MIT-yocto_tr808_ngspice.txt). Read side by side with Roland's notes; where the two differ, Roland's value is used |
| Cymbal, hats, cow bell | Kurt James Werner, Jonathan S. Abel and Julius O. Smith, [The TR-808 Cymbal: a Physically-Informed, Circuit-Bendable, Digital Model](https://speech.di.uoa.gr/ICMC-SMC-2014/images/VOL_2/1453.pdf), ICMC 2014, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/): the frequencies of the square waves, and how the parts divide |
| Bass drum | The same authors' study from DAFx 2014, in the table above |

| Drums of the TR-606 and the TR-909 | Source |
|---|---|
| Bass drum, snare, toms, hats and cymbal of the TR-606 | [lemus](https://github.com/lemus-dev/lemus), by its contributors, GNU AGPL version 3: `machines/tr606/core/netlists/` `bd.cir`, `sd.cir`, `toms.cir`, `hats.cir`, `cy.cir`, `metal.cir`, `models.cir` |
| Bass drum, snare, toms, rim shot and hand clap of the TR-909 | The same project: `machines/tr909/core/netlists/` `bd.cir`, `sd.cir`, `lt.cir`, `mt.cir`, `ht.cir`, `tomnoise.cir`, `rs.cir`, `hc.cir`, `models.cir` |

Those fourteen decks (`kickback/decks/*6.cir` and `*9.cir`) were written anew for this solver in December 2026 from what lemus connects to what and the values it gives, which it read from Roland's
service notes, and changed where a knob was added. They stay under the GNU AGPL, version 3. Anything wrong with them is ours, not theirs.
The hats and cymbals of the TR-909 are recordings that belong to Roland, so they aren't here.

| Drums of the DR-110 | Source |
|---|---|
| Bass drum, snare, hand clap, hats and cymbal | Roland's service drawing of its [voicing board](https://www.emusic-diy.org/_media/schematics:drums:dr110b.gif), kept at E-Music DIY. Facts only: no drawing or text from it is in here |

The drawing leaves two things open, and the decks say what was put there: C29 in the snare has no value on it and got that of its neighbours, and how far apart the three claps are isn't written down, so it is ten milliseconds.
How hard you hit works at the trigger here; on the original an accent turned up the whole machine at its volume knob.

| Drums of the TR-77, the CR-78 and the MFB-501 | Source |
|---|---|
| Bass drum, snare, rim shot, hi-hat, cymbal, tambourine, guiro, cow bell, conga, two bongos, claves and maracas of the TR-77 | Roland's [service notes](https://www.synfo.nl/servicemanuals/Roland/ROLAND_TR-77_SERVICE_NOTES.pdf), 1976, kept at Synfo: the drawing, and the table of pitches and lengths. Facts only |
| The same drums of the CR-78, and its metallic beat | Roland's [service notes](https://www.synfo.nl/servicemanuals/Roland/ROLAND_CR-78_SERVICE_NOTES.pdf), 20 June 1979, in the same place. Facts only |
| Bass drum, snare, tom, two bongos, two pieces of wood, hi-hat and two cymbals of the MFB-501 | A [plan of it](https://www.synfo.nl/servicemanuals/BME/MFB-501_SCHEMATICS.jpg) drawn by hand, in the same place. Facts only |

None of the three had an accent for each drum, so how hard you hit works at the trigger. The transistors of the CR-78 and the TR-77 are a 2SC945 here, and the chip in the MFB-501 has typical numbers.
The drawing of the CR-78 gives two of its coils a colour and no size; they got that of the same coils in the TR-77.

| Drums of the Side Man | Source |
|---|---|
| Bass drum, two toms, two temple blocks, wood block, claves, maracas, brush and cymbal | Joseph H. Hearne, [US patent 3,358,069](https://patents.google.com/patent/US3358069A/en), Rhythm device, filed in 1961, granted to Wurlitzer in 1967 and expired: what is connected to what, and the values |
| Two capacitors of the cymbal | The same inventor's [US patent 3,317,649](https://patents.google.com/patent/US3317649A/en), Manual control of electronic percussion generator with organ, expired as well |

The patent gives no values for the second tom, the second temple block, the wood block and the claves, only their pitches, so their capacitors were chosen for those. It doesn't say how many volts the valves live on either; 300 is a guess.
Two resistors, a capacitor and a coil are printed ten or a thousand times too small or too large to work, and the decks say what was put there. The hiss came from a valve at 27 megahertz; here it comes from outside.
The cymbal's valve, a 6BA6, is two of Koren's triodes side by side, set to its data sheet, and two parts that share its current between plate and screen.

| Drums of the Lell' UDS, a Soviet drum synth of 1987 | Source |
|---|---|
| Bass drum, snare and three toms, built from single parts | A [drawing of it](http://www.ruskeys.net/pasp/leluds/c/udscxem.jpg) kept at ruskeys.net. Facts only |
| The same five with three chips | [Another drawing](http://www.ruskeys.net/pasp/leluds/c/leluds2.jpg) in the same place, scanned by Pedro Granja. Facts only |

It is one circuit with a panel full of knobs. For each drum the knobs that it doesn't need stay where they are, and what is behind the ones at nothing is left out: the hiss of the drum and the toms, the click of the snare, and a second, noisy click.
The hiss came from a chain of memory cells; here it comes from outside. The first drawing prints the envelopes' capacitors ten times too small for the knobs beside them. The second leaves many capacitors without a number, and the voltage that holds its decay knobs is a guess;
what is inside its chips is taken from the first one. How hard a pad pushes is a guess too, and in the second a diode keeps it below the supply. The transistors have typical numbers.

KORG, ARP, Roland, CompuRhythm, Boss, MFB, Vox, Hammond, Wurlitzer, EMS, Formanta, Lell', Steiner-Parker, Moog, Minimoog, Serge, Buchla, EDP, Oberheim, Aries and North Coast Synthesis are the names of their owners. They are here only to say what a circuit follows. None of them has anything to do with
Rosin, has approved it or has heard it, and none of these boards claims to sound the same as the instrument.
- Results are checked against [ngspice](https://ngspice.sourceforge.io). It isn't part of this repository.

Names of parts and makers are only there to say what a circuit resembles.

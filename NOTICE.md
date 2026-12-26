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

Eight boards follow filters (and one drum) from real instruments. The drawings are new: only what is connected to what, and the values, were taken over, and
each deck says at its top where from. The patents on them ran out long ago. The input mixer and the amplifier at the end are Deadbug's own, and here and there a value was
changed so that it plays in tune.

| Board | After | Source |
|---|---|---|
| Howl, Rasp | KORG MS-20, the later and the first filter | Tim Stinchcombe, [A Study of the Korg MS10 & MS20 Filters](http://www.timstinchcombe.co.uk/index.php?pge=korg), 2006 |
| Silk | ARP 4072, in the 2600 and the Odyssey | ARP's patent [US 4,011,466](https://patents.google.com/patent/US4011466A/en); values collected by [Yves Usson](http://yusynth.net) |
| Tide | The four-stage filters in Roland's polysynths | The SMR4 board by Émilie Gillet, [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/), in the [DIY archive](https://pichenettes.github.io/mutable-instruments-diy-archive/) |
| Frostbite | Formanta Polivoks, by Vladimir Kuzmin | The Polivoks board by Émilie Gillet, CC BY-SA 3.0, in the same place |
| Prism | Steiner-Parker Synthacon, by Nyle Steiner | Values collected by [Yves Usson](http://yusynth.net) |
| Briefcase | EMS VCS3 and Synthi, by David Cockerell | Values collected by [Yves Usson](http://yusynth.net) |
| Quake | Roland TR-808, the bass drum | Kurt James Werner, Jonathan S. Abel and Julius O. Smith, [A Physically-Informed, Circuit-Bendable, Digital Model of the Roland TR-808 Bass Drum Circuit](https://www.dafx14.fau.de/papers/dafx14_kurt_james_werner_a_physically_informed,_ci.pdf), DAFx 2014 |

### The drums in Kickback

All sixteen follow the drums of the Roland TR-808. The drawings are new here too: what is connected to what, and the values, were taken over, and the knobs with a red dot, the wires between
drums and the layout on the bench are our own.

| Drums | Source |
|---|---|
| All | Connections, values and the pitches to aim for: Roland's TR-808 Service Notes, 15 June 1981. Facts only: no drawing or text from it is in here |
| All | Reiner Prokein, [yocto_tr808_ngspice](https://github.com/ReinerBforartists/yocto_tr808_ngspice), a netlist of the voices for ngspice, under the [MIT License](LICENSES/MIT-yocto_tr808_ngspice.txt). Read side by side with Roland's notes; where the two differ, Roland's value is used |
| Cymbal, hats, cow bell | Kurt James Werner, Jonathan S. Abel and Julius O. Smith, [The TR-808 Cymbal: a Physically-Informed, Circuit-Bendable, Digital Model](https://speech.di.uoa.gr/ICMC-SMC-2014/images/VOL_2/1453.pdf), ICMC 2014, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/): the frequencies of the square waves, and how the parts divide |
| Bass drum | The same authors' study from DAFx 2014, in the table above |

KORG, ARP, Roland, EMS, Formanta and Steiner-Parker are the names of their owners. They are here only to say what a circuit follows. None of them has anything to do with
Rosin, has approved it or has heard it, and none of these boards claims to sound the same as the instrument.
- Results are checked against [ngspice](https://ngspice.sourceforge.io). It isn't part of this repository.

Names of parts and makers are only there to say what a circuit resembles.

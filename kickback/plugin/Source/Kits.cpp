// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Kits.h"

namespace kb
{
enum { bd, sd, lt, mt, ht, rs, cp, ch, oh, cy, cb, lc, mc, hc, cl, ma };
static std::vector<std::pair<int, double>> join (std::vector<std::pair<int, double>> a, const std::vector<std::pair<int, double>>& b) { a.insert (a.end(), b.begin(), b.end()); return a; }
static std::vector<std::pair<int, double>> every (int p, double x) { std::vector<std::pair<int, double>> v; for (int i = 0; i < kDrums; ++i) v.push_back ({ at (i, p), x }); return v; }

const std::vector<KitPreset>& kits()
{
    static const std::vector<KitPreset> all
    {
        { "Fresh Solder", "Everything as it came out of the box. Start here",
          { { Tempo, 118 } },
          { R"(length 16
bd X..x..x...x..x..
sd ....X.......X...
cp ............x...
ch x.x.x.x.x.x.x.o.
oh ..............x.
cb ..........o..o..)",
            R"(length 16
bd X..x..x...x.x...
sd ....X..o.o..X..o
ch x.xox.xox.xox.x.
oh ..............x.
cl ..x..x....x..x..
ma oxoxoxoxoxoxoxox)",
            R"(length 32
bd X..x..x...x..x..X..x..x...x.....
sd ....X.......X.......X.......X.xX
cp ............x...............x...
ch x.x.x.x.x.x.x...x.x.x.x.x.x.....
oh ..............x...............x.
ht ........................x.x.....
mt ..........................x.x...
lt ............................x.x.
cy X...............................)",
            R"(length 16
bd X.......X.......
cp ....X.......X..o
ch xoxoxoxoxoxoxoxo
rs ...x..x....x..x.
hc ..x.......x.....
lc .....x.......xx.)" } },

        { "Long Goodbye", "A bass drum that takes its time, and hats in a hurry",
          { { Tempo, 142 }, { at (bd, Decay), 0.93 }, { at (bd, Tone), 0.35 }, { at (bd, Tune), -1 }, { at (bd, Level), 0.85 }, { at (sd, Extra), 0.75 }, { at (ch, Decay), 0.3 }, { at (oh, Decay), 0.35 }, { at (cp, Decay), 0.65 }, { at (cp, Send), 0.8 }, { Room, 0.22 }, { RoomSize, 1.6 } },
          { R"(length 32
bd X.....x.............x..x........
sd ................X...............
cp ................x...............
ch x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.
ch@8 x3
ch@15 x4
ch@24 x2
ch@31 x3
oh ..............................o.
rs ......x..........x..............
bd@24 -5
bd@21 +2)",
            R"(length 32
bd X.........x...x.......x.....X...
cp ................X...............
sd ................x............o.o
ch x.xxx.x.x.x.x.x.x.x.x.xxx.x.x.x.
ch@5 x2
ch@13 x4
ch@27 x3
cb ....o.....o.........o.....o.....
hc ......................x..x..x...
bd@11 +3
bd@29 -4)" } },

        { "Four on the Copper", "Straight ahead, with the offbeat open",
          { { Tempo, 124 }, { at (bd, Decay), 0.35 }, { at (bd, Tone), 0.75 }, { at (ch, Decay), 0.35 }, { at (oh, Decay), 0.4 }, { at (cp, Send), 0.6 }, { Swing, 0.18 }, { Room, 0.2 }, { at (ma, Level), 0.55 } },
          { R"(length 16
bd X...X...X...X...
cp ....x.......x...
oh ..x...x...x...x.
ch x..xx..xx..xx..x
ma oxoooxoooxoooxoo
cl ...x..x....x....)",
            R"(length 16
bd X...X...X...X..o
cp ....x.......x...
sd .......o.o.....o
oh ..x...x...x...x.
ch xoxoxoxoxoxoxoxo
lc x..x......x.....
hc ......x.....x.x.)",
            R"(length 32
bd X...X...X...X...X...X...X.......
cp ....x.......x.......x.......x.xx
oh ..x...x...x...x...x...x...x.....
ch x..xx..xx..xx..xx..xx..xx..x....
rs ......o..o......x..x..x..x..x.x.)" } },

        { "Four Machines", "Four of them, side by side, no two with the same parts, and nobody quite on time",
          { { Tempo, 106 }, { Machines, 4 }, { Spread, 0.9 }, { Tolerance, 0.55 }, { Serial, 1981 }, { at (cp, Decay), 0.6 }, { at (sd, Extra), 0.7 }, { Room, 0.12 } },
          { R"(length 16
bd X.....x.x.......
sd ....X.......X..o
cp ....x.......x...
ch x.xxx.x.x.xxx.x.
oh ......x.......x.
cb x..x..x...x.x...)",
            R"(length 16
bd X..x....x.x...x.
sd ....X.......X...
ch xxxxxxxxxxxxxxxx
cy X...............
ht ............x...
mt .............xx.
lt ...............x)" } },

        { "Copper Carnival", "Congas, sticks and a cow, all of them soldered",
          { { Tempo, 112 }, { Swing, 0.12 }, { at (bd, Decay), 0.3 }, { at (lc, Decay), 0.6 }, { at (hc, Decay), 0.55 }, { at (cb, Level), 0.55 }, { at (ma, Level), 0.75 }, { Room, 0.25 }, { RoomSize, 0.7 }, { AccentP, 0.65 } },
          { R"(length 32
bd X.....x.X.......X.....x.X.......
cl x..x..x...x.x...x..x..x...x.x...
cb x...x.xxx...x.x.x...x.xxx...x.x.
hc ..xx....x.xx......xx....x.xx....
mc ......x.......x.......x.........
lc x....x......x..xx....x......xx.x
ma xoxoxoxoxoxoxoxoxoxoxoxoxoxoxoxo
rs ....x.......x.......x.......x...)",
            R"(length 32
bd X..x..x.X..x..x.X..x..x.X..x..x.
cl ....x.x...x..x......x.x...x..x..
hc x.x...xx....x.x.x.x...xx....xxxx
hc@29 x2
hc@31 +2
lc ...xx...x.xx.......xx...x.xx....
cb o.xo.xo.o.xo.xo.o.xo.xo.o.xo.xo.
ma xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
oh ..............x...............x.)" } },

        { "The Bass Drum Sings", "Its circuit is a bell at 50 Hz. Tuned step by step, it is the bass line as well",
          { { Tempo, 128 }, { at (bd, Decay), 0.86 }, { at (bd, Tone), 0.45 }, { at (bd, Level), 0.85 }, { at (sd, Level), 0.6 }, { at (ch, Decay), 0.3 }, { at (cp, Send), 0.7 }, { Room, 0.14 } },
          { R"(length 32
bd X..x..x...X..x..X..x..x...X.x.x.
bd@4 +12
bd@7 +3
bd@11 +5
bd@14 +3
bd@20 +12
bd@23 +10
bd@27 -2
bd@29 +7
bd@31 +5
sd ....x.......x.......x.......x...
cp ............x...............x...
ch ..x...x...x...x...x...x...x...x.
rs ...o..o....o.......o..o....o..o.)",
            R"(length 16
bd X.xX..x.X.xX..x.
bd@3 +12
bd@4 +3
bd@7 +7
bd@9 +5
bd@11 +17
bd@12 +3
bd@15 -2
cp ....x.......x...
ch x.x.x.x.x.x.x.x.
oh ..............x.)" } },

        { "Nearly Flat", "Half the supply is gone. A starving circuit bends first, and then forgets",
          { { Tempo, 84 }, { Supply, 0.46 }, { Tolerance, 0.5 }, { Serial, 77 }, { at (bd, Decay), 0.7 }, { at (sd, Extra), 0.65 }, { at (cy, Decay), 0.7 }, { Room, 0.2 }, { RoomSize, 1.4 }, { Swing, 0.3 } },
          { R"(length 16
bd X......x..X.....
sd ....X.......X..o
ch x.xox.x.x.xox.xo
oh ......o.........
cb ...o....o..o....
lt .............x.x)",
            R"(length 32
bd X......x..X.....X..x......X.....
sd ....X.......X.......X..o....X...
ch x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.
cy X.......................x.......
rs ..x..x....x..x....x..x....x..x..)" } },

        { "Minus Forty", "Left outside overnight. Transistors are slow to wake at this temperature",
          { { Tempo, 98 }, { Celsius, -40 }, { Tolerance, 0.35 }, { Metal, 5 }, { at (cy, Decay), 0.85 }, { at (cy, Tone), 0.7 }, { at (bd, Decay), 0.65 }, { at (rs, Send), 0.8 }, { Echo, 0.3 }, { EchoTime, 3 }, { EchoBack, 0.45 }, { Room, 0.35 }, { RoomSize, 3.2 } },
          { R"(length 16
bd X.........x.....
sd ........X.......
rs ...x..x....x....
ch x...x...x...x.x.
cy X...............
cl .....x.........o)",
            R"(length 32
bd X.........x.....X......x..x.....
sd ........X...............X.......
rs ...x..x....x.......x..x....x..x.
ch x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.
hc .............x..............x...
mc ..............x..............x..)" } },

        { "Green and Loud", "All of it through an overdrive pedal, which is a circuit too",
          { { Tempo, 136 }, { PedalP, 2 }, { Amount, 0.75 }, { ToneP, 0.7 }, { PedalOut, -3 }, { at (bd, Decay), 0.55 }, { at (bd, Tone), 0.8 }, { at (ch, Dirt), 0.3 }, { at (oh, Dirt), 0.3 }, { at (cy, Dirt), 0.2 }, { at (oh, Decay), 0.3 }, { Room, 0.08 } },
          { R"(length 16
bd X..xX..xX..xX.x.
sd ....X.......X...
ch ..x...x...x...x.
oh ..x...x...x...x.
lt .......o.......o
cp ............x...)",
            R"(length 16
bd X.x.X.x.X.x.X.xx
bd@16 x2
rs ...x..x..x..x..x
ch xxxxxxxxxxxxxxxx
cp ....X.......X...
mt ..........x..x..)" } },

        { "Valve Basement", "A glass valve warms the drums, and the room is small",
          { { Tempo, 92 }, { PedalP, 3 }, { Amount, 0.6 }, { ToneP, 0.5 }, { Swing, 0.42 }, { at (bd, Decay), 0.45 }, { at (bd, Tone), 0.4 }, { at (sd, Extra), 0.55 }, { at (sd, Tune), -2 }, { at (ch, Tone), 0.35 }, { Room, 0.22 }, { RoomSize, 0.5 } },
          { R"(length 16
bd X.x....x.xX.....
sd ....X..o.o..X..o
ch x.x.x.x.x.x.x.x.
oh .......x........
rs ..o..........o..)",
            R"(length 32
bd X.x....x..X..x..X.x....x..Xx....
sd ....X..o.o..X.......X..o.o..X.oo
ch x.xxx.x.x.xxx.x.x.xxx.x.x.xxx.x.
oh ..............x.................
ma ..o...o...o...o...o...o...o...o.)" } },

        { "Tall Ship", "Everything an octave down. The tape would have been running at half speed",
          { { Tempo, 76 }, { at (bd, Tune), -5 }, { at (sd, Tune), -9 }, { at (lt, Tune), -12 }, { at (mt, Tune), -12 }, { at (ht, Tune), -12 }, { at (cp, Tune), -10 }, { at (cy, Tune), -12 }, { at (ch, Tune), -7 }, { at (oh, Tune), -12 }, { at (cb, Tune), -12 }, { at (rs, Tune), -12 }, { at (cy, Decay), 0.8 }, { at (sd, Send), 0.8 }, { at (lt, Send), 0.8 }, { at (mt, Send), 0.8 }, { at (cy, Send), 0.9 }, { Room, 0.5 }, { RoomSize, 5 } },
          { R"(length 32
bd X.........x.....X.......x.......
sd ........X...............X.......
lt ............x..............x....
mt .............x..............x...
ht ..............................x.
cy X...............x...............
ch ....x...x...x.......x...x...x...
cb ......o...............o.........)",
            R"(length 32
bd X...............X...............
sd ........X...............X.....o.
cp ........x...............x.......
oh ....x...........x...............
rs ...o..o....o..o....o..o....o..o.)" } },

        { "Pocket Size", "The same circuits, up where the small ones live",
          { { Tempo, 168 }, { at (bd, Tune), 9 }, { at (bd, Decay), 0.3 }, { at (sd, Tune), 7 }, { at (sd, Decay), 0.3 }, { at (lt, Tune), 12 }, { at (mt, Tune), 12 }, { at (ht, Tune), 12 }, { at (cp, Tune), 6 }, { at (cp, Decay), 0.25 }, { at (ch, Tune), 5 }, { at (ch, Decay), 0.2 }, { at (oh, Tune), 5 }, { at (oh, Decay), 0.2 }, { at (cb, Tune), 7 }, { Metal, 4 }, { Room, 0.1 }, { RoomSize, 0.3 } },
          { R"(length 32
bd X.x.......X.....X.x.......X.....
sd ....X..o.o..X..o....X..o.o..X.xx
ch x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.
oh ..............x...............x.
cl ...x..x....x.......x..x....x....)",
            R"(length 16
bd X..x..x.X..x..x.
sd ....X.......X...
ht x.....x.........
mt ..x.....x.......
lt ....x.....x.x...
ma xxxxxxxxxxxxxxxx)" } },

        { "Phase Four", "The cymbals go through four stages of phase shift, the drums stay where they are",
          join (every (Dirt, 0), { { Tempo, 120 }, { PedalP, 4 }, { Amount, 0.7 }, { ToneP, 0.5 }, { PedalRate, 0.18 }, { at (ch, Dirt), 1 }, { at (oh, Dirt), 1 }, { at (cy, Dirt), 1 }, { at (sd, Dirt), 0.6 }, { at (ma, Dirt), 1 }, { at (oh, Decay), 0.65 }, { at (cy, Decay), 0.7 }, { Room, 0.12 } }),
          { R"(length 16
bd X...X...X...X...
sd ....X.......X...
ch xoxxxoxxxoxxxoxx
oh ..x...x...x...x.
cy X...............)",
            R"(length 32
bd X.....x...x.....X.....x...x.x...
sd ....X.......X.......X.......X...
ch xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
cy X...............x...............
oh ......x.......x.......x.......x.)" } },

        { "Dub Bench", "Rim shot, echo, patience",
          { { Tempo, 72 }, { Echo, 0.5 }, { EchoTime, 3 }, { EchoBack, 0.62 }, { Room, 0.25 }, { RoomSize, 2.2 }, { at (bd, Decay), 0.7 }, { at (bd, Tone), 0.25 }, { at (rs, Send), 1 }, { at (hc, Send), 0.9 }, { at (cb, Send), 0.9 }, { at (cb, Level), 0.5 }, { at (sd, Send), 0.5 }, { at (ch, Send), 0.15 } },
          { R"(length 32
bd ........X...............X.......
rs ........X...............X.......
ch x.xox.xox.xox.xox.xox.xox.xox.xo
oh ......x...............x.........
cb ..............................o.
hc ...........x....................
sd ...............................o)",
            R"(length 32
bd X...X...X...X...X...X...X...X...
rs ........X...............X..x....
ch ..x...x...x...x...x...x...x...x.
lt ......................x.x.......
ht ....................x...........
cb ....o...........................)" } },

        { "Crossed Wires", "Three wires from drum to drum: the bass drum wakes a conga, the snare opens the hat",
          { { Tempo, 116 }, { at (bd, Decay), 0.45 }, { at (bd, Level), 0.6 }, { at (lc, Decay), 0.6 }, { at (cb, Level), 0.45 }, { at (sd, Extra), 0.65 }, { Swing, 0.1 }, { Room, 0.16 } },
          { R"(length 16
bd X.....x.x..x....
sd ....X.......X..o
ch x.o.x.o.x.o.x.o.
cb ..x.......x..x..
cp ............x...)",
            R"(length 32
bd X..x......x..x..X..x......x.x...
sd ....X.......X..o....X..o....X...
ch xoxoxoxoxoxoxoxoxoxoxoxoxoxoxoxo
lc ......................x.xx.x....
cb ...x..x....x.......x..x....x.x..
bd@11 +5
bd@27 +3)" },
          {}, "bd.bt lc.t 68k\nsd.w4 ch.env 100k\ncb.a5 bd.bt 100k\n" },

        { "Sympathy", "A tom and a conga that nobody hits. They are wired to the bass drum, and hum along",
          { { Tempo, 88 }, { at (bd, Decay), 0.72 }, { at (bd, Tone), 0.3 }, { at (bd, Level), 0.5 }, { at (lt, Decay), 0.85 }, { at (mc, Decay), 0.85 }, { at (rs, Send), 0.7 }, { Room, 0.3 }, { RoomSize, 1.8 }, { Swing, 0.22 } },
          { R"(length 32
bd X.........x.....X.....x...x.....
bd@11 +7
bd@23 +3
bd@27 +10
rs ........X...............X.......
ch x.x.x.xox.x.x.x.x.x.x.xox.x.xxx.
ma ..o...o...o...o...o...o...o...o.)",
            R"(length 32
bd X.....x...x.....X.....x...x.....
sd ........X...............X.....oo
lt ....x.................x.........
mc ............x.x...........x..x..
ch x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.
cy X...............................)" },
          {}, "bd.bt lt.t 150k\nbd.bt mc.t 150k\n" },

        { "Wrong Parts", "Built from the wrong drawer: a diode across the bass drum, lamps in the tom",
          { { Tempo, 126 }, { at (bd, Decay), 0.5 }, { at (sd, Extra), 0.6 }, { at (cp, Decay), 0.6 }, { Tolerance, 0.7 }, { Serial, 13 }, { Room, 0.12 } },
          { R"(length 16
bd X..x..X...x..x..
sd ....X.......X...
cp ....x.......x..o
ch xxoxxxoxxxoxxxox
lt ......x..x....x.
cb ..x.....x..x....)",
            R"(length 32
bd X...X...X...X.x.X...X...X..x..x.
sd ....X..o....X.......X..o....X.xx
lt ..x..x..x.........x..x..x.......
ht ..........x..x............x..x..
ch x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.
oh ......x.......x.......x.......x.
cy X...............................)" },
          { { "bd", "bend 1 D bt n 1N4148\nset C38 3\nset R161 0.12\n" }, { "sd", "set C59 0.45\nset R197 3\nset C51 2\n" }, { "lt", "swap D80 RED\nswap D81 RED\nset R222 0.3\n" }, { "cp", "set C144 2.2\nset C140 2\n" }, { "ch", "set C71 0.3\nset C15 2\nset C16 2\n" }, { "cb", "set C28 2.2\nset C29 2.2\n" } } },

        { "Little Silver Box", "The TR-606 from top to bottom: small, dry and busy, and the hats do the talking",
          { { Tempo, 128 }, { at (bd, Level), 0.62 }, { at (ch, Level), 0.55 }, { at (oh, Decay), 0.4 }, { at (lt, Decay), 0.45 }, { at (ht, Decay), 0.45 }, { Swing, 0.08 }, { Room, 0.08 } },
          { R"(length 16
bd X...x...X...x.x.
sd ....X.......X..o
ch x.xox.xxx.xox.xx
oh ..x.....x.....x.
lt ...........x....
ht .......x........)",
            R"(length 32
bd X...x...X..xx...X...x...X..xx.x.
sd ....X.......X.......X..o....X.xx
ch xoxxxoxxxoxxxoxxxoxxxoxxxoxxxoxx
oh ..x.......x.......x.......x...x.
lt ..............x.x.............x.
ht ...........x.x.............xx...
cy X...............................)" },
          {}, "", { { "bd", "606" }, { "sd", "606" }, { "lt", "606" }, { "ht", "606" }, { "ch", "606" }, { "oh", "606" }, { "cy", "606" } } },

        { "Warehouse", "The TR-909's drums with the TR-606's hats and cymbal. Four on the floor, and the floor is concrete",
          { { Tempo, 130 }, { at (bd, Level), 0.62 }, { at (bd, Decay), 0.55 }, { at (bd, Tone), 0.6 }, { at (sd, Level), 0.45 }, { at (sd, Extra), 0.6 }, { at (oh, Decay), 0.45 }, { at (cp, Level), 0.5 }, { Room, 0.14 } },
          { R"(length 16
bd X...X...X...X...
cp ....X.......X...
ch x.x.x.x.x.x.x.xo
oh ..x...x...x...x.
rs ...x......x..x..)",
            R"(length 32
bd X...X...X...X...X...X...X...X.x.
sd ....X..o....X.......X..o....X.xx
cp ............X...............X...
ch x.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xx
oh ..x...x...x...x...x...x...x...x.
cy X...............................)",
            R"(length 32
bd X...X...X...X...X...X...X...X...
lt ...x..x.............x..x........
mt ........x..x............x..x....
ht .............x..x............x.x
sd ....X.......X.......X.......X...
oh ..x...x...x...x...x...x...x...x.)" },
          {}, "", { { "bd", "909" }, { "sd", "909" }, { "lt", "909" }, { "mt", "909" }, { "ht", "909" }, { "rs", "909" }, { "cp", "909" }, { "ch", "606" }, { "oh", "606" }, { "cy", "606" } } },

        { "Three Generations", "The TR-808's bass drum and cow bell, the TR-909's snare and rim shot, the TR-606's hats. They get along",
          { { Tempo, 104 }, { at (bd, Decay), 0.68 }, { at (bd, Level), 0.58 }, { at (sd, Level), 0.45 }, { at (sd, Decay), 0.4 }, { at (cb, Level), 0.42 }, { at (cb, Send), 0.4 }, { Swing, 0.18 }, { Room, 0.2 } },
          { R"(length 16
bd X.....x..x......
sd ....X.......X...
ch x.xox.xxx.xox.x.
rs ...x......x....x
cb ......x.......x.)",
            R"(length 32
bd X.....x..x....x.X.....x..x..x...
sd ....X.......X..o....X.......X.xo
ch x.xox.xxx.xox.xxx.xox.xxx.xox.xx
oh ..............x...............x.
rs ...x......x........x......x..x..
cb ......x...x...........x...x.....
cp ............X...............X...)" },
          {}, "", { { "sd", "909" }, { "rs", "909" }, { "ch", "606" }, { "oh", "606" } } },

        { "Four Batteries", "The DR-110 from top to bottom. It fitted in a coat pocket, and every bedroom had room for it",
          { { Tempo, 116 }, { at (bd, Level), 0.64 }, { at (bd, Decay), 0.6 }, { at (sd, Level), 0.52 }, { at (cp, Level), 0.46 }, { at (ch, Level), 0.5 }, { at (cp, Send), 0.35 }, { Room, 0.12 } },
          { R"(length 16
bd X..x..x.X.....x.
sd ....X.......X...
ch x.xox.xox.xox.xo
oh ..............x.)",
            R"(length 32
bd X..x..x.X.....x.X..x..x.X..x..x.
sd ....X.......X.......X.......X..o
cp ............X...............X.xx
ch x.xox.xox.xox.xxx.xox.xox.xox.x.
oh ......x...............x.......x.
cy X...............................)" ,
            R"(length 32
bd X.....X...X.....X.....X...X..x..
cp ....X.......X.......X.......X...
sd ..........o....o..........o..o.X
ch xoxoxoxoxoxoxoxoxoxoxoxoxoxoxoxo
cy X.......x.......X.......x.......)" },
          {}, "", { { "bd", "110" }, { "sd", "110" }, { "cp", "110" }, { "ch", "110" }, { "oh", "110" }, { "cy", "110" } } },

        { "Night Bus", "The DR-110's clap, hats and cymbal far out over the TR-808's bass drum. Rain on the window",
          { { Tempo, 92 }, { at (bd, Decay), 0.74 }, { at (bd, Level), 0.58 }, { at (cp, Level), 0.44 }, { at (cp, Decay), 0.7 }, { at (cp, Send), 0.6 }, { at (ch, Level), 0.42 }, { at (oh, Decay), 0.6 }, { at (rs, Level), 0.35 }, { at (rs, Send), 0.5 }, { at (cy, Send), 0.5 }, { Swing, 0.22 }, { Room, 0.3 }, { RoomSize, 2.6 } },
          { R"(length 16
bd X.........x.....
cp ....X.......X...
ch x.xxx.xox.xxx.x.
oh ......x.........)",
            R"(length 32
bd X.........x....x..X.......x.....
cp ....X.......X.......X.......X...
ch x.xox.xxx.xox.xxx.xox.x.xoxox.xx
oh ......x.................x.......
rs ...o......x........o......x..o..
cy X...............................)" },
          {}, "", { { "cp", "110" }, { "ch", "110" }, { "oh", "110" }, { "cy", "110" } } },
        { "Hotel Lounge", "The TR-77 from top to bottom: coils, brushes and a guiro. Somebody at the bar has asked for a cha-cha",
          { { Tempo, 120 }, { at (cb, Level), 0.5 }, { at (cb, Decay), 0.4 }, { at (cp, Level), 0.5 }, { at (cy, Level), 0.55 }, { at (cy, Decay), 0.65 }, { at (cl, Level), 0.55 }, { at (bd, Decay), 0.6 }, { Swing, 0.06 }, { Room, 0.2 }, { RoomSize, 1.1 } },
          { R"(length 32
bd X.....x.X.....x.X.....x.X.....x.
rs X.....x.....x.......x.....x.....
ch xoxoxoxoxoxoxoxoxoxoxoxoxoxoxoxo
ma o.x.o.x.o.x.o.x.o.x.o.x.o.x.o.x.
lc ..............................x.)",
            R"(length 32
bd X.......X.....x.X.......X.....x.
cb X...X...X...X...X...X...X...X...
oh X...x.x.X...x.x.X...x.x.X...x.x.
mc ........X...............X.......
hc ............X.X.............X.X.
cl X.....x.....x.......x...x.......)",
            R"(length 16
bd X..x..x.X..x..x.
sd ....X..o....X..o
cp ..x...x...x...x.
ch xoxoxoxoxoxoxoxo
mc x..x............
hc ......x...x.x...
lc ........X.....x.)",
            R"(length 24
bd X.....x.....X.....x.....
sd ......X...........X.....
ch X...x.X...x.X...x.X...x.
cy X.......................
cp ..........x...........x.)" },
          {}, "", { { "bd", "77" }, { "sd", "77" }, { "rs", "77" }, { "cp", "77" }, { "ch", "77" }, { "oh", "77" }, { "cy", "77" }, { "cb", "77" }, { "lc", "77" }, { "mc", "77" }, { "hc", "77" }, { "cl", "77" }, { "ma", "77" } } },

        { "Slow Weather", "The CR-78 on its own in a large room, late. The metallic beat keeps the time, and nobody is in a hurry",
          { { Tempo, 86 }, { at (bd, Decay), 0.56 }, { at (bd, Level), 0.6 }, { at (sd, Send), 0.5 }, { at (rs, Send), 0.5 }, { at (oh, Level), 0.5 }, { at (oh, Decay), 0.55 }, { at (oh, Send), 0.35 }, { at (ch, Level), 0.5 }, { at (lc, Send), 0.4 }, { at (mc, Send), 0.4 }, { at (cp, Level), 0.45 }, { Room, 0.28 }, { RoomSize, 2.8 } },
          { R"(length 16
bd X.....x.X.......
sd ....X.......X...
ch x.xox.xox.xox.xo
oh X...x...X...x.x.)",
            R"(length 32
bd X.....x.X.........X...x.X.......
sd ....X.......X.......X.......X...
ch x.xox.xox.xox.xxx.xox.xox.xoxoxo
oh X...x...X...x.x.X...x...X...x.x.
lc ..............x..............x..
mc ............................x...
rs ..........x...............x.....)",
            R"(length 32
bd X..x......X.....X..x......X...x.
rs ....X.......X.......X.......X...
oh x.x.X.x.x.x.X.x.x.x.X.x.x.x.X.x.
ma oxoxoxoxoxoxoxoxoxoxoxoxoxoxoxox
cl ......x........x......x..x......
hc ..............................x.
cp ............x...............x...)" },
          {}, "", { { "bd", "78" }, { "sd", "78" }, { "rs", "78" }, { "cp", "78" }, { "ch", "78" }, { "oh", "78" }, { "cy", "78" }, { "cb", "78" }, { "lc", "78" }, { "mc", "78" }, { "hc", "78" }, { "cl", "78" }, { "ma", "78" } } },

        { "Mirror Ball", "The CR-78 again, dressed to go out: four on the floor, its guiro where the open hat was, and both bongos",
          { { Tempo, 117 }, { at (bd, Decay), 0.42 }, { at (bd, Level), 0.64 }, { at (ch, Level), 0.55 }, { at (oh, Level), 0.5 }, { at (cb, Level), 0.5 }, { at (cp, Level), 0.55 }, { at (cy, Level), 0.55 }, { Swing, 0.1 }, { Room, 0.14 } },
          { R"(length 16
bd X...X...X...X...
sd ....X.......X...
ch x.xox.xox.xox.xx
cp ..x...x...x...x.
mc ...x......x.....
hc ......x......x..)",
            R"(length 32
bd X...X...X...X...X...X...X...X.x.
sd ....X.......X.......X.......X..o
ch xoxxxoxxxoxxxoxxxoxxxoxxxoxxxoxx
oh ........X.x.............X.x.....
cb ..x..x....x..x....x..x....x..x..
lc ..............x.x.............x.
cy X...............................)" },
          {}, "", { { "bd", "78" }, { "sd", "78" }, { "rs", "78" }, { "cp", "78" }, { "ch", "78" }, { "oh", "78g" }, { "cy", "78" }, { "cb", "78" }, { "lc", "78" }, { "mc", "78" }, { "hc", "78" }, { "cl", "78" }, { "ma", "78" } } },

        { "Berlin Basement", "The MFB-501 from top to bottom: every drum is a piece of a chip that was meant for sums. Loud guitars next door",
          { { Tempo, 152 }, { at (bd, Level), 0.66 }, { at (bd, Decay), 0.45 }, { at (sd, Level), 0.62 }, { at (ch, Level), 0.55 }, { at (cy, Level), 0.55 }, { at (mt, Decay), 0.6 }, { Room, 0.1 } },
          { R"(length 16
bd X.x.....X.x.....
sd ....X.......X...
ch x.x.x.x.x.x.x.x.
cl ......x.......x.
rs ..........x....x)",
            R"(length 32
bd X...X...X...X...X...X...X...X...
sd ....X.......X.......X.......X.xx
ch xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
mt ......x.x.............x.x.......
mc ..........x...............x.....
hc ...........x...............x....
cy X...............X...............)",
            R"(length 16
bd X..x..x...x..x..
sd ....X..x....X...
oh ..x...x...x...x.
mt x.......x.......
mc ...x.......x....
hc .....x.......x.x
cl .x....x..x......)" },
          {}, "", { { "bd", "501" }, { "sd", "501" }, { "mt", "501" }, { "rs", "501" }, { "ch", "501" }, { "oh", "501" }, { "cy", "501" }, { "mc", "501" }, { "hc", "501" }, { "cl", "501" } } },

        { "Family Reunion", "The TR-808's bass drum, the TR-909's clap, the CR-78's metallic beat, the TR-77's bongos and maracas, the MFB-501's wood. They all came",
          { { Tempo, 108 }, { at (bd, Decay), 0.6 }, { at (bd, Level), 0.58 }, { at (cp, Level), 0.42 }, { at (cp, Send), 0.3 }, { at (oh, Level), 0.45 }, { at (oh, Send), 0.25 }, { at (ma, Level), 0.55 }, { Swing, 0.16 }, { Room, 0.18 } },
          { R"(length 16
bd X.....x...x.....
cp ....X.......X...
oh ..x.x..x..x.x..x
ma oxoxoxoxoxoxoxox
mc ...x....x.......
hc ......x....x..x.
cl x.....x...x.....)",
            R"(length 32
bd X.....x...x.....X.....x...x..x..
cp ....X.......X.......X.......X...
oh ..x.x..x..x.x..x..x.x..x..x.x.x.
ma oxoxoxoxoxoxoxoxoxoxoxoxoxoxoxox
lc ..........x.............x.....x.
mc ...x....x..........x....x.......
hc ......x....x..x.......x....x.x..
rs ..x.........x.....x.........x...
cl x.....x...x.....x..x..x...x.....)" },
          {}, "", { { "cp", "909" }, { "oh", "78" }, { "ma", "77" }, { "lc", "77" }, { "mc", "77" }, { "hc", "77" }, { "rs", "501" }, { "cl", "501" } } },

        { "Music Room, 1959", "The Side Man from top to bottom: ten drums made of radio valves, in a wooden cabinet beside the organ. A fox trot, a cha-cha, a beguine and a ride home",
          { { Tempo, 126 }, { at (bd, Level), 0.68 }, { at (sd, Level), 0.5 }, { at (cy, Level), 0.52 }, { at (ma, Level), 0.5 }, { at (cl, Level), 0.5 }, { at (mc, Level), 0.52 }, { at (hc, Level), 0.5 }, { Swing, 0.3 }, { Room, 0.22 } },
          { R"(length 16
bd x.......x.......
sd ....x.......x...
cy x...x..ox...x..o)",
            R"(length 16
bd x.......x.......
ma x.o.x.o.x.o.x.o.
mc x.......x.......
hc ....x.......x...
mt ............x.x.
ht x...............
cl ......x.........)",
            R"(length 32
bd x.....x.x...x...x.....x.x...x...
ma x.oox.oox.oox.oox.oox.oox.oox.oo
cl x.....x.....x.......x...x.......
mt ..........x...x...........x.x...
ht ....x...............x.........x.)",
            R"(length 16
bd x.......x.......
mc x..ox..ox..ox..o
hc ..x...x...x...x.
sd ....x.......x...
rs ..............x.
cy X...............)" },
          {}, "", { { "bd", "side" }, { "sd", "side" }, { "mt", "side" }, { "ht", "side" }, { "rs", "side" }, { "cy", "side" }, { "mc", "side" }, { "hc", "side" }, { "cl", "side" }, { "ma", "side" } } },

        { "Grandfather Clock", "Valves from 1959 over the TR-808's bass drum and the TR-909's clap. Twenty years and a transistor apart, and they get along",
          { { Tempo, 116 }, { at (bd, Decay), 0.55 }, { at (bd, Level), 0.62 }, { at (cp, Level), 0.42 }, { at (cp, Send), 0.35 }, { at (sd, Level), 0.45 }, { at (cy, Level), 0.4 }, { at (mc, Send), 0.35 }, { at (hc, Send), 0.35 }, { at (rs, Send), 0.3 }, { Swing, 0.18 }, { Room, 0.2 } },
          { R"(length 16
bd X...X...X...X...
cp ....X.......X...
sd ..x...x...x...x.
ma oxoxoxoxoxoxoxox
mc x.....x...x.....
hc ...x.....x....x.)",
            R"(length 32
bd X...X...X...X...X...X...X...X..x
cp ....X.......X.......X.......X...
sd ..x...x...x...x...x...x...x...x.
ma oxoxoxoxoxoxoxoxoxoxoxoxoxoxoxox
mc x.....x...x.......x...x.........
hc ...x.....x....x......x....x..x..
rs ............x..x............x.xx
cl ..........................x.x...
cy X...............................)" },
          {}, "", { { "cp", "909" }, { "sd", "side" }, { "rs", "side" }, { "cy", "side" }, { "mc", "side" }, { "hc", "side" }, { "cl", "side" }, { "ma", "side" } } },

        // A drum synth of 1987, once after each of its two drawings
        { "Discotheque, 1987", "A Soviet drum synth with the hats of a TR-606: synth pop, and toms that fall down the stairs",
          { { Tempo, 122 }, { at (bd, Decay), 0.55 }, { at (bd, Level), 0.55 }, { at (sd, Level), 0.55 }, { at (sd, Extra), 0.55 }, { at (sd, Send), 0.45 }, { at (lt, Decay), 0.75 }, { at (mt, Decay), 0.75 }, { at (ht, Decay), 0.75 }, { at (lt, Extra), 0.65 }, { at (mt, Extra), 0.65 }, { at (ht, Extra), 0.65 }, { at (lt, Pan), 0.4 }, { at (ht, Pan), -0.4 }, { at (lt, Send), 0.4 }, { at (mt, Send), 0.4 }, { at (ht, Send), 0.4 }, { at (ch, Level), 0.42 }, { at (oh, Level), 0.4 }, { Room, 0.25 } },
          { R"(length 16
bd X.......X.x.....
sd ....X.......X...
ch x.x.x.x.x.x.x.x.
oh ..............x.)",
            R"(length 32
bd X.......X.x.....X.......X.x.....
sd ....X.......X.......X.......X...
ch x.x.x.x.x.x.x.x.x.x.x.x.x.x.....
ht ........................X.x.....
mt ..........................x.X...
lt ............................x.X.)",
            R"(length 16
bd X..x..X...X..x..
sd ....X.......X..x
ch xoxoxoxoxoxoxoxo
ht ..x.......x.....
mt .....x.......x..
lt .......x.......X)",
            R"(length 16
bd X...X...X...X...
sd ....X.......X...
ht X.xx............
mt ....X.xx........
lt ........X.xxX.X.)" },
          {}, "", { { "bd", "uds" }, { "sd", "uds" }, { "lt", "uds" }, { "mt", "uds" }, { "ht", "uds" }, { "ch", "606" }, { "oh", "606" } } },

        { "Palace of Culture", "The same drum synth after its other drawing, slow and wide, with a TR-909's clap and a cymbal of radio valves",
          { { Tempo, 96 }, { at (bd, Decay), 0.55 }, { at (bd, Extra), 0.4 }, { at (sd, Decay), 0.55 }, { at (sd, Tone), 0.4 }, { at (sd, Level), 0.55 }, { at (sd, Send), 0.5 }, { at (lt, Decay), 0.7 }, { at (mt, Decay), 0.7 }, { at (ht, Decay), 0.7 }, { at (lt, Pan), 0.45 }, { at (ht, Pan), -0.45 }, { at (lt, Send), 0.5 }, { at (mt, Send), 0.5 }, { at (ht, Send), 0.5 }, { at (cp, Level), 0.38 }, { at (cp, Send), 0.4 }, { at (cy, Level), 0.42 }, { Room, 0.35 } },
          { R"(length 16
bd x.....o.x.......
sd ....X.......X...
cp ............x...
ch o.o.x.o.o.o.x.o.
cy X...............)",
            R"(length 32
bd x.....o.x.......x.....o.x.......
sd ....X.......X.......X...........
cp ............x...................
ch o.o.x.o.o.o.x.o.o.o.x.o.........
ht ........................X..x....
mt ..........................x..X..
lt ............................x..X
cy X...............................)" },
          {}, "", { { "bd", "udsb" }, { "sd", "udsb" }, { "lt", "udsb" }, { "mt", "udsb" }, { "ht", "udsb" }, { "cp", "909" }, { "cy", "side" } } },
    };
    return all;
}

Values valuesOf (int i) { auto v = defaults(); for (const auto& [k, x] : kits()[(size_t) i].values) v[(size_t) k] = (float) x; v[Volume] = (float) levelOf (i); return v; }
double levelOf (int i)
{
    static const double all[] { 0, -5, 0, -1.5, 0, -4.5, 4, 0, 5, 1, -1.5, 1, 0, -1.5, -4, -3, 0, 2.5, 1.5, 2.5, 2.5, 3.5, -2, 4, 4, 2.5, 1.5, 5, 0, -1, -2.5 };
    return i >= 0 && i < (int) (sizeof all / sizeof *all) ? all[i] : 0;
}
} // namespace kb

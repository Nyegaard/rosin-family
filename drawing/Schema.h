// SPDX-License-Identifier: GPL-3.0-or-later
//
// Between a circuit as text and a circuit as a drawing: which symbol stands for which line, what is a rail, and what
// happens to the text when somebody pulls a wire. No window in here, so all of it can be tested without one.
//
// The ways a label or a power symbol may stand on its lead (labelMarks, powerMarks) follow Kelvin's sch_tidy/shapes.rs,
// https://github.com/hridaya423/kelvin at commit 8db0db8d. Copyright (C) 2026 the Kelvin authors. GPL-3.0-or-later.
// Changed on 25 December 2026 for Rosin: translated from Rust, the sizes are our own, and "further" adds longer ways round.
#pragma once
#include "Tidy.h"
#include "../spice/Deck.h"
#include <set>
#include <string>

namespace schema
{
enum class What { Part, Port, Out, SenseA, SenseB, SenseCut };                     // Port: a source with one leg on ground. Out: what you hear
struct Pin { int node = 0, line = 0, word = 0; std::string name; };                // where in the text the node is written; line 0: nowhere
struct Box { float x = 0, y = 0, w = 0, h = 0; int just = 0; };                    // in cells, from the middle of the part. just: -1 left, 0 middle, 1 right
struct Item
{
    What what = What::Part; int part = -1; std::string name, label; std::vector<Pin> pins; bool locked = false;      // locked: it is inside a .subckt
    std::array<Box, 8> nameAt, valueAt;                                            // for each way of turning it
};
struct Plan { spice::Deck deck; std::vector<Item> items; std::vector<tidy::Part> parts; std::vector<tidy::Net> nets; int find (const std::string& name) const; };      // a net's number is the node's

// The circuit as symbols. Every part has eight shapes: turned 0 to 3 quarters clockwise, plus 4 when it is mirrored first.
Plan plan (const std::string& text, const spice::Edits& edits);
tidy::Pt spun (tidy::Pt, int shape);
std::string portLabel (const spice::Part&);
bool isAuto (const std::string& node);                                             // n1, n2: a name nobody chose

// ------------------------------------------------------------------ positions: "at NAME x y shape" among what was done by hand
struct Place { std::string name; int x, y, shape; };
std::vector<Place> placesOf (const std::string& edits);
std::string withPlaces (const std::string& edits, const std::vector<Place>&);      // the old ones go
std::string noPlaces (const std::string& edits);
std::string placesAsComments (const std::string& edits);                           // "*~ ra 12 4 0, rb 12 10 0", so they travel with the file
std::string placesFromComments (std::string& text);                                // takes them out of the text, and gives them back as "at" lines
std::vector<Place> places (std::string text, const std::string& edits);            // all that is known: what the text says, and what was moved since

// ------------------------------------------------------------------ hands on the text. False: it can't be done, and why says so
struct Text { std::string deck, edits; };
bool join (Text&, const std::string& a, const std::string& b, std::string& why, std::string* name = nullptr);     // two joints become one
bool plug (Text&, const std::vector<Pin>& pins, const std::string& node, std::string& why);                      // these ends go to that joint
bool rename (Text&, const std::string& from, const std::string& to, std::string& why);
bool remove (Text&, const std::string& part, std::string& why);
bool setValue (Text&, const std::string& part, const std::string& value, std::string& why);                      // a number, a {sum}, or a model
std::string valueOf (const Text&, const std::string& part);                                                      // as it is written; empty when it was turned by hand since
bool add (Text&, const std::string& line, std::string& why);
bool hearAt (Text&, const std::string& node, std::string& why);                                                  // the sound comes out here
std::string freshNode (const spice::Deck&, int skip = 0);
std::string freshName (const spice::Deck&, const std::string& start);              // "R" gives R1, or the first number that is free
std::string newLine (const spice::Deck&, const std::string& kind, const std::string& value, const std::vector<std::string>& nodes, std::string* name);     // kind: a letter, or a model's type
std::string rail (const spice::Deck&, bool negative);                              // the name of the supply, if there is one
} // namespace schema

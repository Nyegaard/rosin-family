// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The bench, the drawing and the boxes around them serve more than one instrument. They know it as a Rig and ask it for a handful of things:
// the circuit's text, what was done to it by hand, where its knobs are. Every plugin has a Rig.h of its own; this is Deadbug's.
#include "PluginProcessor.h"
using Rig = DeadbugProcessor; using RigSeen = db::Seen;      // RigSeen: what its engine shows of the voltages

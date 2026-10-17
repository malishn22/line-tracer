// Splitting a recording into strokes (the "lines" a person sees and hovers). No platform code in core/.
#pragma once
#include <cstdint>
#include <vector>

#include "path.h"

namespace lt {

// Stroke k is segments (ends[k-1], ends[k]] (the first starts at segment 1); ends is strictly increasing and the
// last entry is samples.size()-1. A stroke may contain non-segments (FLAG_BREAK), which callers skip as usual.
//
// Boundaries are where the hand changed movement: a flick speeds up and slows down, so strokes split at speed
// valleys (speed well below the peaks on both sides) and at pauses (the recorder stores nothing while the cursor
// rests, so a rest is a long time gap). Pieces shorter than STROKE_MIN_LEN px are merged into a neighbour.
constexpr double STROKE_MIN_LEN = 100.0;
std::vector<uint32_t> buildStrokes(const Path& p);

// True if ends is a valid stroke table for a path of n samples.
bool validStrokes(const std::vector<uint32_t>& ends, size_t n);

// The stroke holding segment i, as segment range [lo, hi]. False if i is out of range or there are no strokes.
bool strokeOf(const Path& p, size_t i, size_t& lo, size_t& hi);

}  // namespace lt

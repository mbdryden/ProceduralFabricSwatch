#pragma once
#include <vector>
#include "vec3.hpp"

// +1 for knit and -1 for purl
enum class StitchType { Knit, Purl };

// gauge and loop shape. One stitch cell is width x height (column spacing x row spacing).
struct StitchParams {
    float width      = 1.0f;   // column spacing
    float height     = 0.8f;   // row spacing
    float depth      = 0.65f;  // how far heads and sinkers sit in front of or behind z=0
    float legDepth   = 0.05f;  // how far legs sit from z=0 (shallower than heads/sinkers, so a
                               // purl loop's legs clear the sinker of a knit row above it)
    float loopHeight = 1.97f;  // loop height in ROWS. >1 so each loop's head reaches up into the
                               // next row, where that row's legs are pulled through it
    float pinch      = 0.31f;  // fraction of width: legs pinch toward the column centre (the "V")
                               // and the head widens, so the next row's legs fit inside the head
    float flatness   = 1.19f;  // <1 flattens the sinker / legs / head so each part stays at its own
                               // depth longer and the bend between them is quicker: the bottom of
                               // the loop stays on its own side until it has cleared the loop below
};

// What a stitch needs to know about its neighbours.
//   self   : how this loop was pulled through the loop below (knit: back -> front)
//   above  : the stitch worked INTO this loop. It decides which side this loop's head ends up on
//            (a knit above pulls the head to the back, a purl above leaves it at the front).
//            Use self for the top row.
//   left / right : neighbours in the same row (self at the edges). The sinker loop between two
//            stitches lies behind (K|K), in front (P|P) or passes through the mid-plane (K|P).
struct StitchContext {
    StitchType self = StitchType::Knit, above = StitchType::Knit;
    StitchType left = StitchType::Knit, right = StitchType::Knit;
}; 

// One stitch = one full loop, t in [0,1]. In cell-local coordinates (origin = bottom-left corner
// of the cell at the row baseline): starts at (0,0,zLeft) in the left sinker, goes up the left leg,
// over the head (centred at x = width/2, y = loopHeight*height), down the right leg, and ends at
// (width,0,zRight). zLeft/zRight depend only on the two stitches sharing that sinker, so
// neighbouring stitches always join into one continuous yarn.
//
// knit loop (front = +z): sinker behind, legs in front, head behind (if knit above).
// purl loop is the same with self's z sign flipped.
Vec3 stitchCurvePoint(const StitchContext& ctx, const StitchParams& p, float t);

// n+1 evenly spaced points of stitchCurvePoint (first and last are the sinker junctions).
std::vector<Vec3> stitchControlPoints(const StitchContext& ctx, const StitchParams& p, int n = 16);

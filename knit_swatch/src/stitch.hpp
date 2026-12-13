#pragma once
#include <vector>
#include "vec3.hpp"

// +1 for knit and -1 for purl
enum class StitchType { Knit, Purl };

// Gauge and loop shape. One stitch cell is width x height (column spacing x row spacing).
//
// The loop is drawn through key points that follow real stockinette, left half shown (the right
// half is its mirror image about the column centre). x is in stitch widths, y in rows, z in model
// units. For a knit loop (front = +z):
//
//   head      (0.5,       headY,     -headDepth)   top of the loop, behind the legs of the row above
//   shoulder  (shoulderX, shoulderY,  0)           leg turns to go behind; the row above's legs pass
//                                                  through the loop just inside here
//   leg top   (legTopX,   legTopY,   +frontDepth)  the leg runs straight down-and-in from here...
//   leg       (legMid of the way from crossing to leg top, +frontDepth)
//   crossing  (crossX,    crossY,     0)           ...to the bottom of the "V", where it passes
//                                                  through the head of the loop below
//   sinker    (sinkerX,   sinkerY,   -backDepth)   behind, curving down to the cell edge
//   junction  (0,         0,          shared)      shared with the neighbour stitch
//
// A purl loop is the knit loop mirrored front to back. The side of the head, shoulder and leg top
// is set by the stitch worked into this loop (see StitchContext); the sinker and lower leg by the
// loop itself. Fabric thickness is about frontDepth + backDepth plus one yarn
// diameter, as in real knitting, instead of a deep zig-zag.
struct StitchParams {
    float width      = 1.0f;    // column spacing
    float height     = 0.8f;    // row spacing
    float sinkerX    = 0.172f,  sinkerY   = 0.037f;
    float crossX     = 0.382f, crossY    = 0.222f;
    float legTopX    = 0.20f,  legTopY   = 1.055f;
    float legMid     = 0.4f;    // where along crossing -> leg top the "leg" key point sits
    float shoulderX  = 0.115f, shoulderY = 1.41f;
    float headY      = 1.56f;
    float frontDepth = 0.19f;   // legs in front of z=0
    float backDepth  = 0.252f;   // sinkers behind z=0
    float headDepth  = 0.34f;   // head behind z=0 (in front when a purl is worked into the loop)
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

// One stitch = one full loop, t in [0,1], in cell-local coordinates (origin = bottom-left corner of
// the cell at the row baseline). Starts at the left junction (0,0,zLeft), goes up the left leg,
// over the head and down the right leg, and ends at (width,0,zRight). zLeft/zRight depend only on
// the two stitches sharing that junction, and the curve leaves each junction with the tangent the
// neighbour arrives with, so neighbouring stitches join into one smooth yarn.
Vec3 stitchCurvePoint(const StitchContext& ctx, const StitchParams& p, float t);

// n+1 evenly spaced points of stitchCurvePoint (first and last are the junctions).
std::vector<Vec3> stitchControlPoints(const StitchContext& ctx, const StitchParams& p, int n = 32);

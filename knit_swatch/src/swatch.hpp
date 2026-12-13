#pragma once
#include <vector>
#include "bspline.hpp"
#include "pattern.hpp"
#include "stitch.hpp"
#include "tube.hpp"

struct SwatchParams {
    StitchParams stitch;
    float yarnRadius = 0.11f;
    int pointsPerStitch = 32;    // control points per stitch loop
    int samplesPerSegment = 4;
    int tubeSides = 12;
    bool joinRows = true;        // one continuous yarn: rows alternate direction and turn at the
                                 // edges (flat knitting). false: every row is its own strand.
    float turnReach = 0.30f;     // how far (in stitch widths) the turning loop bulges past the edge
};

// Where one stitch loop lives on the yarn: samples a..b (a < b) of strands[strand], from one
// sinker junction to the other.
struct LoopRange { int strand = 0, a = 0, b = 0; };

struct Swatch {
    std::vector<std::vector<Vec3>> strandControlPoints;  // one control-point list per yarn strand
    std::vector<std::vector<CurveSample>> strands;       // sampled yarn centerline per strand
    std::vector<std::vector<LoopRange>> loops;           // loops[row][col]
    Mesh mesh;                                           // tube mesh for all strands
    float radius = 0;
    float width = 0, height = 0;                         // extent of the stitch grid
};

// Stitch (col,row) is placed in grid cell (col,row): origin = (col*width, row*height).
// Each loop is pulled through the loop of the same column in the row below (see stitch.hpp).
// Row 0 is worked right to left (a right-side row) and rows alternate direction; with joinRows the
// yarn turns at each edge and continues into the next row. No cast-on or bind-off edge.
Swatch buildSwatch(const Pattern& pat, const SwatchParams& sp);

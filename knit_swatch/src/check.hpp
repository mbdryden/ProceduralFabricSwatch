#pragma once
#include "swatch.hpp"

struct GeometryReport {
    float minDistance = 1e9f;     // smallest centerline distance between eligible sample pairs
    int   violations  = 0;        // eligible pairs closer than 2*radius
    float minCurvatureRadius = 1e9f;
    Vec3  worstA, worstB;         // location of the closest pair
    int   loopPairs = 0;          // vertically adjacent loop pairs tested for interlocking
    int   unlinked  = 0;          // pairs whose linking number is not +/-1
    int   badRow = -1, badCol = -1;   // first failing pair (loop in badRow, loop above it)
    bool  ok = true;
};

// Gauss linking number of two closed polylines (each implicitly closed last -> first).
// exact for polygons (signed solid-angle formula); rounds to an integer when the curves are disjoint.
double linkingNumber(const std::vector<Vec3>& a, const std::vector<Vec3>& b);

// stitch loop (row, col) as a closed polyline: its yarn samples, closed by the straight chord
// between its two sinker junctions.
std::vector<Vec3> stitchLoop(const Swatch& sw, int row, int col);

// half of stitch (row, col): its left (or right) sinker up the leg to the head apex, closed by a
// path far outside the fabric. Its linking number with stitchLoop(row-1, col) counts how many
// times that leg passes through the loop below (+/-1 when the stitch is pulled through).
std::vector<Vec3> legThroughPath(const Swatch& sw, int row, int col, bool rightLeg);

// yarn-yarn intersection test for the rest shape. Two samples are compared unless they lie on
// the same row and are within sepFactor*radius of each other in arc length (neighbors along one
// strand are naturally close). Also reports the minimum radius of curvature (must be >= radius).
// Interlock test: both legs of every loop must pass through the loop below it in the same column
// (the new loop was pulled through the old one). Loops that merely sit on
// top of each other give 0. (Whole loops closed at their bases are NOT linked even in real
// knitting: the two legs cancel. That is why each leg is tested separately.)
GeometryReport checkSwatch(const Swatch& sw, float sepFactor = 6.0f);

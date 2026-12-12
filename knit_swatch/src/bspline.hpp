#pragma once
#include <vector>
#include "vec3.hpp"

struct CurveSample {
    Vec3 p;    // position
    Vec3 t;    // unit tangent (finite differences of the samples)
    float s;   // arc length from the start of the curve
};

// point on one uniform cubic B-spline segment (t in [0,1]) using control points P0..P3.
// curve passes near control points but not through them
Vec3 evalCubicBSegment(const Vec3& P0, const Vec3& P1, const Vec3& P2, const Vec3& P3, float t);

// turns control points into curve samples
// n control points -> n-3 segments.
// clampEnds repeats the first/last control point so the curve starts and ends exactly on them
// returns empty list is fewer than 2 control points or fewer than 1 sample per segment
std::vector<CurveSample> sampleBSpline(const std::vector<Vec3>& ctrl, int samplesPerSegment,
                                       bool clampEnds = true);

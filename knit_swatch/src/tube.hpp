#pragma once
#include <vector>
#include "bspline.hpp"

struct TubeVertex {
    Vec3 pos;
    Vec3 normal;
    Vec3 tangent;
    float u, v; // u: arc length along yarn, v: angle around the tube
};

struct Mesh {
    std::vector<TubeVertex> verts;
    std::vector<unsigned> indices;   // triangles
};

// sweep a circle of the given radius along the samples. Uses rotation-minimizing frames
// (double reflection method, Wang et al. 2008) so the tube does not flip at inflection points
// does nothing if curve has fewer than 2 samples or fewer than 3 sides
void appendTube(Mesh& mesh, const std::vector<CurveSample>& curve, float radius, int sides);

// the rotation-minimizing reference direction appendTube uses: one unit vector per sample,
// perpendicular to that sample's tangent. (The second frame axis is cross(t, r).)
std::vector<Vec3> rotationMinimizingFrame(const std::vector<CurveSample>& curve);

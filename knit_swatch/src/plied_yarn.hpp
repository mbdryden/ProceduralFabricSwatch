#pragma once
#include <vector>
#include "swatch.hpp"

// yarn (ply_preview.cpp) laid along the swatch's yarn centerline.
//
// 3 plies twisted around the yarn axis, each ply made of 7 fibers twisted the other way
// around the ply axis. The numbers below are  PlySpec / YarnSpec values; the whole
// cross-section is scaled so the yarn's outer radius equals the swatch's yarnRadius, which keeps the
// stitch geometry (and its intersection / interlock checks) unchanged.
//
// The plies are real geometry. The fibers inside each ply are drawn by the viewer's shader as
// helical ridges (fibersPerPly per turn of fiberPitch), since a full swatch of individual fiber tubes
// would be millions of vertices.
struct PlyLook {
    int   plies        = 3;
    int   fibersPerPly = 7;
    float plyOrbit     = 0.27f;    // ply axis distance from the yarn axis
    float fiberOrbit   = 0.16f;    // fiber axis distance from the ply axis
    float fiberRadius  = 0.071f;
    float repeatLength = 1.72f;    // yarn length of one twist repeat
    int   plyTurns     = -1;       // ply turns around the yarn axis per repeat (sign = handedness)
    int   fiberTurns   = 2;        // fiber turns around the ply axis per repeat (opposite handedness)
    int   samplesPerTurn = 12;     // ply centerline samples per ply turn
    int   sides        = 10;       // ply tube sides
    float hairsPerRadius = 5.0f;   // fuzz hairs per yarn-radius of yarn length
};

struct PliedVertex {
    Vec3  pos, normal, tangent;
    float u, v;        // u: yarn arc length, v: angle around the ply (turns) from its outward side
    float ply;         // which ply (0..plies-1), for the per-ply colour variation
    float ao;          // contact shading: 1 = open, lower where other yarn or the other plies are close
};

struct HairVertex { Vec3 pos; float r, g, b, a; };

struct PliedYarn {
    std::vector<PliedVertex> verts;
    std::vector<unsigned> indices;     // triangles
    std::vector<HairVertex> hairs;     // line segments (pairs of vertices)
    float scale = 1;                   // her units -> swatch units
    float fiberPitch = 1;              // ply length per fiber turn (swatch units)
    int   fibersPerPly = 7;
};

PliedYarn buildPliedYarn(const Swatch& sw, const PlyLook& look = PlyLook());

// fiber grain texture (makeFiberTexture in ply_preview.cpp): size x size luminance bytes that
// tile on both axes, grain stretched along the fiber (the first axis).
std::vector<unsigned char> fiberGrainTexture(int size = 256);

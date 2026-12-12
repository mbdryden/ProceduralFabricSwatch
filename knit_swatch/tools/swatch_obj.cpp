// Export a grid pattern as a Wavefront OBJ so it can be inspected in Blender/MeshLab.
// Usage: swatch_obj patterns/rib2x2.txt out.obj [yarnRadius]
#include <cstdio>
#include <cstdlib>
#include "../src/check.hpp"

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s pattern.txt out.obj [yarnRadius]\n", argv[0]); return 2; }
    Pattern pat = parsePatternFile(argv[1]);
    if (!pat.error.empty()) { fprintf(stderr, "%s: %s\n", argv[1], pat.error.c_str()); return 2; }
    SwatchParams sp;
    if (argc > 3) sp.yarnRadius = (float)atof(argv[3]);
    Swatch sw = buildSwatch(pat, sp);
    FILE* f = fopen(argv[2], "w");
    if (!f) { perror(argv[2]); return 2; }
    for (const auto& v : sw.mesh.verts) fprintf(f, "v %f %f %f\n", v.pos.x, v.pos.y, v.pos.z);
    for (const auto& v : sw.mesh.verts) fprintf(f, "vn %f %f %f\n", v.normal.x, v.normal.y, v.normal.z);
    for (size_t i = 0; i + 2 < sw.mesh.indices.size(); i += 3) {
        unsigned a = sw.mesh.indices[i] + 1, b = sw.mesh.indices[i + 1] + 1, c = sw.mesh.indices[i + 2] + 1;
        fprintf(f, "f %u//%u %u//%u %u//%u\n", a, a, b, b, c, c);
    }
    fclose(f);
    GeometryReport r = checkSwatch(sw);
    printf("%dx%d stitches, %zu verts, %zu tris -> %s  (intersection check: %s, min dist %.3f vs %.3f needed)\n",
           pat.width, pat.rows, sw.mesh.verts.size(), sw.mesh.indices.size() / 3, argv[2],
           r.ok ? "OK" : "FAIL", r.minDistance, 2 * sw.radius);
    return r.ok ? 0 : 1;
}

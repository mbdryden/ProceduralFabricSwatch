Procedural Knit Swatch - stitch geometry and pattern generation
================================================================
A pattern file is a grid: ONE CHARACTER = ONE STITCH = ONE GRID CELL.
  K = knit, P = purl (spaces ignored, '#' starts a comment). Two ways to write it:

  @front (default)  A picture of the right side. The first line is the TOP row, and each letter
                    is how the stitch LOOKS from the front.
  @worked           The instructions as you knit them. Put @worked on its own line before the
                    rows. The first line is row 1 (right side), rows alternate RS / WS, and each
                    line lists stitches in the order you work them (RS rows run right to left
                    across the front; WS rows are worked from the back, so a WS knit shows as purl).

  # garter, picture of the front      @worked
  PPPPPPPP                            # garter as instructions: knit every row
  KKKKKKKK                            KKKKKKKK
                                      KKKKKKKK

Stitch (col,row) sits in grid cell (col,row). The whole swatch is one yarn: row 1 is worked right
to left, rows alternate direction, and the yarn turns at each edge into the next row. The yarn
centerline is a cubic B-spline swept into a tube. Each loop is pulled through the loop below it;
purl is the knit loop mirrored front-to-back.

Files
  src/vec3.hpp          vector math
  src/bspline.*         uniform cubic B-spline sampling (clamped ends)
  src/tube.*            sweep a circle along the curve with rotation-minimizing frames
  src/stitch.*          parametric knit loop + shape parameters (purl = z flipped; which side a
                        loop's head lies on is set by the stitch worked into it)
  src/pattern.*         grid parser
  src/swatch.*          tile stitches by grid cell into rows -> curves -> tube mesh
  src/check.*           yarn-yarn intersection, curvature, and interlock check (both legs of every
                        loop must pass through the loop below it; per-leg linking number)
  src/main.cpp          GLFW viewer (needs only GLFW; no GL loader file)
  tests/check_geometry  run all checks on stockinette / purl / garter / rib / seed
  tests/tune_template   search the loop shape parameters (must interlock; maximize clearance)
  tools/swatch_obj      export a pattern to .obj for Blender/MeshLab
  patterns/             sample grids

Build (Linux/macOS)
  sudo apt install build-essential pkg-config libglfw3-dev     # or: brew install glfw pkg-config
  make              && ./knit_swatch                           # viewer
  make check                                                   # no GLFW needed
  make obj PATTERN=patterns/diamond.txt OUT=diamond.obj        # no GLFW needed

Build (Windows)
  Copy include/GLFW/ and lib/glfw3.lib from the course starter into this folder, open
  knit_swatch.sln in Visual Studio 2026 (x64), build, run from the project root.

Viewer: drag = orbit, scroll = zoom, Up/Down = next/previous pattern, R = reload, W = wireframe.

Known limits
  - Rest shape only; no physics. No cast-on/bind-off edges; the yarn simply starts at the bottom
    right and ends at the top. Edge turns are a smooth arc, not a modelled selvedge stitch.
  - Set SwatchParams::joinRows = false to draw every row as its own strand.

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

Each loop is a smooth curve through key points modelled on real stockinette: the sinker behind at
the cell edge, the bottom of the "V" where the leg passes through the loop below, a straight leg
in front, the shoulder, and the head tucked behind the next row's legs. The fabric is about two
yarn diameters thick and a stitch is about four and a half yarn diameters wide, close to real
knitting, so neighbouring loops nest against each other and the pattern reads clearly.

Files
  src/vec3.hpp          vector math
  src/bspline.*         uniform cubic B-spline sampling (clamped ends)
  src/tube.*            sweep a circle along the curve with rotation-minimizing frames
  src/stitch.*          knit loop through key points + shape parameters (purl = z flipped; which
                        side a loop's head and leg tops lie on is set by the stitch worked into it)
  src/pattern.*         grid parser
  src/swatch.*          tile stitches by grid cell into rows -> curves -> tube mesh
  src/plied_yarn.*      Yubeen's yarn (../ply_preview.cpp) laid along the swatch: 3 twisted plies as
                        geometry, fibers as shaded ridges, contact shading, fuzz, her grain texture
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
  Double-click ../run_knit_swatch.bat (builds Release with the VS C++ build tools and runs), or open
  knit_swatch.sln in Visual Studio (x64), build, run from this folder. GLFW is bundled in include/ + lib/.

Viewer: drag = orbit, scroll = zoom, Up/Down = next/previous pattern, R = reload, W = wireframe,
        Y = plied yarn / plain tube, F = fuzz on/off, P = save screenshot_N.png
  knit_swatch --screenshot out.png [pattern] [--plain] [--no-fuzz] [--zoom 3] [--yaw 0.5] [--pitch 0.3]
        renders one frame without opening a window.

Known limits
  - Rest shape only; no physics. No cast-on/bind-off edges; the yarn simply starts at the bottom
    right and ends at the top. Edge turns are a smooth arc, not a modelled selvedge stitch.
  - Set SwatchParams::joinRows = false to draw every row as its own strand.

AI Usage (Brooke)
  AI was used to help create a first draft of the stitch geometry, integrate both Brooke and Yubeen's
  parts, and debug. The yarn geometry model, pattern format, stitch types, and testing were decided
  upon and implemented by Brooke.

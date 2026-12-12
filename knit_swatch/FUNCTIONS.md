# Function reference: knit_swatch

This file explains how each function in the project works, in the order data flows through the program:

```
pattern file ─► parsePatternText ─► Pattern (grid of K/P)
                                        │
                                        ▼
                                   buildSwatch ──► stitchControlPoints ─► stitchCurvePoint   (one loop per cell)
                                        │      ──► sampleBSpline ─► evalCubicBSegment         (smooth yarn centerline)
                                        │      ──► appendTube                                 (triangle mesh)
                                        ▼
                                     Swatch ──► viewer (main.cpp) / OBJ export / checkSwatch (tests)
```

Coordinates: **x** runs left to right across the fabric, **y** runs up the rows, **z** points out of the
front (right side) of the fabric. Stitch `(col,row)` sits in the cell whose bottom-left corner is
`(col*width, row*height, 0)`.

---

## src/vec3.hpp: vector math

`Vec3` is a plain `{x, y, z}` float struct, so the geometry code needs no outside libraries.

| Function | What it does |
|---|---|
| `operator+`, `operator-` | Add or subtract two vectors component by component. |
| `operator*(Vec3, float)`, `operator*(float, Vec3)` | Scale a vector. Both orders work. |
| `dot(a, b)` | `a.x*b.x + a.y*b.y + a.z*b.z`. |
| `cross(a, b)` | Standard right-handed cross product. |
| `length(a)` | `sqrt(dot(a, a))`. |
| `normalize(a)` | Returns `a / length(a)`. If the length is ~0 (≤ 1e-12) it returns `(0,0,0)` instead of dividing by zero. |

---

## src/bspline.cpp: smooth curve through control points

### `evalCubicBSegment(P0, P1, P2, P3, t)`
Returns one point on a uniform cubic B-spline segment for `t ∈ [0,1]`. It computes the four standard
B-spline basis weights:

```
b0 = (1-t)^3 / 6
b1 = (3t^3 - 6t^2 + 4) / 6
b2 = (-3t^3 + 3t^2 + 3t + 1) / 6
b3 = t^3 / 6
```

and returns `P0*b0 + P1*b1 + P2*b2 + P3*b3`. The weights always add up to 1, so the point is a blend of
the four control points. The curve passes *near* the control points but not through them.

### `sampleBSpline(ctrl, samplesPerSegment, clampEnds = true)`
Turns a list of control points into a dense list of `CurveSample`s (position `p`, unit tangent `t`,
arc length `s`).

1. **Clamping.** If `clampEnds` is set, the first and last control points are each added two more
   times (three copies in total). With three equal points, the spline starts and ends exactly on
   them. Without this, the yarn would stop short of its real endpoints.
2. **Sampling.** `n` control points give `n-3` segments. Each segment is evaluated at
   `t = 0, 1/spp, 2/spp, …`. The point at `t = 1` is only added for the **last** segment, because
   `t = 1` of one segment is the same point as `t = 0` of the next one.
3. **Arc length.** `s` is a running total of the distances between consecutive samples.
4. **Tangents.** Each tangent is found by finite differences (`normalize(next - previous)`, one-sided
   at the two ends). The exact derivative is not used, because at a clamped end it is exactly zero,
   which would give a useless tangent.

Returns an empty list if there are fewer than 2 control points or `samplesPerSegment < 1`.

---

## src/tube.cpp: turning the centerline into a 3D yarn mesh

### `reflect(v, axis, c)` (static helper)
Reflects vector `v` across the plane perpendicular to `axis`: `v - axis * (2/c * dot(axis, v))`.
The caller passes `c = dot(axis, axis)` so it is not computed twice.

### `appendTube(mesh, curve, radius, sides)`
Sweeps a circle of `radius` along the sampled curve and **appends** the vertices and triangles to
`mesh`. It does not clear the mesh, so several strands can share one mesh.

1. **Starting frame.** It picks a "reference" vector `r` perpendicular to the first tangent. It
   crosses the tangent with world-up `(0,1,0)`, or with `(1,0,0)` if the tangent is nearly vertical.
2. **Rotation-minimizing frames (double reflection, Wang et al. 2008).** For each next sample, it
   moves `r` forward with two reflections:
   - reflect `r` and the previous tangent across the plane perpendicular to the step `v1 = p[i] - p[i-1]`;
   - reflect again across the plane perpendicular to `v2 = t[i] - reflected tangent`.

   This gives the frame with the least twist around the curve. With a simpler choice (e.g. the
   Frenet frame), the tube would visibly twist or flip where the curve changes bend direction. After
   each step `r` is made perpendicular to the tangent again and normalized, so rounding errors do not
   pile up.
3. **Rings.** `s = cross(t, r)` completes the frame. A ring of `sides + 1` vertices is placed at
   angles `0 … 2π`. The first and last vertex are at the same spot (the "seam"), so that texture
   coordinate `v` can run cleanly from 0 to 1. Each vertex stores position, outward normal, tangent,
   `u` = arc length and `v` = position around the ring.
4. **Triangles.** Each quad between ring `i` and ring `i+1` becomes two triangles: `(a, d, b)` and
   `(b, d, e)`.

Does nothing if the curve has fewer than 2 samples or `sides < 3`.

---

## src/stitch.cpp: the shape of one knit or purl loop

### `sgn(StitchType)` (static helper)
Returns `+1` for Knit and `-1` for Purl. A purl is a knit loop mirrored front to back, so most depth
terms are simply multiplied by this sign.

### `stitchCurvePoint(ctx, params, t)`
The parametric formula for one complete stitch loop, `t ∈ [0,1]`, in the stitch's own cell
coordinates. The loop starts at the left sinker `(0, 0, zL)`, goes up the left leg, over the head,
down the right leg, and ends at the right sinker `(width, 0, zR)`. With `u = 2πt`:

- **x** = `width * (t + pinch * sin 2u)`. This mostly moves left to right. The `sin 2u` term pulls
  the lower legs in toward the column center (the "V" of a knit stitch) and pushes the head outward,
  so the next row's legs fit inside the head.
- **y** = `height * loopHeight * (1 - cos u) / 2`. Goes from 0 up to the head at the middle and back
  to 0. `loopHeight > 1` means the head reaches up into the next row, where it gets caught.
- **z** (depth) combines several "bumps", each active only in its own part of the loop. Each is the
  positive part of `±cos 2u`, raised to the power `flatness`:
  - `legs` (around t = ¼ and ¾): placed at `+legDepth * s` (in front for knit).
  - `sinkL` / `sinkR` (the two ends): placed at `-depth * s` (behind for knit).
  - `head` (middle half): placed at `-depth * sa`, where `sa` is the sign of the stitch **above**.
    A knit worked into this loop pulls its head to the back. A purl above leaves it at the front.
  - **Junction blend.** Two narrow Gaussians (`wL`, `wR`, width 0.03 in t) bend the very ends to the
    shared junction depth `zL = -½(s + s_left) * depth` (and the same for `zR`). The result: K|K
    junctions sit behind, P|P in front, and K|P at z = 0. Both neighbors compute the same value, so
    the yarn is continuous between stitches.

`flatness < 1` makes each bump flatter at the top. The yarn then stays at each depth longer and moves
between depths faster, which helps it get past the loop below without touching it.

### `stitchControlPoints(ctx, params, n = 16)`
Samples `stitchCurvePoint` at `n+1` evenly spaced values of `t`. It then sets the first and last
point exactly to `(0, 0, z)` and `(width, 0, z)`, so that neighboring stitches share the same
junction point. These points are used as B-spline control points, not as the final curve.

---

## src/pattern.cpp / pattern.hpp: reading pattern files

### `trim(s)` (static helper)
Removes leading and trailing spaces, tabs, `\r` and `\n`. Returns `""` for a string that is only
whitespace.

### `parsePatternText(text)`
Turns pattern text into a `Pattern` (grid of `StitchType`, width, rows, error message).

1. Reads the text line by line. Everything after `#` is removed (comments).
2. A line starting with `@` is a directive. It must be `@front` or `@worked` (any capitalization)
   and must come **before** the first stitch row. Anything else gives an error.
3. Every other character must be `K` or `P` (either case). Whitespace is skipped. Any other
   character gives an error with the line number. Empty rows are skipped.
4. Every row must have as many stitches as the first one. Otherwise it reports an error.
5. **Converting to the front view** (`grid[0]` is always the bottom row, `col 0` the left):
   - `@front`: the file is a picture of the front, top row first, so the rows are just reversed.
   - `@worked`: line `i` is row `i`. On right-side rows (even rows) the row is reversed, because
     they are worked right to left, so the first stitch written is the rightmost. On wrong-side rows
     K and P are swapped, because a stitch worked from the back looks like the opposite stitch from
     the front. The order is kept: a WS row is worked left to right as seen from the front.

On any error, `pat.error` is set and the function returns right away. Callers check
`pat.error.empty()`.

### `parsePatternFile(path)`
Reads the whole file into a string and calls `parsePatternText`. If the file cannot be opened, it
returns a `Pattern` with `error = "cannot open <path>"`.

### `rowWorkedRightToLeft(row)` (inline, pattern.hpp)
`true` for even rows. Row 0 is a right-side row worked right to left, and the direction alternates
from row to row. Both the parser and `buildSwatch` use this, so they always agree.

---

## src/swatch.cpp: building the whole swatch

### `buildSwatch(pattern, swatchParams)`
Builds the yarn path for the whole grid and returns a `Swatch`: control points, sampled strands, a
loop index (`loops[row][col]`) and the tube mesh.

**For each row `r`:**
1. **Lay out the row left to right.** For each stitch `c` it fills a `StitchContext`: `self`, `above`
   (or `self` on the top row), and `left`/`right` (or `self` at the edges). It gets
   `stitchControlPoints` and moves them to `(c*W, r*H, 0)`. Neighboring stitches share their
   junction point, so the first point of every stitch except stitch 0 is dropped.
2. **Apply the working direction.** The loop shape is mirror-symmetric, so a row worked right to
   left is just the same points in reverse order. `local(i)` converts a left-to-right index into
   the index in yarn order.
3. **Choose the strand.** With `joinRows` (the default), the whole swatch is one yarn. Otherwise
   each row starts a new strand.
4. **Turning loop.** When a row continues an existing strand, three extra control points connect
   the end of the previous row to the start of this one. They bulge outward past the edge by
   `turnReach * W` (to the right if the previous row ended on the right half, otherwise to the
   left), so the turn does not cut through the edge stitches.
5. **Remember where each stitch is.** For each stitch it stores which control points begin and end
   that stitch (`PendingLoop`). Sample indices are only known after the spline is sampled.

**For each strand:**
1. Samples the control points with `sampleBSpline` (clamped ends).
2. Converts each stored control-point index `k` to a sample index. Because of the two extra copies
   at the start of a clamped spline, control point `k` lies closest to the start of segment `k+1`,
   which is sample `(k+1) * samplesPerSegment`. The first and last points map to the first and last
   samples. The result is stored as `loops[row][col] = {strand, min, max}`.
3. Adds the strand's tube to the shared mesh with `appendTube`.

`sw.width` / `sw.height` are the grid size (`stitches × stitch width`, `rows × row height`), used by
the viewer to center the camera.

---

## src/check.cpp: geometry checks

### `stitchLoop(swatch, row, col)`
Returns the yarn samples of one stitch, from one sinker junction to the other, using
`loops[row][col]`. The polyline is treated as closed: the straight line from the last point back to
the first is implied.

### `legThroughPath(swatch, row, col, rightLeg)`
Builds a closed path for **one leg** of a stitch. It takes the samples from that leg's sinker up to
the head apex (the middle sample), then closes the path far away from the fabric: 50 units straight
up from the apex, then 50 units behind the fabric, then back to directly behind the sinker. The
closing path stays far outside the fabric, so only the real yarn part can pass through any other
loop.

Why per leg: a whole loop closed at its base is **not** linked with the loop below, even in real
knitting, because its two legs pass through in opposite senses and cancel out. Testing each leg on
its own shows whether the stitch was really pulled through.

### `linkingNumber(A, B)`
Computes the Gauss linking number of two closed polylines with the exact formula of Klenin &
Langowski (2000). For each pair of segments (one from A, one from B) it computes the solid angle
they span from the four normals of the quadrilateral `p1,p2,p3,p4` (sum of four `asin` terms). The
sign comes from `dot(cross(p4-p3, p2-p1), p3-p1)`. The total divided by `4π` is (nearly) an integer
when the curves do not touch: 0 = not linked, ±1 = passes through once. Cost is O(|A|·|B|).

### `checkSwatch(swatch, sepFactor = 6)`
Runs three checks and returns a `GeometryReport`. `ok` is true only if all three pass.

1. **Yarn–yarn intersection.** Puts every sample into a spatial hash grid with cell size `2R`. For
   each sample, it looks at the 27 surrounding cells and measures the distance to every other
   sample there, counting each pair once. Pairs on the same strand that are within
   `sepFactor * R` of each other in arc length are skipped, since they are just neighbors along the
   same yarn. It records the smallest distance and where it happens (`worstA`, `worstB`). Every pair
   closer than `2R` (two yarn radii) counts as a violation.
   *Note:* the header comment says "same row", but the code compares **strand** and arc length. With
   `joinRows` the whole swatch is one strand, and the arc-length test is what makes this work.
2. **Curvature.** For every three consecutive samples, it computes the radius of the circle through
   them (`|ab|·|bc|·|ca| / (2·|cross(b-a, c-a)|)`). The smallest one must be ≥ `R`. Otherwise the
   tube would fold into itself on the inside of the bend.
3. **Interlocking.** For every stitch that has a stitch above it, it computes the linking number of
   `stitchLoop(r, col)` with each leg path of the stitch at `(r+1, col)`. Both values must be about
   ±1 and equal to each other (tolerance 0.25), meaning both legs went through in the same
   direction. Failures are counted in `unlinked`, and the first one is stored in `badRow`/`badCol`.

---

## src/main.cpp: interactive viewer

| Function | What it does |
|---|---|
| `GL_FUNCS` / `DECL` macros | List every OpenGL function the viewer uses and declare a function pointer for each, so no separate GL loader library is needed. |
| `loadGL()` | Fills each pointer with `glfwGetProcAddress`. Prints any missing function and returns `false` if one is missing. |
| `mul(a, b)` | 4×4 matrix multiply, column-major (same layout as GLSL). |
| `perspective(fovy, aspect, near, far)` | Standard OpenGL perspective projection matrix. |
| `lookAt(eye, at, up)` | View matrix: builds the camera axes (`s`, `u`, `-f`) and the translation. |
| `compile(type, src)` | Compiles one shader and prints the error log if it fails. |
| `scanPatterns()` | Lists `patterns/*.txt`, sorted (only when `<filesystem>` is available). |
| `onKey` | Esc quits, R reloads, W toggles wireframe, Up/Down go to the previous/next pattern (wrapping around). Each sets `g_dirty` so the swatch is rebuilt. |
| `onMouse` | Starts or stops a left-button drag and remembers the cursor position. |
| `onCursor` | While dragging, changes yaw/pitch by 0.01 rad per pixel. Pitch is limited to ±1.5 rad. |
| `onScroll` | Zooms by a factor of 0.9 per scroll step, never closer than distance 1. |
| `main` | Picks the starting file (the command-line argument, which is added to the list if not already in it). Creates a GLFW window with an OpenGL 3.3 core context, loads GL, builds the shader program. Each frame: if `g_dirty`, parse → `buildSwatch` → upload position+normal (6 floats per vertex) and indices, recenter the camera, and show the pattern size or the parse error in the window title. Then build the orbit camera from yaw/pitch/distance and draw. |

The shaders are minimal: the vertex shader transforms by `uMVP`, and the fragment shader uses simple
fixed-direction lighting from the normal. This is only meant to show the shape, not realistic yarn.

---

## tests/check_geometry.cpp

### `expectSameGrid(name, worked, front)`
Parses the same pattern written as `@worked` and as `@front`, and checks that both give the same
grid. Prints OK/FAIL and returns 1 on failure.

### `main(argc, argv)`
Optional arguments: yarn radius, samples per segment. It runs five test grids (stockinette, all purl,
garter, 2×2 rib, seed) twice: once as one joined yarn and once as separate row strands. For each it
prints the `checkSwatch` results and where the problem is if one fails. Then it runs three
`@worked`→front conversion tests (garter, stockinette, row direction / WS swap). Exit code is 1 if
anything failed.

---

## tests/tune_template.cpp

### `score(swatchParams)`
Builds all five test grids and returns one number:
- **negative** (minus the number of non-interlocked loops) if any stitch is not pulled through;
- otherwise the worst of `minDistance / 2R` and `minCurvatureRadius / R` over all grids. A score of
  1 or more means everything passes.

### `main(argc, argv)`
Coordinate-descent search over the five loop-shape settings (`depth`, `legDepth`, `loopHeight`,
`pinch`, `flatness`), each kept within its own min/max range. Each round tries moving every setting
up and down by its step size, keeps any change that improves the score, and repeats until nothing
improves. Then the step sizes are halved. It runs 6 rounds and prints the best values to paste into
`StitchParams` in [src/stitch.hpp](src/stitch.hpp).

---

## tools/swatch_obj.cpp

### `main(argc, argv)`
`swatch_obj pattern.txt out.obj [yarnRadius]`. Parses the pattern, builds the swatch, and writes a
Wavefront OBJ file: `v` lines, `vn` lines, and `f a//a b//b c//c` faces (OBJ indices start at 1). It
then runs `checkSwatch` and prints the mesh size and the intersection result. The exit code is
nonzero if the check fails, so it can be used in scripts.

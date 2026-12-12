#pragma once
#include <string>
#include <vector>
#include "stitch.hpp"

// A pattern is a grid: ONE CHARACTER = ONE STITCH = ONE GRID CELL.
//   K = knit, P = purl. Spaces are ignored, '#' starts a comment, blank lines are skipped.
//   All rows must have the same number of stitches.
//
// Two ways to write it (pick with a line containing only @front or @worked; @front is the default):
//
//   @front   The file is a picture of the RIGHT SIDE of the finished swatch. The FIRST line is the
//            TOP row. Each character is how the stitch looks from the front, so a stitch knitted on
//            a wrong-side row is written P.
//
//   @worked  The file is the knitting instructions, row by row, as you work them. The FIRST line is
//            row 1 (the bottom), a right-side row; rows alternate RS / WS. Each line lists stitches
//            in the order you work them: right to left across the front on RS rows, left to right
//            on WS rows. On WS rows K and P are as worked from the back (a WS knit looks like a
//            purl from the front). Garter stitch is simply every row "KKKKKKKK".
//
//   # 2x2 rib, picture of the front          @worked
//   KKPPKKPPKK                               # 2x2 rib as instructions (K2, P2 / K2, P2)
//   KKPPKKPPKK                               KKPPKKPPKK
//                                            PPKKPPKKPP
//
// grid[row][col] is always the FRONT view: row 0 at the BOTTOM (the first row worked, a right-side
// row worked right to left), col 0 at the left.
struct Pattern {
    int width = 0;   // stitches per row
    int rows  = 0;
    bool worked = false;   // file was written in @worked form (grid is converted to the front view)
    std::vector<std::vector<StitchType>> grid;
    std::string error;   // non-empty if parsing failed
};

Pattern parsePatternText(const std::string& text);
Pattern parsePatternFile(const std::string& path);

// Direction row r is worked, as seen from the front. Row 0 is a right-side row, worked right to
// left; rows alternate.
inline bool rowWorkedRightToLeft(int row) { return row % 2 == 0; }

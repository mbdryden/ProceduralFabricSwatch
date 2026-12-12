#include "pattern.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

Pattern parsePatternText(const std::string& text) {
    Pattern pat;
    std::vector<std::vector<StitchType>> lines;   // in file order
    std::istringstream in(text);
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        size_t h = line.find('#');
        if (h != std::string::npos) line.erase(h);
        std::string t = trim(line);
        if (!t.empty() && t[0] == '@') {
            std::string d = t;
            std::transform(d.begin(), d.end(), d.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            if (d == "@front") pat.worked = false;
            else if (d == "@worked") pat.worked = true;
            else { pat.error = "line " + std::to_string(lineNo) + ": unknown directive '" + t + "' (use @front or @worked)"; return pat; }
            if (!lines.empty()) { pat.error = "line " + std::to_string(lineNo) + ": " + t + " must come before the first row"; return pat; }
            continue;
        }
        std::vector<StitchType> row;
        for (char ch : line) {
            if (std::isspace((unsigned char)ch)) continue;
            char c = (char)std::toupper((unsigned char)ch);
            if (c == 'K') row.push_back(StitchType::Knit);
            else if (c == 'P') row.push_back(StitchType::Purl);
            else {
                pat.error = "line " + std::to_string(lineNo) + ": unknown stitch '" + std::string(1, ch) +
                            "' (use K or P)";
                return pat;
            }
        }
        if (row.empty()) continue;
        if (!lines.empty() && row.size() != lines[0].size()) {
            pat.error = "line " + std::to_string(lineNo) + ": row has " + std::to_string(row.size()) +
                        " stitches, expected " + std::to_string(lines[0].size());
            return pat;
        }
        lines.push_back(std::move(row));
    }
    if (lines.empty()) { pat.error = "no stitches found"; return pat; }
    pat.rows = (int)lines.size();
    pat.width = (int)lines[0].size();
    if (!pat.worked) {
        pat.grid.assign(lines.rbegin(), lines.rend());   // first file line = top row = last grid row
    } else {
        // Instructions: line i is grid row i. Convert to the front view.
        for (int r = 0; r < pat.rows; ++r) {
            std::vector<StitchType> row = lines[r];
            if (rowWorkedRightToLeft(r)) {
                std::reverse(row.begin(), row.end());   // RS: first stitch worked is the rightmost
            } else {
                for (auto& s : row)                     // WS: worked from the back
                    s = (s == StitchType::Knit) ? StitchType::Purl : StitchType::Knit;
            }
            pat.grid.push_back(std::move(row));
        }
    }
    return pat;
}

Pattern parsePatternFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) { Pattern p; p.error = "cannot open " + path; return p; }
    std::stringstream ss;
    ss << f.rdbuf();
    return parsePatternText(ss.str());
}

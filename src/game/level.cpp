#include "level.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace lr {

void Level::clear() {
    rows.clear();
    maxCols = 0;
}

void Level::initBlank(int cols, int rowCount) {
    rows.assign((size_t)rowCount, std::string((size_t)cols, '.'));
    if (rowCount >= 2) {
        for (int c = 0; c < cols; ++c) {
            rows[rowCount - 2][c] = '#';
            rows[rowCount - 1][c] = '#';
        }
    }
    if (rowCount >= 3 && cols >= 4) {
        rows[rowCount - 3][2] = 'P';
        rows[rowCount - 3][cols - 3] = 'F';
    }
    maxCols = cols;
}

void Level::recomputeWidth() {
    maxCols = 0;
    for (const auto& row : rows) {
        if ((int)row.size() > maxCols) maxCols = (int)row.size();
    }
}

bool Level::loadFromText(const std::string& text, std::string& error, const std::string& label) {
    std::vector<std::string> parsed;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) continue;
        parsed.push_back(line);
    }

    if (parsed.empty()) {
        error = "Level file is empty: " + label;
        return false;
    }

    rows = std::move(parsed);
    recomputeWidth();
    if (maxCols <= 0) {
        error = "Level has zero columns: " + label;
        return false;
    }
    return true;
}

bool Level::saveToFile(const std::string& path, std::string& error) const {
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out) {
        error = "Could not save level to: " + path;
        return false;
    }
    for (const auto& row : rows) {
        out << row << '\n';
    }
    if (!out) {
        error = "Failed while writing level: " + path;
        return false;
    }
    return true;
}

char Level::get(int c, int r) const {
    if (r < 0 || r >= (int)rows.size()) return '.';
    if (c < 0 || c >= (int)rows[r].size()) return '.';
    return rows[r][c];
}

void Level::set(int c, int r, char ch) {
    if (r < 0 || r >= (int)rows.size() || c < 0) return;
    if (c >= (int)rows[r].size()) {
        rows[r].resize((size_t)(c + 1), '.');
    }
    rows[r][c] = ch;
    if (c + 1 > maxCols) maxCols = c + 1;
}

bool Level::solid(int c, int r) const {
    // Above and below the map are empty; left and right edges are solid walls.
    if (r < 0 || r >= (int)rows.size()) return false;
    if (c < 0 || c >= maxCols) return true;
    if (c >= (int)rows[r].size()) return false;
    return rows[r][c] == '#';
}

void moveX(Body& b, const Level& lv, float dt) {
    b.x += b.vx * dt;
    if (b.vx == 0.0f) return;

    int top = (int)std::floor(b.y / (float)TILE);
    int bottom = (int)std::floor((b.y + b.h - 0.01f) / (float)TILE);
    float edge = (b.vx > 0.0f) ? (b.x + b.w - 0.01f) : b.x;
    int col = (int)std::floor(edge / (float)TILE);

    for (int r = top; r <= bottom; ++r) {
        if (lv.solid(col, r)) {
            if (b.vx > 0.0f) {
                b.x = (float)(col * TILE) - b.w;
            } else {
                b.x = (float)((col + 1) * TILE);
            }
            b.vx = 0.0f;
            break;
        }
    }
}

void moveY(Body& b, const Level& lv, float dt) {
    b.y += b.vy * dt;
    b.onGround = false;
    if (b.vy == 0.0f) return;

    int left = (int)std::floor(b.x / (float)TILE);
    int right = (int)std::floor((b.x + b.w - 0.01f) / (float)TILE);
    float edge = (b.vy > 0.0f) ? (b.y + b.h - 0.01f) : b.y;
    int row = (int)std::floor(edge / (float)TILE);

    for (int c = left; c <= right; ++c) {
        if (lv.solid(c, row)) {
            if (b.vy > 0.0f) {
                b.y = (float)(row * TILE) - b.h;
                b.onGround = true;
            } else {
                b.y = (float)((row + 1) * TILE);
            }
            b.vy = 0.0f;
            break;
        }
    }
}

} // namespace lr

#pragma once

#include "../engine/math.hpp"

#include <string>
#include <vector>

namespace lr {

// Tile legend:
//   # solid, . empty, P player spawn, C coin, E enemy, ^ spike, F finish, S checkpoint
struct Level {
    std::vector<std::string> rows;
    int maxCols = 0;

    void clear();
    void initBlank(int cols, int rowCount);
    bool loadFromText(const std::string& text, std::string& error, const std::string& label = "level");
    bool saveToFile(const std::string& path, std::string& error) const;
    void recomputeWidth();

    int numRows() const { return (int)rows.size(); }
    int numCols() const { return maxCols; }
    float pixelWidth() const { return (float)(maxCols * TILE); }
    float pixelHeight() const { return (float)((int)rows.size() * TILE); }

    char get(int c, int r) const;
    void set(int c, int r, char ch);
    bool solid(int c, int r) const;
};

void moveX(Body& b, const Level& lv, float dt);
void moveY(Body& b, const Level& lv, float dt);

} // namespace lr

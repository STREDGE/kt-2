#pragma once
#include <string>
#include <vector>

#include "../engine/renderer.h"

struct StageBox {
    M4 m;
    V3 color;
    float emissive;
};

struct Stage {
    std::string name;
    std::vector<StageBox> boxes;
    std::vector<StageBox> spheres;
    Lighting light;
    V4 skyTop, skyBottom;
    std::vector<Point3D> snow;
    std::vector<V3> snowVel;

    void build(int variant);
    void update(float dt, float camX);
    void draw(Renderer& r) const;
};

int stageCount();

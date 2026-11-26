#pragma once

#include "Mesh.hpp"

#include <memory>

namespace claro {

struct PreviewTriangle {
    std::array<Projected, 3> points;
    std::array<Point2, 3> uv;
    const Surface* texture;
    double light;
    std::uint32_t color;
    int owner, material, left, right;
    bool highlighted;

    void Draw(Canvas& canvas) const;
};

class HardwarePreview {
public:
    HardwarePreview();
    ~HardwarePreview();
    bool Ready();
    bool Draw(Canvas& canvas, const std::vector<PreviewTriangle>& triangles, unsigned anisotropy = 1);
    void ClearTextures();
    void Reset();

private:
    struct Device;
    std::unique_ptr<Device> device;
    bool failed = false;
};

}

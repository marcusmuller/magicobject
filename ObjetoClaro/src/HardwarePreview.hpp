#pragma once

#include "Mesh.hpp"
#include "StudioEnvironment.hpp"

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

struct PreviewSceneVertex {
    float x,y,z,nx,ny,nz,u,v,editedU,editedV;
    std::uint32_t color,editedColor;
    int owner,material;
    unsigned flags;
};

struct PreviewSceneBatch {
    const Surface* original;
    const Surface* edited;
    unsigned first,count;
    unsigned pane=0;
    const Surface* studioBase=nullptr;
    std::array<const Surface*,3> studioMaps{};
};

struct PreviewSceneCamera {
    std::array<float,4> right,up,toward,screen,light,mapping;
    int left,edge;
    unsigned pane=0;
    bool operator==(const PreviewSceneCamera& other) const
    {
        return right==other.right && up==other.up && toward==other.toward && screen==other.screen &&
            light==other.light && mapping==other.mapping && left==other.left && edge==other.edge && pane==other.pane;
    }
};

struct PreviewSceneStyle {
    enum class Mode { Materials, Clay, XRay, XRayHidden, Studio };
    Mode mode=Mode::Materials;
    std::uint32_t color=0;
    float gloss=0, metal=0;
    bool iridescent=false, dark=false;
    std::shared_ptr<const StudioEnvironment> environment;
    float panoramaOpacity=0,panoramaBlur=0;
    bool operator==(const PreviewSceneStyle& other) const
    {
        return mode==other.mode && color==other.color && gloss==other.gloss &&
            metal==other.metal && iridescent==other.iridescent && dark==other.dark && environment==other.environment &&
            panoramaOpacity==other.panoramaOpacity && panoramaBlur==other.panoramaBlur;
    }
};

class HardwarePreview {
public:
    HardwarePreview();
    ~HardwarePreview();
    bool Ready();
    bool Draw(Canvas& canvas, const std::vector<PreviewTriangle>& triangles, unsigned anisotropy = 1,
              bool reuseDepthRange = false);
    bool UploadScene(const std::vector<PreviewSceneVertex>& vertices,std::vector<PreviewSceneBatch> batches);
    bool DrawScene(Canvas& canvas,const PreviewSceneCamera* cameras,std::size_t count,unsigned anisotropy = 1,
                   PreviewSceneStyle style={},const PreviewSceneStyle* paneStyles=nullptr);
    void ClearScene();
    void ClearTextures();
    void Reset();

private:
    struct Device;
    std::unique_ptr<Device> device;
    bool failed = false;
};

}

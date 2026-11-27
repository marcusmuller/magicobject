#pragma once

#include "Mesh.hpp"
#include <algorithm>
#include <cmath>
#include <tuple>

namespace magic {

enum class UvProjection { Original, Box, Planar, Spherical, Cylindrical };

struct UvMapping {
    UvProjection projection=UvProjection::Original;
    int axis=2;
    double repeat=1., angle=0., offsetU=0., offsetV=0.;
};

inline bool SameUvMapping(const UvMapping& a,const UvMapping& b)
{
    return std::tie(a.projection,a.axis,a.repeat,a.angle,a.offsetU,a.offsetV)==
        std::tie(b.projection,b.axis,b.repeat,b.angle,b.offsetU,b.offsetV);
}

inline claro::Bounds UvBounds(const claro::Piece& piece,int material)
{
    claro::Bounds bounds{{INFINITY,INFINITY,INFINITY},{-INFINITY,-INFINITY,-INFINITY}};
    for (const auto& face : piece.faces) {
        if (face.material!=material) continue;
        for (const auto index : face.v) {
            const auto p=piece.vertices[index];
            bounds.low={std::min(bounds.low.x,p.x),std::min(bounds.low.y,p.y),std::min(bounds.low.z,p.z)};
            bounds.high={std::max(bounds.high.x,p.x),std::max(bounds.high.y,p.y),std::max(bounds.high.z,p.z)};
        }
    }
    return bounds;
}

struct UvProjector {
    UvMapping mapping;
    claro::Bounds bounds;
    claro::TextureRotation rotation;
    claro::Vec3 center, size;
    double tile;

    UvProjector(UvMapping settings,claro::Bounds extent)
        : mapping(settings),bounds(extent),rotation(static_cast<int>(settings.angle)),
        center((bounds.low+bounds.high)*.5),size(bounds.high-bounds.low),
        tile(std::max({size.x,size.y,size.z,1e-12})) {}

    static bool Wraps(UvProjection projection)
    {
        return projection==UvProjection::Spherical || projection==UvProjection::Cylindrical;
    }

    claro::Point2 ProjectPoint(claro::Vec3 vertex,int axis,UvProjection projection) const
    {
        using namespace claro;
        const auto p=vertex-center;
        const Vec3 oriented=axis==0 ? Vec3{p.y,p.z,p.x} : axis==1 ? Vec3{p.x,-p.z,p.y} : p;
        if (!Wraps(projection)) return {.5+oriented.x/tile,.5+oriented.y/tile};
        constexpr double pi=3.14159265358979323846;
        const auto height=axis==0 ? size.x : axis==1 ? size.y : size.z;
        return {.5+std::atan2(oriented.y,oriented.x)/(2*pi),projection==UvProjection::Spherical ?
            .5+std::atan2(oriented.z,std::hypot(oriented.x,oriented.y))/pi :
            .5+oriented.z/std::max(height,1e-12)};
    }

    std::array<claro::Point2,3> Project(const claro::Piece& piece,const claro::Triangle& face,
        const std::vector<claro::Point2>* projected=nullptr) const
    {
        using namespace claro;
        const auto projection=mapping.projection==UvProjection::Original && !face.mapped ?
            UvProjection::Box : mapping.projection;
        auto uv=face.uv;
        if (projection!=UvProjection::Original) {
            auto axis=mapping.axis;
            if (projection==UvProjection::Box) {
                const auto a=piece.vertices[face.v[0]],b=piece.vertices[face.v[1]],c=piece.vertices[face.v[2]];
                const auto normal=Cross(b-a,c-a);
                axis=std::abs(normal.z)>=std::max(std::abs(normal.x),std::abs(normal.y)) ? 2 :
                    std::abs(normal.x)>std::abs(normal.y) ? 0 : 1;
            }
            for (int k=0;k<3;++k)
                uv[k]=projected ? (*projected)[face.v[k]] : ProjectPoint(piece.vertices[face.v[k]],axis,projection);
            if (Wraps(projection)) {
                // Unwrap the seam within this triangle so pixels don't interpolate around the whole image.
                const auto range=std::minmax({uv[0].x,uv[1].x,uv[2].x});
                if (range.second-range.first>.5)
                    for (auto& point : uv)
                        if (point.x<.5) point.x+=1.;
            }
        }
        return uv;
    }

    std::array<claro::Point2,3> Map(const claro::Piece& piece,const claro::Triangle& face,
        const std::vector<claro::Point2>* projected=nullptr) const
    {
        auto uv=rotation.Apply(Project(piece,face,projected));
        for (auto& point : uv) {
            point.x=(point.x-.5)*mapping.repeat+.5+mapping.offsetU;
            point.y=(point.y-.5)*mapping.repeat+.5+mapping.offsetV;
        }
        return uv;
    }
};

} // namespace magic

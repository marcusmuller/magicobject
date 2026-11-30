#pragma once

#include "Glb.hpp"
#include "Import.hpp"

#include <algorithm>
#include <cmath>

namespace claro {

struct MaterialPbrEdit {
    magic::TwinmotionMaps source;
    int roughness=-1;
    int normalStrength=100;
    bool bump=false;
};

inline double PbrComponent(std::uint32_t pixel,int shift)
{
    return ((pixel>>shift)&255)/255.;
}

inline std::uint32_t PbrRgb(double r,double g,double b)
{
    const auto byte=[](double value) { return std::uint32_t(std::lround(std::clamp(value,0.,1.)*255)); };
    return 0xff000000u|(byte(r)<<16)|(byte(g)<<8)|byte(b);
}

inline Surface BakeRoughness(const Surface& map,int factor)
{
    if (factor<0 || (factor==100 && !map.preview.empty())) return map;
    const bool textured=!map.preview.empty();
    Canvas image(textured ? map.previewWidth : 1,textured ? map.previewHeight : 1);
    for (std::size_t i=0;i<image.pixels.size();++i) {
        const double source=textured ? PbrComponent(map.preview[i],16) : 1.;
        const auto value=source*factor/100.;
        image.pixels[i]=PbrRgb(value,value,value);
    }
    return DecodeProjectImage(EncodeReferenceCanvas(image));
}

inline Surface BakeNormal(const Surface& map,bool bump,int strength)
{
    if (map.preview.empty() || (!bump && strength==100)) return map;
    const auto width=map.previewWidth,height=map.previewHeight;
    Canvas image(width,height);
    const auto heightAt=[&](int x,int y) {
        const auto pixel=map.preview[std::size_t((y+height)%height)*width+(x+width)%width];
        return .2126*PbrComponent(pixel,16)+.7152*PbrComponent(pixel,8)+.0722*PbrComponent(pixel,0);
    };
    const double scale=strength/100.;
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        const auto index=std::size_t(y)*width+x;
        const auto pixel=map.preview[index];
        const Vec3 direction=bump ? Vec3{
            (heightAt(x-1,y)-heightAt(x+1,y))*scale*3,
            (heightAt(x,y+1)-heightAt(x,y-1))*scale*3,1} :
            Vec3{(2*PbrComponent(pixel,16)-1)*scale,(2*PbrComponent(pixel,8)-1)*scale,
                std::max(.01,2*PbrComponent(pixel,0)-1)};
        const auto normal=Unit(direction);
        image.pixels[index]=PbrRgb(normal.x*.5+.5,normal.y*.5+.5,normal.z*.5+.5);
    }
    return DecodeProjectImage(EncodeReferenceCanvas(image));
}

inline magic::TwinmotionMaps BakeMaterialPbr(const MaterialPbrEdit& edit)
{
    return {edit.source.baseColor,BakeNormal(edit.source.normal,edit.bump,edit.normalStrength),
        BakeRoughness(edit.source.roughness,edit.roughness),edit.source.metallic,false};
}

inline Canvas RenderMaterialSphere(const Surface& source,const magic::TwinmotionMaps* maps,
    int backgroundR,int backgroundG,int backgroundB)
{
    constexpr int size=132,samples=2;
    Canvas frame(size,size);
    const auto sample=[](const Surface& map,double u,double v,std::uint32_t fallback) {
        if (map.preview.empty()) return fallback;
        const int x=std::min(map.previewWidth-1,int(u*map.previewWidth));
        const int y=std::min(map.previewHeight-1,int(v*map.previewHeight));
        return map.preview[std::size_t(y)*map.previewWidth+x];
    };
    const auto background=PbrRgb(backgroundR/255.,backgroundG/255.,backgroundB/255.);
    const auto sourceColor=PbrRgb(source.r,source.g,source.b);
    const auto& base=maps && !maps->baseColor.preview.empty() ? maps->baseColor : source;
    const Vec3 light=Unit({-.52,.67,.61}), half=Unit(light+Vec3{0,0,1});
    const Vec3 fill=Unit({.66,.33,.55});
    constexpr double pi=3.141592653589793;
    for (int row=0;row<size;++row) for (int col=0;col<size;++col) {
        double r=0,g=0,b=0;
        for (int sy=0;sy<samples;++sy) for (int sx=0;sx<samples;++sx) {
            const double x=(2*(col+(sx+.5)/samples)-size)/(size-9);
            const double y=(size-2*(row+(sy+.5)/samples))/(size-9);
            const double distance=x*x+y*y;
            if (distance>=1.) {
                r+=PbrComponent(background,16); g+=PbrComponent(background,8); b+=PbrComponent(background,0);
                continue;
            }
            const double z=std::sqrt(1-distance);
            const double u=std::atan2(x,z)/(2*pi)+.5, v=std::acos(y)/pi;
            Vec3 n{x,y,z};
            if (maps && !maps->normal.preview.empty()) {
                const auto pixel=sample(maps->normal,u,v,0xff8080ff);
                const auto tangent=Unit({z,0,-x});
                const auto bitangent=Cross(n,tangent);
                n=Unit(tangent*(2*PbrComponent(pixel,16)-1)+bitangent*(2*PbrComponent(pixel,8)-1)+
                    n*std::max(.01,2*PbrComponent(pixel,0)-1));
            }
            const auto color=sample(base,u,v,sourceColor);
            const double metal=maps ? PbrComponent(sample(maps->metallic,u,v,0xff000000),16) : 0.;
            const double rough=maps ? PbrComponent(sample(maps->roughness,u,v,0xffc2c2c2),16) : .76;
            const double diffuse=.29+.66*std::max(0.,Dot(n,light))+.19*std::max(0.,Dot(n,fill));
            const double highlight=std::pow(std::max(0.,Dot(n,half)),9+139*(1-rough)*(1-rough));
            const double spec=highlight*(1.65-.96*rough);
            const auto render=[&](int shift) {
                const double tint=std::pow(PbrComponent(color,shift),2.2);
                const double shaded=tint*diffuse*(1-.57*metal)+spec*(.04*(1-metal)+tint*metal);
                return std::pow(std::clamp(shaded,0.,1.),1./2.2);
            };
            r+=render(16); g+=render(8); b+=render(0);
        }
        frame.pixels[std::size_t(row)*size+col]=PbrRgb(r/(samples*samples),g/(samples*samples),b/(samples*samples));
    }
    return frame;
}

}

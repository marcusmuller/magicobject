#include "StudioEnvironment.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <zlib.h>
#include <DirectXPackedVector.h>

#define TINYEXR_USE_MINIZ 0
#define TINYEXR_IMPLEMENTATION
#include "../vendor/tinyexr/tinyexr.h"
#define STB_IMAGE_STATIC
#define STBI_ONLY_HDR
#define STB_IMAGE_IMPLEMENTATION
#include "../../assimp-5.4.3/contrib/stb/stb_image.h"

namespace claro {
std::shared_ptr<const StudioEnvironment> LoadStudioEnvironment(const std::filesystem::path& file)
{
    const auto size=std::filesystem::file_size(file);
    if (!size || size>(256u<<20)) throw std::runtime_error("HDRI file is too large or empty.");
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    std::ifstream stream(file,std::ios::binary);
    if (!stream.read(reinterpret_cast<char*>(bytes.data()),bytes.size())) throw std::runtime_error("Could not read HDRI.");
    int width=0,height=0;
    float* image=nullptr;
    if (_wcsicmp(file.extension().c_str(),L".hdr")==0) {
        int channels=0;
        if (!stbi_info_from_memory(bytes.data(),int(bytes.size()),&width,&height,&channels) ||
            width<16 || height<8 || width>8192 || height>4096)
            throw std::runtime_error("Unsupported HDR dimensions.");
        image=stbi_loadf_from_memory(bytes.data(),int(bytes.size()),&width,&height,&channels,4);
    } else {
        EXRVersion version{};
        if (ParseEXRVersionFromMemory(&version,bytes.data(),bytes.size())!=TINYEXR_SUCCESS ||
            version.multipart || version.non_image) throw std::runtime_error("Unsupported OpenEXR.");
        EXRHeader header{};
        InitEXRHeader(&header);
        const char* error=nullptr;
        const int parsed=ParseEXRHeaderFromMemory(&header,&version,bytes.data(),bytes.size(),&error);
        const auto dimensions=header.data_window;
        FreeEXRHeader(&header);
        if (error) FreeEXRErrorMessage(error);
        const auto w=1LL+dimensions.max_x-dimensions.min_x,h=1LL+dimensions.max_y-dimensions.min_y;
        if (parsed!=TINYEXR_SUCCESS || w<16 || h<8 || w>8192 || h>4096)
            throw std::runtime_error("Unsupported EXR dimensions.");
        error=nullptr;
        if (LoadEXRFromMemory(&image,&width,&height,bytes.data(),bytes.size(),&error)!=TINYEXR_SUCCESS) {
            if (error) FreeEXRErrorMessage(error);
            throw std::runtime_error("Could not decode OpenEXR.");
        }
    }
    const std::unique_ptr<float,decltype(&std::free)> pixels(image,&std::free);
    if (!pixels || width<16 || height<8 || std::abs(width-2*height)>2)
        throw std::runtime_error("Use an equirectangular 2:1 HDRI.");
    // A common lighting resolution keeps shader and memory costs identical for 1K and 2K.
    auto result=std::make_shared<StudioEnvironment>();
    result->width=512;
    result->height=256;
    result->rgba.resize(result->width*result->height*4);
    for (int y=0;y<result->height;++y) for (int x=0;x<result->width;++x) {
        const int left=x*width/result->width,right=std::max(left+1,(x+1)*width/result->width);
        const int top=y*height/result->height,bottom=std::max(top+1,(y+1)*height/result->height);
        auto* out=&result->rgba[(y*result->width+x)*4];
        for (int sy=top;sy<bottom;++sy) for (int sx=left;sx<right;++sx)
            for (int k=0;k<3;++k) {
                const float value=pixels.get()[(sy*width+sx)*4+k];
                if (std::isfinite(value)) out[k]+=std::clamp(value,0.f,65504.f);
            }
        for (int k=0;k<3;++k) out[k]/=(right-left)*(bottom-top);
        out[3]=1;
    }
    // The visual panorama keeps its own resolution. The lighting cache stays compact.
    result->panoramaWidth=std::min(width,4096);
    result->panoramaHeight=std::min(height,2048);
    result->panorama.resize(std::size_t(result->panoramaWidth)*result->panoramaHeight*4);
    for (int y=0;y<result->panoramaHeight;++y) for (int x=0;x<result->panoramaWidth;++x) {
        const int left=x*width/result->panoramaWidth,right=std::max(left+1,(x+1)*width/result->panoramaWidth);
        const int top=y*height/result->panoramaHeight,bottom=std::max(top+1,(y+1)*height/result->panoramaHeight);
        auto* dst=&result->panorama[(std::size_t(y)*result->panoramaWidth+x)*4];
        float rgba[3]{};
        for (int sy=top;sy<bottom;++sy) for (int sx=left;sx<right;++sx)
            for (int channel=0;channel<3;++channel) {
                const float value=pixels.get()[(std::size_t(sy)*width+sx)*4+channel];
                if (std::isfinite(value)) rgba[channel]+=std::clamp(value,0.f,65504.f);
            }
        for (int channel=0;channel<3;++channel)
            dst[channel]=DirectX::PackedVector::XMConvertFloatToHalf(rgba[channel]/((right-left)*(bottom-top)));
        dst[3]=0x3c00;
    }
    return result;
}
}

#pragma once

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

struct StorylandTextureUploadLevelKey {
    uintptr_t pixels=0;
    uintptr_t ps2Alpha=0;
    size_t pixelBytes=0;
    size_t alphaBytes=0;
    int width=0;
    int height=0;
    bool ps2FiveBitColor=false;

    bool operator<(const StorylandTextureUploadLevelKey& other) const {
        return std::tie(pixels,ps2Alpha,pixelBytes,alphaBytes,width,height,ps2FiveBitColor)<
            std::tie(other.pixels,other.ps2Alpha,other.pixelBytes,other.alphaBytes,
                other.width,other.height,other.ps2FiveBitColor);
    }
};

struct StorylandTextureUploadKey {
    StorylandTextureUploadLevelKey base;
    bool pspRaster=false;
    bool clampU=false;
    bool clampV=false;
    std::vector<StorylandTextureUploadLevelKey> mipLevels;

    bool operator<(const StorylandTextureUploadKey& other) const {
        return std::tie(base,pspRaster,clampU,clampV,mipLevels)<
            std::tie(other.base,other.pspRaster,other.clampU,other.clampV,other.mipLevels);
    }
};

template<class Image>
StorylandTextureUploadLevelKey storylandTextureUploadLevelKey(const Image& image) {
    return {reinterpret_cast<uintptr_t>(image.rgba.data()),
        reinterpret_cast<uintptr_t>(image.ps2Alpha.data()),image.rgba.size(),image.ps2Alpha.size(),
        image.width,image.height,image.ps2FiveBitColor};
}

template<class Image>
StorylandTextureUploadKey storylandTextureUploadKey(const Image& image) {
    StorylandTextureUploadKey key;
    key.base=storylandTextureUploadLevelKey(image);
    key.pspRaster=image.pspRaster;
    key.clampU=image.pspRaster&&image.pspClampU;
    key.clampV=image.pspRaster&&image.pspClampV;
    key.mipLevels.reserve(image.mipLevels.size());
    for(const auto& level:image.mipLevels)
        key.mipLevels.push_back(storylandTextureUploadLevelKey(level));
    return key;
}

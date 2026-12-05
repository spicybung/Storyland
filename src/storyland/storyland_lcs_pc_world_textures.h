#pragma once

#include "src/leeds/leeds_archive.h"
#include "src/storyland/storyland_pc_assets.h"
#include <algorithm>
#include <map>
#include <memory>
#include <unordered_map>

// The third authored level in each PC sign is the original raster at its
// native size. Compare every RGBA byte so anonymous sector IDs and unrelated
// dictionary entries with the same raster name cannot alias.
class StorylandLcsPcWorldTextures {
public:
    void clearBindings() { bindings.clear(); }

    const StorylandDirectTextureResource* select(const StorylandDirectTextureResource* source,
        bool lcs, bool pcMode) {
        if (!source || !lcs || !pcMode || source->rgba.empty()) return source;
        if (!loaded) {
            std::vector<StorylandPcTexture> textures;
            std::string diagnostic;
            storylandReadPcTextures(StorylandPcTexturePack::LcsWorldSigns, textures, diagnostic);
            for (auto& texture : textures) {
                auto& image = texture.image;
                if (image.mipLevels.size() != 2) continue;
                const auto& base = image.mipLevels.back();
                if (base.width * 4 != image.width || base.height * 4 != image.height ||
                    image.mipLevels.front().width != base.width * 2 ||
                    image.mipLevels.front().height != base.height * 2) continue;
                const auto shape = std::make_pair(base.width, base.height);
                Sign sign;
                sign.pixels = std::move(image.rgba);
                sign.middle = std::move(image.mipLevels.front());
                sign.original = std::move(image.mipLevels.back());
                signs[shape].push_back(std::move(sign));
            }
            loaded = true;
        }
        const auto candidates = signs.find({source->width, source->height});
        if (candidates == signs.end()) return source;
        auto& binding = bindings[source];
        const auto pixels = source->rgba.owner();
        if (binding.pixels.expired() || binding.pixels.owner_before(pixels) || pixels.owner_before(binding.pixels)) {
            binding.pixels = pixels;
            binding.variant.reset();
            for (const auto& sign : candidates->second) {
                if (!std::equal(source->rgba.begin(), source->rgba.end(),
                        sign.original.rgba.begin(), sign.original.rgba.end())) continue;
                auto variant = std::make_unique<StorylandDirectTextureResource>(*source);
                variant->width = source->width * 4;
                variant->height = source->height * 4;
                variant->bpp = 32;
                variant->rgba = sign.pixels;
                variant->ps2Alpha.clear();
                variant->ps2FiveBitColor = false;
                RgbaMipLevel retail = sign.original;
                retail.ps2Alpha = source->ps2Alpha;
                retail.ps2FiveBitColor = source->ps2FiveBitColor;
                std::vector<RgbaMipLevel> levels;
                levels.reserve(2 + source->mipLevels.size());
                levels.push_back(sign.middle);
                levels.push_back(std::move(retail));
                levels.insert(levels.end(), source->mipLevels.begin(), source->mipLevels.end());
                variant->mipLevels = std::move(levels);
                variant->storageBytes = uint32_t(storylandDirectTextureDecodedBytes(*variant));
                binding.variant = std::move(variant);
                break;
            }
        }
        return binding.variant ? binding.variant.get() : source;
    }

private:
    struct Sign {
        StorylandSharedBuffer<uint8_t> pixels;
        RgbaMipLevel middle, original;
    };
    struct Binding {
        std::weak_ptr<const std::vector<uint8_t>> pixels;
        std::unique_ptr<StorylandDirectTextureResource> variant;
    };
    std::map<std::pair<int,int>, std::vector<Sign>> signs;
    std::unordered_map<const StorylandDirectTextureResource*, Binding> bindings;
    bool loaded = false;
};

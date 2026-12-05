#pragma once

#include "src/leeds/leeds_texture.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

enum class StorylandHalloweenSkin : uint8_t { Original, Green, DarkGreen, Runner };

template<class Ped>
StorylandHalloweenSkin storylandHalloweenSkin(const Ped& ped) {
    if(!ped.zombie.active||!ped.zombie.halloween)return StorylandHalloweenSkin::Original;
    if(ped.zombie.runner)return StorylandHalloweenSkin::Runner;
    const auto identity=ped.speechIdentity^(ped.speechIdentity>>32);
    return (identity&1u)?StorylandHalloweenSkin::DarkGreen:StorylandHalloweenSkin::Green;
}

template<class Ped>
bool storylandShowInfectedBlip(const Ped& ped) {
    return ped.zombie.active&&ped.zombie.halloween&&ped.health>0&&ped.renderAlpha>0;
}
enum class StorylandPedRadarDot { Hidden, Normal, Infected };

template<class Ped>
StorylandPedRadarDot storylandPedRadarDot(const Ped& ped,bool showOrdinary) {
    if(ped.zombie.active&&ped.zombie.halloween)
        return storylandShowInfectedBlip(ped)?StorylandPedRadarDot::Infected:StorylandPedRadarDot::Hidden;
    return showOrdinary?StorylandPedRadarDot::Normal:StorylandPedRadarDot::Hidden;
}
constexpr uint32_t storylandInfectedBlipColor=0xff62e84au;

enum class StorylandPedSkinRegion { None, Exposed, Face, LowerLeftPortrait, StreetWoman, Shopper, CityWoman };

inline StorylandPedSkinRegion storylandPedSkinRegion(std::string name) {
    std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){return char(std::tolower(c));});
    if(name=="female02"||name=="b_wom3")return StorylandPedSkinRegion::LowerLeftPortrait;
    if(name=="st_womflesh")return StorylandPedSkinRegion::StreetWoman;
    if(name=="shopper3_flesh")return StorylandPedSkinRegion::Shopper;
    if(name=="ct_womflesh")return StorylandPedSkinRegion::CityWoman;
    // Retail LCS half-face portraits whose raster names omit "head" or "face".
    for(const char* portrait:{"male02","fatfemale01","fatfemale02","b_wom1h","mod_womh",
            "fan_man2h","fan_womh","shopper1h","stud_womh","camp_womh","mod_manh_new",
            "fanman1h","shopper3_h"})
        if(name==portrait)return StorylandPedSkinRegion::Face;
    // Confirmed bare limb rasters. Similar names elsewhere include sleeves,
    // trousers, boots or straps, so those keep their original artwork.
    static const std::set<std::string> exposedLimbs={
        "bfobe_limbs","bfost_limbs","bfybe_limbs","bmobe_limbs","bmybe_limbs","hfobe_limbs",
        "hfost_limbs","hmobe_limbs","hmybe_limbs","wfobe_limbs","wfogo_limbs","wfybe_limbs",
        "wfylg_limbs","wmobe_limbs","wmybe_limbs","wmyjg_limbs","wmylg_limbs","wmysk_limbs",
        "bfyst_arm","bmodk_arm","bmotr_arm","bmybb_arm","bmycr_arm","hmyst_arm",
        "cokhed_arms","flmcrw_arms","hmost_arms","hmyap_arms","wmost_arms","wmycw_arms","wmyst_arms",
        "hfori_leg","hfybu_leg","wfori_leg","wfost_leg","wfybu_leg","bfori_legs","bfyri_legs","wfysh_legs"
    };
    if(exposedLimbs.count(name))return StorylandPedSkinRegion::Exposed;
    const auto endsWith=[&](const std::string& suffix) {
        return name.size()>=suffix.size()&&name.compare(name.size()-suffix.size(),suffix.size(),suffix)==0;
    };
    for(const char* suffix:{"head","head2","head4bit","head_new","face","face_new"})
        if(endsWith(suffix))return StorylandPedSkinRegion::Face;
    for(const char* suffix:{"hand","hands","hand_base_32","flesh","cleavage"})
        if(endsWith(suffix))return StorylandPedSkinRegion::Exposed;
    return StorylandPedSkinRegion::None;
}

inline bool storylandPedSkinTexel(StorylandPedSkinRegion region,float u,float v,const uint8_t* rgba) {
    if(region==StorylandPedSkinRegion::None||!rgba[3])return false;
    if(region==StorylandPedSkinRegion::StreetWoman&&((u<.5f&&v<.22f)||(u>=.5f&&v>=.60f)))return false;
    if(region==StorylandPedSkinRegion::Shopper&&u>=.5f&&v>=.5f)return false;
    if(region==StorylandPedSkinRegion::CityWoman&&((u<.5f&&v<.20f)||(u>=.5f&&v<.5f)))return false;
    if(region==StorylandPedSkinRegion::LowerLeftPortrait) {
        // Both pack the half-face in the lower left. The blouse, pants and accessories
        // occupy the other islands even when their brown fabric matches the skin hue.
        if(u>=.5f||v<.5f)return false;
        u*=2;v=(v-.5f)*2;
        region=StorylandPedSkinRegion::Face;
    }
    // Half-face portraits face right. Exclude the crown/hat, hair at the rear,
    // and lower-left collar before considering colour.
    if(region==StorylandPedSkinRegion::Face&&(v<.34f||u<.25f||(u<.53f&&v>.84f)))return false;
    const int r=rgba[0],g=rgba[1],b=rgba[2];
    return r>=26&&r>g+3&&g>=b&&r-b>=9&&100*g>=30*r&&100*b>=10*r;
}

using StorylandPedSkinTextures=std::array<std::vector<RgbaImage>,3>;

inline void storylandUpdatePedSkinMips(const RgbaImage& original,RgbaImage& tinted) {
    for(auto& mip:tinted.mipLevels) {
        if(mip.width<=0||mip.height<=0||mip.width>original.width||mip.height>original.height||
            mip.rgba.size()!=size_t(mip.width)*size_t(mip.height)*4)continue;
        for(int y=0;y<mip.height;++y)for(int x=0;x<mip.width;++x) {
            const int left=x*original.width/mip.width,right=(x+1)*original.width/mip.width;
            const int top=y*original.height/mip.height,bottom=(y+1)*original.height/mip.height;
            const int pixels=(right-left)*(bottom-top);
            std::array<int64_t,3> delta{};
            for(int sy=top;sy<bottom;++sy)for(int sx=left;sx<right;++sx) {
                const size_t pixel=(size_t(sy)*original.width+sx)*4;
                for(size_t channel=0;channel<3;++channel)
                    delta[channel]+=int(tinted.rgba[pixel+channel])-int(original.rgba[pixel+channel]);
            }
            const size_t pixel=(size_t(y)*mip.width+x)*4;
            for(size_t channel=0;channel<3;++channel)
                mip.rgba[pixel+channel]=uint8_t(std::clamp<int64_t>(mip.rgba[pixel+channel]+delta[channel]/pixels,0,255));
        }
    }
}

inline void storylandPreparePedSkinTextures(const std::vector<std::string>& names,
        const std::vector<RgbaImage>& images,StorylandPedSkinTextures& output,
        const std::set<std::string>& clothingTextures={}) {
    for(auto& variant:output)variant.clear();
    constexpr std::array<std::array<unsigned,3>,3> tint{{
        {{86,165,82}},{{56,106,56}},{{128,53,39}}
    }};
    for(size_t slot=0;slot<std::min(names.size(),images.size());++slot) {
        if(clothingTextures.count(names[slot]))continue;
        const auto region=storylandPedSkinRegion(names[slot]);
        const auto& image=images[slot];
        if(region==StorylandPedSkinRegion::None||image.width<=0||image.height<=0||
            image.rgba.size()!=size_t(image.width)*size_t(image.height)*4)continue;
        for(int y=0;y<image.height;++y)for(int x=0;x<image.width;++x) {
            const size_t index=(size_t(y)*image.width+x)*4;
            const auto* original=&image.rgba[index];
            if(!storylandPedSkinTexel(region,(x+.5f)/image.width,(y+.5f)/image.height,original))continue;
            const unsigned light=(unsigned(original[0])*3u+unsigned(original[1])*5u+unsigned(original[2]))/9u;
            for(size_t variant=0;variant<output.size();++variant) {
                auto& replacements=output[variant];
                if(replacements.size()<=slot)replacements.resize(slot+1);
                if(replacements[slot].rgba.empty())replacements[slot]=image;
                for(size_t channel=0;channel<3;++channel)
                    replacements[slot].rgba[index+channel]=uint8_t(std::min(255u,
                        (tint[variant][channel]*(48u+light*7u/4u)+127u)/255u));
            }
        }
        for(auto& variant:output)
            if(slot<variant.size()&&!variant[slot].rgba.empty())storylandUpdatePedSkinMips(image,variant[slot]);
    }
}

inline const RgbaImage& storylandPedSkinImage(const RgbaImage& original,size_t slot,
        StorylandHalloweenSkin skin,const StorylandPedSkinTextures& textures) {
    if(skin==StorylandHalloweenSkin::Original)return original;
    const auto& replacements=textures[size_t(skin)-1];
    return slot<replacements.size()&&!replacements[slot].rgba.empty()?replacements[slot]:original;
}

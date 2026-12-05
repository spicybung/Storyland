#pragma once

#include "src/leeds/leeds_archive.h"
#include "src/storyland/storyland_atomic_io.h"
#include <zlib.h>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

inline bool storylandCompressWorldRebuild(const std::vector<uint8_t>& input,bool compress,
    std::vector<uint8_t>& output,std::string& error) {
    if(input.empty()||input.size()>std::numeric_limits<uLong>::max()) {
        error="Invalid rebuild input size.";return false;
    }
    if(!compress) {output=input;return true;}
    const uLong sourceSize=uLong(input.size());
    uLongf compressedSize=compressBound(sourceSize);
    output.resize(size_t(compressedSize));
    if(compress2(output.data(),&compressedSize,input.data(),sourceSize,Z_BEST_COMPRESSION)!=Z_OK) {
        error="Could not compress the rebuilt archive.";return false;
    }
    output.resize(size_t(compressedSize));
    std::vector<uint8_t> decoded(input.size());
    uLongf decodedSize=uLongf(decoded.size());
    if(uncompress(decoded.data(),&decodedSize,output.data(),uLong(output.size()))!=Z_OK||
        decodedSize!=input.size()||decoded!=input) {
        error="The rebuilt archive failed compression verification.";return false;
    }
    return true;
}

inline bool storylandSaveEditedNativeWorld(const std::vector<uint8_t>& dtz,bool compressedDtz,
    const std::filesystem::path& path,std::string& error) {
    if(dtz.size()<24) {error="The edited GAME.DTZ is incomplete.";return false;}
    const auto word=[&](size_t offset) {
        return uint32_t(dtz[offset])|(uint32_t(dtz[offset+1])<<8)|
            (uint32_t(dtz[offset+2])<<16)|(uint32_t(dtz[offset+3])<<24);
    };
    if(word(0)!=0x47544147u||word(8)!=dtz.size()||word(12)>word(16)||
        uint64_t(word(16))+uint64_t(word(20))*4u!=dtz.size()) {
        error="The edited GTAG file has an invalid header or memory-link table.";return false;
    }
    std::vector<uint8_t> output;
    if(!storylandCompressWorldRebuild(dtz,compressedDtz,output,error))return false;
    return storylandWriteFilesTransaction({{path,&output}},error);
}

// Writes the new DTZ and the edited LVZ/IMG as one rollback-capable
// transaction. The unchanged game IMG is intentionally not rewritten.
inline bool storylandSaveEditedWorld(const StorylandArchiveBrowser& area,
    const std::vector<uint8_t>& dtz,bool compressedDtz,
    const std::filesystem::path& dtzPath,const std::filesystem::path& lvzPath,
    const std::filesystem::path& imgPath,std::string& error) {
    if(dtz.size()<0x18||area.lvzBytes().empty()||area.imgBytes().empty()) {
        error="The DTZ or LVZ/IMG working archive is missing.";return false;
    }
    const auto word=[&](size_t offset) {
        return uint32_t(dtz[offset])|(uint32_t(dtz[offset+1])<<8)|
            (uint32_t(dtz[offset+2])<<16)|(uint32_t(dtz[offset+3])<<24);
    };
    if(word(0)!=0x47544147u||word(8)!=dtz.size()||word(12)>word(16)||
        uint64_t(word(16))+uint64_t(word(20))*4u!=dtz.size()) {
        error="The edited GTAG file has an invalid header or memory-link table.";return false;
    }
    std::string report;
    if(!area.validateLvzImgPair(report,error))return false;
    std::vector<uint8_t> dtzOutput,lvzOutput;
    if(!storylandCompressWorldRebuild(dtz,compressedDtz,dtzOutput,error)||
       !storylandCompressWorldRebuild(area.lvzBytes(),area.wasCompressedLvzInput(),lvzOutput,error))return false;
    return storylandWriteFilesTransaction({{dtzPath,&dtzOutput},{lvzPath,&lvzOutput},
        {imgPath,&area.imgBytes()}},error);
}

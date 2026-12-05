#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

// The bytes are retained independently from the source files. No MechaCon
// command handler is implied by loading these companion images.
struct StorylandPs2BiosFiles {
    std::vector<std::uint8_t> bios;
    std::array<std::uint8_t,1024> nvm{};
    std::array<std::uint8_t,4> mec{};
    bool hasNvm=false,hasMec=false,hasRom1=false,hasRom2=false;
    std::filesystem::path nvmSource,mecSource,nvmWorkingCopy;
};

class StorylandPs2BiosLoader {
public:
    static bool load(const std::filesystem::path& biosPath,
                     const std::filesystem::path& workingNvmPath,
                     StorylandPs2BiosFiles& output,std::string& error) {
        error.clear();
        const auto extension=lower(biosPath.extension().string());
        if(extension==".rom1" || extension==".rom2" || extension==".diff" ||
           extension==".nvm" || extension==".mec") {
            error="Choose the main BIOS image, not a companion file.";return false;
        }
        StorylandPs2BiosFiles candidate;
        candidate.bios.resize(4u*1024u*1024u);
        if(!readExact(biosPath,candidate.bios.data(),candidate.bios.size(),error))return false;
        std::filesystem::path rom1,rom2;
        if(!findCompanions(biosPath,candidate.nvmSource,candidate.mecSource,rom1,rom2,error))return false;
        candidate.hasRom1=!rom1.empty();candidate.hasRom2=!rom2.empty();
        if(!candidate.nvmSource.empty()) {
            if(!readExact(candidate.nvmSource,candidate.nvm.data(),candidate.nvm.size(),error))return false;
            candidate.hasNvm=true;
        }
        if(!candidate.mecSource.empty()) {
            if(!readExact(candidate.mecSource,candidate.mec.data(),candidate.mec.size(),error))return false;
            candidate.hasMec=true;
        }
        if(!workingNvmPath.empty()) {
            if(sameExistingFile(workingNvmPath,biosPath) ||
               sameExistingFile(workingNvmPath,candidate.nvmSource) ||
               sameExistingFile(workingNvmPath,candidate.mecSource) ||
               sameExistingFile(workingNvmPath,rom1) || sameExistingFile(workingNvmPath,rom2)) {
                error="Choose an NVM working copy separate from all supplied BIOS files.";return false;
            }
            std::error_code ec;
            const bool exists=std::filesystem::exists(workingNvmPath,ec);
            if(ec) {error="Could not inspect the NVM working copy.";return false;}
            if(exists) {
                if(!readExact(workingNvmPath,candidate.nvm.data(),candidate.nvm.size(),error))return false;
                candidate.hasNvm=true;
            } else {
                if(!candidate.hasNvm) {error="No NVM companion exists to initialize the working copy.";return false;}
                if(!std::filesystem::copy_file(candidate.nvmSource,workingNvmPath,
                    std::filesystem::copy_options::none,ec)) {
                    error="Could not create the NVM working copy without overwriting a file.";return false;
                }
                // Read the created file so the retained bytes match the copy.
                if(!readExact(workingNvmPath,candidate.nvm.data(),candidate.nvm.size(),error))return false;
            }
            candidate.nvmWorkingCopy=workingNvmPath;
        }
        output=std::move(candidate);
        return true;
    }
private:
    static std::string lower(std::string text) {
        std::transform(text.begin(),text.end(),text.begin(),[](unsigned char c){return char(std::tolower(c));});
        return text;
    }
    static bool sameExistingFile(const std::filesystem::path& left,const std::filesystem::path& right) {
        if(left.empty()||right.empty())return false;
        std::error_code ec;
        return std::filesystem::equivalent(left,right,ec)&&!ec;
    }
    static bool readExact(const std::filesystem::path& path,std::uint8_t* data,std::size_t size,std::string& error) {
        std::error_code ec;
        if(std::filesystem::file_size(path,ec)!=size || ec) {
            error="BIOS or companion file has an unexpected size or cannot be read.";return false;
        }
        std::ifstream input(path,std::ios::binary);
        if(!input.read(reinterpret_cast<char*>(data),std::streamsize(size))) {
            error="Could not read BIOS or companion file.";return false;
        }
        return true;
    }
    static bool findCompanions(const std::filesystem::path& biosPath,std::filesystem::path& nvm,
        std::filesystem::path& mec,std::filesystem::path& rom1,std::filesystem::path& rom2,std::string& error) {
        const auto directory=biosPath.has_parent_path()?biosPath.parent_path():std::filesystem::path(".");
        std::error_code ec;
        std::filesystem::directory_iterator it(directory,ec),end;
        if(ec) {error="Could not inspect the BIOS companion directory.";return false;}
        for(;it!=end;it.increment(ec)) {
            if(ec) {error="Could not inspect the BIOS companion directory.";return false;}
            const auto path=it->path();
            if(path.stem()!=biosPath.stem())continue;
            const auto ext=lower(path.extension().string());
            auto* found=ext==".nvm"?&nvm:ext==".mec"?&mec:ext==".rom1"?&rom1:ext==".rom2"?&rom2:nullptr;
            if(!found)continue;
            if(!found->empty()) {error="Multiple BIOS companion files have the same extension.";return false;}
            *found=path;
        }
        if(ec) {error="Could not inspect the BIOS companion directory.";return false;}
        return true;
    }
};

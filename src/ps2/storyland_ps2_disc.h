#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

// Read-only ISO 9660 data-track access. This is not a CDVD hardware emulator.
class StorylandPs2Disc {
public:
    static constexpr std::uint64_t SectorSize = 2048;
    struct Entry { std::uint32_t sector = 0; std::uint32_t size = 0; bool directory = false; };
    struct NamedEntry {
        std::string name;
        Entry entry;
        std::array<std::uint8_t, 7> recordingTime{};
        bool rawExtent = false;
    };

    bool open(const std::filesystem::path& path, std::string& error) {
        StorylandPs2Disc candidate;
        std::error_code ec;
        candidate.length_ = std::filesystem::file_size(path, ec);
        if (ec || candidate.length_ < SectorSize * 17 || candidate.length_ % SectorSize != 0) {
            error = "Select an uncompressed 2048-byte-sector ISO image."; return false;
        }
        candidate.path_ = path;
        // A boot record may precede the primary descriptor. Walk the volume
        // descriptor sequence instead of assuming the primary is sector 16.
        std::vector<std::uint8_t> sector;
        bool foundPrimary = false;
        const std::uint64_t sectorCount = candidate.length_ / SectorSize;
        for (std::uint64_t descriptor = 16; descriptor < sectorCount &&
             descriptor <= std::numeric_limits<std::uint32_t>::max(); ++descriptor) {
            if (!candidate.readSector(static_cast<std::uint32_t>(descriptor), sector, error)) return false;
            if (std::string(reinterpret_cast<const char*>(sector.data()+1), 5) != "CD001" || sector[6] != 1) {
                error = "Invalid ISO 9660 volume descriptor sequence."; return false;
            }
            if (sector[0] == 1) { foundPrimary = true; break; }
            if (sector[0] == 255) break;
        }
        if (!foundPrimary) {
            error = "ISO 9660 primary volume descriptor is missing."; return false;
        }
        if (read16(sector.data()+128) != SectorSize || !same32(sector.data()+80)) {
            error = "Unsupported or malformed ISO volume descriptor."; return false;
        }
        const auto volumeSectors = read32(sector.data()+80);
        if (!volumeSectors || std::uint64_t(volumeSectors) * SectorSize > candidate.length_) {
            error = "ISO volume exceeds the image file."; return false;
        }
        candidate.volumeSectors_ = volumeSectors;
        if (!candidate.parseEntry(sector.data()+156, SectorSize-156, candidate.root_, error) || !candidate.root_.directory) {
            if (error.empty()) error = "ISO root directory is invalid.";
            return false;
        }
        std::copy_n(sector.data()+156+18,candidate.rootTime_.size(),candidate.rootTime_.begin());
        *this = std::move(candidate); error.clear(); return true;
    }

    bool readSector(std::uint32_t sector, std::vector<std::uint8_t>& result, std::string& error) const {
        if (path_.empty() || std::uint64_t(sector) >= length_ / SectorSize || (volumeSectors_ && sector >= volumeSectors_)) {
            error = "Disc sector is outside the image."; return false;
        }
        std::ifstream input(path_, std::ios::binary);
        if (!input || !input.seekg(std::streamoff(std::uint64_t(sector)*SectorSize))) { error = "Unable to open or seek disc image."; return false; }
        std::vector<std::uint8_t> next(SectorSize);
        if (!input.read(reinterpret_cast<char*>(next.data()), std::streamsize(next.size()))) { error = "Disc sector is truncated."; return false; }
        result = std::move(next); error.clear(); return true;
    }

    // Create an entry for an explicitly requested logical-block extent. This
    // provides bounds checking only; it does not identify the data's format.
    bool rawEntry(std::uint32_t sector, std::uint32_t size, Entry& result, std::string& error) const {
        if (path_.empty() || !volumeSectors_) { error = "No disc image is open."; return false; }
        const auto start = std::uint64_t(sector) * SectorSize;
        const auto limit = std::uint64_t(volumeSectors_) * SectorSize;
        if (start >= limit || std::uint64_t(size) > limit - start) {
            error = "Raw disc extent is outside the volume."; return false;
        }
        result = Entry{sector, size, false};
        error.clear();
        return true;
    }

    bool find(std::string path, Entry& result, std::string& error, bool* missing = nullptr) const {
        if (missing) *missing = false;
        if (path_.empty()) { error="No disc image is open."; return false; }
        for (char& c : path) { if (c=='\\') c='/'; else c=char(std::toupper(static_cast<unsigned char>(c))); }
        if (path.rfind("CDROM0:",0)==0) path.erase(0,7);
        while (!path.empty() && path.front()=='/') path.erase(path.begin());
        Entry current=root_;
        std::size_t pos=0;
        while (pos < path.size()) {
            const auto end=path.find('/',pos);
            std::string component=path.substr(pos,end==std::string::npos?std::string::npos:end-pos);
            if (component.empty() || component=="." || component=="..") {error="Invalid ISO path.";return false;}
            if (!current.directory) {error="ISO path traverses a file.";return false;}
            if (!lookup(current,component,current,error,missing)) return false;
            if(end==std::string::npos) break;
            pos=end+1;
        }
        result=current; error.clear(); return true;
    }

    bool list(std::string path, std::vector<NamedEntry>& result, std::string& error, bool* missing = nullptr) const {
        Entry directory;
        if (!find(std::move(path), directory, error, missing)) return false;
        if (!directory.directory) { error="ISO path is not a directory."; return false; }
        if (directory.size > 16u*1024u*1024u) { error="ISO directory is too large."; return false; }
        std::vector<std::uint8_t> data;
        if (!readExtent(directory, data, error)) return false;
        std::vector<NamedEntry> entries;
        for (std::size_t offset=0; offset<data.size();) {
            const auto length=data[offset];
            if (!length) { offset=((offset/SectorSize)+1)*SectorSize; continue; }
            const auto remaining=SectorSize-(offset%SectorSize);
            Entry entry;
            if (length>remaining || !parseEntry(data.data()+offset,
                std::min<std::size_t>(data.size()-offset,remaining),entry,error)) return false;
            const auto nameLength=data[offset+32];
            const auto* nameBytes=data.data()+offset+33;
            if (!(nameLength==1 && nameBytes[0]<=1)) {
                std::string name(reinterpret_cast<const char*>(nameBytes),nameLength);
                const auto version=name.find(';');
                if (version!=std::string::npos) name.resize(version);
                if (name.empty() || name.find_first_of("/\\")!=std::string::npos ||
                    name.find('\0')!=std::string::npos) {
                    error="Invalid ISO directory entry name."; return false;
                }
                if (name!="." && name!="..") {
                    if (entries.size()>=65536) { error="ISO directory has too many entries."; return false; }
                    NamedEntry named;
                    named.name=std::move(name);
                    named.entry=entry;
                    std::copy_n(data.data()+offset+18,named.recordingTime.size(),named.recordingTime.begin());
                    entries.push_back(std::move(named));
                }
            }
            offset+=length;
        }
        result=std::move(entries);
        error.clear();
        return true;
    }

    bool stat(std::string path, NamedEntry& result, std::string& error, bool* missing = nullptr) const {
        Entry found;
        if (!find(path, found, error, missing)) return false;
        if (!path.empty() && (path.back() == '/' || path.back() == '\\') && !found.directory) {
            error = "ISO path is not a directory."; return false;
        }
        for (char& value : path) {
            if (value == '\\') value = '/';
            else value = char(std::toupper(static_cast<unsigned char>(value)));
        }
        if (path.rfind("CDROM0:", 0) == 0) path.erase(0, 7);
        while (!path.empty() && path.front() == '/') path.erase(path.begin());
        while (!path.empty() && path.back() == '/') path.pop_back();
        if (path.empty()) {
            result = NamedEntry{"", root_, rootTime_};
            error.clear();
            return true;
        }
        const auto slash = path.find_last_of('/');
        const std::string parent = slash == std::string::npos ? "" : path.substr(0, slash);
        std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
        const auto version = name.find(';');
        if (version != std::string::npos) name.resize(version);
        std::vector<NamedEntry> entries;
        if (!list(parent, entries, error)) return false;
        for (const auto& candidate : entries) {
            std::string actual = candidate.name;
            for (char& value : actual) value = char(std::toupper(static_cast<unsigned char>(value)));
            if (actual == name) {
                result = candidate;
                error.clear();
                return true;
            }
        }
        error = "File not found in ISO: " + name;
        return false;
    }

    bool readFile(const std::string& path, std::vector<std::uint8_t>& result, std::string& error,
                  std::size_t maximum=128u*1024u*1024u) const {
        Entry entry;
        if (!find(path,entry,error)) return false;
        if (entry.directory || entry.size > maximum) {error="ISO entry is a directory or exceeds the size limit.";return false;}
        return readExtent(entry,result,error);
    }

    // Read a bounded part of a file without allocating its entire extent.
    // The entry is checked again so a fabricated or stale entry cannot read
    // beyond the mounted volume. Output is unchanged on a failed read.
    bool readFileRange(const Entry& entry, std::uint64_t offset, std::size_t requested,
                       std::vector<std::uint8_t>& result, std::string& error) const {
        if (path_.empty() || entry.directory) {
            error = "The disc entry is not an open file."; return false;
        }
        const std::uint64_t start = std::uint64_t(entry.sector) * SectorSize;
        const std::uint64_t limit = std::uint64_t(volumeSectors_) * SectorSize;
        if (start > limit || std::uint64_t(entry.size) > limit - start) {
            error = "Disc entry extends outside the volume."; return false;
        }
        if (offset > entry.size) {
            error = "File offset is outside the disc entry."; return false;
        }
        const auto available = std::uint64_t(entry.size) - offset;
        const auto count = std::min<std::uint64_t>(requested, available);
        if (count > std::uint64_t(std::numeric_limits<std::streamsize>::max())) {
            error = "Disc read is too large."; return false;
        }
        std::ifstream input(path_, std::ios::binary);
        if (!input || !input.seekg(std::streamoff(start + offset))) {
            error = "Unable to seek disc entry."; return false;
        }
        std::vector<std::uint8_t> data(static_cast<std::size_t>(count));
        if (!data.empty() && !input.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size()))) {
            error = "Disc entry is truncated."; return false;
        }
        result = std::move(data); error.clear(); return true;
    }

    bool bootExecutable(std::vector<std::uint8_t>& bytes, std::string& bootPath, std::string& error) const {
        std::vector<std::uint8_t> config;
        if (!readFile("SYSTEM.CNF",config,error,64u*1024u)) return false;
        const std::string text(config.begin(),config.end());
        std::size_t line=0;
        while(line<text.size()) {
            const auto end=text.find_first_of("\r\n",line);
            std::string row=text.substr(line,end==std::string::npos?std::string::npos:end-line);
            auto equal=row.find('=');
            if(equal!=std::string::npos) {
                auto key=trim(row.substr(0,equal));
                for(char& c:key)c=char(std::toupper(static_cast<unsigned char>(c)));
                if(key=="BOOT2") {
                    auto value=trim(row.substr(equal+1));
                    if(value.size()<7) {error="Invalid BOOT2 entry in SYSTEM.CNF.";return false;}
                    std::string prefix=value.substr(0,7);
                    for(char& c:prefix)c=char(std::toupper(static_cast<unsigned char>(c)));
                    if(prefix!="CDROM0:") {error="BOOT2 must reference cdrom0:.";return false;}
                    std::vector<std::uint8_t> candidate;
                    if(!readFile(value,candidate,error))return false;
                    bytes=std::move(candidate);bootPath=value;error.clear();return true;
                }
            }
            if(end==std::string::npos)break;
            line=end+1;
        }
        error="SYSTEM.CNF does not contain a BOOT2 entry.";return false;
    }
private:
    static std::uint16_t read16(const std::uint8_t* p) {return std::uint16_t(p[0])|(std::uint16_t(p[1])<<8);}
    static std::uint32_t read32(const std::uint8_t* p) {return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
    static bool same32(const std::uint8_t* p) {return read32(p)==((std::uint32_t(p[4])<<24)|(std::uint32_t(p[5])<<16)|(std::uint32_t(p[6])<<8)|p[7]);}
    static std::string trim(std::string s) {while(!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))s.pop_back();std::size_t n=0;while(n<s.size() && std::isspace(static_cast<unsigned char>(s[n])))++n;return s.substr(n);}
    bool parseEntry(const std::uint8_t* data, std::size_t available, Entry& result, std::string& error) const {
        const std::size_t length=data[0];
        if(length<34 || length>available || std::size_t(data[32])+33>length || !same32(data+2) || !same32(data+10) || (data[25]&0x80) || data[26] || data[27]) {error="Unsupported or corrupt ISO directory entry.";return false;}
        Entry e{read32(data+2),read32(data+10),(data[25]&2)!=0};
        const std::uint64_t bytes=std::uint64_t(e.sector)*SectorSize;
        const std::uint64_t limit=volumeSectors_?std::uint64_t(volumeSectors_)*SectorSize:length_;
        if(bytes>limit || e.size>limit-bytes) {error="ISO entry extends outside the volume.";return false;}
        result=e;return true;
    }
    bool readExtent(const Entry& entry,std::vector<std::uint8_t>& output,std::string& error) const {
        std::ifstream input(path_,std::ios::binary);
        if(!input || !input.seekg(std::streamoff(std::uint64_t(entry.sector)*SectorSize))) {error="Unable to seek ISO entry.";return false;}
        std::vector<std::uint8_t> data(entry.size);
        if(!data.empty() && !input.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size()))) {error="ISO entry is truncated.";return false;}
        output=std::move(data);error.clear();return true;
    }
    bool lookup(const Entry& directory,const std::string& component,Entry& output,std::string& error,bool* missing = nullptr) const {
        if(directory.size>16u*1024u*1024u){error="ISO directory is too large.";return false;}
        std::vector<std::uint8_t> data;if(!readExtent(directory,data,error))return false;
        for(std::size_t offset=0;offset<data.size();) {
            const auto length=data[offset];
            if(!length){offset=((offset/SectorSize)+1)*SectorSize;continue;}
            const auto sectorRemaining=SectorSize-(offset%SectorSize);
            Entry found;
            if(length>sectorRemaining || !parseEntry(data.data()+offset,std::min<std::size_t>(data.size()-offset,sectorRemaining),found,error))return false;
            const auto nameLength=data[offset+32];
            if(!(nameLength==1 && data[offset+33]<=1)) {
                std::string name(reinterpret_cast<const char*>(data.data()+offset+33),nameLength);
                for(char& c:name)c=char(std::toupper(static_cast<unsigned char>(c)));
                const auto version=name.find(';');if(version!=std::string::npos)name.resize(version);
                std::string wanted=component;const auto requestedVersion=wanted.find(';');if(requestedVersion!=std::string::npos)wanted.resize(requestedVersion);
                if(name==wanted){output=found;return true;}
            }
            offset+=length;
        }
        if (missing) *missing = true;
        error="File not found in ISO: "+component;return false;
    }
    std::filesystem::path path_;
    std::uint64_t length_=0;
    std::uint32_t volumeSectors_=0;
    Entry root_{};
    std::array<std::uint8_t, 7> rootTime_{};
};

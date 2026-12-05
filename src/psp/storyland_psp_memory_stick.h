#pragma once

#include "storyland_psp_bus.h"
#include "../ps2/storyland_ps2_disc.h"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>
#if defined(_WIN32)
#include "storyland_psp_memory_windows.h"
#endif
#if !defined(_WIN32)
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif
#else
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#endif

// Guest files live under a dedicated Memory Stick root. On POSIX, each path
// component is resolved relative to an open directory with O_NOFOLLOW.
class StorylandPspMemoryStick {
public:
    static constexpr std::uint32_t NoDevice = 0x80010013u;
    static constexpr std::uint32_t Invalid = 0x80010016u;
    static constexpr std::uint32_t BadFile = 0x80020323u;

    bool mount(const std::filesystem::path& root, std::string& error) {
        std::error_code ec;
        if (root.empty()) { error = "No Memory Stick directory was configured."; return false; }
        std::filesystem::create_directories(root, ec);
        if (ec) { error = "Cannot create the Memory Stick directory: " + ec.message(); return false; }
        auto resolved = std::filesystem::canonical(root, ec);
        if (ec || !std::filesystem::is_directory(resolved, ec)) { error = "Cannot open the Memory Stick directory."; return false; }
#if !defined(_WIN32)
        const int fd = ::open(resolved.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        if (fd < 0) { error = "Cannot open the Memory Stick directory."; return false; }
        rootHandle_ = std::shared_ptr<int>(new int(fd), [](int* p) { ::close(*p); delete p; });
#endif
        root_ = resolved;
#if defined(_WIN32)
        if (StorylandPspMemoryWindows::lockRoot(root_, rootLock_) != 0) { error = "Cannot securely lock the Memory Stick directory."; rootLock_.reset(); root_.clear(); return false; }
#endif
        files_.clear();
        // PSP applications normally expect this system directory to exist.
        const auto first = makeDirectory("ms0:/PSP");
        if (first != 0 && first != 0x80010011u) { error = "Cannot initialize the Memory Stick PSP directory."; unmount(); return false; }
        const auto second = makeDirectory("ms0:/PSP/SAVEDATA");
        if (second != 0 && second != 0x80010011u) { error = "Cannot initialize the Memory Stick save-data directory."; unmount(); return false; }
        error.clear(); return true;
    }
    void unmount() { files_.clear(); root_.clear();
#if !defined(_WIN32)
        rootHandle_.reset();
#else
        rootLock_.reset();
#endif
    }
    bool mounted() const { return !root_.empty(); }
    void closeAll() { files_.clear(); }
    bool freeBytes(std::uint64_t& bytes) const {
        if (!mounted()) return false;
        std::error_code ec; const auto info=std::filesystem::space(root_,ec);
        if (ec) return false;
        bytes=info.available; return true;
    }
    static bool isPath(const std::string& p) {
        return p.size() >= 4 && (p[0]=='m'||p[0]=='M') && (p[1]=='s'||p[1]=='S') && p[2]=='0' && p[3]==':';
    }

    std::uint32_t open(const std::string& path, std::uint32_t flags, std::uint32_t& handle) {
        if (!mounted()) return NoDevice;
        constexpr std::uint32_t known = 3u | 0x100u | 0x200u | 0x400u | 0x800u;
        const auto access = flags & 3u;
        if ((flags & ~known) || !access || (access == 1 && (flags & (0x100u|0x400u)))) return Invalid;
        int nativeFlags = access == 1 ? O_RDONLY : access == 2 ? O_WRONLY : O_RDWR;
        if (flags & 0x100u) nativeFlags |= O_APPEND;
        if (flags & 0x200u) nativeFlags |= O_CREAT;
        // Truncation is deferred until after checking the opened inode.
        if (flags & 0x800u) nativeFlags |= O_EXCL;
        int fd = -1;
#if !defined(_WIN32)
        int parent = -1; std::string leaf;
        const auto status = parentDirectory(path, parent, leaf);
        if (status) return status;
        fd = ::openat(parent, leaf.c_str(), nativeFlags | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0666);
        const int openError = errno;
        ::close(parent);
        if (fd < 0) return fromErrno(openError);
        struct stat st{};
        if (::fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_nlink != 1) { ::close(fd); return Invalid; }
        if ((flags & 0x400u) && ::ftruncate(fd,0)) { const auto rc=fromErrno(errno); ::close(fd); return rc; }
#else
        std::vector<std::string> parts; if (!components(path,parts) || parts.empty()) return Invalid;
        const auto status = StorylandPspMemoryWindows::open(root_, rootLock_, parts, flags, fd);
        if (status) return status;
#endif
        std::uint32_t id = 1;
        while (files_.count(id)) ++id;
        files_.emplace(id, File{std::shared_ptr<int>(new int(fd), [](int* p) {
#if !defined(_WIN32)
            ::close(*p);
#else
            _close(*p);
#endif
            delete p;
        }), access});
        handle = id; return 0;
    }
    std::uint32_t close(std::uint32_t handle) { return files_.erase(handle) ? 0u : BadFile; }
    std::uint32_t readBytes(std::uint32_t handle, std::vector<std::uint8_t>& bytes, std::size_t maximum) {
        const auto it=files_.find(handle); if(it==files_.end() || it->second.access==2) return BadFile;
        if(maximum>StorylandPspBus::RamSize) return Invalid;
        bytes.resize(maximum);
#if !defined(_WIN32)
        const auto result=::read(*it->second.fd,bytes.data(),bytes.size());
#else
        const auto result=_read(*it->second.fd,bytes.data(),static_cast<unsigned>(bytes.size()));
#endif
        if(result<0){bytes.clear();return fromErrno(errno);}bytes.resize(static_cast<std::size_t>(result));return 0;
    }
    std::uint32_t writeBytes(std::uint32_t handle, const std::vector<std::uint8_t>& bytes, std::size_t& count) {
        const auto it=files_.find(handle); if(it==files_.end() || it->second.access==1) return BadFile;
        if(bytes.size()>StorylandPspBus::RamSize) return Invalid;
#if !defined(_WIN32)
        const auto result=::write(*it->second.fd,bytes.data(),bytes.size());
#else
        const auto result=_write(*it->second.fd,bytes.data(),static_cast<unsigned>(bytes.size()));
#endif
        if(result<0)return fromErrno(errno);count=static_cast<std::size_t>(result);return 0;
    }
    std::uint32_t sync(std::uint32_t handle) {
        const auto it=files_.find(handle);if(it==files_.end())return BadFile;
#if !defined(_WIN32)
        return ::fsync(*it->second.fd)?fromErrno(errno):0;
#else
        return _commit(*it->second.fd)?fromErrno(errno):0;
#endif
    }
    std::uint32_t read(std::uint32_t handle, StorylandPspBus& bus, std::uint32_t address,
                       std::uint32_t requested, std::uint32_t& count) {
        const auto it=files_.find(handle); if (it==files_.end() || it->second.access==2) return BadFile;
        if (requested && !bus.canAccessRamRange(address,requested)) return Invalid;
        std::vector<std::uint8_t> bytes(requested);
#if !defined(_WIN32)
        const auto result=::read(*it->second.fd,bytes.data(),bytes.size());
#else
        const auto result=_read(*it->second.fd,bytes.data(),static_cast<unsigned>(bytes.size()));
#endif
        if (result<0) return fromErrno(errno);
        count=static_cast<std::uint32_t>(result);
        if (count && !bus.loadBytes(address,bytes.data(),count)) return Invalid;
        return 0;
    }
    std::uint32_t write(std::uint32_t handle, const StorylandPspBus& bus, std::uint32_t address,
                        std::uint32_t requested, std::uint32_t& count) {
        const auto it=files_.find(handle); if (it==files_.end() || it->second.access==1) return BadFile;
        if (requested && !bus.canAccessRamRange(address,requested)) return Invalid;
        std::vector<std::uint8_t> bytes(requested);
        for (std::uint32_t i=0;i<requested;++i) if (!bus.read8(address+i,bytes[i])) return Invalid;
#if !defined(_WIN32)
        const auto result=::write(*it->second.fd,bytes.data(),bytes.size());
#else
        const auto result=_write(*it->second.fd,bytes.data(),static_cast<unsigned>(bytes.size()));
#endif
        if (result<0) return fromErrno(errno);
        count=static_cast<std::uint32_t>(result); return 0;
    }
    std::uint32_t seek(std::uint32_t handle, std::int64_t offset, int origin, std::uint64_t& position,
                       std::uint64_t maximum=std::uint64_t(std::numeric_limits<std::int64_t>::max())) {
        const auto it=files_.find(handle); if (it==files_.end()) return BadFile;
        if (origin<0 || origin>2) return Invalid;
#if !defined(_WIN32)
        const auto old=::lseek(*it->second.fd,0,SEEK_CUR);
        const auto next=::lseek(*it->second.fd,offset,origin);
#else
        const auto old=_lseeki64(*it->second.fd,0,SEEK_CUR);
        const auto next=_lseeki64(*it->second.fd,offset,origin);
#endif
        if (next<0) return fromErrno(errno);
        if (std::uint64_t(next)>maximum) {
#if !defined(_WIN32)
            ::lseek(*it->second.fd,old,SEEK_SET);
#else
            _lseeki64(*it->second.fd,old,SEEK_SET);
#endif
            return Invalid;
        }
        position=std::uint64_t(next); return 0;
    }
    std::uint32_t list(const std::string& path, std::vector<StorylandPs2Disc::NamedEntry>& entries) const {
        if (!mounted()) return NoDevice;
#if !defined(_WIN32)
        int fd=-1; const auto code=openDirectory(path,fd); if(code) return code;
        DIR* dir=::fdopendir(fd); if(!dir) { const auto e=fromErrno(errno); ::close(fd); return e; }
        int readError=0;
        for (;;) {
            errno=0; const auto item=::readdir(dir); if (!item) { readError=errno; break; }
            const std::string name(item->d_name); if(name=="."||name=="..") continue;
            struct stat st{}; if(::fstatat(fd,name.c_str(),&st,AT_SYMLINK_NOFOLLOW) || (!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode))) continue;
            StorylandPs2Disc::NamedEntry entry{}; entry.name=name; entry.entry.directory=S_ISDIR(st.st_mode);
            entry.entry.size=static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t(st.st_size),0xffffffffu));
            entries.push_back(entry);
        }
        ::closedir(dir); if(readError) return fromErrno(readError);
#else
        std::vector<std::string> parts; if (!components(path,parts)) return Invalid;
        const auto status=StorylandPspMemoryWindows::list(root_,rootLock_,parts,entries); if(status) return status;
#endif
        std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.name<b.name;}); return 0;
    }
    std::uint32_t stat(const std::string& path, StorylandPs2Disc::NamedEntry& entry) const {
        if(!mounted()) return NoDevice;
#if !defined(_WIN32)
        int parent=-1; std::string leaf; const auto code=parentDirectory(path,parent,leaf,true); if(code) return code;
        struct stat st{}; const int result=leaf.empty() ? ::fstat(parent,&st) : ::fstatat(parent,leaf.c_str(),&st,AT_SYMLINK_NOFOLLOW);
        const int e=errno; ::close(parent); if(result) return fromErrno(e);
        if(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)) return Invalid;
        entry={}; entry.name=leaf; entry.entry.directory=S_ISDIR(st.st_mode);
        entry.entry.size=static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t(st.st_size),0xffffffffu));
#else
        std::vector<std::string> parts; if (!components(path,parts)) return Invalid;
        const auto code=StorylandPspMemoryWindows::stat(root_,rootLock_,parts,entry); if(code) return code;
#endif
        return 0;
    }
    std::uint32_t makeDirectory(const std::string& path) {
        if(!mounted()) return NoDevice;
#if !defined(_WIN32)
        int parent=-1;std::string leaf;const auto code=parentDirectory(path,parent,leaf);if(code) return code;
        const int result=::mkdirat(parent,leaf.c_str(),0777);const int e=errno;::close(parent);return result?fromErrno(e):0;
#else
        std::vector<std::string> parts; if (!components(path,parts) || parts.empty()) return Invalid;
        return StorylandPspMemoryWindows::makeDirectory(root_,rootLock_,parts);
#endif
    }
    std::uint32_t remove(const std::string& path,bool directory) {
        if(!mounted()) return NoDevice;
#if !defined(_WIN32)
        int parent=-1;std::string leaf;const auto code=parentDirectory(path,parent,leaf);if(code) return code;
        struct stat st{}; if(::fstatat(parent,leaf.c_str(),&st,AT_SYMLINK_NOFOLLOW)) {const int e=errno;::close(parent);return fromErrno(e);}
        if((directory&&!S_ISDIR(st.st_mode))||(!directory&&!S_ISREG(st.st_mode))) {::close(parent);return Invalid;}
        const int result=::unlinkat(parent,leaf.c_str(),directory?AT_REMOVEDIR:0);const int e=errno;::close(parent);return result?fromErrno(e):0;
#else
        std::vector<std::string> parts; if (!components(path,parts) || parts.empty()) return Invalid;
        return StorylandPspMemoryWindows::remove(root_,rootLock_,parts,directory);
#endif
    }
    std::uint32_t rename(const std::string& oldPath,const std::string& newPath) {
        if(!mounted()) return NoDevice;
        std::vector<std::string> oldParts,newParts;
        if(!components(oldPath,oldParts)||oldParts.empty()||!components(newPath,newParts)||newParts.empty())return Invalid;
        // sceIoRename uses the source directory and the destination basename.
        std::string normalizedNew="ms0:/";
        for(std::size_t i=0;i+1<oldParts.size();++i) normalizedNew+=oldParts[i]+"/";
        normalizedNew+=newParts.back();
#if !defined(_WIN32)
        int oldParent=-1,newParent=-1;std::string oldLeaf,newLeaf;
        auto code=parentDirectory(oldPath,oldParent,oldLeaf);if(code)return code;
        code=parentDirectory(normalizedNew,newParent,newLeaf);if(code){::close(oldParent);return code;}
        struct stat source{},destination{};
        if(::fstatat(oldParent,oldLeaf.c_str(),&source,AT_SYMLINK_NOFOLLOW)) {const int e=errno;::close(oldParent);::close(newParent);return fromErrno(e);}
        if(!S_ISREG(source.st_mode)&&!S_ISDIR(source.st_mode)){::close(oldParent);::close(newParent);return Invalid;}
        if(::fstatat(newParent,newLeaf.c_str(),&destination,AT_SYMLINK_NOFOLLOW)==0) {::close(oldParent);::close(newParent);return 0x80010011u;}
        if(errno!=ENOENT){const int e=errno;::close(oldParent);::close(newParent);return fromErrno(e);}
#if defined(__linux__) && defined(SYS_renameat2)
        const int result=static_cast<int>(::syscall(SYS_renameat2,oldParent,oldLeaf.c_str(),newParent,newLeaf.c_str(),1u));
#else
        // link/unlink safely avoids replacing a destination; directory rename
        // is not supported where an atomic no-replace primitive is unavailable.
        if(!S_ISREG(source.st_mode)){::close(oldParent);::close(newParent);return Invalid;}
        int result=::linkat(oldParent,oldLeaf.c_str(),newParent,newLeaf.c_str(),0);
        if(!result && ::unlinkat(oldParent,oldLeaf.c_str(),0)) { const int e=errno; ::unlinkat(newParent,newLeaf.c_str(),0); errno=e; result=-1; }
#endif
        const int e=errno;::close(oldParent);::close(newParent);return result?fromErrno(e):0;
#else
        newParts.clear(); if(!components(normalizedNew,newParts))return Invalid;
        return StorylandPspMemoryWindows::rename(root_,rootLock_,oldParts,newParts);
#endif
    }
    std::uint32_t syncDirectory(const std::string& path, bool* durable=nullptr) const {
        if(durable) *durable=false;
        if(!mounted()) return NoDevice;
#if !defined(_WIN32)
        int directory=-1; const auto code=openDirectory(path,directory); if(code)return code;
        const int result=::fsync(directory); const int e=errno; ::close(directory);
        if(!result && durable) *durable=true;
        return result?fromErrno(e):0;
#else
        std::vector<std::string> parts; if(!components(path,parts))return Invalid;
        bool flushed=false; const auto code=StorylandPspMemoryWindows::syncDirectory(root_,rootLock_,parts,flushed);
        if(durable) *durable=flushed; return code;
#endif
    }
    static std::uint32_t fromErrno(int e) {
        switch(e) {
        case ENOENT:return 0x80010002u; case EACCES:case EPERM:return 0x8001000du;
        case EEXIST:return 0x80010011u; case ENOTDIR:return 0x80010014u;
        case ENOSPC:return 0x8001001cu; case EMFILE:return 0x80010018u;
        default:return Invalid;
        }
    }
private:
    struct File { std::shared_ptr<int> fd; std::uint32_t access; };
    static bool components(const std::string& path,std::vector<std::string>& parts) {
        if(!isPath(path))return false;
        std::string part;
        for(std::size_t i=4;i<=path.size();++i) {
            const char ch=i==path.size()?'/':path[i];
            if(ch=='/'||ch=='\\') {
                if(part.empty()||part==".") {part.clear();continue;}
                if(part==".."||part.size()>255||part.find(':')!=std::string::npos)return false;
                parts.push_back(part);part.clear();
            } else {if(static_cast<unsigned char>(ch)<32)return false;part.push_back(ch);}
        }
        return true;
    }
#if !defined(_WIN32)
    std::uint32_t parentDirectory(const std::string& path,int& parent,std::string& leaf,bool allowRoot=false) const {
        std::vector<std::string> parts;if(!components(path,parts)||(!allowRoot&&parts.empty()))return Invalid;
        int fd=::dup(*rootHandle_);if(fd<0)return fromErrno(errno);
        for(std::size_t i=0;i+(parts.empty()?0:1)<parts.size();++i) {
            const int next=::openat(fd,parts[i].c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
            const int e=errno;::close(fd);if(next<0)return fromErrno(e);fd=next;
        }
        parent=fd;leaf=parts.empty()?std::string():parts.back();return 0;
    }
    std::uint32_t openDirectory(const std::string& path,int& result) const {
        int parent=-1;std::string leaf;const auto code=parentDirectory(path,parent,leaf,true);if(code)return code;
        if(leaf.empty()){result=parent;return 0;}
        const int fd=::openat(parent,leaf.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
        const int e=errno;::close(parent);if(fd<0)return fromErrno(e);result=fd;return 0;
    }
    std::shared_ptr<int> rootHandle_;
#else
    std::shared_ptr<void> rootLock_;
#endif
    std::filesystem::path root_;
    std::map<std::uint32_t,File> files_;
};

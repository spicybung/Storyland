#pragma once

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "../ps2/storyland_ps2_disc.h"

// Every ancestor stays open without FILE_SHARE_DELETE while an operation is
// performed. Reparse points are never traversed below the configured root.
class StorylandPspMemoryWindows {
    class Handle {
    public:
        explicit Handle(HANDLE h = INVALID_HANDLE_VALUE) : h_(h) {}
        Handle(const Handle&) = delete;
        Handle& operator=(const Handle&) = delete;
        Handle(Handle&& other) noexcept : h_(other.release()) {}
        Handle& operator=(Handle&& other) noexcept {
            if (this != &other) { close(); h_ = other.release(); }
            return *this;
        }
        ~Handle() { close(); }
        HANDLE get() const { return h_; }
        HANDLE release() { HANDLE h = h_; h_ = INVALID_HANDLE_VALUE; return h; }
        explicit operator bool() const { return h_ != INVALID_HANDLE_VALUE; }
    private:
        void close() { if (h_ != INVALID_HANDLE_VALUE) CloseHandle(h_); h_ = INVALID_HANDLE_VALUE; }
        HANDLE h_;
    };

    static constexpr std::uint32_t Invalid = 0x80010016u;
    static std::uint32_t error(DWORD code) {
        switch (code) {
        case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: return 0x80010002u;
        case ERROR_ACCESS_DENIED: case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: return 0x8001000du;
        case ERROR_FILE_EXISTS: case ERROR_ALREADY_EXISTS: return 0x80010011u;
        case ERROR_NOT_SAME_DEVICE: return 0x80010012u;
        case ERROR_DIRECTORY: return 0x80010014u;
        case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: return 0x8001001cu;
        case ERROR_TOO_MANY_OPEN_FILES: return 0x80010018u;
        case ERROR_DIR_NOT_EMPTY: return 0x8001005au;
        default: return Invalid;
        }
    }
    static bool validPart(const std::wstring& part) {
        if (part.empty() || part == L"." || part == L".." || part.back() == L'.' || part.back() == L' ') return false;
        for (wchar_t c : part)
            if (c < 32 || c == L'/' || c == L'\\' || c == L':' || c == L'<' || c == L'>' ||
                c == L'"' || c == L'|' || c == L'?' || c == L'*') return false;
        std::wstring name = part.substr(0, part.find(L'.'));
        std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) {
            return c >= L'a' && c <= L'z' ? wchar_t(c - L'a' + L'A') : c;
        });
        if (name == L"CON" || name == L"PRN" || name == L"AUX" || name == L"NUL") return false;
        if (name.size() == 4 && (name.compare(0, 3, L"COM") == 0 || name.compare(0, 3, L"LPT") == 0) &&
            name[3] >= L'1' && name[3] <= L'9') return false;
        return true;
    }
    static std::uint32_t lockDirectory(const std::filesystem::path& path, std::vector<Handle>& handles) {
        Handle handle(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (!handle) return error(GetLastError());
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(handle.get(), &info)) return error(GetLastError());
        if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return Invalid;
        handles.push_back(std::move(handle));
        return 0;
    }
    static std::uint32_t pathWithParents(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                                         const std::vector<std::string>& parts,
                                         bool leafRequired, std::filesystem::path& path, std::vector<Handle>& handles) {
        if (!rootLock || !root.is_absolute() || (leafRequired && parts.empty())) return Invalid;
        path = root.root_path();
        if (path.empty()) return Invalid;
        auto result = lockDirectory(path, handles);
        if (result) return result;
        try {
            for (const auto& component : root.relative_path()) {
                path /= component;
                result = lockDirectory(path, handles);
                if (result) return result;
            }
            BY_HANDLE_FILE_INFORMATION expected{}, actual{};
            if (!GetFileInformationByHandle(static_cast<HANDLE>(rootLock.get()), &expected) ||
                !GetFileInformationByHandle(handles.back().get(), &actual)) return error(GetLastError());
            if (expected.dwVolumeSerialNumber != actual.dwVolumeSerialNumber ||
                expected.nFileIndexHigh != actual.nFileIndexHigh || expected.nFileIndexLow != actual.nFileIndexLow) return Invalid;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                const auto component = std::filesystem::u8path(parts[i]);
                if (!validPart(component.native())) return Invalid;
                path /= component;
                if (i + 1 < parts.size()) {
                    result = lockDirectory(path, handles);
                    if (result) return result;
                }
            }
        } catch (const std::filesystem::filesystem_error&) { return Invalid; }
        catch (const std::exception&) { return Invalid; }
        return 0;
    }
    static std::uint32_t openItem(const std::filesystem::path& path, DWORD access, DWORD creation,
                                  bool directoryAllowed, Handle& result) {
        Handle handle(CreateFileW(path.c_str(), access | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, creation, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (!handle) return error(GetLastError());
        if (GetFileType(handle.get()) != FILE_TYPE_DISK) return Invalid;
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(handle.get(), &info)) return error(GetLastError());
        if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
            (!directoryAllowed && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))) return Invalid;
        if (!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && info.nNumberOfLinks > 1) return Invalid;
        result = std::move(handle);
        return 0;
    }
public:
    static std::uint32_t lockRoot(const std::filesystem::path& root, std::shared_ptr<void>& rootLock) {
        std::vector<Handle> handles;
        const auto result = lockDirectory(root, handles);
        if (result) return result;
        const HANDLE handle = handles.back().release();
        rootLock = std::shared_ptr<void>(handle, [](void* value) { CloseHandle(static_cast<HANDLE>(value)); });
        return 0;
    }
    static std::uint32_t open(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                              const std::vector<std::string>& parts,
                              std::uint32_t flags, int& fd) {
        std::filesystem::path path; std::vector<Handle> parents;
        auto result = pathWithParents(root, rootLock, parts, true, path, parents); if (result) return result;
        const auto access = flags & 3u;
        const DWORD desired = access == 1 ? GENERIC_READ : access == 2 ? GENERIC_WRITE : GENERIC_READ | GENERIC_WRITE;
        const bool create = (flags & 0x200u) != 0, truncate = (flags & 0x400u) != 0, exclusive = (flags & 0x800u) != 0;
        const DWORD disposition = create ? (exclusive ? CREATE_NEW : OPEN_ALWAYS) : OPEN_EXISTING;
        Handle file;
        result = openItem(path, desired, disposition, false, file); if (result) return result;
        if (truncate) {
            LARGE_INTEGER zero{};
            if (!SetFilePointerEx(file.get(), zero, nullptr, FILE_BEGIN) || !SetEndOfFile(file.get())) return error(GetLastError());
        }
        const int mode = _O_BINARY | (access == 1 ? _O_RDONLY : access == 2 ? _O_WRONLY : _O_RDWR) |
            ((flags & 0x100u) ? _O_APPEND : 0);
        const int native = _open_osfhandle(reinterpret_cast<intptr_t>(file.get()), mode);
        if (native < 0) return Invalid;
        file.release(); fd = native; return 0;
    }
    static std::uint32_t stat(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                              const std::vector<std::string>& parts,
                              StorylandPs2Disc::NamedEntry& entry) {
        std::filesystem::path path; std::vector<Handle> parents;
        auto result = pathWithParents(root, rootLock, parts, false, path, parents); if (result) return result;
        Handle item; result = openItem(path, FILE_READ_ATTRIBUTES, OPEN_EXISTING, true, item); if (result) return result;
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(item.get(), &info)) return error(GetLastError());
        entry = {}; if (!parts.empty()) entry.name = parts.back();
        entry.entry.directory = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        const std::uint64_t size = (std::uint64_t(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
        entry.entry.size = static_cast<std::uint32_t>(std::min<std::uint64_t>(size, 0xffffffffu));
        return 0;
    }
    static std::uint32_t list(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                              const std::vector<std::string>& parts,
                              std::vector<StorylandPs2Disc::NamedEntry>& entries) {
        std::filesystem::path path; std::vector<Handle> parents;
        auto result = pathWithParents(root, rootLock, parts, false, path, parents); if (result) return result;
        if (!parts.empty()) { result = lockDirectory(path, parents); if (result) return result; }
        WIN32_FIND_DATAW data{};
        const auto pattern = path / L"*";
        HANDLE find = FindFirstFileW(pattern.c_str(), &data);
        if (find == INVALID_HANDLE_VALUE) {
            const DWORD e = GetLastError(); return e == ERROR_FILE_NOT_FOUND ? 0u : error(e);
        }
        for (;;) {
            const std::wstring name(data.cFileName);
            if (name != L"." && name != L".." && !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                StorylandPs2Disc::NamedEntry entry{};
                try { entry.name = std::filesystem::path(name).u8string(); }
                catch (const std::exception&) { FindClose(find); return Invalid; }
                entry.entry.directory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                const std::uint64_t size = (std::uint64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
                entry.entry.size = static_cast<std::uint32_t>(std::min<std::uint64_t>(size, 0xffffffffu));
                entries.push_back(std::move(entry));
            }
            if (!FindNextFileW(find, &data)) break;
        }
        const DWORD e = GetLastError(); FindClose(find);
        return e == ERROR_NO_MORE_FILES ? 0u : error(e);
    }
    static std::uint32_t makeDirectory(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                                       const std::vector<std::string>& parts) {
        std::filesystem::path path; std::vector<Handle> parents;
        const auto result = pathWithParents(root, rootLock, parts, true, path, parents); if (result) return result;
        return CreateDirectoryW(path.c_str(), nullptr) ? 0u : error(GetLastError());
    }
    static std::uint32_t syncDirectory(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                                       const std::vector<std::string>& parts, bool& durable) {
        durable = false;
        std::filesystem::path path; std::vector<Handle> parents;
        auto result = pathWithParents(root, rootLock, parts, false, path, parents);
        if (result) return result;
        if (!parts.empty()) { result = lockDirectory(path, parents); if (result) return result; }
        Handle directory(CreateFileW(path.c_str(), GENERIC_WRITE | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (!directory) {
            const DWORD code = GetLastError();
            if (code == ERROR_ACCESS_DENIED || code == ERROR_INVALID_FUNCTION || code == ERROR_NOT_SUPPORTED ||
                code == ERROR_INVALID_PARAMETER || code == ERROR_INVALID_HANDLE) return 0;
            return error(code);
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if (GetFileType(directory.get()) != FILE_TYPE_DISK ||
            !GetFileInformationByHandle(directory.get(), &info)) return Invalid;
        if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
            !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return Invalid;
        if (FlushFileBuffers(directory.get())) { durable = true; return 0; }
        const DWORD code = GetLastError();
        if (code == ERROR_ACCESS_DENIED || code == ERROR_INVALID_FUNCTION || code == ERROR_NOT_SUPPORTED ||
            code == ERROR_INVALID_PARAMETER || code == ERROR_INVALID_HANDLE) return 0;
        return error(code);
    }
    static std::uint32_t remove(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                                const std::vector<std::string>& parts, bool directory) {
        std::filesystem::path path; std::vector<Handle> parents;
        auto result = pathWithParents(root, rootLock, parts, true, path, parents); if (result) return result;
        Handle item; result = openItem(path, DELETE, OPEN_EXISTING, true, item); if (result) return result;
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(item.get(), &info)) return error(GetLastError());
        if (((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != directory) return Invalid;
        FILE_DISPOSITION_INFO disposition{}; disposition.DeleteFile = TRUE;
        return SetFileInformationByHandle(item.get(), FileDispositionInfo, &disposition, sizeof(disposition)) ? 0u : error(GetLastError());
    }
    static std::uint32_t rename(const std::filesystem::path& root, const std::shared_ptr<void>& rootLock,
                                const std::vector<std::string>& oldParts, const std::vector<std::string>& newParts) {
        std::filesystem::path oldPath, newPath;
        std::vector<Handle> oldParents, newParents;
        auto result = pathWithParents(root, rootLock, oldParts, true, oldPath, oldParents);
        if (result) return result;
        result = pathWithParents(root, rootLock, newParts, true, newPath, newParents);
        if (result) return result;
        Handle source;
        result = openItem(oldPath, DELETE, OPEN_EXISTING, true, source);
        if (result) return result;
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(source.get(), &info)) return error(GetLastError());
        const DWORD rights = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? FILE_ADD_SUBDIRECTORY : FILE_ADD_FILE;
        Handle parent(CreateFileW(newPath.parent_path().c_str(), rights | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (!parent) return error(GetLastError());
        BY_HANDLE_FILE_INFORMATION parentInfo{};
        if (!GetFileInformationByHandle(parent.get(), &parentInfo)) return error(GetLastError());
        if ((parentInfo.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
            !(parentInfo.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return Invalid;
        std::wstring leaf;
        try { leaf = std::filesystem::u8path(newParts.back()).native(); }
        catch (const std::exception&) { return Invalid; }
        const auto length = leaf.size() * sizeof(wchar_t);
        const auto bytes = std::max(sizeof(FILE_RENAME_INFO), offsetof(FILE_RENAME_INFO, FileName) + length);
        std::vector<std::max_align_t> storage((bytes + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
        auto* data = reinterpret_cast<FILE_RENAME_INFO*>(storage.data());
        data->ReplaceIfExists = FALSE;
        data->RootDirectory = parent.get();
        data->FileNameLength = static_cast<DWORD>(length);
        std::memcpy(data->FileName, leaf.data(), length);
        return SetFileInformationByHandle(source.get(), FileRenameInfo, data, static_cast<DWORD>(bytes)) ? 0u : error(GetLastError());
    }
};

#endif

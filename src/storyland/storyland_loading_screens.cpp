#include "src/storyland/storyland_loading_screens.h"
#include "src/storyland/storyland_game_files.h"

#include <SDL.h>
#include <map>
#include <fstream>
#include <memory>
#include <set>

namespace {
constexpr size_t loadingFileLimit = 32u * 1024u * 1024u;
constexpr size_t loadingPixelLimit = 64u * 1024u * 1024u;

std::string loadingLowerName(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char character) { return char(std::tolower(character)); });
    return value;
}

std::filesystem::path loadingNamedFolder(const std::filesystem::path& root,
    const std::string& name) {
    if (loadingLowerName(root.filename().u8string()) == name) return root;
    std::error_code error;
    std::filesystem::directory_iterator cursor(root,
        std::filesystem::directory_options::skip_permission_denied, error), end;
    for (; !error && cursor != end; cursor.increment(error)) {
        if (loadingLowerName(cursor->path().filename().u8string()) != name) continue;
        std::error_code entryError;
        if (cursor->is_directory(entryError) && !entryError) return cursor->path();
    }
    return {};
}

std::filesystem::path loadingArtworkDirectory(const std::filesystem::path& assetFolder) {
    std::vector<std::filesystem::path> roots;
    if (char* executable = SDL_GetBasePath()) {
        roots.push_back(std::filesystem::u8path(executable));
        SDL_free(executable);
    }
    std::error_code error;
    const auto workingDirectory = std::filesystem::current_path(error);
    if (!error) roots.push_back(workingDirectory);

    std::set<std::filesystem::path> visited;
    for (auto root : roots) {
        for (unsigned depth = 0; depth < 4 && !root.empty(); ++depth) {
            root = root.lexically_normal();
            if (visited.insert(root).second) {
                const auto candidate = root / "assets" / assetFolder;
                error.clear();
                if (std::filesystem::is_directory(candidate, error) && !error)
                    return candidate;
            }
            const auto parent = root.parent_path();
            if (parent == root || parent == parent.root_path()) break;
            root = parent;
        }
    }
    return {};
}

bool loadingReadImage(const std::filesystem::path& path, RgbaImage& image,
    size_t availableBytes, LeedsPlatform platform = LeedsPlatform::Auto) {
    const auto filename = path.u8string();
    std::unique_ptr<SDL_RWops, decltype(&SDL_RWclose)> source(
        SDL_RWFromFile(filename.c_str(), "rb"), SDL_RWclose);
    if (!source) return false;
    const Sint64 length = SDL_RWsize(source.get());
    if (length <= 0 || uint64_t(length) > loadingFileLimit) return false;
    std::vector<uint8_t> bytes(size_t(length), 0);
    if (SDL_RWread(source.get(), bytes.data(), 1, bytes.size()) != bytes.size())
        return false;

    LeedsTextureArchive textures;
    std::string diagnostic;
    if (!textures.loadFromMemory(bytes, platform, diagnostic)) return false;
    size_t largest = SIZE_MAX;
    size_t area = 0;
    const auto& entries = textures.textures();
    for (size_t index = 0; index < entries.size(); ++index) {
        const auto& texture = entries[index];
        if (texture.width < 64 || texture.height < 64 ||
            texture.width > 2048 || texture.height > 2048) continue;
        const size_t pixels = size_t(texture.width) * size_t(texture.height);
        if (pixels > area) {
            area = pixels;
            largest = index;
        }
    }
    if (largest == SIZE_MAX || area * 4 > availableBytes) return false;
    if (!textures.decodeTexture(largest, image, diagnostic) || image.rgba.size() != area * 4)
        return false;
    return true;
}

std::vector<StorylandLoadingScreen> loadingReadBundledArtwork(
    bool vcs, const std::filesystem::path& artworkDirectory) {
    const std::filesystem::path folder = vcs ? "loading/vcs" : "pc/lcs/loading";
    const auto directory = artworkDirectory.empty() ? loadingArtworkDirectory(folder) : artworkDirectory;
    const auto platform = vcs ? LeedsPlatform::Auto : LeedsPlatform::DesktopRw;
    std::vector<StorylandLoadingScreen> result;
    size_t decodedBytes = 0;
    const auto add = [&](const std::string& name) {
        const auto filename = name + (vcs ? ".xtx" : ".txd");
        auto path = directory / filename;
        RgbaImage image;
        const size_t available = loadingPixelLimit - decodedBytes;
        bool decoded = !directory.empty() && loadingReadImage(path, image, available, platform);
#if defined(__ANDROID__)
        if (!decoded && artworkDirectory.empty()) {
            path = folder / filename;
            decoded = loadingReadImage(path, image, available, platform);
        }
#endif
        if (!decoded) return;
        decodedBytes += image.rgba.size();
        result.push_back({path, name, std::move(image), true});
    };
    for (unsigned index = 0; index < (vcs ? 12u : 4u); ++index)
        add("loadsc" + std::to_string(index));
    if (!vcs)
        for (unsigned index = 1; index <= 3; ++index) add("splash" + std::to_string(index));
    return result;
}
}

std::map<std::string,std::filesystem::path> storylandLcsPspScreenFiles(const std::filesystem::path& gamePath) {
    if (gamePath.empty()) return {};
    for (const auto& root : storylandNativeGameFolders(gamePath)) {
        const auto directory = loadingNamedFolder(root, "txd");
        if (directory.empty()) continue;
        std::error_code error;
        std::map<std::string,std::filesystem::path> files;
        std::filesystem::directory_iterator it(directory,
            std::filesystem::directory_options::skip_permission_denied,error),end;
        for (; !error && it != end; it.increment(error)) {
            if (loadingLowerName(it->path().extension().u8string()) != ".chk") continue;
            std::error_code typeError;
            if (it->is_regular_file(typeError) && !typeError)
                files.emplace(loadingLowerName(it->path().stem().u8string()), it->path());
        }
        for (const char* probe : {"loadsc0","splash1","scealegal","sceelegale"}) {
            const auto found=files.find(probe);
            if (found == files.end()) continue;
            LeedsTextureArchive archive;
            std::string diagnostic;
            if (archive.loadFromFile(found->second.wstring(),LeedsPlatform::Psp,diagnostic) &&
                !archive.textures().empty() && archive.textures().front().kind==TextureKind::Psp)
                return files;
        }
    }
    return {};
}

std::filesystem::path storylandLcsPspLegalCard(const std::filesystem::path& gamePath,bool european,
        const std::string& language) {
    const auto files=storylandLcsPspScreenFiles(gamePath);
    if(files.empty())return {};
    // UMD_DATA begins with the disc ID. PARAM.SFO also carries the ID when the
    // user selected PSP_GAME/USRDIR from an extracted disc without UMD_DATA.
    bool knownRegion=false;
    for(const char* metadata:{"UMD_DATA.BIN","PARAM.SFO"}) {
        const auto path=storylandFindNativeGameFile(gamePath,metadata);
        std::ifstream input(path,std::ios::binary);
        if(!input)continue;
        std::array<char,16384> buffer{};
        input.read(buffer.data(),buffer.size());
        const std::string bytes(buffer.data(),size_t(input.gcount()));
        if(bytes.find("ULES")!=std::string::npos||bytes.find("UCES")!=std::string::npos)
            {european=true;knownRegion=true;break;}
        if(bytes.find("ULUS")!=std::string::npos||bytes.find("UCUS")!=std::string::npos)
            {european=false;knownRegion=true;break;}
    }
    const auto text=loadingLowerName(std::filesystem::path(language).stem().u8string());
    const std::string regional=text=="french"?"sceelegalf":text=="german"?"sceelegalg":
        text=="italian"?"sceelegali":text=="spanish"?"sceelegals":"sceelegale";
    const bool local=european || (!knownRegion&&regional!="sceelegale");
    for (const std::string& key : std::array<std::string,3>{{local?regional:"scealegal",
             "sceelegale","scealegal"}}) {
        const auto file=files.find(key);
        if (file!=files.end())return file->second;
    }
    return {};
}

std::vector<StorylandLoadingScreen> storylandReadVcsSplashScreens(
    const std::filesystem::path& artworkDirectory) {
    return loadingReadBundledArtwork(true, artworkDirectory);
}

std::vector<StorylandLoadingScreen> storylandReadLoadingScreens(
    const std::filesystem::path& gamePath, bool vcs,
    const std::filesystem::path& artworkDirectory, bool lcsPcArtwork) {
    std::vector<StorylandLoadingScreen> result;
    if (vcs || lcsPcArtwork) {
        result = loadingReadBundledArtwork(vcs, artworkDirectory);
        if (result.size() == (vcs ? 12u : 7u)) return result;
    }
    if (gamePath.empty()) return result;
    if (!vcs) {
        const auto pspFiles = storylandLcsPspScreenFiles(gamePath);
        if (!pspFiles.empty()) {
            for (unsigned number = 0; number < 4; ++number) {
                const auto name = "loadsc" + std::to_string(number);
                if (std::any_of(result.begin(),result.end(),[&](const auto& screen){return screen.name==name;}))
                    continue;
                const auto file = pspFiles.find(name);
                RgbaImage image;
                if (file != pspFiles.end() && loadingReadImage(file->second,image,loadingPixelLimit,LeedsPlatform::Psp))
                    result.push_back({file->second,name,std::move(image),true,480.0f/272.0f});
            }
            std::sort(result.begin(),result.end(),[](const auto& a,const auto& b) {
                return storylandLoadingArtworkOrder(a.name)<storylandLoadingArtworkOrder(b.name);
            });
            return result;
        }
    }

    std::error_code error;
    const auto root = std::filesystem::absolute(gamePath, error);
    if (error) return result;
    const auto gameFolder = std::filesystem::is_directory(root, error) ? root : root.parent_path();
    std::set<std::filesystem::path> splashFolders;
    for (const auto& folder : storylandNativeGameFolders(root)) {
        const auto folderName = loadingLowerName(folder.filename().u8string());
        if (folder == gameFolder || folderName == "rundata" || folderName == "psp" || folderName == "ps2")
            splashFolders.insert(folder);
        const auto splash = loadingNamedFolder(folder, "splash");
        if (!splash.empty()) splashFolders.insert(splash);
    }

    std::map<std::pair<int, int>, std::filesystem::path> files;
    for (const auto& splash : splashFolders) {
        error.clear();
        std::filesystem::directory_iterator cursor(splash,
            std::filesystem::directory_options::skip_permission_denied, error), end;
        for (; !error && cursor != end; cursor.increment(error)) {
            std::error_code entryError;
            if (!cursor->is_regular_file(entryError) || entryError) continue;
            auto order = storylandLoadingArtworkOrder(cursor->path().stem().u8string());
            if (order.first < 0) continue;
            if (vcs) order.first = 0;
            const auto extension = loadingLowerName(cursor->path().extension().u8string());
            if (extension != ".xtx" && extension != ".chk" && extension != ".txd") continue;
            files.emplace(order, cursor->path());
        }
    }

    size_t decodedBytes = 0;
    std::set<std::pair<int, int>> selected;
    for (const auto& screen : result) {
        selected.insert(storylandLoadingArtworkOrder(screen.name));
        decodedBytes += screen.image.rgba.size();
    }
    for (const auto& file : files) {
        if (result.size() >= 64) break;
        if (selected.count(file.first)) continue;
        RgbaImage image;
        if (!loadingReadImage(file.second, image, loadingPixelLimit - decodedBytes)) continue;
        decodedBytes += image.rgba.size();
        const auto name = vcs ? "loadsc" + std::to_string(file.first.second) :
            loadingLowerName(file.second.stem().u8string());
        result.push_back({file.second, name, std::move(image), vcs});
    }
    std::sort(result.begin(), result.end(),
        [](const StorylandLoadingScreen& first, const StorylandLoadingScreen& second) {
            return storylandLoadingArtworkOrder(first.name) < storylandLoadingArtworkOrder(second.name);
        });
    return result;
}

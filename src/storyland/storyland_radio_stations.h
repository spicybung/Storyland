#pragma once
#include "src/re/reVCS/audio/Radio.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <cctype>
#include <string>
#include <iterator>
#include <cstdint>

inline int storylandPoliceRadioChannel(bool vcs) {
    return vcs ? 31 : 23;
}

inline bool storylandPoliceRadioStream(const std::string& stem) {
    std::string name;
    for (unsigned char character : stem)
        if (std::isalnum(character)) name.push_back(char(std::tolower(character)));
    return name == "police";
}

inline double storylandRadioScriptPositionSeconds(int32_t position, bool vcs, bool psp = false,
    uint32_t sampleRate = StorylandVcsRadio::PspSampleRate) {
    if (position < 0) return 0.0;
    const uint64_t native = StorylandVcsRadio::scriptPosition(position, psp);
    const uint64_t milliseconds = vcs ?
        StorylandVcsRadio::nativeToMilliseconds(native, psp, sampleRate) : uint64_t(position);
    return double(milliseconds) / 1000.0;
}

struct StorylandRadioSourceInfo {
    uint64_t length = 0;
    uint32_t sampleRate = StorylandVcsRadio::PspSampleRate;
};

inline StorylandRadioSourceInfo storylandRadioSourceInfo(const std::filesystem::path& path, bool psp) {
    StorylandRadioSourceInfo result;
    auto extension = path.extension().u8string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char character) { return char(std::tolower(character)); });
    if (extension == ".vb") {
        std::error_code error;
        const uint64_t bytes = std::filesystem::file_size(path, error);
        if (!error) result.length = psp ? bytes * 7u * result.sampleRate / 256000u : bytes;
        return result;
    }
    if (!psp) return result;
    std::ifstream source(path, std::ios::binary);
    std::array<unsigned char, 12> riff{};
    if (!source.read(reinterpret_cast<char*>(riff.data()), riff.size()) ||
        std::string(reinterpret_cast<const char*>(riff.data()), 4) != "RIFF" ||
        std::string(reinterpret_cast<const char*>(riff.data() + 8), 4) != "WAVE") return result;
    const auto word = [](const unsigned char* bytes) {
        return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 |
            uint32_t(bytes[2]) << 16 | uint32_t(bytes[3]) << 24;
    };
    uint64_t offset = 12;
    while (source && offset < 65536) {
        std::array<unsigned char, 8> chunk{};
        if (!source.read(reinterpret_cast<char*>(chunk.data()), chunk.size())) break;
        const uint32_t size = word(chunk.data() + 4);
        const std::string name(reinterpret_cast<const char*>(chunk.data()), 4);
        offset += 8;
        if (name == "fmt " && size >= 8) {
            std::array<unsigned char, 8> format{};
            if (!source.read(reinterpret_cast<char*>(format.data()), format.size())) break;
            const uint32_t rate = word(format.data() + 4);
            if (rate >= 8000 && rate <= 192000) result.sampleRate = rate;
        } else if (name == "fact" && size >= 4) {
            std::array<unsigned char, 4> samples{};
            if (!source.read(reinterpret_cast<char*>(samples.data()), samples.size())) break;
            result.length = word(samples.data());
        }
        if (name == "data") break;
        offset += uint64_t(size) + (size & 1u);
        if (offset >= 65536) break;
        source.seekg(std::streamoff(offset));
    }
    return result;
}

inline int storylandRadioSourcePriority(const std::filesystem::path& path, bool psp) {
    auto extension = path.extension().u8string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char character) { return char(std::tolower(character)); });
    if (extension == ".vb") return psp ? 1 : 3;
    if (extension == ".at3" || extension == ".aa3" || extension == ".oma") return psp ? 3 : 1;
    return 2;
}

inline bool storylandPreferRadioSource(const std::filesystem::path& candidate,
    const std::filesystem::path& current, bool psp) {
    return current.empty() || storylandRadioSourcePriority(candidate, psp) >
        storylandRadioSourcePriority(current, psp);
}

inline bool storylandCompressedStreamAvailable(const std::filesystem::path& path,
    bool compressedAudioAvailable) {
    auto extension = path.extension().u8string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char character) { return char(std::tolower(character)); });
    const bool compressed = extension == ".at3" || extension == ".aa3" || extension == ".oma" ||
        extension == ".mp3" || extension == ".ogg" || extension == ".flac";
    return !compressed || compressedAudioAvailable;
}

struct StorylandRadioBroadcast {
    struct Station {
        uint64_t milliseconds = 0;
        uint64_t savedTick = 0;
        uint32_t nativePosition = 0;
        bool hasNativePosition = false;
        bool psp = false;
    };
    std::array<Station, 113> stations{};

    static uint64_t tick(uint32_t gameMilliseconds) {
        return uint64_t(gameMilliseconds) * 30u / 1000u;
    }

    void remember(int channel, uint64_t playbackMilliseconds, uint32_t gameMilliseconds) {
        if (channel >= 0 && size_t(channel) < stations.size())
            stations[size_t(channel)] = {playbackMilliseconds, tick(gameMilliseconds)};
    }

    void rememberScript(int channel, int32_t position, uint32_t gameMilliseconds, bool psp,
        uint32_t sampleRate = StorylandVcsRadio::PspSampleRate) {
        if (channel < 0 || size_t(channel) >= stations.size() || position < 0) return;
        const uint32_t native = StorylandVcsRadio::scriptPosition(position, psp);
        stations[size_t(channel)] = {StorylandVcsRadio::nativeToMilliseconds(native, psp, sampleRate),
            tick(gameMilliseconds), native, true, psp};
    }

    int32_t savedPosition(int channel, bool psp,
        uint32_t sampleRate = StorylandVcsRadio::PspSampleRate) const {
        if (channel < 0 || size_t(channel) >= stations.size()) return 0;
        const auto& station = stations[size_t(channel)];
        return int32_t(station.hasNativePosition && station.psp == psp ? station.nativePosition :
            StorylandVcsRadio::millisecondsToNative(station.milliseconds, psp, sampleRate));
    }

    double position(int channel, bool vcs, uint32_t gameMilliseconds, uint64_t nativeLength,
        bool psp = false, uint32_t sampleRate = StorylandVcsRadio::PspSampleRate) const {
        if (channel < 0 || size_t(channel) >= stations.size()) return 0.0;
        const auto& station = stations[size_t(channel)];
        const uint64_t now = tick(gameMilliseconds);
        const uint64_t elapsed = now >= station.savedTick ? now - station.savedTick : now;
        if (vcs) {
            uint64_t native = StorylandVcsRadio::resumePosition(unsigned(channel),
                uint32_t(savedPosition(channel, psp, sampleRate)), uint32_t(elapsed), psp,
                uint32_t(std::min(nativeLength, uint64_t(UINT32_MAX))));
            if (psp && nativeLength) native %= nativeLength;
            return double(StorylandVcsRadio::nativeToMilliseconds(native, psp, sampleRate)) / 1000.0;
        }
        if (channel >= 10 && channel != storylandPoliceRadioChannel(false)) return 0.0;
        const uint64_t milliseconds = station.milliseconds + 33u * elapsed + 500u;
        const uint64_t duration = nativeLength * 7u / 256u;
        return double(duration ? milliseconds % duration : milliseconds) / 1000.0;
    }

    double position(int channel, bool vcs, uint32_t gameMilliseconds,
        const std::filesystem::path& path, bool psp = false) const {
        const auto source = storylandRadioSourceInfo(path, psp);
        return position(channel, vcs, gameMilliseconds, source.length, psp, source.sampleRate);
    }
};

inline bool storylandIsRadioStation(const std::string& stem) {
    std::string name;
    for(unsigned char character:stem)
        if(std::isalnum(character))name.push_back(char(std::tolower(character)));
    static const char* stations[]={
        "head", "headradio", "lips", "lips106", "class", "classical", "double", "doubleclef",
        "doublecleffm", "rise", "risefm", "world", "radiodelmundo", "delmundo", "kjah", "kjahradio",
        "jam", "game", "gamefm", "libertyjam", "thelibertyjam", "msx", "msx98", "flash",
        "flashback", "flashbackfm", "chat", "lcfr", "libertycityfreeradio", "emotion", "emotion983", "fever",
        "fever105", "espant", "espantoso", "radioespantoso", "flashfm", "fresh", "fresh105", "freshfm",
        "paradise", "paradisefm", "vcfl", "vcpr", "vrock", "wave", "wave103", "classic",
        "msxfm", "kjahwest", "chatterbox",
    };
    return std::any_of(std::begin(stations),std::end(stations),[&](const char* station){return name==station;});
}

struct StorylandRadioStationInfo {
    std::string key, label;
};
inline const char* storylandRadioChannelKey(int channel,bool vcs) {
    // VCS retail debug station list, SLUS_215.90 strings at file offset 0x3C3FD8.
    static const char* vice[]={"flash","vrock","paradise","vcpr","vcfl","wave","fresh","espantoso","emotion"};
    static const char* liberty[]={"headradio","doubleclef","kjah","rise","lips106","delmundo","msx98","flashback","libertyjam","lcfr"};
    const int count=vcs?9:10;
    if(channel<0||channel>=count)return nullptr;
    return vcs?vice[channel]:liberty[channel];
}
inline int storylandRadioStationOrder(const std::string& key, bool vcs) {
    const int count = vcs ? 9 : 10;
    for (int channel = 0; channel < count; ++channel) {
        const char* nativeKey = storylandRadioChannelKey(channel, vcs);
        if (nativeKey && key == nativeKey) return channel;
    }
    return count;
}
inline StorylandRadioStationInfo storylandRadioStationInfo(const std::string& stem, bool vcs) {
    std::string name;
    for(unsigned char character:stem)
        if(std::isalnum(character))name.push_back(char(std::tolower(character)));
    struct Station {const char* key;const char* label;const char* aliases;};
    const Station lcs[]={
        {"headradio","Head Radio","|head|headradio|"},
        {"doubleclef","Double Clef FM","|class|classic|classical|double|doubleclef|doublecleffm|"},
        {"kjah","K-JAH","|kjah|kjahradio|"},
        {"rise","Rise FM","|rise|risefm|"},
        {"lips106","Lips 106","|lips|lips106|"},
        {"delmundo","Radio del Mundo","|world|delmundo|radiodelmundo|"},
        {"msx98","MSX 98","|msx|msx98|msxfm|"},
        {"flashback","Flashback FM","|flash|flashback|flashbackfm|"},
        {"libertyjam","The Liberty Jam","|jam|game|gamefm|libertyjam|thelibertyjam|"},
        {"lcfr","LCFR","|chat|lcfr|libertycityfreeradio|"}
    };
    const Station vice[]={
        {"wave","Wave 103","|wave|wave103|waveam|"},
        {"flash","Flash FM","|flash|flashfm|"},
        {"vrock","V-Rock","|vrock|"},
        {"vcfl","VCFL","|vcfl|"},
        {"paradise","Paradise FM","|paradise|paradisefm|"},
        {"espantoso","Radio Espantoso","|espant|espantoso|radioespantoso|"},
        {"emotion","Emotion 98.3","|emotion|emotion983|"},
        {"fresh","Fresh 105","|fresh|fresh105|freshfm|"},
        {"vcpr","VCPR","|vcpr|"}
    };
    const std::string alias="|"+name+"|";
    const Station* first=vcs?std::begin(vice):std::begin(lcs);
    const Station* last=vcs?std::end(vice):std::end(lcs);
    for(auto station=first;station!=last;++station)
        if(std::string(station->aliases).find(alias)!=std::string::npos)return {station->key,station->label};
    return {};
}
inline bool storylandRadioNonStation(const std::string& stem) {
    std::string name;
    for(unsigned char character:stem)
        if(std::isalnum(character))name.push_back(char(std::tolower(character)));
    return name=="city"||name=="water"||name=="ambience"||name=="ambient"||
        name=="frontend"||name=="intro"||name=="credits"||name=="loading"||
        name=="police"||name=="taxi";
}

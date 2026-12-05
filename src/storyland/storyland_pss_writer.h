#pragma once

#include "src/storyland/storyland_pss_audio.h"
#include "src/storyland/storyland_audio_edit.h"
#include "src/storyland/storyland_video_export.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace StorylandPssWriter {

inline void appendWord(std::vector<uint8_t>& bytes, uint32_t value) {
    for (unsigned byte = 0; byte < 4; ++byte) bytes.push_back(uint8_t(value >> (byte * 8u)));
}

inline bool readFile(const std::filesystem::path& path, std::vector<uint8_t>& bytes, std::string& error) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) { error = "Could not open the intermediate movie data."; return false; }
    const auto size = input.tellg();
    constexpr uint64_t maximumBytes = 1024ull * 1024ull * 1024ull;
    if (size < 0 || uint64_t(size) > maximumBytes) {
        error = "Intermediate PSS data exceeds the 1 GiB supported limit."; return false;
    }
    bytes.resize(size_t(size));
    input.seekg(0);
    if (!bytes.empty() && !input.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) {
        error = "Could not read the intermediate movie data."; return false;
    }
    return true;
}

inline bool buildSound(const std::vector<uint8_t>& pcm, uint32_t sampleRate, uint16_t channels,
                       uint32_t interleave, std::vector<uint8_t>& result, std::string& error) {
    if ((channels != 1 && channels != 2) || !sampleRate || !interleave || (interleave & 1u) ||
        pcm.size() % (size_t(channels) * 2u) != 0u) {
        error = "PSS PCM data does not match the original audio layout."; return false;
    }
    const uint64_t block = uint64_t(interleave) * channels;
    if (pcm.empty() || uint64_t(pcm.size()) > UINT32_MAX - block || block > 131072u) {
        error = "PSS audio is empty or too large."; return false;
    }
    const size_t roundedSize = size_t((uint64_t(pcm.size()) + block - 1u) / block * block);
    result.clear(); result.reserve(40u + roundedSize);
    result.insert(result.end(), {'S','S','h','d'});
    appendWord(result, 24); appendWord(result, 1); appendWord(result, sampleRate);
    appendWord(result, channels); appendWord(result, interleave);
    appendWord(result, UINT32_MAX); appendWord(result, UINT32_MAX);
    result.insert(result.end(), {'S','S','b','d'}); appendWord(result, uint32_t(roundedSize));
    const size_t framesPerBlock = interleave / 2u;
    const size_t bytesPerFrame = size_t(channels) * 2u;
    for (size_t base = 0; base < roundedSize; base += size_t(block)) {
        for (uint16_t channel = 0; channel < channels; ++channel) {
            for (size_t frame = 0; frame < framesPerBlock; ++frame) {
                const size_t source = base + frame * bytesPerFrame + size_t(channel) * 2u;
                result.push_back(source < pcm.size() ? pcm[source] : 0u);
                result.push_back(source + 1u < pcm.size() ? pcm[source + 1u] : 0u);
            }
        }
    }
    error.clear(); return true;
}

inline bool replacePrivatePackets(std::vector<uint8_t>& program, const std::vector<uint8_t>& sound,
                                  std::string& error) {
    size_t offset = 0, written = 0, packets = 0;
    while (offset + 6u <= program.size()) {
        if (program[offset] != 0 || program[offset+1] != 0 || program[offset+2] != 1) {
            error = "The MPEG program stream contains an unexpected packet boundary."; return false;
        }
        const uint8_t code = program[offset + 3u];
        if (code == 0xB9) break;
        if (code == 0xBA) {
            if (program.size() - offset < 14u || (program[offset+4u] & 0xC0u) != 0x40u) {
                error = "The intermediate movie has an invalid MPEG-2 pack header."; return false;
            }
            const size_t length = 14u + (program[offset+13u] & 7u);
            if (length > program.size() - offset) {error = "The MPEG pack header is truncated."; return false;}
            offset += length; continue;
        }
        if (code < 0xBB) { error = "The intermediate movie contains an unexpected start code."; return false; }
        const size_t length = (size_t(program[offset+4u]) << 8u) | program[offset+5u];
        if (length > program.size() - offset - 6u) {error = "An MPEG packet is truncated."; return false;}
        const size_t end = offset + 6u + length;
        if (code == 0xBD) {
            if (length < 7u || (program[offset+6u] & 0xC0u) != 0x80u) {
                error = "The intermediate audio packet has an invalid PES header."; return false;
            }
            const size_t payload = offset + 9u + program[offset+8u];
            if (payload > end || end - payload < 4u || program[payload] != 0xA0u) {
                error = "The intermediate audio packet is not DVD PCM."; return false;
            }
            const size_t capacity = end - payload - 4u;
            const size_t remaining = sound.size() - std::min(sound.size(), written);
            const size_t count = std::min(capacity, remaining);
            program[payload] = 0xFF; program[payload+1u] = 0xA0;
            program[payload+2u] = 0; program[payload+3u] = 0;
            std::copy_n(sound.begin() + written, count, program.begin() + payload + 4u);
            std::fill(program.begin() + payload + 4u + count, program.begin() + end, 0u);
            written += count; ++packets;
        }
        offset = end;
    }
    if (!packets || written != sound.size()) {
        error = "The MPEG output has insufficient room for the native PCM track."; return false;
    }
    // Original PS2 PSS files terminate with the MPEG program-end code.
    if (program.size() < 4u || !std::equal(program.end()-4,program.end(),
        std::array<uint8_t,4>{0,0,1,0xB9}.begin()))
        program.insert(program.end(), {0,0,1,0xB9});
    error.clear(); return true;
}

inline bool verifyPcm(const std::vector<uint8_t>& program, const std::vector<uint8_t>& expected,
                      uint32_t rate, uint16_t channels, double& audioStart, std::string& error) {
    StorylandPssAudio audio;
    if (!audio.openStream(program.size(), [&program](uint64_t offset,uint8_t* out,size_t count) {
        if (offset > program.size() || count > program.size() - size_t(offset)) return false;
        std::copy_n(program.data() + size_t(offset), count, out); return true;
    }, error)) return false;
    if (audio.rate() != rate || audio.channelCount() != channels) {
        error = "Rebuilt PSS audio metadata failed verification."; return false;
    }
    audioStart = audio.startSeconds();
    std::vector<int16_t> chunk; bool eof = false; size_t position = 0;
    while (!eof) {
        if (!audio.read(chunk, eof, error)) return false;
        for (int16_t sample : chunk) {
            const uint16_t raw = uint16_t(sample);
            if (position < expected.size() && expected[position] != uint8_t(raw)) {
                error = "Rebuilt PSS audio differs from the input PCM."; return false;
            }
            ++position;
            if (position < expected.size() && expected[position] != uint8_t(raw >> 8u)) {
                error = "Rebuilt PSS audio differs from the input PCM."; return false;
            }
            ++position;
        }
    }
    if (position < expected.size()) { error = "Rebuilt PSS audio is incomplete."; return false; }
    error.clear(); return true;
}

} // namespace StorylandPssWriter

inline bool storylandExtractPssAudioWave(const std::wstring& sourcePath,
                                        const std::wstring& outputPath, std::string& error,
                                        double* audioStartSeconds = nullptr) {
    try {
        StorylandPssAudio audio;
        const auto source = StorylandVideoExport::pathFromWide(sourcePath);
        const auto output = StorylandVideoExport::pathFromWide(outputPath);
        std::error_code ec;
        if (source.empty() || output.empty() || std::filesystem::exists(output,ec)) {
            error = "Choose a new temporary WAV path."; return false;
        }
        if (!audio.open(source,error)) return false;
        if (audioStartSeconds) *audioStartSeconds = audio.startSeconds();
        StorylandMediaClip clip;
        clip.name = "PSS audio"; clip.sampleRate = audio.rate(); clip.channels = audio.channelCount();
        std::vector<int16_t> block; bool eof = false;
        constexpr size_t maximumSamples = 64u * 1024u * 1024u;
        while (!eof) {
            if (!audio.read(block,eof,error)) return false;
            if (block.size() > maximumSamples - std::min(maximumSamples, clip.pcm.size())) {
                error = "The PSS audio exceeds the decoded-audio size limit."; return false;
            }
            clip.pcm.insert(clip.pcm.end(),block.begin(),block.end());
        }
        clip.durationSeconds = double(clip.pcm.size() / clip.channels) / clip.sampleRate;
        return storylandAudioWriteWave(output,clip,error);
    } catch (const std::exception& exception) {
        error = std::string("PSS audio extraction failed: ") + exception.what(); return false;
    }
}

inline bool storylandWritePss(const std::wstring& editedVideoPath,
                              const std::wstring& templatePssPath,
                              const std::wstring& outputPath,
                              const std::wstring& ffmpegExecutable,
                              std::string& error) {
    using namespace StorylandVideoExport;
    try {
        const auto input = pathFromWide(editedVideoPath);
        const auto original = pathFromWide(templatePssPath);
        const auto output = std::filesystem::absolute(pathFromWide(outputPath));
        const auto ffmpeg = pathFromWide(ffmpegExecutable.empty()?L"ffmpeg":ffmpegExecutable);
        const auto ffprobe = probeExecutable(ffmpegExecutable);
        std::error_code ec;
        if (!std::filesystem::is_regular_file(input,ec) || ec ||
            !std::filesystem::is_regular_file(original,ec) || ec) {
            error="Open the edited video and an original PS2 PSS template."; return false;
        }
        if (std::filesystem::exists(output,ec) || ec) {
            error="Choose a new PSS output file."; return false;
        }
        StorylandPssAudio templateAudio;
        if (!templateAudio.open(original,error)) {
            error="The original PSS audio template is unsupported: "+error; return false;
        }
        const uint32_t rate = templateAudio.rate();
        const uint16_t channels = templateAudio.channelCount();
        const uint32_t interleave = templateAudio.interleaveBytes();
        if (rate != 48000u || (channels != 1u && channels != 2u)) {
            error="This PSS writer currently supports 48 kHz mono or stereo template audio."; return false;
        }
        TemporaryDirectory temporary;
        if (!createTemp(output.parent_path(),temporary,error)) return false;
        const auto probe = temporary.path/"probe.txt";
        if (!run({ffprobe,"-v","error","-select_streams","v:0","-show_entries",
                  "stream=width,height,r_frame_rate","-of","default=noprint_wrappers=1",original},probe,error)) return false;
        unsigned width=0,height=0; double fps=0;
        {
            std::ifstream stream(probe); std::string line;
            while (std::getline(stream,line)) {
                const auto equals=line.find('='); if(equals==std::string::npos) continue;
                const auto key=line.substr(0,equals),value=line.substr(equals+1);
                try {
                    if(key=="width") width=unsigned(std::stoul(value));
                    else if(key=="height") height=unsigned(std::stoul(value));
                    else if(key=="r_frame_rate") {
                        const auto slash=value.find('/');
                        if(slash!=std::string::npos) {
                            const double denominator=std::stod(value.substr(slash+1));
                            if(denominator>0) fps=std::stod(value.substr(0,slash))/denominator;
                        }
                    }
                } catch(const std::exception&) {error="Original PSS video metadata is invalid.";return false;}
            }
        }
        if (!width || !height || width>720 || height>576 || (width&1u) || (height&1u) ||
            !std::isfinite(fps) || fps<20 || fps>30.1) {
            error="Original PSS dimensions or frame rate are not supported."; return false;
        }
        if (!run({ffprobe,"-v","error","-select_streams","a:0","-show_entries","stream=index",
                  "-of","csv=p=0",input},probe,error)) return false;
        std::ifstream audioProbe(probe); std::string audioLine; std::getline(audioProbe,audioLine);
        if (!std::any_of(audioLine.begin(),audioLine.end(),[](unsigned char c){return std::isdigit(c);})) {
            error="The edited video has no readable soundtrack. Select replacement audio before rebuilding PSS."; return false;
        }
        uint64_t sourceFrames = 0; double sourceFps = 0;
        if (!storylandProbeVideoFrames(editedVideoPath,ffmpegExecutable,sourceFrames,sourceFps,error)) return false;
        const double sourceDuration=double(sourceFrames)/sourceFps;
        if (!std::isfinite(sourceDuration) || sourceDuration<=0) {
            error="The edited video duration is invalid."; return false;
        }
        const auto intermediate=temporary.path/"movie.vob";
        const std::string filter="scale="+std::to_string(width)+":"+std::to_string(height)+
            ":force_original_aspect_ratio=decrease,pad="+std::to_string(width)+":"+std::to_string(height)+
            ":(ow-iw)/2:(oh-ih)/2,setsar=1";
        const std::vector<std::filesystem::path> encode={ffmpeg,"-nostdin","-v","error","-y","-i",input,
            "-map","0:v:0","-map","0:a:0","-vf",filter,"-r",number(fps),"-c:v","mpeg2video",
            "-pix_fmt","yuv420p","-b:v","2500k","-maxrate","6000k","-bufsize","1835008",
            "-af","apad","-t",number(sourceDuration),"-c:a","pcm_dvd","-ar",std::to_string(rate),"-ac",std::to_string(channels),
            "-f","vob",intermediate};
        if (!run(encode,temporary.path/"encode.log",error)) return false;
        const auto raw=temporary.path/"audio.pcm";
        if (!run({ffmpeg,"-nostdin","-v","error","-y","-i",intermediate,"-map","0:a:0",
                  "-acodec","pcm_s16le","-f","s16le",raw},temporary.path/"decode.log",error)) return false;
        std::vector<uint8_t> program,pcm,sound;
        double audioStart=0;
        if (!StorylandPssWriter::readFile(intermediate,program,error) ||
            !StorylandPssWriter::readFile(raw,pcm,error) ||
            !StorylandPssWriter::buildSound(pcm,rate,channels,interleave,sound,error) ||
            !StorylandPssWriter::replacePrivatePackets(program,sound,error) ||
            !StorylandPssWriter::verifyPcm(program,pcm,rate,channels,audioStart,error)) return false;
        const auto candidate=temporary.path/"movie.pss";
        {
            std::ofstream stream(candidate,std::ios::binary|std::ios::trunc);
            if(!stream || !stream.write(reinterpret_cast<const char*>(program.data()),std::streamsize(program.size()))) {
                error="Could not write the rebuilt PSS."; return false;
            }
        }
        if(!run({ffmpeg,"-nostdin","-v","error","-xerror","-i",candidate,"-map","0:v:0","-f","null","-"},
                temporary.path/"verify.log",error)) return false;
        if(!run({ffprobe,"-v","error","-select_streams","v:0","-read_intervals","%+#1",
                 "-show_entries","frame=best_effort_timestamp_time","-of","csv=p=0",candidate},probe,error)) return false;
        std::ifstream videoProbe(probe); std::string videoLine; std::getline(videoProbe,videoLine);
        const auto comma=videoLine.find(','); if(comma!=std::string::npos) videoLine.resize(comma);
        double videoStart=0;
        try {size_t used=0;videoStart=std::stod(videoLine,&used);if(used!=videoLine.size()||!std::isfinite(videoStart))throw std::invalid_argument("timestamp");}
        catch(const std::exception&) {error="Cannot verify the rebuilt PSS video start time.";return false;}
        if(!std::isfinite(audioStart)||audioStart<0 || std::abs(videoStart-audioStart)>0.001) {
            error="Rebuilt PSS audio and video start times do not match.";return false;
        }
        uint64_t encodedFrames=0; double encodedFps=0;
        if(!storylandProbeVideoFrames(candidate.wstring(),ffmpegExecutable,encodedFrames,encodedFps,error)) return false;
        const double encodedDuration=double(encodedFrames)/encodedFps;
        if(std::abs(encodedDuration-sourceDuration)>std::max(1.5/fps,0.01) ||
           std::abs(double(pcm.size())/(double(rate)*channels*2.0)-sourceDuration)>0.05) {
            error="Rebuilt PSS video and PCM duration did not match the edited movie."; return false;
        }
#ifdef _WIN32
        if(!MoveFileW(candidate.c_str(),output.c_str())) {error="Could not save the PSS, or the destination exists.";return false;}
#else
        if(link(candidate.c_str(),output.c_str())!=0) {error="Could not save the PSS, or the destination exists.";return false;}
#endif
        error.clear(); return true;
    } catch(const std::exception& exception) {
        error=std::string("PSS rebuild failed: ")+exception.what(); return false;
    }
}

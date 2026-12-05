#pragma once

#include "src/storyland/storyland_video_edit.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <codecvt>
#include <locale>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#endif

namespace StorylandVideoExport {

inline std::filesystem::path pathFromWide(const std::wstring& value) {
#ifdef _WIN32
    return std::filesystem::path(value);
#else
    return std::filesystem::u8path(std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(value));
#endif
}

#ifdef _WIN32
inline std::wstring quoteArgument(const std::wstring& argument) {
    std::wstring result=L"\"";
    size_t slashes=0;
    for (wchar_t c:argument) {
        if (c==L'\\') { ++slashes; continue; }
        if (c==L'\"') { result.append(slashes*2+1,L'\\'); result.push_back(c); }
        else { result.append(slashes,L'\\'); result.push_back(c); }
        slashes=0;
    }
    result.append(slashes*2,L'\\');
    result.push_back(L'\"');
    return result;
}
#endif

inline bool run(const std::vector<std::filesystem::path>& arguments,
                const std::filesystem::path& logPath, std::string& error) {
    if (arguments.empty()) { error="No media tool specified."; return false; }
#ifdef _WIN32
    std::wstring command;
    for (const auto& arg:arguments) {
        if (!command.empty()) command.push_back(L' ');
        command+=quoteArgument(arg.wstring());
    }
    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES),nullptr,TRUE};
    HANDLE log=CreateFileW(logPath.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&attributes,CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY,nullptr);
    if (log==INVALID_HANDLE_VALUE) {error="Could not create the media export log.";return false;}
    HANDLE processInput=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&attributes,
                             OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(processInput==INVALID_HANDLE_VALUE){CloseHandle(log);error="Could not open the media process input.";return false;}
    STARTUPINFOW startup{}; startup.cb=sizeof(startup); startup.dwFlags=STARTF_USESTDHANDLES;
    startup.hStdOutput=log; startup.hStdError=log; startup.hStdInput=processInput;
    PROCESS_INFORMATION process{};
    const BOOL started=CreateProcessW(nullptr,command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,
                                      nullptr,nullptr,&startup,&process);
    CloseHandle(log);
    CloseHandle(processInput);
    if (!started) {error="Could not start "+arguments.front().u8string()+". Install FFmpeg and ensure its tools are on PATH.";return false;}
    WaitForSingleObject(process.hProcess,INFINITE);
    DWORD status=1; GetExitCodeProcess(process.hProcess,&status);
    CloseHandle(process.hThread); CloseHandle(process.hProcess);
    if (status==0) return true;
#else
    const int log=open(logPath.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
    if(log<0){error="Could not create the media export log.";return false;}
    std::vector<std::string> text; text.reserve(arguments.size());
    for(const auto& argument:arguments) text.push_back(argument.u8string());
    std::vector<char*> argv; argv.reserve(text.size()+1);
    for(auto& item:text) argv.push_back(item.data());
    argv.push_back(nullptr);
    const pid_t child=fork();
    if(child<0){close(log);error="Could not start the media export process.";return false;}
    if(child==0){dup2(log,STDOUT_FILENO);dup2(log,STDERR_FILENO);close(log);execvp(argv[0],argv.data());_exit(127);}
    close(log);
    int status=0;
    while(waitpid(child,&status,0)<0) { if(errno!=EINTR){error="Could not wait for the media export process.";return false;} }
    if(WIFEXITED(status)&&WEXITSTATUS(status)==0)return true;
    if(WIFEXITED(status)&&WEXITSTATUS(status)==127){error="Could not start "+text.front()+". Install FFmpeg and ensure its tools are on PATH.";return false;}
#endif
    std::ifstream exportLog(logPath,std::ios::binary);
    std::string details((std::istreambuf_iterator<char>(exportLog)),std::istreambuf_iterator<char>());
    if(details.size()>4000)details=details.substr(details.size()-4000);
    error="The media export tool failed.";
    if(!details.empty())error+="\n"+details;
    return false;
}

inline void appendLe16(std::ofstream& out,uint16_t value) {
    out.put(char(value));out.put(char(value>>8));
}
inline void appendLe32(std::ofstream& out,uint32_t value) {
    for(unsigned i=0;i<4;++i)out.put(char(value>>(i*8u)));
}
inline bool writeBmp(const std::filesystem::path& path,const StorylandVideoFrame& frame,std::string& error) {
    const uint64_t row=(uint64_t(frame.width)*3u+3u)&~uint64_t(3u);
    const uint64_t bytes=row*frame.height;
    if(!frame.width||!frame.height||bytes>UINT32_MAX-54u||
       frame.bgra.size()!=uint64_t(frame.width)*frame.height*4u){error="A replacement video frame has invalid dimensions.";return false;}
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    if(!out){error="Could not create a temporary replacement frame.";return false;}
    out.put('B');out.put('M');appendLe32(out,uint32_t(54u+bytes));appendLe32(out,0);appendLe32(out,54);
    appendLe32(out,40);appendLe32(out,frame.width);appendLe32(out,frame.height);appendLe16(out,1);appendLe16(out,24);
    appendLe32(out,0);appendLe32(out,uint32_t(bytes));appendLe32(out,0);appendLe32(out,0);appendLe32(out,0);appendLe32(out,0);
    for(uint32_t rowIndex=0;rowIndex<frame.height;++rowIndex){
        const size_t base=size_t(frame.height-1u-rowIndex)*frame.width*4u;
        for(uint32_t x=0;x<frame.width;++x){out.put(char(frame.bgra[base+x*4]));out.put(char(frame.bgra[base+x*4+1]));out.put(char(frame.bgra[base+x*4+2]));}
        for(uint64_t pad=uint64_t(frame.width)*3u;pad<row;++pad)out.put(0);
    }
    if(!out){error="Could not write a temporary replacement frame.";return false;}
    return true;
}

inline std::string number(double value) {
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(12)<<value;return out.str();
}

struct TemporaryDirectory {
    std::filesystem::path path;
    ~TemporaryDirectory(){std::error_code ec;if(!path.empty())std::filesystem::remove_all(path,ec);}
};

inline bool createTemp(const std::filesystem::path& parent,TemporaryDirectory& directory,std::string& error) {
    static std::atomic<uint64_t> serial{0};
    const auto now=std::chrono::steady_clock::now().time_since_epoch().count();
    for(unsigned attempt=0;attempt<100;++attempt){
        const auto name=".storyland-media-"+std::to_string(uint64_t(now))+"-"+std::to_string(serial.fetch_add(1));
        auto candidate=parent/std::filesystem::u8path(name);std::error_code ec;
        if(std::filesystem::create_directory(candidate,ec)){directory.path=candidate;return true;}
        if(ec&&ec!=std::errc::file_exists){error="Could not create a temporary export directory: "+ec.message();return false;}
    }
    error="Could not allocate a temporary export directory.";return false;
}

inline std::filesystem::path probeExecutable(const std::wstring& ffmpegExecutable) {
    const auto ffmpeg=pathFromWide(ffmpegExecutable.empty()?L"ffmpeg":ffmpegExecutable);
#ifdef _WIN32
    const auto probeName=std::filesystem::path(L"ffprobe.exe");
#else
    const auto probeName=std::filesystem::path("ffprobe");
#endif
    auto probe=ffmpeg.parent_path().empty()?probeName:ffmpeg.parent_path()/probeName;
    if(!ffmpeg.parent_path().empty()&&!std::filesystem::exists(probe))probe=probeName;
    return probe;
}

} // namespace StorylandVideoExport

inline bool storylandProbeVideoFrames(const std::wstring& sourcePath,const std::wstring& ffmpegExecutable,
                                     uint64_t& frames,double& fps,std::string& error) {
    using namespace StorylandVideoExport;
    frames=0;fps=0.0;
    try {
        const auto source=pathFromWide(sourcePath);
        std::error_code ec;
        if(!std::filesystem::is_regular_file(source,ec)||ec){error="The video could not be opened.";return false;}
        TemporaryDirectory temporary;
        const auto parent=std::filesystem::temp_directory_path(ec);
        if(ec||!createTemp(parent,temporary,error))return false;
        const auto log=temporary.path/"probe.txt";
        if(!run({probeExecutable(ffmpegExecutable),"-v","error","-count_frames","-select_streams","v:0",
                 "-show_entries","stream=nb_read_frames,r_frame_rate","-of","default=noprint_wrappers=1",source},log,error))return false;
        std::ifstream input(log);std::string line;
        while(std::getline(input,line)) {
            const auto equals=line.find('=');if(equals==std::string::npos)continue;
            const auto key=line.substr(0,equals), value=line.substr(equals+1);
            if(key=="nb_read_frames") {
                try {size_t used=0;auto count=std::stoull(value,&used);if(used==value.size())frames=count;}catch(const std::exception&){}
            } else if(key=="r_frame_rate") {
                const auto slash=value.find('/');
                try {if(slash!=std::string::npos){double num=std::stod(value.substr(0,slash)),den=std::stod(value.substr(slash+1));if(den>0)fps=num/den;}}catch(const std::exception&){}
            }
        }
        if(!frames||!std::isfinite(fps)||fps<=0||fps>1000){error="Could not determine the decoded video frame count or frame rate.";return false;}
        error.clear();return true;
    } catch(const std::exception& exception){error=std::string("Video inspection failed: ")+exception.what();return false;}
}

inline bool storylandExportEditedVideo(const StorylandVideoEdit& edit,const std::wstring& outputPath,
                                       std::string& error, const std::wstring& ffmpegExecutable=L"ffmpeg",
                                       bool allowSilentGameVideo=false,
                                       const std::wstring& originalAudioPath=L"",
                                       double originalAudioStartSeconds=std::numeric_limits<double>::quiet_NaN(),
                                       bool losslessAudio=false) {
    using namespace StorylandVideoExport;
    try {
        if(edit.sourcePath.empty()||outputPath.empty()||!std::isfinite(edit.fps)||edit.fps<=0||
           edit.fps>1000||edit.width==0||edit.height==0||edit.retained.empty()){
            error="Open a video and retain at least one frame before exporting.";return false;
        }
        const auto source=pathFromWide(edit.sourcePath);
        const auto ffmpeg=pathFromWide(ffmpegExecutable.empty()?L"ffmpeg":ffmpegExecutable);
        const auto ffprobe=probeExecutable(ffmpegExecutable);
        const auto destination=std::filesystem::absolute(pathFromWide(outputPath));
        auto extension=destination.extension().u8string();
        std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){return char(std::tolower(c));});
        if(extension!=".mp4"){error="Choose an MP4 output file.";return false;}
        std::error_code ec;
        if(std::filesystem::exists(destination,ec)){error="The output already exists. Choose a new file name.";return false;}
        if(ec){error="Could not inspect the output path: "+ec.message();return false;}
        if(!std::filesystem::is_regular_file(source,ec)||ec){error="The original video could not be opened.";return false;}
        std::vector<StorylandVideoRange> ranges=edit.retained;
        uint64_t last=0; bool first=true;
        for(const auto& range:ranges){
            if(range.first>=range.last||range.last>edit.frameCount||(!first&&range.first<last)){
                error="The retained video ranges are invalid or overlap.";return false;
            }
            last=range.last;first=false;
        }
        TemporaryDirectory temporary;
        auto parent=destination.parent_path();
        if(parent.empty())parent=std::filesystem::current_path();
        if(!createTemp(parent,temporary,error))return false;
        const auto probeLog=temporary.path/"probe.txt";
        if(!run({ffprobe,"-v","error","-select_streams","v:0","-show_entries",
                 "frame=best_effort_timestamp_time","-of","csv=p=0",source},probeLog,error))return false;
        std::ifstream frameInput(probeLog);
        std::string line; uint64_t decodedFrames=0; unsigned trailingUntimedFrames=0; double firstTimestamp=0.0;
        const double interval=1.0/edit.fps;
        while(std::getline(frameInput,line)) {
            if(line.empty())continue;
            const auto comma=line.find(',');if(comma!=std::string::npos)line.resize(comma);
            if(line.empty())continue;
            if(line=="N/A") {
                if(decodedFrames==0 || ++trailingUntimedFrames>2) {
                    error="The video has frame timestamps that cannot be verified.";return false;
                }
                ++decodedFrames;
                continue;
            }
            if(trailingUntimedFrames) {
                error="The video has missing timestamps before the end of the stream.";return false;
            }
            double timestamp=0;
            try {size_t consumed=0;timestamp=std::stod(line,&consumed);if(consumed!=line.size())throw std::invalid_argument("timestamp");}
            catch(const std::exception&){error="Could not verify the video's frame timestamps.";return false;}
            if(!std::isfinite(timestamp)){error="The video contains invalid frame timestamps.";return false;}
            if(decodedFrames==0)firstTimestamp=timestamp;
            const double expected=firstTimestamp+double(decodedFrames)*interval;
            const double tolerance=std::max(0.002, double(decodedFrames)*0.000001);
            if(std::abs(timestamp-expected)>tolerance){error="This video has variable frame timing. Export requires constant frame rate so video and audio cuts remain synchronized.";return false;}
            ++decodedFrames;
        }
        if(decodedFrames==0){error="The video has no decoded frames.";return false;}
        double originalAudioOffset=0.0;
        if(!originalAudioPath.empty() && edit.replacementAudioPath.empty()) {
            if(!std::isfinite(originalAudioStartSeconds)) {
                error="The original game audio start time is unavailable.";return false;
            }
            originalAudioOffset=firstTimestamp-originalAudioStartSeconds;
            if(!std::isfinite(originalAudioOffset) || std::abs(originalAudioOffset)>3600.0) {
                error="The original game audio and video timestamps are too far apart.";return false;
            }
        }
        if(last==edit.frameCount && last!=decodedFrames) {
            if(ranges.back().first>=decodedFrames) {
                error="The selected frame range extends beyond the decoded video.";return false;
            }
            ranges.back().last=decodedFrames;
        } else if(last>decodedFrames) {
            error="The selected frame range extends beyond the decoded video.";return false;
        }
        const auto probeAudio=[&](const std::filesystem::path& input,bool& result) {
            if(!run({ffprobe,"-v","error","-select_streams","a:0","-show_entries","stream=index",
                     "-of","csv=p=0",input},probeLog,error))return false;
            std::ifstream probe(probeLog);std::string stream;std::getline(probe,stream);
            result=std::any_of(stream.begin(),stream.end(),[](unsigned char c){return std::isdigit(c);});
            return true;
        };
        const auto checkAudioStart=[&](const std::filesystem::path& input) {
            double times[2]={};
            for(int index=0;index<2;++index) {
                if(!run({ffprobe,"-v","error","-select_streams",index==0?"v:0":"a:0",
                         "-show_entries","stream=start_time","-of","csv=p=0",input},probeLog,error))return false;
                std::ifstream probe(probeLog);std::string value;std::getline(probe,value);
                try {size_t consumed=0;times[index]=std::stod(value,&consumed);
                    if(consumed!=value.size()||!std::isfinite(times[index]))throw std::invalid_argument("start");
                } catch(const std::exception&) {
                    error="Cannot verify this video's audio/video start times. Select replacement audio to export safely.";return false;
                }
            }
            if(std::abs(times[0]-times[1])>0.001) {
                error="This video's audio and video start at different times. Export cannot yet preserve that offset; select replacement audio to export safely.";return false;
            }
            return true;
        };
        bool originalAudio=false;
        if(!probeAudio(source,originalAudio))return false;
        if(originalAudio && originalAudioPath.empty() && edit.replacementAudioPath.empty() && !checkAudioStart(source))return false;
        auto sourceExtension=source.extension().u8string();
        std::transform(sourceExtension.begin(),sourceExtension.end(),sourceExtension.begin(),
            [](unsigned char c){return char(std::tolower(c));});
        if(!originalAudio && originalAudioPath.empty() && edit.replacementAudioPath.empty() && !allowSilentGameVideo &&
           (sourceExtension==".pmf" || sourceExtension==".pss")) {
            error="FFmpeg found no audio stream in this game video. It may use a separate or unsupported audio format. Choose replacement audio, or explicitly enable export without audio if the source is silent.";
            return false;
        }
        std::vector<std::filesystem::path> args={ffmpeg,"-nostdin","-v","error","-y","-i",source};
        struct SegmentInput {size_t input=0;size_t audioInput=0;bool audio=false;};
        std::vector<SegmentInput> inputs(ranges.size());
        size_t nextInput=1;
        size_t originalAudioInput=0;
        if(!originalAudioPath.empty() && edit.replacementAudioPath.empty()) {
            const auto separate=pathFromWide(originalAudioPath);
            if(!std::filesystem::is_regular_file(separate,ec)||ec){error="The extracted original audio could not be opened.";return false;}
            bool available=false;
            if(!probeAudio(separate,available))return false;
            if(!available){error="The extracted original audio has no readable stream.";return false;}
            originalAudioInput=nextInput++;
            args.push_back("-i");args.push_back(separate);
            originalAudio=true;
        }
        bool anyAudio=originalAudio;
        for(size_t index=0;index<ranges.size();++index) {
            const auto& range=ranges[index];
            if(range.replacementPath.empty()){inputs[index]={0,originalAudioInput,originalAudio};continue;}
            const auto replacement=pathFromWide(range.replacementPath);
            if(!std::filesystem::is_regular_file(replacement,ec)||ec){error="A replacement video could not be opened.";return false;}
            bool audio=false;if(!probeAudio(replacement,audio))return false;
            if(audio && edit.replacementAudioPath.empty() && !checkAudioStart(replacement))return false;
            inputs[index]={nextInput,nextInput,audio};++nextInput;anyAudio=anyAudio||audio;
            args.push_back("-i");args.push_back(replacement);
        }
        size_t externalAudioInput=0;
        if(!edit.replacementAudioPath.empty()) {
            const auto replacement=pathFromWide(edit.replacementAudioPath);
            if(!std::filesystem::is_regular_file(replacement,ec)||ec){error="The replacement audio could not be opened.";return false;}
            bool audio=false;if(!probeAudio(replacement,audio))return false;
            if(!audio){error="The replacement audio file has no audio stream.";return false;}
            externalAudioInput=nextInput++;args.push_back("-i");args.push_back(replacement);
        }
        const bool segmentAudio=externalAudioInput==0&&anyAudio;
        struct Replacement {uint64_t frame; size_t input;};
        std::vector<Replacement> replacements;
        for(const auto& entry:edit.replacements){
            bool present=false;
            for(const auto& range:ranges)if(entry.first>=range.first&&entry.first<range.last){present=true;break;}
            if(!present)continue;
            if(entry.second.width!=edit.width||entry.second.height!=edit.height){error="Replacement frame dimensions do not match the video.";return false;}
            const auto path=temporary.path/("frame-"+std::to_string(replacements.size())+".bmp");
            if(!writeBmp(path,entry.second,error))return false;
            replacements.push_back({entry.first,nextInput++});args.push_back("-i");args.push_back(path);
        }
        if(replacements.size()>200){error="This export contains more than 200 replacement images; export shorter sections separately.";return false;}
        std::ostringstream filters;filters.imbue(std::locale::classic());
        double totalDuration=0.0;
        for(size_t index=0;index<ranges.size();++index){
            const auto& range=ranges[index];
            const auto& input=inputs[index];
            const uint64_t frames=range.last-range.first;
            const double duration=double(frames)/edit.fps;
            totalDuration+=duration;
            if(input.input==0) {
                filters<<"[0:v:0]trim=start_frame="<<range.first<<":end_frame="<<range.last<<",setpts=PTS-STARTPTS[v"<<index<<"_0];";
            } else {
                filters<<"["<<input.input<<":v:0]fps=fps="<<number(edit.fps)<<",scale="<<edit.width<<":"<<edit.height
                    <<":force_original_aspect_ratio=decrease,pad="<<edit.width<<":"<<edit.height<<":(ow-iw)/2:(oh-ih)/2,setsar=1,"
                    <<"tpad=stop_mode=clone:stop="<<(range.replacementStart+frames)<<",trim=start_frame="<<range.replacementStart
                    <<":end_frame="<<(range.replacementStart+frames)<<",setpts=PTS-STARTPTS[v"<<index<<"_0];";
            }
            size_t stage=0;
            for(const auto& replacement:replacements){
                if(replacement.frame<range.first||replacement.frame>=range.last)continue;
                filters<<"[v"<<index<<"_"<<stage<<"]["<<replacement.input<<":v:0]overlay=eof_action=repeat:enable='eq(n,"<<(replacement.frame-range.first)<<")'[v"<<index<<"_"<<(stage+1)<<"];";
                ++stage;
            }
            filters<<"[v"<<index<<"_"<<stage<<"]setsar=1[v"<<index<<"];";
            if(segmentAudio){
                if(input.audio){
                    const double start=input.input==0?double(range.first)/edit.fps+originalAudioOffset:double(range.replacementStart)/edit.fps;
                    const double end=start+duration;
                    if(end<=0.0) {
                        filters<<"anullsrc=r=48000:cl=stereo,atrim=duration="<<number(duration)<<",asetpts=PTS-STARTPTS[a"<<index<<"];";
                        continue;
                    }
                    filters<<"["<<input.audioInput<<":a:0]atrim=start="<<number(std::max(0.0,start))<<":end="<<number(end)
                           <<",asetpts=PTS-STARTPTS,aresample=48000,aformat=sample_rates=48000:channel_layouts=stereo";
                    if(start<0.0)filters<<",adelay="<<uint64_t(std::llround(-start*48000.0))<<"S:all=1";
                    filters<<",apad,atrim=duration="<<number(duration)<<"[a"<<index<<"];";
                } else filters<<"anullsrc=r=48000:cl=stereo,atrim=duration="<<number(duration)<<",asetpts=PTS-STARTPTS[a"<<index<<"];";
            }
        }
        for(size_t index=0;index<ranges.size();++index){filters<<"[v"<<index<<"]";if(segmentAudio)filters<<"[a"<<index<<"]";}
        filters<<"concat=n="<<ranges.size()<<":v=1:a="<<(segmentAudio?1:0)<<"[video]";
        if(segmentAudio)filters<<"[audio]";
        if(externalAudioInput)filters<<";["<<externalAudioInput<<":a:0]asetpts=PTS-STARTPTS,aresample=48000,aformat=sample_rates=48000:channel_layouts=stereo,apad,atrim=duration="<<number(totalDuration)<<"[audio]";
        const bool hasAudio=segmentAudio||externalAudioInput!=0;
        const auto script=temporary.path/"filters.txt";
        {std::ofstream out(script,std::ios::binary);out<<filters.str();if(!out){error="Could not prepare the video edit.";return false;}}
        const auto encoded=temporary.path/"output.mp4";
        args.insert(args.end(),{"-filter_complex_script",script,"-map","[video]"});
        if(hasAudio)args.insert(args.end(),{"-map","[audio]"});
        args.insert(args.end(),{"-r",number(edit.fps),"-c:v","mpeg4","-q:v","2","-pix_fmt","yuv420p"});
        if(hasAudio)args.insert(args.end(),{"-c:a",losslessAudio?"alac":"aac"});
        args.insert(args.end(),{"-movflags","+faststart","-f","mp4",encoded});
        if(!run(args,temporary.path/"export.log",error))return false;
#ifdef _WIN32
        if(!MoveFileW(encoded.c_str(),destination.c_str())){error="Could not save the exported video, or the destination already exists.";return false;}
#else
        if(link(encoded.c_str(),destination.c_str())!=0){error="Could not save the exported video, or the destination already exists.";return false;}
#endif
        error.clear();return true;
    } catch(const std::exception& exception) {error=std::string("Video export failed: ")+exception.what();return false;}
}

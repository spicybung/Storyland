#pragma once

#include <chrono>
#include <ctime>
#include <deque>
#include <iomanip>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

enum class StorylandLogLevel { Info, Warning, Error };

struct StorylandLogEntry {
    std::string time;
    StorylandLogLevel level = StorylandLogLevel::Info;
    std::string source;
    std::string message;
};

class StorylandDebugLog {
public:
    static constexpr size_t MaximumEntries = 2048;
    static constexpr size_t MaximumMessageLength = 2048;

    void add(StorylandLogLevel level,const std::string& source,const std::string& message) {
        if(message.empty())return;
        const auto now=std::chrono::system_clock::now();
        const std::time_t raw=std::chrono::system_clock::to_time_t(now);
        std::tm time{};
#ifdef _WIN32
        localtime_s(&time,&raw);
#else
        localtime_r(&raw,&time);
#endif
        std::ostringstream stamp;
        stamp<<std::put_time(&time,"%H:%M:%S");
        const auto milliseconds=std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count()%1000;
        stamp<<'.'<<std::setw(3)<<std::setfill('0')<<milliseconds;
        std::string text=message.substr(0,MaximumMessageLength);
        if(message.size()>MaximumMessageLength)text+="...";
        std::lock_guard<std::mutex> guard(mutex_);
        if(entries_.size()>=MaximumEntries)entries_.pop_front();
        entries_.push_back({stamp.str(),level,source.substr(0,128),std::move(text)});
        ++revision_;
    }

    std::vector<StorylandLogEntry> entries() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return {entries_.begin(),entries_.end()};
    }

    void clear() {
        std::lock_guard<std::mutex> guard(mutex_);
        entries_.clear();
        ++revision_;
    }

    size_t revision() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return revision_;
    }

    static const char* levelName(StorylandLogLevel level) {
        switch(level) {
        case StorylandLogLevel::Warning:return "Warning";
        case StorylandLogLevel::Error:return "Error";
        default:return "Info";
        }
    }

    static std::string format(const std::vector<StorylandLogEntry>& entries) {
        std::ostringstream output;
        for(const auto& entry:entries)
            output<<'['<<entry.time<<"] ["<<levelName(entry.level)<<"] ["<<entry.source<<"] "<<entry.message<<'\n';
        return output.str();
    }

private:
    mutable std::mutex mutex_;
    std::deque<StorylandLogEntry> entries_;
    size_t revision_=0;
};

inline StorylandDebugLog& storylandDebugLog() {
    static StorylandDebugLog log;
    return log;
}

class StorylandDebugLogObserver {
public:
    void update(bool active,bool vcs,const std::string& status,const std::string& diagnostic,
        const std::set<std::string>& scriptErrors,const std::string& audioStatus={},
        const std::string& applicationStatus={}) {
        auto& log=storylandDebugLog();
        if(active!=active_) {
            log.add(StorylandLogLevel::Info,"Session",active?(vcs?"VCS session started":"LCS session started"):
                "Session stopped");
            active_=active;
            lastStatus_.clear();lastDiagnostic_.clear();lastAudio_.clear();lastApplication_.clear();lastScriptErrors_.clear();
        }
        observe(lastStatus_,status,StorylandLogLevel::Info,"Session");
        observe(lastDiagnostic_,diagnostic,StorylandLogLevel::Error,"Script");
        observe(lastAudio_,audioStatus,StorylandLogLevel::Info,"Audio");
        observe(lastApplication_,applicationStatus,StorylandLogLevel::Info,"Application");
        for(const auto& error:scriptErrors)
            if(!lastScriptErrors_.count(error))log.add(StorylandLogLevel::Error,"Script",error);
        lastScriptErrors_=scriptErrors;
    }

private:
    static void observe(std::string& previous,const std::string& current,StorylandLogLevel level,const char* source) {
        if(current==previous)return;
        previous=current;
        if(!current.empty())storylandDebugLog().add(level,source,current);
    }
    bool active_=false;
    std::string lastStatus_,lastDiagnostic_,lastAudio_,lastApplication_;
    std::set<std::string> lastScriptErrors_;
};

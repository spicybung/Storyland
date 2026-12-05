#pragma once

#include "src/storyland/storyland_media.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <vector>

struct StorylandVideoRange {
    uint64_t first = 0;
    uint64_t last = 0;
    std::wstring replacementPath;
    uint64_t replacementStart = 0;
};

class StorylandVideoEdit {
public:
    std::wstring sourcePath;
    std::wstring replacementAudioPath;
    double fps = 0;
    uint64_t frameCount = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<StorylandVideoRange> retained;
    std::map<uint64_t, StorylandVideoFrame> replacements;

    bool reset(const std::wstring& source, double frameRate, uint64_t frames,
               uint32_t frameWidth, uint32_t frameHeight, std::string& error) {
        if (source.empty() || !std::isfinite(frameRate) || frameRate <= 0.0 ||
            frameRate > 1000.0 || frames == 0 || frameWidth == 0 || frameHeight == 0 ||
            uint64_t(frameWidth) * frameHeight > uint64_t(std::numeric_limits<size_t>::max()) / 4u) {
            error = "The video must have a source, frame rate, dimensions and a nonzero frame count.";
            return false;
        }
        sourcePath = source;
        replacementAudioPath.clear();
        fps = frameRate;
        frameCount = frames;
        width = frameWidth;
        height = frameHeight;
        retained = {{0, frames, L"", 0}};
        replacements.clear();
        error.clear();
        return true;
    }

    bool setFrameCount(uint64_t frames, std::string& error) {
        if (sourcePath.empty() || frames == 0 || hasEdits()) {
            error = "Update the frame count before making edits.";
            return false;
        }
        frameCount = frames;
        retained = {{0, frames, L"", 0}};
        error.clear();
        return true;
    }

    bool containsFrame(uint64_t frame) const {
        for (const auto& range : retained)
            if (frame >= range.first && frame < range.last) return true;
        return false;
    }

    uint64_t editedFrameCount() const {
        uint64_t count = 0;
        for (const auto& range : retained) count += range.last - range.first;
        return count;
    }

    bool hasEdits() const {
        if (sourcePath.empty()) return false;
        return !replacementAudioPath.empty() || !replacements.empty() || retained.size() != 1 ||
            retained.front().first != 0 || retained.front().last != frameCount ||
            !retained.front().replacementPath.empty();
    }

    bool replaceAudio(const std::wstring& audioPath, std::string& error) {
        if (sourcePath.empty() || audioPath.empty()) {
            error = "Open a video and select a replacement audio file.";
            return false;
        }
        replacementAudioPath = audioPath;
        error.clear();
        return true;
    }

    void restoreOriginalAudio() { replacementAudioPath.clear(); }

    bool removeRange(uint64_t first, uint64_t last, std::string& error) {
        if (first >= last || last > frameCount || retained.empty()) {
            error = "Select a nonempty frame range inside the source video.";
            return false;
        }
        std::vector<StorylandVideoRange> result;
        bool removed = false;
        for (const auto& range : retained) {
            if (last <= range.first || first >= range.last) {
                result.push_back(range);
                continue;
            }
            removed = true;
            if (first > range.first) {
                auto left = range;
                left.last = first;
                result.push_back(std::move(left));
            }
            if (last < range.last) {
                auto right = range;
                right.replacementStart += last - range.first;
                right.first = last;
                result.push_back(std::move(right));
            }
        }
        if (!removed) {
            error = "The selected frames have already been removed.";
            return false;
        }
        if (result.empty()) {
            error = "Keep at least one frame in the video.";
            return false;
        }
        retained = std::move(result);
        for (auto it = replacements.lower_bound(first); it != replacements.end() && it->first < last;)
            it = replacements.erase(it);
        error.clear();
        return true;
    }

    bool replaceRange(uint64_t first, uint64_t last, const std::wstring& replacementPath, std::string& error) {
        if (first >= last || last > frameCount || retained.empty() || replacementPath.empty()) {
            error = "Select a nonempty video range and a replacement video.";
            return false;
        }
        uint64_t covered = 0;
        for (const auto& range : retained) {
            const uint64_t start = std::max(first, range.first);
            const uint64_t end = std::min(last, range.last);
            if (start < end) covered += end - start;
        }
        if (covered != last - first) {
            error = "The selected range includes frames that were already removed.";
            return false;
        }
        std::vector<StorylandVideoRange> result;
        bool inserted = false;
        for (const auto& range : retained) {
            if (last <= range.first || first >= range.last) {
                result.push_back(range);
                continue;
            }
            if (first > range.first) {
                auto left = range;
                left.last = first;
                result.push_back(std::move(left));
            }
            if (!inserted) {
                result.push_back({first, last, replacementPath, 0});
                inserted = true;
            }
            if (last < range.last) {
                auto right = range;
                right.replacementStart += last - range.first;
                right.first = last;
                result.push_back(std::move(right));
            }
        }
        retained = std::move(result);
        for (auto it = replacements.lower_bound(first); it != replacements.end() && it->first < last;)
            it = replacements.erase(it);
        error.clear();
        return true;
    }

    bool replaceFrame(uint64_t index, const StorylandVideoFrame& replacement, std::string& error) {
        if (!containsFrame(index)) {
            error = "The selected frame is outside the video or has been removed.";
            return false;
        }
        if (replacement.width != width || replacement.height != height ||
            replacement.bgra.size() != uint64_t(width) * height * 4u) {
            error = "The replacement image must match the video dimensions.";
            return false;
        }
        replacements[index] = replacement;
        error.clear();
        return true;
    }

    bool nextRetainedFrame(uint64_t index, bool forward, uint64_t& result) const {
        if (forward) {
            for (const auto& range : retained) {
                if (index < range.first) { result = range.first; return true; }
                if (index < range.last && index != std::numeric_limits<uint64_t>::max() && index + 1 < range.last) {
                    result = index + 1;
                    return true;
                }
            }
        } else {
            for (auto it = retained.rbegin(); it != retained.rend(); ++it) {
                if (index >= it->last) { result = it->last - 1; return true; }
                if (index > it->first && index <= it->last) { result = index - 1; return true; }
            }
        }
        return false;
    }
};

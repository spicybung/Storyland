#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

struct StorylandRadioCarouselStation {
    std::string key;
    std::string label;
};

struct StorylandRadioCarouselItem {
    std::string key;
    std::string label;
    float offset = 0.0f;
    float opacity = 0.0f;
};

class StorylandRadioCarousel {
public:
    void reset() {
        stations_.clear();
        start_ = target_ = 0.0;
        elapsed_ = duration_;
        initialized_ = false;
    }

    void setStations(std::vector<StorylandRadioCarouselStation> stations) {
        const bool same = stations.size() == stations_.size() &&
            std::equal(stations.begin(), stations.end(), stations_.begin(),
                [](const auto& a, const auto& b) {
                    return a.key == b.key && a.label == b.label;
                });
        if (same) return;
        reset();
        stations_ = std::move(stations);
    }

    void switchStation(int oldIndex, int newIndex, int direction) {
        const int count = static_cast<int>(stations_.size());
        if (count == 0 || direction == 0) return;
        const int step = direction < 0 ? -1 : 1;
        newIndex = normalize(newIndex, count);
        if (oldIndex < 0 || oldIndex >= count) oldIndex = normalize(newIndex - step, count);
        if (!initialized_ || normalize(static_cast<int>(std::llround(target_)), count) != oldIndex) {
            start_ = target_ = static_cast<double>(oldIndex);
            elapsed_ = duration_;
            initialized_ = true;
        }
        const double position = currentPosition();
        double nextTarget = target_ + step;
        if (normalize(static_cast<int>(std::llround(nextTarget)), count) != newIndex) {
            nextTarget = static_cast<double>(newIndex);
            while (step > 0 && nextTarget <= target_) nextTarget += count;
            while (step < 0 && nextTarget >= target_) nextTarget -= count;
        }
        start_ = position;
        target_ = nextTarget;
        elapsed_ = 0.0f;
    }

    void advance(float seconds) {
        if (std::isfinite(seconds) && seconds > 0.0f)
            elapsed_ = std::min(duration_, elapsed_ + seconds);
        if (initialized_ && elapsed_ >= duration_ && std::fabs(target_) > 4096.0) {
            const double count = static_cast<double>(stations_.size());
            if (count > 0.0) start_ = target_ = std::fmod(target_, count);
        }
    }

    bool active() const { return initialized_ && !stations_.empty(); }

    std::vector<StorylandRadioCarouselItem> frame() const {
        std::vector<StorylandRadioCarouselItem> items;
        if (!active()) return items;
        const int count = static_cast<int>(stations_.size());
        if (count == 1) {
            items.push_back({stations_[0].key, stations_[0].label, 0.0f, 1.0f});
            return items;
        }
        const double position = currentPosition();
        const int first = static_cast<int>(std::ceil(position - 1.65));
        const int last = static_cast<int>(std::floor(position + 1.65));
        for (int item = first; item <= last; ++item) {
            const float offset = static_cast<float>(item - position);
            const float opacity = std::clamp((1.65f - std::fabs(offset)) / 0.65f, 0.0f, 1.0f);
            const auto& station = stations_[static_cast<size_t>(normalize(item, count))];
            items.push_back({station.key, station.label, offset, opacity});
        }
        return items;
    }

private:
    static int normalize(int value, int count) {
        const int index = value % count;
        return index < 0 ? index + count : index;
    }

    double currentPosition() const {
        const float t = std::clamp(elapsed_ / duration_, 0.0f, 1.0f);
        const float eased = t * t * (3.0f - 2.0f * t);
        return start_ + (target_ - start_) * eased;
    }

    std::vector<StorylandRadioCarouselStation> stations_;
    double start_ = 0.0, target_ = 0.0;
    float elapsed_ = 0.28f;
    static constexpr float duration_ = 0.28f;
    bool initialized_ = false;
};

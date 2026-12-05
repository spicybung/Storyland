#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_thread.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <limits>
#include <mutex>
#include <string>
#include <vector>

// Experimental PCM output for the PSP audio imports. It copies guest PCM into
// bounded per-channel queues and mixes it for a host output callback. Guest
// samples are copied on submission; real hardware reads directly from guest
// memory, so modifications during playback are not yet reproduced.
// A blocked guest retries when the host output frees its channel. Hardware
// playback timing and guest writes to a buffer while playing are approximate.
class StorylandPspAudio {
public:
    enum class Result { Unhandled, Completed, Failed, WouldBlock };
    static constexpr unsigned ChannelCount = 8;
    static constexpr unsigned Output2 = ChannelCount;
    static constexpr std::uint32_t SampleRate = 44100;

    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        channels_ = {};
        hostReady_ = false;
        waiters_.clear();
        nextWaitPoll_ = 0;
        lastWaitGeneration_ = 0;
        waitRetry_ = false;
        retrying_ = false;
        nextReservationIdentity_ = 1;
        generation_.store(0, std::memory_order_relaxed);
    }

    void setHostReady(bool ready) {
        std::lock_guard<std::mutex> lock(mutex_);
        hostReady_ = ready;
        generation_.fetch_add(1, std::memory_order_relaxed);
    }

    static bool needsHostOutput(const StorylandPspImport& imported) {
        if (imported.library != "sceAudio") return false;
        return imported.nid == 0x8c1009b2u || imported.nid == 0x136caf51u ||
            imported.nid == 0xe2d56b2du || imported.nid == 0x13f592bcu ||
            imported.nid == 0x2d53f36eu;
    }

    bool hasWaiters() const { return !waiters_.empty(); }
    std::uint64_t nextWaitPollCycle() const { return nextWaitPoll_; }
    bool waitCanProgressNow() const {
        return waitRetry_ || generation_.load(std::memory_order_relaxed) != lastWaitGeneration_;
    }

    bool wait(const StorylandPspImport& imported, StorylandPspCpu& cpu,
              StorylandPspExperimentalKernel& kernel, std::string& error) {
        const auto thread = kernel.currentThreadId;
        if (!thread || !kernel.interruptsEnabled ||
            std::any_of(waiters_.begin(), waiters_.end(),
                [thread](const Waiter& waiter) { return waiter.thread == thread; })) {
            error = "Cannot wait for PSP audio in the current thread context.";
            return false;
        }
        const auto channel = imported.nid == 0x2d53f36eu ? Output2 : cpu.gpr[4];
        std::uint64_t reservation = 0;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (channel >= channels_.size() || !channels_[channel].reserved) {
                error = "PSP audio channel was released before the wait.";
                return false;
            }
            reservation = channels_[channel].reservationIdentity;
        }
        waiters_.push_back({thread, channel, reservation, imported, cpu});
        waitRetry_ = true;
        const auto maximum = std::numeric_limits<std::uint64_t>::max();
        const auto deadline = kernel.virtualCycles > maximum - pollInterval ? maximum :
            kernel.virtualCycles + pollInterval;
        if (waiters_.size() == 1 || deadline < nextWaitPoll_) nextWaitPoll_ = deadline;
        if (!kernel.externalDeadlineActive || nextWaitPoll_ < kernel.externalDeadline)
            kernel.setExternalDeadline(nextWaitPoll_);
        if (!kernel.blockCurrent(cpu) || cpu.halted) {
            waiters_.pop_back();
            error = !kernel.error.empty() ? kernel.error :
                !cpu.error.empty() ? cpu.error : "Cannot block the PSP audio thread.";
            return false;
        }
        error.clear();
        return true;
    }

    bool serviceWaiters(const StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel,
                        std::string& error) {
        if (waiters_.empty()) return true;
        const auto generation = generation_.load(std::memory_order_relaxed);
        if (!waitRetry_ && generation == lastWaitGeneration_ && kernel.virtualCycles < nextWaitPoll_)
            return true;
        waitRetry_ = false;
        lastWaitGeneration_ = generation;
        for (auto waiter = waiters_.begin(); waiter != waiters_.end();) {
            if (!kernel.canWakeThread(waiter->thread)) {
                waiter = waiters_.erase(waiter);
                continue;
            }
            bool reservationMatches = false;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                reservationMatches = waiter->channel < channels_.size() &&
                    channels_[waiter->channel].reserved &&
                    channels_[waiter->channel].reservationIdentity == waiter->reservation;
            }
            if (!reservationMatches) {
                if (!kernel.wakeThread(waiter->thread, 0x80260001u)) {
                    error = "Cannot resume a PSP audio thread after channel release.";
                    return false;
                }
                waiter = waiters_.erase(waiter);
                continue;
            }
            auto pending = waiter->context;
            retrying_ = true;
            const auto result = call(waiter->imported, pending, bus, error);
            retrying_ = false;
            if (result == Result::WouldBlock) {
                ++waiter;
                continue;
            }
            if (result != Result::Completed || !kernel.wakeThread(waiter->thread, pending.gpr[2])) {
                if (error.empty()) error = "Cannot resume a waiting PSP audio thread.";
                return false;
            }
            waiter = waiters_.erase(waiter);
        }
        if (!waiters_.empty()) {
            const auto maximum = std::numeric_limits<std::uint64_t>::max();
            nextWaitPoll_ = kernel.virtualCycles > maximum - pollInterval ? maximum :
                kernel.virtualCycles + pollInterval;
        }
        error.clear();
        return true;
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                const StorylandPspBus& bus, std::string& error) {
        if (imported.library != "sceAudio") return Result::Unhandled;
        switch (imported.nid) {
        case 0x5ec81c55u: return reserve(cpu, error);
        case 0x6fc46853u: return release(cpu, error);
        case 0xcb2e439eu: return length(cpu, error);
        case 0x95fd0c2du: return format(cpu, error);
        case 0xb7e1d8e7u: return volume(cpu, error);
        case 0xb011922fu: return remaining(cpu, false, error);
        case 0xe9d97901u: return remaining(cpu, true, error);
        case 0x8c1009b2u: return output(cpu, bus, false, false, false, error);
        case 0x136caf51u: return output(cpu, bus, true, false, false, error);
        case 0xe2d56b2du: return output(cpu, bus, false, true, false, error);
        case 0x13f592bcu: return output(cpu, bus, true, true, false, error);
        case 0x01562ba3u: return reserveOutput2(cpu, error);
        case 0x43196845u: return releaseOutput2(cpu, error);
        case 0x63f2889cu: return lengthOutput2(cpu, error);
        case 0x647cef33u: return remainingOutput2(cpu, error);
        case 0x2d53f36eu: return output(cpu, bus, true, false, true, error);
        default: return Result::Unhandled;
        }
    }

    // output has interleaved stereo samples and must hold frames * 2 entries.
    void mix(std::int16_t* output, std::size_t frames) {
        if (!output) return;
        std::lock_guard<std::mutex> lock(mutex_);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            std::int32_t left = 0, right = 0;
            for (auto& channel : channels_) {
                if (channel.blocks.empty()) continue;
                auto& block = channel.blocks.front();
                const auto sampleIndex = block.position * block.channels;
                const auto leftSample = std::int32_t(block.samples[sampleIndex]);
                const auto rightSample = block.channels == 2 ?
                    std::int32_t(block.samples[sampleIndex + 1]) : leftSample;
                left += std::int32_t((std::int64_t(leftSample) * channel.left) / 32768);
                right += std::int32_t((std::int64_t(rightSample) * channel.right) / 32768);
                if (++block.position == block.frames) {
                    channel.blocks.pop_front();
                    generation_.fetch_add(1, std::memory_order_relaxed);
                }
            }
            output[frame * 2] = static_cast<std::int16_t>(std::clamp(left, -32768, 32767));
            output[frame * 2 + 1] = static_cast<std::int16_t>(std::clamp(right, -32768, 32767));
        }
    }

private:
    struct Waiter {
        std::uint32_t thread, channel;
        std::uint64_t reservation;
        StorylandPspImport imported;
        StorylandPspCpu context;
    };
    static constexpr std::uint64_t pollInterval = 222000u;
    struct Block {
        std::vector<std::int16_t> samples;
        std::uint32_t frames = 0, position = 0, channels = 0;
    };
    struct Channel {
        bool reserved = false;
        std::uint32_t frames = 0, channels = 0, left = 0x8000u, right = 0x8000u;
        std::uint32_t nullRemaining = 0;
        std::uint64_t reservationIdentity = 0;
        std::deque<Block> blocks;
    };

    static bool channelFormat(std::uint32_t format, std::uint32_t& channels) {
        if (format == 0) { channels = 2; return true; }
        if (format == 0x10u) { channels = 1; return true; }
        return false;
    }
    static bool validLength(std::uint32_t frames) {
        return frames >= 64 && frames <= 65472 && !(frames & 63u);
    }
    static bool validVolume(std::uint32_t volume) { return volume <= 0xffffu || (volume & 0x80000000u); }
    bool channelHasWaiter(std::uint32_t index) const {
        return std::any_of(waiters_.begin(), waiters_.end(),
            [index](const Waiter& waiter) { return waiter.channel == index; });
    }
    static Result failed(std::string& error, const char* message) { error = message; return Result::Failed; }
    static Result completed(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value); error.clear(); return Result::Completed;
    }
    static Result guestError(StorylandPspCpu& cpu, std::uint32_t code, std::string& error) {
        cpu.returnFromHostFunction(code); error.clear(); return Result::Completed;
    }

    Result reserve(StorylandPspCpu& cpu, std::string& error) {
        const auto requested = cpu.gpr[4], frames = cpu.gpr[5];
        std::uint32_t channels = 0;
        std::lock_guard<std::mutex> lock(mutex_);
        unsigned selected = requested;
        if (requested == 0xffffffffu) {
            selected = ChannelCount;
            while (selected > 0) {
                --selected;
                if (!channels_[selected].reserved && channels_[selected].blocks.empty()) break;
            }
        }
        if (selected >= ChannelCount || channels_[selected].reserved || !channels_[selected].blocks.empty())
            return guestError(cpu, 0x80260003u, error);
        if (!validLength(frames)) return guestError(cpu, 0x80260006u, error);
        if (!channelFormat(cpu.gpr[6], channels)) return guestError(cpu, 0x80260007u, error);
        channels_[selected] = Channel{};
        channels_[selected].reserved = true;
        channels_[selected].reservationIdentity = nextReservation();
        channels_[selected].frames = frames;
        channels_[selected].channels = channels;
        generation_.fetch_add(1, std::memory_order_relaxed);
        return completed(cpu, selected, error);
    }

    Result reserveOutput2(StorylandPspCpu& cpu, std::string& error) {
        const auto frames = cpu.gpr[4];
        if (frames < 17 || frames > 4111) return guestError(cpu, 0x80000104u, error);
        std::lock_guard<std::mutex> lock(mutex_);
        auto& channel = channels_[Output2];
        if (channel.reserved) return guestError(cpu, 0x80268002u, error);
        channel = Channel{};
        channel.reserved = true; channel.frames = frames; channel.channels = 2;
        channel.reservationIdentity = nextReservation();
        generation_.fetch_add(1, std::memory_order_relaxed);
        return completed(cpu, 0, error);
    }

    Result releaseOutput2(StorylandPspCpu& cpu, std::string& error) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto& channel = channels_[Output2];
        if (!channel.reserved) return guestError(cpu, 0x80260008u, error);
        if (!channel.blocks.empty()) return guestError(cpu, 0x80268002u, error);
        channel = Channel{};
        generation_.fetch_add(1, std::memory_order_relaxed);
        return completed(cpu, 0, error);
    }

    Result lengthOutput2(StorylandPspCpu& cpu, std::string& error) {
        const auto frames = cpu.gpr[4];
        if (frames < 17 || frames > 4111) return guestError(cpu, 0x80260006u, error);
        std::lock_guard<std::mutex> lock(mutex_);
        auto& channel = channels_[Output2];
        if (!channel.reserved) return guestError(cpu, 0x80260008u, error);
        channel.frames = frames;
        return completed(cpu, 0, error);
    }

    Result remainingOutput2(StorylandPspCpu& cpu, std::string& error) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto& channel = channels_[Output2];
        if (!channel.reserved) return guestError(cpu, 0x80260008u, error);
        return completed(cpu, static_cast<std::uint32_t>(channel.blocks.size()) * channel.frames, error);
    }

    Result release(StorylandPspCpu& cpu, std::string& error) {
        const auto index = cpu.gpr[4];
        std::lock_guard<std::mutex> lock(mutex_);
        if (index >= ChannelCount) return guestError(cpu, 0x80260003u, error);
        if (!channels_[index].reserved) return guestError(cpu, 0x80260008u, error);
        if (channelHasWaiter(index)) return guestError(cpu, 0x80260002u, error);
        channels_[index].reserved = false;
        generation_.fetch_add(1, std::memory_order_relaxed);
        return completed(cpu, 0, error);
    }

    Result length(StorylandPspCpu& cpu, std::string& error) {
        const auto index = cpu.gpr[4], frames = cpu.gpr[5];
        std::lock_guard<std::mutex> lock(mutex_);
        if (index >= ChannelCount) return guestError(cpu, 0x80260003u, error);
        if (!validLength(frames)) return guestError(cpu, 0x80260006u, error);
        if (channelHasWaiter(index)) return guestError(cpu, 0x80260002u, error);
        if (!channels_[index].reserved) return guestError(cpu, 0x80260001u, error);
        channels_[index].frames = frames;
        return completed(cpu, 0, error);
    }

    Result format(StorylandPspCpu& cpu, std::string& error) {
        const auto index = cpu.gpr[4];
        std::uint32_t channels = 0;
        std::lock_guard<std::mutex> lock(mutex_);
        if (index >= ChannelCount) return guestError(cpu, 0x80260003u, error);
        if (channelHasWaiter(index) || !channels_[index].blocks.empty()) return guestError(cpu, 0x80260002u, error);
        if (!channels_[index].reserved) return guestError(cpu, 0x80260008u, error);
        if (!channelFormat(cpu.gpr[5], channels)) return guestError(cpu, 0x80260007u, error);
        channels_[index].channels = channels;
        return completed(cpu, 0, error);
    }

    Result volume(StorylandPspCpu& cpu, std::string& error) {
        const auto index = cpu.gpr[4], left = cpu.gpr[5], right = cpu.gpr[6];
        if (!validVolume(left) || !validVolume(right)) return guestError(cpu, 0x8026000bu, error);
        std::lock_guard<std::mutex> lock(mutex_);
        if (index >= ChannelCount) return guestError(cpu, 0x80260003u, error);
        if (!(left & 0x80000000u)) channels_[index].left = left;
        if (!(right & 0x80000000u)) channels_[index].right = right;
        return completed(cpu, 0, error);
    }

    Result remaining(StorylandPspCpu& cpu, bool includeNull, std::string& error) {
        const auto index = cpu.gpr[4];
        std::lock_guard<std::mutex> lock(mutex_);
        if (index >= ChannelCount || !channels_[index].reserved)
            return failed(error, "Invalid PSP audio channel.");
        std::uint32_t total = includeNull ? channels_[index].nullRemaining : 0;
        for (const auto& block : channels_[index].blocks) total += block.frames - block.position;
        if (channelHasWaiter(index)) total += channels_[index].frames;
        return completed(cpu, total, error);
    }

    Result output(StorylandPspCpu& cpu, const StorylandPspBus& bus, bool blocking,
                  bool panned, bool output2, std::string& error) {
        const auto index = output2 ? Output2 : cpu.gpr[4];
        const auto left = output2 ? cpu.gpr[4] : cpu.gpr[5];
        const auto right = panned ? cpu.gpr[6] : left;
        const auto address = output2 ? cpu.gpr[5] : (panned ? cpu.gpr[7] : cpu.gpr[6]);
        if (!validVolume(left) || !validVolume(right) || (blocking && panned && ((left | right) & 0x80000000u)))
            return guestError(cpu, 0x8026000bu, error);
        std::lock_guard<std::mutex> lock(mutex_);
        if ((!output2 && index >= ChannelCount) || index >= channels_.size())
            return guestError(cpu, 0x80260003u, error);
        if (!channels_[index].reserved) return guestError(cpu, 0x80260001u, error);
        if (!hostReady_) return failed(error, "PSP audio output is unavailable.");
        auto& channel = channels_[index];
        const auto count = std::size_t(channel.frames) * channel.channels;
        if ((address || output2) && ((address & 1u) || !bus.canAccessRamRange(address, count * 2u)))
            return failed(error, "PSP audio buffer is outside aligned guest RAM.");
        if ((!output2 && !channel.blocks.empty()) || (output2 && channel.blocks.size() >= 2)) {
            error = blocking ? "PSP audio output needs a guest-thread wait." : "PSP audio channel is busy.";
            if (!blocking) return guestError(cpu, 0x80260002u, error);
            if (!output2 && !retrying_ && channelHasWaiter(index))
                return guestError(cpu, 0x80260002u, error);
            return Result::WouldBlock;
        }
        if (output2 && !channel.blocks.empty()) {
            error = "PSP output 2 needs a guest-thread wait."; return Result::WouldBlock;
        }
        if (!output2 && !address) {
            if (!(left & 0x80000000u)) channel.left = left;
            if (!(right & 0x80000000u)) channel.right = right;
            channel.nullRemaining = channel.frames;
            return completed(cpu, channel.frames, error);
        }
        Block block;
        block.frames = channel.frames; block.channels = channel.channels;
        block.samples.resize(count);
        for (std::size_t i = 0; i < count; ++i) {
            std::uint16_t raw = 0;
            if (!bus.read16(address + static_cast<std::uint32_t>(i * 2u), raw))
                return failed(error, "Unable to read PSP audio samples.");
            const int signedValue = raw < 0x8000u ? int(raw) : int(raw) - 65536;
            block.samples[i] = static_cast<std::int16_t>(signedValue);
        }
        if (!(left & 0x80000000u)) channel.left = left;
        if (!(right & 0x80000000u)) channel.right = right;
        channel.nullRemaining = 0;
        channel.blocks.push_back(std::move(block));
        return completed(cpu, channel.frames, error);
    }

    std::mutex mutex_;
    std::array<Channel, ChannelCount + 1> channels_{};
    bool hostReady_ = false;
    std::uint64_t nextReservationIdentity_ = 1;
    std::uint64_t nextReservation() {
        const auto value = nextReservationIdentity_++;
        if (nextReservationIdentity_ == 0) ++nextReservationIdentity_;
        return value;
    }
    std::deque<Waiter> waiters_;
    std::atomic<std::uint64_t> generation_{0};
    std::uint64_t nextWaitPoll_ = 0, lastWaitGeneration_ = 0;
    bool waitRetry_ = false;
    bool retrying_ = false;
};

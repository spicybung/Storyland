#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

// EE on-chip serial port subset. The runtime may advance an approximate
// fixed-rate TX clock; received bits and serial interrupts are not emulated.
// Register locations follow ps2sdk's
// ee/kernel/include/sio.h; FIFO occupancy is described in Wisi's SIO notes.
class StorylandPs2Sio {
public:
    static constexpr std::uint32_t LineControl = 0x1000f100u;
    static constexpr std::uint32_t InterruptEnable = 0x1000f120u;
    static constexpr std::uint32_t InterruptStatus = 0x1000f130u;
    static constexpr std::uint32_t FifoControl = 0x1000f140u;
    static constexpr std::uint32_t BaudControl = 0x1000f150u;
    static constexpr std::uint32_t TransmitFifo = 0x1000f180u;
    static constexpr std::size_t FifoCapacity = 8;
    static constexpr std::size_t OutputCapacity = 1024 * 1024;
    // Used when the selected clock or baud divisor cannot yet be decoded.
    // Ten bits at 115200 baud on a 294.912 MHz EE clock.
    static constexpr std::uint32_t EstimatedEeCyclesPerByte = 25600;

    std::uint32_t transmitCyclesPerByte() const {
        // PS2SDK's sio_init derives the divider from CPUCLK / (baud * 256)
        // and multiplies its clock scale by four for each selector step.
        // The non-CPU clock and a zero divisor need separate hardware data.
        const auto divisor = baudControl_ & 0xffu;
        if (!(lineControl_ & 0x20u) || !divisor) return EstimatedEeCyclesPerByte;
        const unsigned shift = ((baudControl_ >> 8u) & 3u) * 2u;
        const unsigned dataBits = (lineControl_ & 1u) ? 7u : 8u;
        const unsigned stopBits = (lineControl_ & 4u) ? 2u : 1u;
        const unsigned parityBits = (lineControl_ & 8u) ? 1u : 0u;
        const unsigned bitsPerFrame = 1u + dataBits + stopBits + parityBits;
        return divisor * 256u * (1u << shift) * bitsPerFrame;
    }

    void reset() {
        lineControl_ = interruptEnable_ = fifoControl_ = baudControl_ = 0;
        transmit_.clear(); output_.clear(); droppedOutputBytes_ = 0;
        transmitCyclesRemaining_ = EstimatedEeCyclesPerByte;
    }

    bool read32(std::uint32_t address, std::uint32_t& value) const {
        switch (address) {
        case LineControl: value = lineControl_; return true;
        case InterruptEnable: value = interruptEnable_; return true;
        case FifoControl: value = fifoControl_; return true;
        case BaudControl: value = baudControl_; return true;
        case InterruptStatus:
            // No RX or serial interrupts are emulated.
            // Refuse to claim status unless those features are disabled.
            if (interruptEnable_) return false;
            value = std::uint32_t(transmit_.size()) << 12;
            if (transmit_.empty()) value |= 2u;
            return true;
        default: return false;
        }
    }

    bool write32(std::uint32_t address, std::uint32_t value) {
        switch (address) {
        case LineControl:
            // Hardware flow control cannot be modeled without a CTS input.
            if (value & 0x100u) return false;
            lineControl_ = value & 0xffffu;
            return true;
        case InterruptEnable:
            if (value & 0x0fu) return false;
            interruptEnable_ = 0;
            return true;
        case FifoControl:
            fifoControl_ = value & 7u;
            if ((fifoControl_ & 5u) == 5u) {
                transmit_.clear();
                transmitCyclesRemaining_ = EstimatedEeCyclesPerByte;
            }
            return true;
        case BaudControl: baudControl_ = value & 0x3ffu; return true;
        case TransmitFifo:
            if ((fifoControl_ & 5u) == 5u || transmit_.size() == FifoCapacity) return false;
            if (transmit_.empty()) transmitCyclesRemaining_ = transmitCyclesPerByte();
            transmit_.push_back(std::uint8_t(value));
            return true;
        default: return false;
        }
    }

    // Data already delivered to the host log survives a guest FIFO reset.
    // A full host log must not block the emulated transmitter.
    std::size_t drainTransmit(std::size_t maximum) {
        std::size_t count = 0;
        while (count < maximum && !transmit_.empty()) {
            if (output_.size() < OutputCapacity) output_.push_back(transmit_.front());
            else ++droppedOutputBytes_;
            transmit_.pop_front();
            ++count;
        }
        if (count) transmitCyclesRemaining_ = transmitCyclesPerByte();
        return count;
    }
    void advanceTransmit(std::uint64_t eeCycles) {
        while (!transmit_.empty() && eeCycles >= transmitCyclesRemaining_) {
            eeCycles -= transmitCyclesRemaining_;
            drainTransmit(1);
            transmitCyclesRemaining_ = transmitCyclesPerByte();
        }
        if (!transmit_.empty()) transmitCyclesRemaining_ -= std::uint32_t(eeCycles);
    }
    const std::vector<std::uint8_t>& output() const { return output_; }
    std::uint64_t droppedOutputBytes() const { return droppedOutputBytes_; }
    void clearOutput() { output_.clear(); droppedOutputBytes_ = 0; }

private:
    std::uint32_t lineControl_ = 0, interruptEnable_ = 0, fifoControl_ = 0, baudControl_ = 0;
    std::deque<std::uint8_t> transmit_;
    std::vector<std::uint8_t> output_;
    std::uint64_t droppedOutputBytes_ = 0;
    std::uint32_t transmitCyclesRemaining_ = EstimatedEeCyclesPerByte;
};

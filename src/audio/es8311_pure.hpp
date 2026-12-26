#pragma once

#include <cstdint>

inline auto dacVolumeRegister(uint8_t volume) -> uint8_t {
    return volume == 0U ? 0U : static_cast<uint8_t>((static_cast<uint16_t>(volume) * 256U) / 100U - 1U);
}

// Waveshare 07_Audio_out: 24 kHz, MCLK = 256 × fs. Never unmute a partially configured DAC.
template <typename Write, typename Wait> auto es8311PreparePlayback(uint8_t volume, Write writeReg, Wait waitMs) -> bool {
    if (!writeReg(0x00, 0x1F)) {
        return false;
    }
    waitMs(20);
    struct Register {
        uint8_t address;
        uint8_t value;
    };
    static constexpr Register setup[] = {
        {0x00, 0x00}, {0x00, 0x80}, // CSM before clock and format
        {0x01, 0x3F}, {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10},
        {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xFF}, // BCLK and LRCK dividers
        {0x09, 0x0C}, {0x0A, 0x0C},                             // 16-bit I2S slave
        {0x0D, 0x01}, {0x0E, 0x02},                             // analog path required for DAC
        {0x14, 0x00}, {0x16, 0x00}, {0x17, 0x00},               // mute mic without powering down DAC path
        {0x12, 0x00}, {0x13, 0x10}, {0x1C, 0x6A}, {0x37, 0x08},
    };
    for (const auto &reg : setup) {
        if (!writeReg(reg.address, reg.value)) {
            return false;
        }
    }
    return writeReg(0x32, dacVolumeRegister(volume)) && writeReg(0x31, 0x00);
}

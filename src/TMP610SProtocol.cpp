#include "TMP610SProtocol.h"

#include <cmath>
#include <cstring>

namespace tmp610s {
uint16_t read16(const uint8_t* bytes) {
    return static_cast<uint16_t>((uint16_t(bytes[0]) << 8) | bytes[1]);
}

void write16(uint8_t* bytes, uint16_t number) {
    bytes[0] = number >> 8;
    bytes[1] = number & 0xFF;
}

uint16_t crc16(const uint8_t* bytes, size_t length) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < length; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
        }
    }
    return crc;
}

size_t encode(uint8_t* frame, uint8_t flags, uint8_t command, uint16_t sequence,
              const uint8_t* payload, size_t length) {
    frame[0] = 0xAA;
    frame[1] = 0x55;
    frame[2] = 0x10;
    frame[3] = flags;
    frame[4] = command;
    write16(frame + 5, sequence);
    write16(frame + 7, length);
    std::memcpy(frame + HeaderSize, payload, length);
    write16(frame + HeaderSize + length, crc16(frame + 2, HeaderSize - 2 + length));
    return FrameOverhead + length;
}

bool validFrame(const uint8_t* frame, size_t length) {
    if (length < FrameOverhead || frame[2] != 0x10) return false;
    const auto stored = read16(frame + length - 2);
    if (crc16(frame + 2, length - 4) == stored) return true;
    return length >= 14 && frame[3] == 0x80 && frame[4] == 0x01
        && crc16(frame + 2, 10) == stored;
}

Reading decodeReading(const uint8_t* bytes) {
    static_assert(sizeof(float) == 4, "Requires a 32-bit float");
    uint32_t bits = (uint32_t(bytes[4]) << 24) | (uint32_t(bytes[5]) << 16)
                  | (uint32_t(bytes[6]) << 8) | bytes[7];
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    const bool overload = bits == 0x7F7FFFFF;
    return {static_cast<Function>(bytes[1]), bytes[2], bytes[3],
            overload ? NAN : value, bytes[8], bytes[9], overload};
}

const char* Reading::unit() const {
    static const char* units[] = {"?", "mV", "V", "uA", "mA", "A", "ohm",
                                  "kohm", "Mohm", "nF", "uF", "mF"};
    return unitCode < sizeof(units) / sizeof(units[0]) ? units[unitCode] : "?";
}
}

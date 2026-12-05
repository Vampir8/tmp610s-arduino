#pragma once

#include <cstddef>
#include <cstdint>

namespace tmp610s {
constexpr size_t MaxPayload = 256;
constexpr size_t HeaderSize = 9;
constexpr size_t FrameOverhead = 11;

enum class Function : uint8_t {
    DcVoltage = 0x01, AcVoltage = 0x02, Resistance = 0x03, Capacitance = 0x04,
    DcCurrent = 0x05, AcCurrent = 0x06, InCircuitResistance = 0x21, Diode = 0x22,
    Continuity = 0x23, Frequency = 0x24, Temperature = 0x25,
    AcDcVoltage = 0x26, AcDcCurrent = 0x27,
};

constexpr uint8_t Auto = 0x07;
constexpr uint8_t AutoPlus = 0x08;

struct Reading {
    Function function;
    uint8_t range;
    uint8_t activeRange;
    float value;
    uint8_t decimals;
    uint8_t unitCode;
    bool overload;
    const char* unit() const;
};

uint16_t read16(const uint8_t* bytes);
void write16(uint8_t* bytes, uint16_t number);
uint16_t crc16(const uint8_t* bytes, size_t length);
size_t encode(uint8_t* frame, uint8_t flags, uint8_t command, uint16_t sequence,
              const uint8_t* payload, size_t length);
bool validFrame(const uint8_t* frame, size_t length);
Reading decodeReading(const uint8_t* value);
}

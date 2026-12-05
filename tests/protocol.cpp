#include "TMP610SProtocol.h"

#include <cassert>
#include <cmath>
#include <cstring>

int main() {
    const uint8_t expected[] = {
        0xAA, 0x55, 0x10, 0x20, 0x02, 0, 1, 0, 10, 0, 0x11, 0, 6,
        'F', 'N', 'I', 'R', 'S', 'I', 0x46, 0x4F
    };
    uint8_t frame[sizeof(expected)] = {};
    assert(tmp610s::encode(frame, 0x20, 2, 1, expected + 9, 10) == sizeof(expected));
    assert(std::memcmp(frame, expected, sizeof(frame)) == 0);
    assert(tmp610s::validFrame(frame, sizeof(frame)));
    frame[9] ^= 1;
    assert(!tmp610s::validFrame(frame, sizeof(frame)));

    const uint8_t meterAck[] = {
        0xAA, 0x55, 0x10, 0x80, 1, 0, 1, 0, 5, 0, 0, 0, 1, 1, 0x85, 0xD0
    };
    assert(tmp610s::validFrame(meterAck, sizeof(meterAck)));

    uint8_t readingBytes[] = {1, 1, 7, 0, 0x3D, 0xBE, 0xF1, 0x61, 2, 1};
    const auto reading = tmp610s::decodeReading(readingBytes);
    assert(reading.function == tmp610s::Function::DcVoltage);
    assert(reading.range == tmp610s::Auto && reading.activeRange == 0);
    assert(reading.decimals == 2 && std::strcmp(reading.unit(), "mV") == 0);
    assert(std::abs(reading.value - 0.0932338f) < 0.00001f);
    readingBytes[4] = 0x7F;
    readingBytes[5] = 0x7F;
    readingBytes[6] = 0xFF;
    readingBytes[7] = 0xFF;
    const auto overload = tmp610s::decodeReading(readingBytes);
    assert(overload.overload && std::isnan(overload.value));
}

#pragma once

#include <NimBLEDevice.h>
#include <mutex>
#include <vector>

#include "TMP610SProtocol.h"

class TMP610S {
public:
    TMP610S() = default;
    ~TMP610S();
    TMP610S(const TMP610S&) = delete;
    TMP610S& operator=(const TMP610S&) = delete;

    bool connect(uint32_t scanMs = 5000, const char* name = "TMP-610S");
    void disconnect();
    bool connected() const;

    // Call these from the Arduino loop or a single owning task.
    void poll();
    bool read(tmp610s::Reading& reading);
    bool setMode(tmp610s::Function function, uint8_t range = tmp610s::Auto);
    bool setHold(bool enabled);
    bool setRelative(bool enabled);

private:
    bool request(const uint8_t* payload, size_t length);
    bool writeRegister(uint16_t reg, const uint8_t* value, size_t length);
    void handleFrame(const uint8_t* frame, size_t payloadLength);

    NimBLEClient* client_ = nullptr;
    NimBLERemoteCharacteristic* writer_ = nullptr;
    std::mutex inboxMutex_;
    std::vector<uint8_t> inbox_;
    std::vector<uint8_t> stream_;
    bool dropped_ = false;
    uint16_t sequence_ = 0;
    uint16_t awaited_ = 0;
    bool acknowledged_ = false;
    tmp610s::Reading latest_{};
    bool available_ = false;
};

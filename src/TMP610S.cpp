#include "TMP610S.h"

#include <Arduino.h>
#include <cstring>

namespace {
constexpr char NotifyService[] = "ffcc";
constexpr char NotifyCharacteristic[] = "ffe4";
constexpr char WriteService[] = "ffe5";
constexpr char WriteCharacteristic[] = "ffe9";
constexpr uint8_t AckPayload[] = {0, 0, 0, 1, 1};
constexpr size_t InboxLimit = 2048;
}

TMP610S::~TMP610S() {
    disconnect();
}

bool TMP610S::connect(uint32_t scanMs, const char* name) {
    disconnect();
    if (scanMs == 0 || !name) return false;
    if (!NimBLEDevice::isInitialized()) NimBLEDevice::init("");
    auto* scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    const auto results = scan->getResults(scanMs);
    for (int i = 0; i < results.getCount(); ++i) {
        const auto* device = results.getDevice(i);
        if (device->getName() != name) continue;
        client_ = NimBLEDevice::createClient();
        if (client_) {
            client_->setConnectTimeout(8 * 1000);
            if (!client_->connect(device)) disconnect();
        }
        break;
    }
    scan->clearResults();
    if (!connected()) return false;

    auto* tx = client_->getService(WriteService);
    auto* rx = client_->getService(NotifyService);
    writer_ = tx ? tx->getCharacteristic(WriteCharacteristic) : nullptr;
    auto* notifier = rx ? rx->getCharacteristic(NotifyCharacteristic) : nullptr;
    if (!writer_ || !notifier || !notifier->subscribe(true,
        [this](NimBLERemoteCharacteristic*, uint8_t* data, size_t size, bool) {
            std::lock_guard<std::mutex> guard(inboxMutex_);
            if (size > InboxLimit - inbox_.size()) {
                inbox_.clear();
                dropped_ = true;
            }
            if (size <= InboxLimit) inbox_.insert(inbox_.end(), data, data + size);
        })) {
        disconnect();
        return false;
    }

    const uint8_t greeting[] = {'F', 'N', 'I', 'R', 'S', 'I'};
    const uint8_t readFirst[] = {0, 0x15, 0, 0, 0, 0x16, 0, 0, 0x10, 0x06, 0, 0};
    const uint8_t readSecond[] = {0x10, 1, 0, 0, 0x10, 2, 0, 0, 0x10, 8, 0, 0, 0x10, 3, 0, 0};
    if (writeRegister(0x0011, greeting, sizeof(greeting)) &&
        request(readFirst, sizeof(readFirst)) && request(readSecond, sizeof(readSecond))) return true;
    disconnect();
    return false;
}

void TMP610S::disconnect() {
    if (client_) NimBLEDevice::deleteClient(client_);
    client_ = nullptr;
    writer_ = nullptr;
    available_ = false;
    sequence_ = 0;
    stream_.clear();
    std::lock_guard<std::mutex> guard(inboxMutex_);
    inbox_.clear();
    dropped_ = false;
}

bool TMP610S::connected() const {
    return client_ && client_->isConnected();
}

void TMP610S::poll() {
    std::vector<uint8_t> incoming;
    {
        std::lock_guard<std::mutex> guard(inboxMutex_);
        if (dropped_) stream_.clear();
        dropped_ = false;
        incoming.swap(inbox_);
    }
    stream_.insert(stream_.end(), incoming.begin(), incoming.end());
    size_t cursor = 0;
    while (stream_.size() - cursor >= 2) {
        const uint8_t* frame = stream_.data() + cursor;
        if (frame[0] != 0xAA || frame[1] != 0x55) {
            ++cursor;
            continue;
        }
        if (stream_.size() - cursor < tmp610s::HeaderSize) break;
        const size_t payloadLength = tmp610s::read16(frame + 7);
        if (payloadLength > tmp610s::MaxPayload) {
            cursor += 2;
            continue;
        }
        const size_t frameLength = payloadLength + tmp610s::FrameOverhead;
        if (stream_.size() - cursor < frameLength) break;
        if (!tmp610s::validFrame(frame, frameLength)) {
            cursor += 2;
            continue;
        }
        handleFrame(frame, payloadLength);
        cursor += frameLength;
    }
    stream_.erase(stream_.begin(), stream_.begin() + cursor);
}

void TMP610S::handleFrame(const uint8_t* frame, size_t payloadLength) {
    const uint8_t flags = frame[3];
    const uint16_t sequence = tmp610s::read16(frame + 5);
    if (frame[4] == 0x01) {
        if (flags == 0x80 && sequence == awaited_) acknowledged_ = true;
        return;
    }
    if (flags == 0xA0 && writer_ && connected()) {
        uint8_t ack[tmp610s::FrameOverhead + sizeof(AckPayload)];
        size_t count = tmp610s::encode(ack, 0, 1, sequence, AckPayload, sizeof(AckPayload));
        writer_->writeValue(ack, count, true);
    }
    if (frame[4] != 0x03 || (flags != 0x80 && flags != 0xA0)) return;
    const uint8_t* payload = frame + tmp610s::HeaderSize;
    for (size_t offset = 0; offset + 4 <= payloadLength;) {
        const uint16_t reg = tmp610s::read16(payload + offset);
        const uint16_t length = tmp610s::read16(payload + offset + 2);
        offset += 4;
        if (length > payloadLength - offset) break;
        if (reg == 0x1002 && length == 10 && payload[offset + 1] != 0) {
            latest_ = tmp610s::decodeReading(payload + offset);
            available_ = true;
        }
        offset += length;
    }
}

bool TMP610S::read(tmp610s::Reading& reading) {
    poll();
    if (!available_) return false;
    reading = latest_;
    available_ = false;
    return true;
}

bool TMP610S::request(const uint8_t* payload, size_t length) {
    if (!writer_ || !connected() || length > tmp610s::MaxPayload) return false;
    uint8_t frame[tmp610s::FrameOverhead + tmp610s::MaxPayload];
    awaited_ = ++sequence_;
    acknowledged_ = false;
    const size_t count = tmp610s::encode(frame, 0x20, 2, awaited_, payload, length);
    for (int attempt = 0; attempt < 2 && connected(); ++attempt) {
        if (!writer_->writeValue(frame, count, true)) continue;
        const uint32_t started = millis();
        do {
            poll();
            if (acknowledged_) return true;
            delay(2);
        } while (connected() && millis() - started < 1000);
    }
    return false;
}

bool TMP610S::writeRegister(uint16_t reg, const uint8_t* value, size_t length) {
    uint8_t payload[10];
    if (length > sizeof(payload) - 4) return false;
    tmp610s::write16(payload, reg);
    tmp610s::write16(payload + 2, length);
    std::memcpy(payload + 4, value, length);
    return request(payload, length + 4);
}

bool TMP610S::setMode(tmp610s::Function function, uint8_t range) {
    if (range > tmp610s::AutoPlus) return false;
    const uint8_t value[] = {static_cast<uint8_t>(function), range};
    return writeRegister(0x1004, value, sizeof(value));
}

bool TMP610S::setHold(bool enabled) {
    const uint8_t value = enabled;
    return writeRegister(0x1005, &value, 1);
}

bool TMP610S::setRelative(bool enabled) {
    const uint8_t value = enabled;
    return writeRegister(0x1007, &value, 1);
}

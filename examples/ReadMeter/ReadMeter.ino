#include <TMP610S.h>

TMP610S meter;

void setup() {
    Serial.begin(115200);
}

void loop() {
    if (!meter.connected()) {
        Serial.println("Looking for TMP-610S...");
        if (!meter.connect()) {
            delay(2000);
            return;
        }
        Serial.println("Connected");
    }

    tmp610s::Reading reading;
    if (meter.read(reading)) {
        if (reading.overload) {
            Serial.println("OL");
        } else {
            Serial.print(reading.value, min(reading.decimals, uint8_t(9)));
            Serial.print(' ');
            Serial.println(reading.unit());
        }
    }
    delay(10);
}

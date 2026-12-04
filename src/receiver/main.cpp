// Tally receiver firmware (Seeed XIAO ESP32-S3).
//
// Skeleton for section 1: proves the shared core builds for the target. The
// ESP-NOW receiver, LEDs, display, button and battery measurement follow in
// section 3.
#include <Arduino.h>

#include <tally_core.h>

namespace {

tally::LinkMonitor radioLink;

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.printf("tally receiver %u.%u\n", tally::kFirmwareMajor, tally::kFirmwareMinor);
}

void loop() {
  tally::IndicatorInput in;
  in.nowMs = millis();
  in.linkAlive = radioLink.linkAlive(in.nowMs);
  const tally::IndicatorOutput out = tally::indicatorFor(in);
  (void)out;
  delay(10);
}

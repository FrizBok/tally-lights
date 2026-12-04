// Tally bridge firmware (Olimex ESP32-POE-ISO-EA).
//
// Skeleton for section 1: proves the shared core builds for the target and
// exercises the transmit scheduler. Source adapters (ATEM, OBS, vMix), the
// ESP-NOW transmitter and the web UI follow in the next sections.
#include <Arduino.h>

#include <tally_core.h>

namespace {

tally::TxScheduler scheduler;
tally::TallyFrame frame;
std::uint32_t framesBuilt = 0;
std::uint32_t lastReportMs = 0;

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.printf("tally bridge %u.%u\n", tally::kFirmwareMajor, tally::kFirmwareMinor);
  frame.header.networkId = 1;
}

void loop() {
  const std::uint32_t now = millis();
  if (scheduler.poll(now)) {
    std::uint8_t buf[tally::kMaxFrameSize];
    ++frame.header.sequence;
    if (tally::encode(frame, buf, sizeof buf) > 0) ++framesBuilt;
  }
  if (now - lastReportMs >= 5000) {
    lastReportMs = now;
    Serial.printf("frames built: %lu\n", static_cast<unsigned long>(framesBuilt));
  }
  delay(1);
}

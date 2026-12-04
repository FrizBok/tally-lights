// Runs the connection to the configured video source (ATEM, vMix or OBS) in
// its own FreeRTOS task, so blocking network calls never delay the radio.
// The main loop reads a copy of the latest snapshot.
#pragma once

#include <Arduino.h>

#include <tally_core.h>

#include <memory>
#include <string>

class SourceRunner {
 public:
  void begin();

  // Replaces the source settings; the task reconnects with the new ones.
  void configure(const tally::SourceConfig& config);

  // Copies the snapshot if it changed since `version`. Returns true and
  // updates `version` when a copy was made.
  bool fetch(std::uint32_t& version, tally::SourceSnapshot& out);

  // One line for the console and later the web interface.
  std::string statusLine();

 private:
  static void taskEntry(void* self);
  void run();
  void runAtem(const tally::SourceConfig& cfg);
  void runTcp(const tally::SourceConfig& cfg);
  bool configChanged();
  void publish(const tally::SourceSession& session);
  void publish(const tally::SourceSnapshot& snapshot);
  void setStatus(const std::string& s);

  SemaphoreHandle_t mutex_ = nullptr;
  tally::SourceConfig config_;
  std::uint32_t configVersion_ = 0;
  std::uint32_t runningConfigVersion_ = 0;
  tally::SourceSnapshot snapshot_;
  std::uint32_t snapshotVersion_ = 0;
  std::string status_ = "idle";
};

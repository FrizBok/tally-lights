// Mixer connection of the PC hub in its own thread: ATEM over UDP, vMix
// and OBS over TCP, with the protocol sessions from tally_core. The main
// loop configures it and fetches the latest snapshot (as on the station).
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

#include <tally_core.h>

class SourceThread {
 public:
  ~SourceThread() { stop(); }
  void start();
  void stop();
  void configure(const tally::SourceConfig& config);
  // True (and fills `out`) if the snapshot changed since `version`.
  bool fetch(std::uint32_t& version, tally::SourceSnapshot& out);
  std::string statusLine();

 private:
  void run();
  void runAtem(const tally::SourceConfig& cfg);
  void runTcp(const tally::SourceConfig& cfg);
  bool configChanged();
  void setStatus(const std::string& s);
  void publish(const tally::SourceSnapshot& s);

  std::mutex mutex_;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  tally::SourceConfig config_;
  std::uint32_t configVersion_ = 0;
  std::uint32_t runningVersion_ = 0;
  tally::SourceSnapshot snapshot_;
  std::uint32_t snapshotVersion_ = 0;
  std::string status_ = "starting";
};

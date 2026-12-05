#include "hub_core.h"

#include <algorithm>

namespace tally {

HubCore::HubCore(const BridgeConfig& config) { setConfig(config); }

void HubCore::setConfig(const BridgeConfig& config) {
  config_ = config;
  frame_.header.networkId = config_.networkId;
  // A hub has no neighbours to share banks with: auto means bank 1.
  frame_.bank = config_.bank != 0 ? config_.bank : 1;
  recompute();
  scheduler_.notifyChanged();
}

void HubCore::setSnapshot(const SourceSnapshot& snapshot) {
  snapshot_ = snapshot;
  recompute();
}

void HubCore::recompute() {
  TallyFrame next = frame_;
  computeTally(config_.assignments, snapshot_, next);
  if (!frameValid_ || next.states != frame_.states || next.flags != frame_.flags) {
    frame_ = next;
    frameValid_ = true;
    scheduler_.notifyChanged();
  }
}

OutDatagram HubCore::datagram(const std::uint8_t* data, std::size_t len, const Endpoint* to) {
  OutDatagram d;
  d.broadcast = to == nullptr;
  if (to != nullptr) d.to = *to;
  d.data.assign(data, data + len);
  return d;
}

void HubCore::onDatagram(const Endpoint& from, const std::uint8_t* data, std::size_t len,
                         std::uint32_t nowMs, std::vector<OutDatagram>& out) {
  FrameHeader header;
  if (peekHeader(data, len, header) != DecodeResult::Ok) return;
  if (header.networkId == kPairingNetwork) {
    if (header.type != FrameType::PairRequest) return;
    PairRequestFrame request;
    if (decode(data, len, request) != DecodeResult::Ok) return;
    PairAcceptFrame accept;
    if (!pairing_.onRequest(request, config_.networkId, nowMs, accept)) return;
    std::uint8_t buf[kMaxFrameSize];
    const std::size_t n = encode(accept, buf, sizeof buf);
    out.push_back(datagram(buf, n, &from));
    return;
  }
  if (header.type != FrameType::Status) return;
  StatusFrame status;
  if (decode(data, len, config_.networkId, status, config_.key) != DecodeResult::Ok) return;
  // Over UDP only the frame says who sent it.
  if (!status.hasExtension) return;
  receivers_.onStatus(status.mac, status, 0, nowMs);
  auto it = std::find_if(known_.begin(), known_.end(),
                         [&](const Known& k) { return k.mac == status.mac; });
  if (it == known_.end()) {
    known_.push_back(Known{});
    it = known_.end() - 1;
    it->mac = status.mac;
    // A new receiver gets the current state right away.
    scheduler_.notifyChanged();
  }
  it->endpoint = from;
  it->lastMs = nowMs;
}

bool HubCore::endpointOf(const MacAddress& mac, std::uint32_t nowMs, Endpoint& out) const {
  for (const Known& k : known_) {
    if (k.mac == mac && nowMs - k.lastMs < kEndpointTimeoutMs) {
      out = k.endpoint;
      return true;
    }
  }
  return false;
}

void HubCore::poll(std::uint32_t nowMs, std::vector<OutDatagram>& out) {
  if (standby_ && pairing_.isOpen(nowMs)) pairing_.close();
  if (scheduler_.poll(nowMs) && !standby_) {
    ++frame_.header.sequence;
    frame_.hasStamp = true;
    frame_.stamp = static_cast<std::uint16_t>(nowMs);
    std::uint8_t buf[kMaxFrameSize];
    const std::size_t n = encode(frame_, buf, sizeof buf, config_.key);
    for (const Known& k : known_) {
      if (nowMs - k.lastMs < kEndpointTimeoutMs) out.push_back(datagram(buf, n, &k.endpoint));
    }
  }
  if (pairing_.offerDue(nowMs)) {
    const PairOfferFrame offer =
        pairing_.offer(config_.networkId, config_.channel, config_.key, config_.name);
    std::uint8_t buf[kMaxFrameSize];
    const std::size_t n = encode(offer, buf, sizeof buf);
    out.push_back(datagram(buf, n, nullptr));
  }
  // Forget addresses nobody uses any more (the registry keeps the device).
  known_.erase(std::remove_if(known_.begin(), known_.end(),
                              [&](const Known& k) { return nowMs - k.lastMs > 10 * 60 * 1000u; }),
               known_.end());
}

void HubCore::sendCommand(const PlannedCommand& c, std::uint32_t nowMs,
                          std::vector<OutDatagram>& out) {
  CommandFrame cmd;
  cmd.header.networkId = config_.networkId;
  cmd.header.sequence = ++commandSequence_;
  cmd.targetMac = c.mac;
  cmd.command = c.type;
  cmd.argument = c.argument;
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(cmd, buf, sizeof buf, config_.key);
  Endpoint to;
  const bool known = endpointOf(c.mac, nowMs, to);
  // Unicast is acknowledged by the access point; twice is plenty.
  for (int i = 0; i < 2; ++i) out.push_back(datagram(buf, n, known ? &to : nullptr));
  if (c.type == CommandType::Unpair) {
    receivers_.remove(c.mac);
    known_.erase(std::remove_if(known_.begin(), known_.end(),
                                [&](const Known& k) { return k.mac == c.mac; }),
                 known_.end());
  }
}

std::string HubCore::command(const std::string& line, std::uint32_t nowMs,
                             std::vector<OutDatagram>& out, bool& recognized) {
  recognized = true;
  if (line == "pair") {
    standby_ = false;
    pairing_.open(nowMs);
    return std::string();
  }
  if (line == "pair stop") {
    pairing_.close();
    return std::string();
  }
  const CommandPlan plan = planReceiverCommand(line, receivers_, nowMs);
  recognized = plan.recognized;
  if (!plan.recognized) return "unknown command";
  if (!plan.error.empty()) return plan.error;
  for (const auto& c : plan.commands) sendCommand(c, nowMs, out);
  return std::string();
}

}  // namespace tally

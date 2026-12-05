#include "pairing.h"

#include "version.h"

namespace tally {

namespace {
bool before(std::uint32_t a, std::uint32_t b) { return static_cast<std::int32_t>(a - b) < 0; }
}  // namespace

constexpr std::uint32_t PairingClient::kSweepMs;

// --- PairingWindow ---------------------------------------------------------

void PairingWindow::open(std::uint32_t nowMs) {
  if (!isOpen(nowMs)) events_.clear();
  open_ = true;
  openedMs_ = nowMs;
  nextOfferMs_ = nowMs;
}

bool PairingWindow::isOpen(std::uint32_t nowMs) const {
  return open_ && nowMs - openedMs_ < kOpenMs;
}

std::uint32_t PairingWindow::remainingMs(std::uint32_t nowMs) const {
  return isOpen(nowMs) ? kOpenMs - (nowMs - openedMs_) : 0;
}

bool PairingWindow::offerDue(std::uint32_t nowMs) {
  if (!isOpen(nowMs)) {
    open_ = false;
    return false;
  }
  if (before(nowMs, nextOfferMs_)) return false;
  nextOfferMs_ = nowMs + kOfferIntervalMs;
  return true;
}

PairOfferFrame PairingWindow::offer(std::uint16_t networkId, std::uint8_t channel,
                                    const NetworkKey& key, const std::string& name) {
  PairOfferFrame f;
  f.header.sequence = ++sequence_;
  f.networkId = networkId;
  f.channel = channel;
  f.key = key;
  for (std::size_t i = 0; i < kStationNameMax && i < name.size(); ++i) f.name[i] = name[i];
  return f;
}

bool PairingWindow::onRequest(const PairRequestFrame& request, std::uint16_t networkId,
                              std::uint32_t nowMs, PairAcceptFrame& accept) {
  if (!isOpen(nowMs) || request.networkId != networkId) return false;
  accept = PairAcceptFrame{};
  accept.header.sequence = ++sequence_;
  accept.targetMac = request.mac;
  accept.networkId = networkId;
  // A receiver repeats its request until it hears the accept; list it once.
  for (auto& e : events_) {
    if (e.mac == request.mac) {
      e.receiverId = request.receiverId;
      return true;
    }
  }
  if (events_.size() >= kMaxEvents) events_.erase(events_.begin());
  events_.push_back({request.mac, request.receiverId, nowMs});
  return true;
}

// --- PairingClient ---------------------------------------------------------

void PairingClient::start(std::uint32_t nowMs) {
  state_ = State::Searching;
  startMs_ = nowMs;
  sweepStartMs_ = nowMs;
  haveBest_ = false;
  bestRssi_ = -128;
}

std::uint8_t PairingClient::channel(std::uint32_t nowMs) const {
  if (state_ == State::Joining) return chosen_.channel;
  if (state_ != State::Searching) return 0;
  const std::uint32_t step = ((nowMs - sweepStartMs_) / kDwellMs) % (kLastChannel - kFirstChannel + 1);
  return static_cast<std::uint8_t>(kFirstChannel + step);
}

void PairingClient::poll(std::uint32_t nowMs) {
  switch (state_) {
    case State::Idle:
      return;
    case State::Paired:
    case State::Failed:
      if (nowMs - resultMs_ >= kResultShownMs) state_ = State::Idle;
      return;
    case State::Searching:
    case State::Joining:
      break;
  }
  if (nowMs - startMs_ >= kTimeoutMs) {
    state_ = State::Failed;
    resultMs_ = nowMs;
    return;
  }
  if (state_ == State::Searching && nowMs - sweepStartMs_ >= kSweepMs) {
    if (haveBest_) {
      chosen_ = best_;
      state_ = State::Joining;
      joinStartMs_ = nowMs;
      nextRequestMs_ = nowMs;
    } else {
      sweepStartMs_ = nowMs;  // nothing heard, sweep again
    }
  } else if (state_ == State::Joining && nowMs - joinStartMs_ >= kJoinTimeoutMs) {
    // No answer: the window may have closed. Search again from scratch.
    state_ = State::Searching;
    sweepStartMs_ = nowMs;
    haveBest_ = false;
    bestRssi_ = -128;
  }
}

void PairingClient::onOffer(const PairOfferFrame& offer, std::int8_t rssi, std::uint32_t nowMs) {
  (void)nowMs;
  if (state_ != State::Searching) return;
  if (offer.networkId == kPairingNetwork || offer.channel < kFirstChannel ||
      offer.channel > kLastChannel || isZeroKey(offer.key)) {
    return;
  }
  if (!haveBest_ || rssi > bestRssi_) {
    best_ = offer;
    bestRssi_ = rssi;
    haveBest_ = true;
  }
}

bool PairingClient::onAccept(const PairAcceptFrame& accept, const MacAddress& ownMac,
                             std::uint32_t nowMs) {
  if (state_ != State::Joining || accept.targetMac != ownMac ||
      accept.networkId != chosen_.networkId) {
    return false;
  }
  state_ = State::Paired;
  resultMs_ = nowMs;
  return true;
}

std::size_t PairingClient::pollRequest(std::uint32_t nowMs, const MacAddress& ownMac,
                                       ReceiverId id, std::uint8_t* out, std::size_t capacity) {
  if (state_ != State::Joining || before(nowMs, nextRequestMs_)) return 0;
  nextRequestMs_ = nowMs + kRequestIntervalMs;
  PairRequestFrame r;
  r.header.sequence = ++sequence_;
  r.mac = ownMac;
  r.networkId = chosen_.networkId;
  r.receiverId = id;
  r.firmwareVersion = kFirmwareVersion;
  return encode(r, out, capacity);
}

std::uint32_t PairingClient::secondsLeft(std::uint32_t nowMs) const {
  if (!active()) return 0;
  const std::uint32_t used = nowMs - startMs_;
  return used >= kTimeoutMs ? 0 : (kTimeoutMs - used + 999) / 1000;
}

}  // namespace tally

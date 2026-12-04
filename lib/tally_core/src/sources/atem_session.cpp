#include "atem_session.h"

#include <cstring>

namespace tally {
namespace {

std::uint16_t be16(const std::uint8_t* p) { return static_cast<std::uint16_t>((p[0] << 8) | p[1]); }

void putBe16(std::uint8_t* p, std::uint16_t v) {
  p[0] = static_cast<std::uint8_t>(v >> 8);
  p[1] = static_cast<std::uint8_t>(v & 0xFF);
}

bool elapsed(std::uint32_t now, std::uint32_t since, std::uint32_t ms) {
  return static_cast<std::uint32_t>(now - since) >= ms;
}

// The same hello every ATEM client sends: flags NewSessionId, length 20,
// session 0x53AB, and a fixed 8 byte payload.
const std::uint8_t kHello[20] = {0x10, 0x14, 0x53, 0xAB, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3A,
                                 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

void setTally(std::vector<TallyState>& table, std::uint16_t id, std::uint8_t flags) {
  if (id == 0 || id > AtemSession::kMaxInputId) return;
  if (table.size() <= id) table.resize(id + 1, TallyState::Off);
  table[id] = (flags & 0x01) ? TallyState::Program
              : (flags & 0x02) ? TallyState::Preview
                               : TallyState::Off;
}

}  // namespace

Datagram AtemSession::start(std::uint32_t nowMs) {
  state_ = State::SynSent;
  sessionId_ = 0;
  lastReceivedId_ = 0;
  startedMs_ = nowMs;
  lastRxMs_ = nowMs;
  haveTallyBySource_ = false;
  initComplete_ = false;
  commandCount_ = 0;
  setConnected(false);
  return Datagram(kHello, kHello + sizeof kHello);
}

bool AtemSession::needsRestart(std::uint32_t nowMs) const {
  switch (state_) {
    case State::Closed: return true;
    case State::SynSent: return elapsed(nowMs, startedMs_, kHandshakeTimeoutMs);
    case State::Established: return elapsed(nowMs, lastRxMs_, kConnectionTimeoutMs);
  }
  return true;
}

Datagram AtemSession::ack(std::uint16_t packetId) const {
  Datagram d(atem::kHeaderSize, 0);
  putBe16(d.data(), static_cast<std::uint16_t>((atem::kAckReply << 11) | atem::kHeaderSize));
  putBe16(d.data() + 2, sessionId_);
  putBe16(d.data() + 4, packetId);
  return d;
}

void AtemSession::onDatagram(const std::uint8_t* data, std::size_t len, std::uint32_t nowMs,
                             std::vector<Datagram>& replies) {
  if (state_ == State::Closed || len < atem::kHeaderSize) return;
  const std::size_t length = be16(data) & 0x07FF;
  if (length != len) return;
  lastRxMs_ = nowMs;

  const std::uint8_t flags = data[0] >> 3;
  sessionId_ = be16(data + 2);
  const std::uint16_t remoteId = be16(data + 10);

  if (flags & atem::kNewSessionId) {
    state_ = State::Established;
    lastReceivedId_ = remoteId;
    replies.push_back(ack(remoteId));
    return;
  }
  if (state_ != State::Established) return;

  if ((flags & atem::kAckRequest) && remoteId < atem::kMaxPacketId) {
    const std::uint16_t distance =
        static_cast<std::uint16_t>((remoteId - lastReceivedId_ + atem::kMaxPacketId) %
                                   atem::kMaxPacketId);
    if (distance == 1) {
      lastReceivedId_ = remoteId;
      if (len > atem::kHeaderSize) handleCommands(data + atem::kHeaderSize, len - atem::kHeaderSize);
      replies.push_back(ack(remoteId));
    } else if (distance == 0 || distance > atem::kMaxPacketId / 2) {
      // Retransmit of something we already have: ack again so it stops.
      replies.push_back(ack(lastReceivedId_));
    }
    // Packets from the future are dropped; the ATEM resends them in order
    // because we have not acknowledged them.
  }
}

void AtemSession::handleCommands(const std::uint8_t* p, std::size_t len) {
  while (len >= 8) {
    const std::size_t cmdLen = be16(p);
    if (cmdLen < 8 || cmdLen > len) {
      fail("malformed ATEM command");
      return;
    }
    char name[5] = {0};
    std::memcpy(name, p + 4, 4);
    handleCommand(name, p + 8, cmdLen - 8);
    ++commandCount_;
    p += cmdLen;
    len -= cmdLen;
  }
}

void AtemSession::handleCommand(const char* name, const std::uint8_t* d, std::size_t len) {
  if (std::strcmp(name, "PrgI") == 0 || std::strcmp(name, "PrvI") == 0) {
    if (len < 4) return;
    const std::uint8_t me = d[0];
    const std::uint16_t source = be16(d + 2);
    if (snapshot_.mixEffects.size() <= me) snapshot_.mixEffects.resize(me + 1);
    std::uint16_t& slot =
        name[1] == 'r' && name[2] == 'g' ? snapshot_.mixEffects[me].program
                                         : snapshot_.mixEffects[me].preview;
    if (slot != source) {
      slot = source;
      markChanged();
    }
  } else if (std::strcmp(name, "AuxS") == 0) {
    if (len < 4) return;
    const std::uint8_t aux = d[0];
    const std::uint16_t source = be16(d + 2);
    if (snapshot_.auxSources.size() <= aux) snapshot_.auxSources.resize(aux + 1, 0);
    if (snapshot_.auxSources[aux] != source) {
      snapshot_.auxSources[aux] = source;
      markChanged();
    }
  } else if (std::strcmp(name, "TlSr") == 0) {
    if (len < 2) return;
    const std::size_t count = be16(d);
    if (len < 2 + count * 3) return;
    std::vector<TallyState> table;
    for (std::size_t i = 0; i < count; ++i) {
      setTally(table, be16(d + 2 + i * 3), d[4 + i * 3]);
    }
    haveTallyBySource_ = true;
    if (table != snapshot_.inputTally) {
      snapshot_.inputTally = std::move(table);
      markChanged();
    }
  } else if (std::strcmp(name, "TlIn") == 0) {
    // Tally by index; only used by old firmware that does not send TlSr.
    if (haveTallyBySource_ || len < 2) return;
    const std::size_t count = be16(d);
    if (len < 2 + count) return;
    std::vector<TallyState> table;
    for (std::size_t i = 0; i < count; ++i) {
      setTally(table, static_cast<std::uint16_t>(i + 1), d[2 + i]);
    }
    if (table != snapshot_.inputTally) {
      snapshot_.inputTally = std::move(table);
      markChanged();
    }
  } else if (std::strcmp(name, "_pin") == 0) {
    // Product name, zero terminated, 44 bytes.
    productName_.assign(reinterpret_cast<const char*>(d), strnlen(reinterpret_cast<const char*>(d), len));
  } else if (std::strcmp(name, "InPr") == 0) {
    // Input properties: u16 id, 20 char long name, ...
    if (len < 22) return;
    const std::uint16_t id = be16(d);
    std::string n(reinterpret_cast<const char*>(d + 2), strnlen(reinterpret_cast<const char*>(d + 2), 20));
    for (auto& entry : inputNames_) {
      if (entry.first == id) {
        entry.second = n;
        return;
      }
    }
    if (id <= kMaxInputId) inputNames_.emplace_back(id, n);
  } else if (std::strcmp(name, "InCm") == 0) {
    initComplete_ = true;
    setConnected(true);
  }
}

std::string AtemSession::inputName(std::uint16_t id) const {
  for (const auto& entry : inputNames_) {
    if (entry.first == id) return entry.second;
  }
  return std::string();
}

}  // namespace tally

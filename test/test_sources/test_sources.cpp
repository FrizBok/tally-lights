// Protocol tests for the source sessions. ATEM command bytes marked
// "libatem" are taken from the test data of sofie-atem-connection (MIT),
// which was captured from Blackmagic's own SDK.
#include <unity.h>

#include <cstring>
#include <string>
#include <vector>

#include "sources/atem_session.h"
#include "sources/obs_session.h"
#include "sources/vmix_session.h"
#include "sources/websocket_client.h"
#include "util/base64.h"
#include "util/sha256.h"

using namespace tally;

void setUp() {}
void tearDown() {}

#define ASSERT_STATE(expected, actual) \
  TEST_ASSERT_EQUAL_STRING(toString(expected), toString(actual))

// ---------------------------------------------------------------- util ----

static void test_sha256_vectors() {
  TEST_ASSERT_EQUAL_STRING("47DEQpj8HBSa+/TImW+5JCeuQeRkm5NMpJWZG3hSuFU=",
                           base64Encode(Sha256::hash("")).c_str());
  TEST_ASSERT_EQUAL_STRING("ungWv48Bz+pBQUDeXa4iI7ADYaOWF3qctBD/YfIAFa0=",
                           base64Encode(Sha256::hash("abc")).c_str());
  // Two blocks.
  TEST_ASSERT_EQUAL_STRING(
      "JI1qYdIGOLjlwCaTDD5gOaM85Flk/yFn9uzt1BnbBsE=",
      base64Encode(Sha256::hash("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")).c_str());
}

static void test_base64_padding() {
  const std::uint8_t d[] = {'f', 'o', 'o', 'b', 'a', 'r'};
  TEST_ASSERT_EQUAL_STRING("Zg==", base64Encode(d, 1).c_str());
  TEST_ASSERT_EQUAL_STRING("Zm8=", base64Encode(d, 2).c_str());
  TEST_ASSERT_EQUAL_STRING("Zm9vYmFy", base64Encode(d, 6).c_str());
}

// ---------------------------------------------------------------- vMix ----

static void test_vmix_subscribes_and_parses_tally() {
  VmixSession s;
  TEST_ASSERT_EQUAL_STRING("SUBSCRIBE TALLY\r\nTALLY\r\n", s.onConnected().c_str());
  TEST_ASSERT_FALSE(s.snapshot().connected);
  s.onData("VERSION OK 27.0.0.49\r\nSUBSCRIBE OK TALLY\r\n");
  TEST_ASSERT_FALSE(s.snapshot().connected);
  TEST_ASSERT_EQUAL_STRING("27.0.0.49", s.version().c_str());

  s.onData("TALLY OK 0120\r\n");
  TEST_ASSERT_TRUE(s.snapshot().connected);
  TEST_ASSERT_TRUE(s.takeChanged());
  ASSERT_STATE(TallyState::Off, s.snapshot().builtInTally(1));
  ASSERT_STATE(TallyState::Program, s.snapshot().builtInTally(2));
  ASSERT_STATE(TallyState::Preview, s.snapshot().builtInTally(3));
  ASSERT_STATE(TallyState::Off, s.snapshot().builtInTally(4));
  ASSERT_STATE(TallyState::Off, s.snapshot().builtInTally(50));
}

static void test_vmix_handles_split_lines_and_no_change() {
  VmixSession s;
  s.onConnected();
  s.onData("TAL");
  TEST_ASSERT_FALSE(s.takeChanged());
  s.onData("LY OK 1\r");
  TEST_ASSERT_FALSE(s.takeChanged());
  s.onData("\n");
  TEST_ASSERT_TRUE(s.takeChanged());
  s.onData("TALLY OK 1\r\n");
  TEST_ASSERT_FALSE(s.takeChanged());  // same state again
  s.onDisconnected();
  TEST_ASSERT_FALSE(s.snapshot().connected);
  TEST_ASSERT_TRUE(s.takeChanged());
}

// ---------------------------------------------------------------- ATEM ----

static std::vector<std::uint8_t> hex(const char* s) {
  std::vector<std::uint8_t> out;
  while (*s) {
    while (*s == ' ' || *s == '-') ++s;
    if (!*s) break;
    out.push_back(static_cast<std::uint8_t>(std::strtoul(std::string(s, 2).c_str(), nullptr, 16)));
    s += 2;
  }
  return out;
}

static Datagram atemPacket(std::uint8_t flags, std::uint16_t session, std::uint16_t packetId,
                           const std::vector<std::uint8_t>& payload = {}) {
  Datagram d(12, 0);
  const std::size_t len = 12 + payload.size();
  d[0] = static_cast<std::uint8_t>((flags << 3) | ((len >> 8) & 0x07));
  d[1] = static_cast<std::uint8_t>(len & 0xFF);
  d[2] = static_cast<std::uint8_t>(session >> 8);
  d[3] = static_cast<std::uint8_t>(session & 0xFF);
  d[10] = static_cast<std::uint8_t>(packetId >> 8);
  d[11] = static_cast<std::uint8_t>(packetId & 0xFF);
  d.insert(d.end(), payload.begin(), payload.end());
  return d;
}

static std::vector<std::uint8_t> cmd(const char* name, const std::vector<std::uint8_t>& data) {
  const std::size_t len = 8 + data.size();
  std::vector<std::uint8_t> c = {static_cast<std::uint8_t>(len >> 8),
                                 static_cast<std::uint8_t>(len & 0xFF), 0, 0};
  c.insert(c.end(), name, name + 4);
  c.insert(c.end(), data.begin(), data.end());
  return c;
}

static std::vector<std::uint8_t> concat(std::initializer_list<std::vector<std::uint8_t>> parts) {
  std::vector<std::uint8_t> out;
  for (const auto& p : parts) out.insert(out.end(), p.begin(), p.end());
  return out;
}

// Connects a session: hello, server SYN-ACK, returns replies.
static void atemConnect(AtemSession& s) {
  const Datagram hello = s.start(0);
  TEST_ASSERT_EQUAL(20, hello.size());
  TEST_ASSERT_EQUAL_HEX8(0x10, hello[0]);
  std::vector<Datagram> replies;
  const Datagram synAck = atemPacket(atem::kNewSessionId, 0x53AB, 0, {0x02, 0, 0, 0, 0, 0, 0, 0});
  s.onDatagram(synAck.data(), synAck.size(), 10, replies);
  TEST_ASSERT_TRUE(s.established());
  TEST_ASSERT_EQUAL(1, replies.size());
  // Ack reply: flags 0x10 -> byte 0x80, length 12, session echoed, ack id 0.
  const Datagram expected = hex("80 0C 53 AB 00 00 00 00 00 00 00 00");
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected.data(), replies[0].data(), 12);
}

static void test_atem_handshake_and_ack() { AtemSession s; atemConnect(s); }

static void test_atem_parses_libatem_commands() {
  AtemSession s;
  atemConnect(s);
  std::vector<Datagram> replies;
  // libatem: PrgI M/E 1 source 3? (constructed), PrvI M/E 2 source 3, AuxS 50 -> 6
  const auto prgI = cmd("PrgI", {0x00, 0x00, 0x00, 0x01});
  const auto prvI = hex("00-10-00-00-50-72-76-49-01-00-00-03-00-0A-13-01");  // libatem
  const auto auxS = hex("00-0C-00-00-41-75-78-53-32-00-00-06");              // libatem
  const auto tlSr = cmd("TlSr", {0x00, 0x03, 0x00, 0x01, 0x01, 0x00, 0x02, 0x02, 0x0B, 0xBA, 0x01});
  const auto inCm = cmd("InCm", {0x01, 0x00, 0x00, 0x00});
  const Datagram p = atemPacket(atem::kAckRequest, 0x8001, 1, concat({prgI, prvI, auxS, tlSr, inCm}));
  s.onDatagram(p.data(), p.size(), 20, replies);

  TEST_ASSERT_EQUAL(5, s.commandCount());
  const SourceSnapshot& snap = s.snapshot();
  TEST_ASSERT_TRUE(snap.connected);
  TEST_ASSERT_EQUAL(2, snap.mixEffects.size());
  TEST_ASSERT_EQUAL(1, snap.mixEffects[0].program);
  TEST_ASSERT_EQUAL(3, snap.mixEffects[1].preview);
  TEST_ASSERT_EQUAL(51, snap.auxSources.size());
  TEST_ASSERT_EQUAL(6, snap.auxSources[50]);
  ASSERT_STATE(TallyState::Program, snap.builtInTally(1));
  ASSERT_STATE(TallyState::Preview, snap.builtInTally(2));
  ASSERT_STATE(TallyState::Off, snap.builtInTally(3));
  ASSERT_STATE(TallyState::Off, snap.builtInTally(3002));  // ignored: > kMaxInputId

  TEST_ASSERT_EQUAL(1, replies.size());
  TEST_ASSERT_EQUAL_HEX8(0x80, replies[0][0]);
  TEST_ASSERT_EQUAL_HEX8(0x80, replies[0][2]);  // session id from the packet
  TEST_ASSERT_EQUAL_HEX8(0x01, replies[0][3]);
  TEST_ASSERT_EQUAL_HEX8(0x01, replies[0][5]);  // acked packet id 1
}

static void test_atem_libatem_prvi_large_source() {
  AtemSession s;
  atemConnect(s);
  std::vector<Datagram> replies;
  const Datagram p = atemPacket(atem::kAckRequest, 0x8001, 1,
                                hex("00-10-00-00-50-72-76-49-00-00-1F-49-00-0A-13-01"));
  s.onDatagram(p.data(), p.size(), 20, replies);
  TEST_ASSERT_EQUAL(8009, s.snapshot().mixEffects[0].preview);
}

static void test_atem_tally_by_index_until_by_source_seen() {
  AtemSession s;
  atemConnect(s);
  std::vector<Datagram> replies;
  Datagram p = atemPacket(atem::kAckRequest, 0x8001, 1, cmd("TlIn", {0x00, 0x03, 0x02, 0x00, 0x01}));
  s.onDatagram(p.data(), p.size(), 20, replies);
  ASSERT_STATE(TallyState::Preview, s.snapshot().builtInTally(1));
  ASSERT_STATE(TallyState::Program, s.snapshot().builtInTally(3));

  p = atemPacket(atem::kAckRequest, 0x8001, 2, cmd("TlSr", {0x00, 0x01, 0x00, 0x02, 0x01}));
  s.onDatagram(p.data(), p.size(), 21, replies);
  ASSERT_STATE(TallyState::Program, s.snapshot().builtInTally(2));
  ASSERT_STATE(TallyState::Off, s.snapshot().builtInTally(3));

  // TlIn is ignored once TlSr has been seen.
  p = atemPacket(atem::kAckRequest, 0x8001, 3, cmd("TlIn", {0x00, 0x01, 0x01}));
  s.onDatagram(p.data(), p.size(), 22, replies);
  ASSERT_STATE(TallyState::Off, s.snapshot().builtInTally(1));
}

static void test_atem_out_of_order_and_retransmit() {
  AtemSession s;
  atemConnect(s);
  std::vector<Datagram> replies;
  // Packet 2 arrives before 1: dropped, not acked.
  Datagram p2 = atemPacket(atem::kAckRequest, 0x8001, 2, cmd("PrgI", {0x00, 0x00, 0x00, 0x05}));
  s.onDatagram(p2.data(), p2.size(), 20, replies);
  TEST_ASSERT_EQUAL(0, replies.size());
  TEST_ASSERT_EQUAL(0, s.snapshot().mixEffects.size());

  Datagram p1 = atemPacket(atem::kAckRequest, 0x8001, 1, cmd("PrgI", {0x00, 0x00, 0x00, 0x04}));
  s.onDatagram(p1.data(), p1.size(), 21, replies);
  s.onDatagram(p2.data(), p2.size(), 22, replies);  // resent by the ATEM
  TEST_ASSERT_EQUAL(5, s.snapshot().mixEffects[0].program);
  TEST_ASSERT_EQUAL(2, replies.size());

  // A retransmit of packet 1 is acked again but not applied.
  s.onDatagram(p1.data(), p1.size(), 23, replies);
  TEST_ASSERT_EQUAL(3, replies.size());
  TEST_ASSERT_EQUAL_HEX8(0x02, replies[2][5]);  // acks the newest id we have
  TEST_ASSERT_EQUAL(5, s.snapshot().mixEffects[0].program);
}

static void test_atem_rejects_bad_length_and_malformed_command() {
  AtemSession s;
  atemConnect(s);
  std::vector<Datagram> replies;
  Datagram p = atemPacket(atem::kAckRequest, 0x8001, 1, cmd("PrgI", {0x00, 0x00, 0x00, 0x05}));
  s.onDatagram(p.data(), p.size() - 1, 20, replies);  // header length mismatch
  TEST_ASSERT_EQUAL(0, replies.size());
  // Command claims 64 bytes but only 12 follow.
  Datagram bad = atemPacket(atem::kAckRequest, 0x8001, 1,
                            {0x00, 0x40, 0x00, 0x00, 'P', 'r', 'g', 'I', 0, 0, 0, 1});
  s.onDatagram(bad.data(), bad.size(), 21, replies);
  TEST_ASSERT_EQUAL(0, s.snapshot().mixEffects.size());
  TEST_ASSERT_FALSE(s.lastError().empty());
}

static void test_atem_timeouts() {
  AtemSession s;
  TEST_ASSERT_TRUE(s.needsRestart(0));
  s.start(1000);
  TEST_ASSERT_FALSE(s.needsRestart(1999));
  TEST_ASSERT_TRUE(s.needsRestart(2000));  // no answer to hello

  atemConnect(s);  // established at t=10
  TEST_ASSERT_FALSE(s.needsRestart(5009));
  TEST_ASSERT_TRUE(s.needsRestart(5010));
}

static void test_atem_input_names_and_product() {
  AtemSession s;
  atemConnect(s);
  std::vector<Datagram> replies;
  std::vector<std::uint8_t> inPr = {0x00, 0x01};
  const char name[20] = "Camera 1";
  inPr.insert(inPr.end(), name, name + 20);
  inPr.insert(inPr.end(), {'C', 'A', 'M', '1', 0, 0, 0, 0});
  std::vector<std::uint8_t> pin(44, 0);
  std::memcpy(pin.data(), "ATEM Mini Pro", 13);
  Datagram p = atemPacket(atem::kAckRequest, 0x8001, 1, concat({cmd("InPr", inPr), cmd("_pin", pin)}));
  s.onDatagram(p.data(), p.size(), 20, replies);
  TEST_ASSERT_EQUAL_STRING("Camera 1", s.inputName(1).c_str());
  TEST_ASSERT_EQUAL_STRING("", s.inputName(2).c_str());
  TEST_ASSERT_EQUAL_STRING("ATEM Mini Pro", s.productName().c_str());
}

// ----------------------------------------------------------- WebSocket ----

static std::uint32_t fixedRandom() { return 0x11223344; }

static std::string serverFrame(std::uint8_t opcode, const std::string& payload, bool fin = true) {
  std::string f;
  f += static_cast<char>((fin ? 0x80 : 0x00) | opcode);
  if (payload.size() < 126) {
    f += static_cast<char>(payload.size());
  } else {
    f += static_cast<char>(126);
    f += static_cast<char>(payload.size() >> 8);
    f += static_cast<char>(payload.size() & 0xFF);
  }
  return f + payload;
}

static std::string unmask(const std::string& frame) {
  // Client frames: 2 byte header (short payloads) + 4 byte mask.
  const std::size_t len = static_cast<std::uint8_t>(frame[1]) & 0x7F;
  TEST_ASSERT_TRUE(len < 126);
  TEST_ASSERT_TRUE(static_cast<std::uint8_t>(frame[1]) & 0x80);
  std::string out;
  for (std::size_t i = 0; i < len; ++i) out += static_cast<char>(frame[6 + i] ^ frame[2 + i % 4]);
  return out;
}

static const char* kHandshakeOk =
    "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
    "Sec-WebSocket-Accept: x\r\n\r\n";

static void test_websocket_handshake_and_messages() {
  WebSocketClient ws(fixedRandom);
  const std::string req = ws.handshakeRequest("10.0.0.5", 4455);
  TEST_ASSERT_TRUE(req.find("GET / HTTP/1.1\r\n") == 0);
  TEST_ASSERT_TRUE(req.find("Host: 10.0.0.5:4455\r\n") != std::string::npos);
  TEST_ASSERT_TRUE(req.find("Sec-WebSocket-Key: RDMiEUQzIhFEMyIRRDMiEQ==\r\n") != std::string::npos);

  std::vector<std::string> got;
  std::string out;
  auto onMsg = [&](const std::string& m) { got.push_back(m); };
  // Handshake and a fragmented message plus a ping in one read.
  const std::string data = std::string(kHandshakeOk) + serverFrame(0x1, "hel", false) +
                           serverFrame(0x9, "p") + serverFrame(0x0, "lo");
  ws.onData(reinterpret_cast<const std::uint8_t*>(data.data()), data.size(), onMsg, out);
  TEST_ASSERT_TRUE(ws.open());
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_EQUAL_STRING("hello", got[0].c_str());
  TEST_ASSERT_EQUAL_HEX8(0x8A, static_cast<std::uint8_t>(out[0]));  // pong
  TEST_ASSERT_EQUAL_STRING("p", unmask(out).c_str());

  // Byte-by-byte delivery of a 200 byte message (16 bit length).
  const std::string big(200, 'x');
  const std::string f = serverFrame(0x1, big);
  for (char c : f) ws.onData(reinterpret_cast<const std::uint8_t*>(&c), 1, onMsg, out);
  TEST_ASSERT_EQUAL(2, got.size());
  TEST_ASSERT_EQUAL(200, got[1].size());
}

static void test_websocket_rejects_bad_handshake() {
  WebSocketClient ws(fixedRandom);
  ws.handshakeRequest("h", 1);
  std::string out;
  const std::string resp = "HTTP/1.1 404 Not Found\r\n\r\n";
  ws.onData(reinterpret_cast<const std::uint8_t*>(resp.data()), resp.size(),
            [](const std::string&) {}, out);
  TEST_ASSERT_TRUE(ws.failed());
}

static void test_websocket_text_frame_is_masked() {
  WebSocketClient ws(fixedRandom);
  const std::string f = ws.textFrame("{\"op\":1}");
  TEST_ASSERT_EQUAL_HEX8(0x81, static_cast<std::uint8_t>(f[0]));
  TEST_ASSERT_EQUAL_STRING("{\"op\":1}", unmask(f).c_str());
}

// ----------------------------------------------------------------- OBS ----

static void test_obs_auth_string() {
  // Example values from the obs-websocket protocol documentation, expected
  // result computed independently with Python's hashlib.
  TEST_ASSERT_EQUAL_STRING(
      "1Ct943GAT+6YQUUX47Ia/ncufilbe6+oD6lY+5kaCu4=",
      ObsSession::authString("supersecretpassword", "lM1GncleQOaCu9lT1yeUZhFYnqhsLLP1G5lAGo3ixaI=",
                             "+IxH4CnCiqpX1rM9scsNynZzbOe4KhDeYcTNS3PDaeY=")
          .c_str());
}

// Feeds a server JSON message, returns the client's JSON replies.
static std::vector<std::string> obsFeed(ObsSession& s, const std::string& json) {
  const std::string out = s.onData(serverFrame(0x1, json));
  std::vector<std::string> msgs;
  std::size_t pos = 0;
  while (pos < out.size()) {
    const std::size_t len = static_cast<std::uint8_t>(out[pos + 1]) & 0x7F;
    msgs.push_back(unmask(out.substr(pos)));
    pos += 6 + len;
  }
  return msgs;
}

static void test_obs_session_flow() {
  ObsSession s(fixedRandom);
  s.setPassword("supersecretpassword");
  s.onConnected("obs", 4455);
  s.onData(std::string(kHandshakeOk));

  auto out = obsFeed(s,
                     R"({"op":0,"d":{"rpcVersion":1,"authentication":{"challenge":"+IxH4CnCiqpX1rM9scsNynZzbOe4KhDeYcTNS3PDaeY=","salt":"lM1GncleQOaCu9lT1yeUZhFYnqhsLLP1G5lAGo3ixaI="}}})");
  TEST_ASSERT_EQUAL(1, out.size());
  TEST_ASSERT_TRUE(out[0].find("\"op\":1") != std::string::npos);
  TEST_ASSERT_TRUE(out[0].find("\"authentication\":\"1Ct943GAT+6YQUUX47Ia/ncufilbe6+oD6lY+5kaCu4=\"") !=
                   std::string::npos);
  TEST_ASSERT_TRUE(out[0].find("\"eventSubscriptions\":1028") != std::string::npos);

  out = obsFeed(s, R"({"op":2,"d":{"negotiatedRpcVersion":1}})");
  TEST_ASSERT_EQUAL(3, out.size());
  TEST_ASSERT_TRUE(out[2].find("GetCurrentProgramScene") != std::string::npos);
  TEST_ASSERT_FALSE(s.snapshot().connected);

  obsFeed(s, R"({"op":7,"d":{"requestType":"GetStudioModeEnabled","requestId":"studio","requestStatus":{"result":true,"code":100},"responseData":{"studioModeEnabled":true}}})");
  obsFeed(s, R"({"op":7,"d":{"requestType":"GetCurrentProgramScene","requestId":"program","requestStatus":{"result":true,"code":100},"responseData":{"sceneName":"Cam 1","sceneUuid":"a"}}})");
  obsFeed(s, R"({"op":7,"d":{"requestType":"GetCurrentPreviewScene","requestId":"preview","requestStatus":{"result":true,"code":100},"responseData":{"sceneName":"Cam 2"}}})");
  TEST_ASSERT_TRUE(s.snapshot().connected);
  TEST_ASSERT_TRUE(s.studioMode());
  TEST_ASSERT_EQUAL_STRING("Cam 1", s.snapshot().programScene.c_str());
  TEST_ASSERT_EQUAL_STRING("Cam 2", s.snapshot().previewScene.c_str());

  TEST_ASSERT_TRUE(s.takeChanged());
  obsFeed(s, R"({"op":5,"d":{"eventType":"CurrentProgramSceneChanged","eventIntent":4,"eventData":{"sceneName":"Cam 2"}}})");
  TEST_ASSERT_TRUE(s.takeChanged());
  TEST_ASSERT_EQUAL_STRING("Cam 2", s.snapshot().programScene.c_str());

  obsFeed(s, R"({"op":5,"d":{"eventType":"StudioModeStateChanged","eventIntent":1024,"eventData":{"studioModeEnabled":false}}})");
  TEST_ASSERT_EQUAL_STRING("", s.snapshot().previewScene.c_str());
  TEST_ASSERT_FALSE(s.shouldClose());
}

static void test_obs_old_field_names_and_no_studio_mode() {
  ObsSession s(fixedRandom);
  s.onConnected("obs", 4455);
  s.onData(std::string(kHandshakeOk));
  auto out = obsFeed(s, R"({"op":0,"d":{"rpcVersion":1}})");
  TEST_ASSERT_TRUE(out[0].find("authentication") == std::string::npos);
  obsFeed(s, R"({"op":2,"d":{}})");
  obsFeed(s, R"({"op":7,"d":{"requestId":"program","requestStatus":{"result":true},"responseData":{"currentProgramSceneName":"Wide"}}})");
  obsFeed(s, R"({"op":7,"d":{"requestId":"preview","requestStatus":{"result":false,"code":506}}})");
  TEST_ASSERT_EQUAL_STRING("Wide", s.snapshot().programScene.c_str());
  TEST_ASSERT_EQUAL_STRING("", s.snapshot().previewScene.c_str());
  // Preview events outside studio mode are ignored.
  obsFeed(s, R"({"op":5,"d":{"eventType":"CurrentPreviewSceneChanged","eventData":{"sceneName":"X"}}})");
  TEST_ASSERT_EQUAL_STRING("", s.snapshot().previewScene.c_str());
}

static void test_obs_password_required_but_missing() {
  ObsSession s(fixedRandom);
  s.onConnected("obs", 4455);
  s.onData(std::string(kHandshakeOk));
  obsFeed(s, R"({"op":0,"d":{"rpcVersion":1,"authentication":{"challenge":"a","salt":"b"}}})");
  TEST_ASSERT_TRUE(s.shouldClose());
  TEST_ASSERT_EQUAL_STRING("OBS requires a password", s.lastError().c_str());
}

static void test_obs_close_frame() {
  ObsSession s(fixedRandom);
  s.onConnected("obs", 4455);
  s.onData(std::string(kHandshakeOk));
  const std::string out = s.onData(serverFrame(0x8, std::string("\x0F\xA9", 2)));
  TEST_ASSERT_TRUE(s.shouldClose());
  TEST_ASSERT_EQUAL_HEX8(0x88, static_cast<std::uint8_t>(out[0]));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sha256_vectors);
  RUN_TEST(test_base64_padding);
  RUN_TEST(test_vmix_subscribes_and_parses_tally);
  RUN_TEST(test_vmix_handles_split_lines_and_no_change);
  RUN_TEST(test_atem_handshake_and_ack);
  RUN_TEST(test_atem_parses_libatem_commands);
  RUN_TEST(test_atem_libatem_prvi_large_source);
  RUN_TEST(test_atem_tally_by_index_until_by_source_seen);
  RUN_TEST(test_atem_out_of_order_and_retransmit);
  RUN_TEST(test_atem_rejects_bad_length_and_malformed_command);
  RUN_TEST(test_atem_timeouts);
  RUN_TEST(test_atem_input_names_and_product);
  RUN_TEST(test_websocket_handshake_and_messages);
  RUN_TEST(test_websocket_rejects_bad_handshake);
  RUN_TEST(test_websocket_text_frame_is_masked);
  RUN_TEST(test_obs_auth_string);
  RUN_TEST(test_obs_session_flow);
  RUN_TEST(test_obs_old_field_names_and_no_studio_mode);
  RUN_TEST(test_obs_password_required_but_missing);
  RUN_TEST(test_obs_close_frame);
  return UNITY_END();
}

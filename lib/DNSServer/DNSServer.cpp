#include "DNSServer.h"

namespace {
constexpr int kHeaderSize = 12;
constexpr int kMaxPacket = 512;
constexpr int kMaxPerCall = 8;
constexpr uint16_t kTypeA = 1;
constexpr uint16_t kClassIn = 1;
}  // namespace

bool DNSServer::start(uint16_t port, const String&, const IPAddress& ip) {
  ip_ = ip;
  return udp_.begin(port) == 1;
}

void DNSServer::stop() { udp_.stop(); }

void DNSServer::processNextRequest() {
  uint8_t query[kMaxPacket];
  for (int i = 0; i < kMaxPerCall && udp_.parsePacket() > 0; ++i) {
    const int length = udp_.read(query, sizeof(query));
    udp_.flush();
    answer(query, length);
  }
}

// Every A query gets our address. Other types get an empty, valid reply, so
// phones fall back to IPv4 right away.
bool DNSServer::answer(const uint8_t* query, int length) {
  if (length < kHeaderSize) return false;
  const bool isQuery = (query[2] & 0xF8) == 0;  // QR = 0, opcode = 0
  const bool oneQuestion = query[4] == 0 && query[5] == 1;
  if (!isQuery || !oneQuestion) return false;

  int pos = kHeaderSize;
  while (pos < length && query[pos] != 0) {
    if (query[pos] > 63) return false;  // no compression in a question
    pos += query[pos] + 1;
  }
  const int end = pos + 5;  // terminating zero, type, class
  if (end > length) return false;
  const uint16_t type = query[pos + 1] << 8 | query[pos + 2];
  const uint16_t cls = query[pos + 3] << 8 | query[pos + 4];
  const bool hasAnswer = type == kTypeA && cls == kClassIn;

  const uint8_t header[kHeaderSize] = {
      query[0], query[1],
      static_cast<uint8_t>(0x84 | (query[2] & 0x01)),  // authoritative reply
      0x80,                                            // recursion available
      0, 1, 0, static_cast<uint8_t>(hasAnswer ? 1 : 0), 0, 0, 0, 0};

  udp_.beginPacket(udp_.remoteIP(), udp_.remotePort());
  udp_.write(header, sizeof(header));
  udp_.write(query + kHeaderSize, end - kHeaderSize);
  if (hasAnswer) {
    const uint8_t record[] = {0xC0, kHeaderSize, 0, kTypeA, 0, kClassIn,
                              0,    0,           0, 10,     0, 4,
                              ip_[0], ip_[1], ip_[2], ip_[3]};
    udp_.write(record, sizeof(record));
  }
  return udp_.endPacket() == 1;
}

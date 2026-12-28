#pragma once

// Replaces the framework's DNSServer, which WiFiManager uses for the setup
// page. The original rejects queries carrying an EDNS record, so many phones
// never find the page. Same interface, limited to what WiFiManager calls.

#include <WiFiUdp.h>

enum class DNSReplyCode { NoError = 0 };

class DNSServer {
 public:
  bool start(uint16_t port, const String& domainName, const IPAddress& ip);
  void stop();
  void processNextRequest();
  void setErrorReplyCode(const DNSReplyCode&) {}

 private:
  bool answer(const uint8_t* query, int length);

  WiFiUDP udp_;
  IPAddress ip_;
};

#pragma once

#include <cstdio>
#include <cstdlib>
#include <span>

#include "protocol.h"
#include "zigbee_znp_observer.h"

namespace virtual_radio {

// Keep checks active in ESPHome's optimized host builds, including with NDEBUG.
inline void check(bool passed, const char *description) {
  if (!passed) {
    std::fprintf(stderr, "Virtual radio failed: %s\n", description);
    std::exit(EXIT_FAILURE);
  }
}

// znp_send splits the request across writes. Match the wire bytes regardless
// of the size of each callback and respond only after a complete command.
inline constexpr uint8_t REQUESTS[] = {
    0xFE, 0x00, 0x21, 0x02, 0x23,  // SYS_VERSION
    0x55, 0x55,                    // ROM autobaud
    0x03, 0x2C, 0x2C,              // bank erase (rejected)
    0x03, 0x25, 0x25,              // reset
};
inline size_t received = 0;

template<typename UART> void respond(UART &radio, std::span<const uint8_t> data) {
  for (uint8_t byte : data) {
    check(received < sizeof(REQUESTS) && byte == REQUESTS[received], "unexpected TX byte");
    ++received;
    if (received == 5) {
      // Discard a bad FCS, then decode a different, valid revision.
      const uint8_t frames[] = {
          0xFE, 9, 0x61, 2, 2, 1, 3, 0x30, 0, 0xAB, 0x56, 0x34, 0x12, 0x52,
          0xFE, 9, 0x61, 2, 2, 1, 3, 0x30, 0, 0x78, 0x56, 0x34, 0x12, 0x52,
      };
      check(radio.inject_rx(frames, sizeof(frames)), "ZNP RX overflow");
    } else if (received == 7 || received == 10 || received == 13) {
      const uint8_t reply[] = {0, static_cast<uint8_t>(received == 10 ? 0x33 : 0xCC)};
      check(radio.inject_rx(reply, sizeof(reply)), "BSL RX overflow");
    }
  }
}

inline void run(esphome::uart::UARTComponent &radio) {
  using namespace esphome::zigbee_gateway;
  ZigbeeSerialInterface serial;
  serial.set_uart(&radio);
  check(serial.claim(ZigbeeSerialOwner::LOCAL), "claim radio");
  uint8_t scratch[16]{};
  ZnpObservation observation{};
  check(znp_exec(&serial, 0x21, 0x02, 0x61, 0x02,
                 [&](const uint8_t *data, uint8_t len) {
                   check(decode_znp_observation(0x61, 0x02, data, len, &observation), "decode SYS_VERSION");
                 },
                 scratch, sizeof(scratch), 10, 10, 100, 1, 0),
        "receive SYS_VERSION");
  check(observation.revision == 0x12345678, "ignore corrupt SYS_VERSION");
  check(bsl_sync(&serial, 100), "ROM sync");
  check(!bsl_bank_erase(&serial, 100, 100, 100, 100), "reject erase on NAK");
  check(bsl_reset(&serial, 100), "recover after NAK");
  check(received == sizeof(REQUESTS) && serial.available() == 0, "complete wire exchange");
  std::puts("Virtual UART integration passed");
  std::exit(EXIT_SUCCESS);
}

}  // namespace virtual_radio

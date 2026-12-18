#pragma once

#include <cstdint>
#include <optional>

namespace esphome::zigbee_gateway {

// ESPHome registers extra services during mDNS setup. Always reconcile the
// initial state, even when booting in USB mode. Later calls can briefly block
// on the mDNS task, so issue them only on a transition or a bounded retry.
class ZigbeeDiscovery {
 public:
  template<typename MDNS>
  void update(MDNS *mdns, bool connected, bool listening, uint32_t now) {
    const bool enabled = connected && listening;
    if (this->requested_ == enabled &&
        (this->synced_ || now - this->last_attempt_ms_ < 5000))
      return;
    if (mdns == nullptr || !mdns->is_ready())
      return;
    this->requested_ = enabled;
    this->last_attempt_ms_ = now;
    this->synced_ = mdns->set_service_enabled("_uzg-01", "_tcp", enabled);
  }

 protected:
  std::optional<bool> requested_;
  bool synced_{false};
  uint32_t last_attempt_ms_{0};
};

}  // namespace esphome::zigbee_gateway

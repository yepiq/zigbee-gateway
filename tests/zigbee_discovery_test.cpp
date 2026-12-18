#include <cassert>
#include <cstring>

#include "components/zigbee_gateway/zigbee_discovery.h"

struct TestMDNS {
  bool ready{false};
  bool fail{false};
  bool advertised{true};
  unsigned calls{0};

  bool is_ready() const { return ready; }
  bool set_service_enabled(const char *service, const char *protocol, bool enabled) {
    assert(std::strcmp(service, "_uzg-01") == 0);
    assert(std::strcmp(protocol, "_tcp") == 0);
    ++calls;
    if (fail)
      return false;
    advertised = enabled;
    return true;
  }
};

int main() {
  esphome::zigbee_gateway::ZigbeeDiscovery discovery;
  TestMDNS mdns;
  discovery.update(&mdns, true, false, 0);
  assert(mdns.calls == 0);
  mdns.ready = true;
  discovery.update(&mdns, true, false, 1);  // USB boot, or bind failed
  assert(!mdns.advertised && mdns.calls == 1);
  discovery.update(&mdns, true, true, 2);
  discovery.update(&mdns, true, true, 9000);
  assert(mdns.advertised && mdns.calls == 2);
  discovery.update(&mdns, false, true, 9100);  // link down, socket still bound
  assert(!mdns.advertised);
  discovery.update(&mdns, true, true, 9200);
  assert(mdns.advertised);
  discovery.update(&mdns, true, false, 9300);  // local flash
  assert(!mdns.advertised && mdns.calls == 5);

  mdns.fail = true;
  discovery.update(&mdns, true, true, UINT32_MAX - 1000);
  mdns.fail = false;
  discovery.update(&mdns, true, true, 3998);
  assert(!mdns.advertised && mdns.calls == 6);
  discovery.update(&mdns, true, true, 3999);
  assert(mdns.advertised && mdns.calls == 7);
  mdns.fail = true;
  discovery.update(&mdns, true, false, 4000);
  mdns.fail = false;
  discovery.update(&mdns, true, true, 4001);  // new state bypasses retry delay
  assert(mdns.advertised && mdns.calls == 9);
}

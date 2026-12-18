# `zigbee_gateway` component

ESPHome external component for the UZG-01 Zigbee radio, TCP server, USB serial
paths, maintenance controls, and diagnostics.

## Requirements

- ESP32 with ESP-IDF.
- ESPHome `network` and two `uart` components.
- Serial logger disabled with `logger.baud_rate: 0`.
- USB-facing UART declared before the radio UART so it receives UART0.

Install from GitHub:

```yaml
external_components:
  - source: github://yepiq/zigbee-gateway@main
    components: [zigbee_gateway]
```

See [`yzg.yaml`](../../yzg.yaml) for a complete UZG-01 configuration that
exposes every available entity. All entity parameters are optional: omitting
one keeps that function inside the component without exposing it to Home
Assistant or the web interface. When an entity is declared, the component
supplies its applicable category, device class, units, state class, accuracy,
and icon. Standard ESPHome entity options may override those defaults.

## Hardware and transport

| Parameter | Required | Default | Description |
| --- | --- | --- | --- |
| `id` | No | Generated | Component ID |
| `uart_id` | Yes | — | UART connected to the Zigbee radio |
| `usb_uart_id` | Yes | — | CH340-facing UART used by USB Bridged |
| `reset_pin` | Yes | — | Zigbee reset output |
| `bsl_pin` | Yes | — | TI radio bootloader/configuration input control |
| `mode_pin` | Yes | — | Hardware selector; high enables USB Direct on UZG-01 |
| `mode_led_pin` | Yes | — | Transport-mode LED output |
| `serial_transport` | No | Not exposed | Select entity with `TCP`, `USB Bridged`, and `USB Direct` |
| `tcp_port` | No | `6638` | Raw TCP serial port |
| `pending_socket_timeout` | No | `30s` | Time allowed for a pending socket to request maintenance |
| `parked_socket_timeout` | No | `10min` | Maximum time to retain a quarantined normal socket |
| `ip_address` | No | — | Existing IP-address text sensor used in logged flashing instructions |

## Transport diagnostics

Each optional parameter exposes one diagnostic entity:

| Parameter | Type | Published value |
| --- | --- | --- |
| `socket_connected` | Binary sensor | At least one active, pending, or parked TCP socket exists |
| `connection_count` | Sensor | Total active, pending, and parked TCP sockets |
| `transport_state` | Text sensor | `idle`, `provisional`, `normal`, or `maintenance` |
| `pending_socket` | Binary sensor | A maintenance candidate occupies the pending slot |
| `parked_socket` | Binary sensor | The previous normal client is quarantined |
| `last_transport_event` | Text sensor | Most recent TCP state transition |
| `rejected_connections` | Sensor | Connections rejected since boot |
| `pending_timeouts` | Sensor | Pending sockets timed out since boot |
| `maintenance_sessions` | Sensor | Maintenance sessions started since boot |
| `recovery_resets` | Sensor | Post-maintenance recovery resets since boot |

## Radio and network information

Each optional parameter exposes one information entity:

| Parameter | Type | Published value |
| --- | --- | --- |
| `hardware` | Text sensor | Detected TI radio family and variant |
| `flash_size` | Sensor | Radio flash capacity in bytes |
| `firmware` | Text sensor | ZNP firmware revision |
| `stack` | Text sensor | Z-Stack version |
| `factory_ieee` | Text sensor | Factory EUI-64 |
| `self_ieee` | Text sensor | Active IEEE address reported by ZNP |
| `role` | Text sensor | Coordinator, router, end device, or unknown |
| `tx_power` | Sensor | Passively observed ZNP transmit-power setting |
| `pan_id` | Sensor | Zigbee PAN ID |
| `channel` | Sensor | Zigbee channel |
| `on_network` | Binary sensor | Joined network state |
| `parent_ieee` | Text sensor | Parent/coordinator IEEE address |
| `extended_pan_id` | Text sensor | Extended PAN ID |
| `metadata_status` | Text sensor | Physical/running-image information provenance |
| `network_information_status` | Text sensor | Network-snapshot provenance |

Factory-resetting a Router clears its previous network snapshot. Joined state
remains unavailable until a later information refresh or passive observation
confirms the new network; YZG does not assume that commissioning succeeded.

## Controls

Each optional parameter exposes one control:

| Parameter | Type | Action |
| --- | --- | --- |
| `restart` | Button | Restart the TI radio |
| `enter_bsl` | Button | Prepare the TI radio for a firmware update |
| `router_factory_reset` | Button | Clear a compatible router's network association and start pairing |
| `refresh_metadata` | Button | Run local Zigbee identification |
| `replay_boot_logs` | Diagnostic button | Replay retained boot warnings to connected log viewers on ESPHome 2026.11 and later |

`refresh_metadata` is intrusive. It runs only in TCP mode with no connected
socket and is rejected in both USB modes.

## Firmware catalog and radio update

The optional `firmware_update` block retrieves compatible images from an online
manifest and provides persistent target selection. Before installation, the
selected image is downloaded into ESP32 flash and verified by SHA-256. The
image must exactly match the detected radio flash size and retain a usable TI
ROM bootloader configuration for the device wiring.

Installation takes exclusive ownership from TCP or USB Bridged, writes the
complete image through the TI ROM bootloader, has the ROM verify the expected
CRC32 as the image is committed, and resets the radio. USB Direct is rejected
because the ESP32 has no UART access in that mode.

The current installer performs a full bank erase. This also erases the radio's
Zigbee network state. Back up a coordinator before updating it, and expect a
router to require commissioning again.

Enabling this block requires ESP-IDF and reserves a 768 KiB `zigbee_fw`
partition in the ESP32 flash. Its entities are independently optional.

| Parameter | Required | Default | Description |
| --- | --- | --- | --- |
| `id` | No | Generated | Firmware manager ID |
| `manifest_url` | Yes | — | HTTPS URL of the XZG-compatible firmware manifest |
| `chip` | Yes | — | TI radio model used to filter the manifest, such as `CC2652P7` |
| `preferred_role` | No | `coordinator` | Initially selected role when no saved target exists |
| `startup_timeout` | Yes | — | Maximum wait for the startup catalog check before allowing the native API to connect |
| `http_timeout` | Yes | — | Timeout for each catalog or firmware HTTP request |
| `max_manifest_size` | Yes | — | Largest manifest accepted in memory |
| `bootloader_backdoor_dio` | Yes | — | TI radio DIO driven to request the ROM bootloader |
| `bootloader_backdoor_active_high` | Yes | — | Active level of that TI radio DIO |

| Entity parameter | Type | Purpose |
| --- | --- | --- |
| `target_firmware_role` | Select | Select coordinator or router firmware |
| `target_firmware_version` | Select | Select an exact compatible catalog build |
| `refresh_firmware_catalog` | Button | Check the catalog immediately |
| `install_firmware` | Button | Download, stage, verify, and install the selected image |
| `invalidate_staged_firmware` | Button | Discard the verified staged image |
| `firmware_catalog_status` | Text sensor | Catalog availability and last check result |
| `firmware_update_status` | Text sensor | Current or final update stage |
| `firmware_update_progress` | Sensor | Combined download and radio-update progress |
| `firmware_catalog_check_failed` | Binary sensor | Whether the most recent catalog check failed |

## ESPHome 2026.11 and 2026.12

Reviewed on 2026-12-18 against the [November releases](https://esphome.io/blog/2026/11/18/esphome-2026-11/)
and [December releases](https://esphome.io/blog/2026/12/16/esphome-2026-12/).
Use 2026.12.1 for the next bench run. For installations staying on November,
use 2026.11.3, which includes the [Device Builder security fix](https://esphome.io/blog/2026/12/11/critical-security-update-in-esphome-2026-11-3/).
That advisory concerns the build environment. Firmware already running on the
gateway is unaffected.

### Compatibility and measured builds

December changed the default framework to ESP-IDF 6.1.1. The original YAML
validated, but compilation failed on `mbedtls/sha256.h`. The
[streaming hash helper](zigbee_sha256.h) now selects the API from the installed
ESP-IDF major version. Both HTTPS download and independent flash readback
check each operation for failure. ESP-IDF 6 uses [PSA Crypto](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/migration-guides/release-6.x/6.0/security.html#psa-crypto-migration)
and checks the returned digest length. ESP-IDF 5 keeps the Mbed TLS API.

Full local builds of [yzg.yaml](../../yzg.yaml) used each release's default
framework. Sizes are bytes. DRAM and IRAM are linker figures.

| ESPHome | ESP-IDF | OTA binary | DRAM | IRAM |
| --- | --- | ---: | ---: | ---: |
| 2026.10.0 | 5.5.6 | 740,288 | 47,913 | 35,251 |
| 2026.11.3 | 5.5.6 | 743,296 | 50,025 | 35,251 |
| 2026.12.1 | 6.1.1 | 752,544 | 50,460 | 35,499 |

All three generated identical partition tables, including two 1,408 KiB OTA
slots and the 768 KiB `zigbee_fw` partition at `0x340000`. The December image
leaves 689,248 bytes in its OTA slot. Runtime heap and hardware behavior still
need measurement.

The [CI workflow](../../.github/workflows/ci.yml) builds the same YAML with
the latest ESPHome image, 2026.11.3 and 2026.10.0. All use their default
frameworks.

Separate local host checks used the software libraries bundled with both
frameworks. The helper matched SHA-256 vectors for empty input, `abc`, and
one million `a` bytes. It rejected injected setup, update and finish errors
and a short PSA digest, then succeeded on retry. These checks do not exercise
ESP32 hardware acceleration or flash I/O.

### Upgrade checks

- **Home Assistant and saved settings.** Update HA to 2026.9.0 or newer first.
  Older versions can recreate entities and lose dependent helpers after the
  [entity key change](https://developers.esphome.io/blog/2026/11/27/entity-keys-hash-the-raw-name/).
  The transport select uses `make_entity_preference<size_t>()` and should
  migrate on upgrade. December also changes NVS storage for values up to
  eight bytes. After rollback, verify the transport before connecting a
  controller. The previous firmware may find a stale setting or default to TCP.
  Radio metadata, catalog and exact target use larger records with explicit keys.
- **Maintenance tools.** November applies browser origin checks to both
  [custom handlers](zigbee_gateway.cpp) registered via `add_handler()`,
  including `/cmdZigBSL` and `/cmdZigRST`. Same-origin calls and clients
  without an Origin header pass this check. Test both supported tools and
  allow only required browser origins. The internal blue LED is also hidden
  from REST by default.
- **Ethernet and USB.** The LAN8720 already uses `clk`. Keep IPv4 enabled
  and `logger.baud_rate: 0`. The USB bridge reads UART0 directly and does
  not use the [logger console](https://developers.esphome.io/blog/2026/11/29/console-readers-must-request-the-console/).
  Repeat warm restarts and USB mode changes, including 115200 to 500000 baud
  and back. The upstream Ethernet fixes alone do not establish PHY recovery.
- **Radio updates.** The catalog and installer use ESP-IDF worker tasks.
  November's asynchronous `http_request` actions and faster ESPHome host OTA
  transfers leave this path unchanged. Check TLS, conditional HTTP 200/304,
  scheduled refresh, dynamic selects after API reconnect, reuse of an existing
  staged image and rejection of corrupt data before radio erase.

### Version-aware configuration

The [gateway schema](__init__.py) selects features while ESPHome validates
the shared YAML and generates C++. No version substitution is required.

| Feature | 2026.10.0 | 2026.11.3 | 2026.12.1 |
| --- | --- | --- | --- |
| Generated socket limit | 18 | 20 | 20 |
| UART exclusivity | Gateway validation | Gateway validation | ESPHome `claim_exclusive` |
| Built-in installer and ESP32 OTA | Schedule separately | Shared lock | Shared lock |
| Replay Boot Logs | Omitted | 2 KiB WARN | 2 KiB WARN |
| TCP discovery and catalog reconnect | Network polling | Network polling | Ethernet listener |
| Virtual UART host test | Unavailable | Unavailable | Enabled in separate test YAML |

- **Sockets.** ESPHome accounts for the TCP listener, two retained clients,
  a transient socket for rejecting extra clients and, with `firmware_update`,
  one outbound HTTPS request. Repeat [TCP-07](../../HARDWARE_TEST_PLAN.md#tcp-07--control-plane-socket-budget)
  under load to check the previous accept error.
- **UARTs.** Both buses must be distinct and exclusive. Validation rejects
  competing UART devices and dummy receivers while allowing passive debug
  taps. Keep serial logging disabled on UART0. The runtime owner still
  controls all protocol and bridge access.
- **Updates.** The built-in installer acquires the [OTA update lock](https://github.com/esphome/esphome/pull/20588)
  before checking freshness or downloading. It holds the lock through radio
  verification, reset and UART recovery, including after a worker failure.
  External TCP and USB tools operate outside this lock.
- **Boot logs.** Adding `zigbee_gateway.replay_boot_logs` enables
  [manual replay](https://esphome.io/components/logger/#logger-replay_boot_logs-action)
  where supported. The component uses the logger's validated severity and
  preserves a custom positive buffer size. Remove the button to opt out of
  the automatic buffer. Subscribe to network logs before pressing it.
- **Discovery.** Once mDNS is ready, the gateway reconciles the configured
  `_uzg-01._tcp` service with connectivity and the listener on `tcp_port`.
  USB modes and local flashing close that listener. Management services
  stay registered. The [Ethernet listener](https://github.com/esphome/esphome/pull/22928)
  also resumes a pending catalog refresh on reconnect.
- **Tests.** Run `python3 tests/esphome_config_test.py` from the repository
  root to check the installed version and package overrides. On 2026.12.1,
  run `esphome compile tests/virtual_uart.yaml` followed by
  `tests/.esphome/build/yzg-virtual-uart/.pioenvs/yzg-virtual-uart/program`.
  This [virtual UART](https://esphome.io/components/virtual_uart/) feeds
  the production serial interface corrupt and valid SYS_VERSION responses,
  a ROM sync ACK, an erase NAK and a reset ACK. Pin timing, baud changes
  and physical bypass require hardware.

Two smaller API changes could simplify future work. December's
[`ESPPreferenceObject::sync()`](https://github.com/esphome/esphome/pull/22389)
can commit one cache record without flushing unrelated preferences. Check
write ordering when updating multiple records. The new
[`on_client_synced` trigger](https://esphome.io/components/api/#on_client_synced-trigger)
can signal when HA has received initial states. Keep the existing catalog
startup gate and reconnect on changed select options because the trigger
fires after entity discovery.

See the [hardware test plan](../../HARDWARE_TEST_PLAN.md), especially BAS-04
through BAS-07, USB-05/06, CATALOG-01/02, STAGE-09, FW-07/13 and HW-04.
Full change lists are available for [November](https://esphome.io/changelog/2026.11.0/)
and [December](https://esphome.io/changelog/2026.12.0/).

## ESPHome 2026.10 improvement backlog

Reviewed on 2026-10-23 against ESPHome 2026.10.0 and the current UZG-01
implementation. Unless marked configured, these are opportunities to evaluate.
Performance gains remain unmeasured. `esphome config yzg.yaml` passed with
2026.10.0; this review did not include a firmware build or hardware testing.

### Priority component changes

1. **Transport-aware mDNS (implemented).** The gateway requests runtime
   service control through `mdns.request_service_enable_disable()` and uses
   `MDNSComponent::set_service_enabled()` once mDNS is ready. Repeat HW-04.
2. **Use the ESP-IDF UART input-flush helper.** Evaluate replacing byte-by-byte
   discard loops in `ZigbeeSerialInterface::drain()` and
   `ZigbeeUartStreamEndpoint::drain()` with `IDFUARTComponent::flush_input()`.
   The helper clears both the peek cache and driver RX buffer. Preserve the
   ownership checks and distinguish RX discard from waiting for TX completion.
   Retest transport changes, passive observation, BSL entry, and maintenance
   recovery so stale bytes cannot cross an ownership handoff.

Both APIs are listed in the
[2026.10 changelog](https://esphome.io/changelog/2026.10.0/).
Use the [hardware test plan](../../HARDWARE_TEST_PLAN.md), particularly discovery,
USB serial transports, and maintenance/UART exclusion, to record validation.

### Build and resource opportunities

- **Compressed ESP32 OTA:** automatically negotiated when the uploader and
  running firmware support it. Upstream reports roughly one-third fewer bytes
  transferred; measure the benefit on our Ethernet gateway. The first update
  from older firmware remains uncompressed. This applies to ESPHome host
  firmware, not the custom TI-radio installer.
- **RAM and state-publication improvements:** rebuilding picks up upstream
  changes such as static select options in flash and web-server state events
  without heap allocation. Compare free heap and responsiveness during catalog
  refresh, downloads, and diagnostic publication. Runtime firmware-catalog
  select options still need their dynamic storage; the existing
  `set_options(FixedVector<...>)` overload remains supported in 2026.10.0.
- **Faster ESP-IDF builds:** upstream build improvements are automatic.
  Evaluate `--skip-bootloader` for development builds intended only for OTA;
  keep full builds for factory/USB installation and release validation.
- **Generic flash driver (configured):** `yzg.yaml` sets
  `esp32.framework.advanced.flash_chip: generic` to omit vendor-specific flash
  drivers and reduce IRAM use. Verify boot, OTA, and staging writes on supported
  UZG-01 board revisions, and measure actual image/RAM savings.

See the [release overview](https://esphome.io/blog/2026/10/21/esphome-2026-10/)
and [select API migration notes](https://developers.esphome.io/blog/2026/10/05/select-options-and-light-effects-move-to-constvector/).

### Transport alternatives and hardware limits

- **Native `uart_tcp`:** offers a UART/TCP bridge, connection diagnostics, and
  IPv4 allowlists. It requires exclusive UART use and serves one TCP connection
  at a time. Adoption would need to preserve our maintenance rendezvous, parked
  clients, USB switching, and passive ZNP observation. Retain the current
  transport state machine for now; evaluate upstream primitives individually.
  See the [UART TCP documentation](https://esphome.io/components/uart_tcp/).
- **Native USB bridge and `uart_mux`:** the new CDC-ACM bridge and its mux support
  ESP32-S2/S3/P4 native USB. They cannot replace the classic ESP32/CH340 path on
  UZG-01. Revisit for a future board with suitable native USB wiring. See the
  [CDC-ACM bridge documentation](https://esphome.io/components/bridge/cdc_acm_uart/).

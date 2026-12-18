"""Exercise production YAML and local package overrides with the installed ESPHome."""

import os
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]


def esphome(directory, *args, error=None):
    result = subprocess.run(
        ["esphome", *args],
        cwd=directory,
        env={
            **os.environ,
            "ESPHOME_DATA_DIR": str(directory / ".esphome"),
            "ESPHOME_BUILD_PATH": "build",
        },
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    if error is not None:
        assert result.returncode and re.search(error, result.stdout), result.stdout
    elif result.returncode:
        raise RuntimeError(result.stdout)
    return result.stdout


def run(directory):
    shutil.copytree(ROOT / "components", directory / "components")
    shutil.copy(ROOT / "yzg.yaml", directory)
    version = esphome(directory, "version")
    release = tuple(map(int, re.search(r"(\d+)\.(\d+)", version).groups()))
    november = release >= (2026, 11)
    december = release >= (2026, 12)
    build = directory / ".esphome/build/yzg"

    def generate(filename):
        esphome(directory, "compile", "--only-generate", filename)
        return (build / "src/esphome/core/defines.h").read_text()

    def socket_limit():
        sdkconfig = (build / "sdkconfig.yzg").read_text()
        return int(re.search(r"CONFIG_LWIP_MAX_SOCKETS=(\d+)", sdkconfig)[1])

    defines = generate("yzg.yaml")
    main = (build / "src/main.cpp").read_text()
    sockets = socket_limit()
    assert sockets >= (20 if november else 18), sockets
    assert "USE_ZIGBEE_GATEWAY_MDNS" in defines
    assert ("USE_ZIGBEE_GATEWAY_OTA_LOCK" in defines) == november
    assert ("ReplayBootLogsButton" in main) == november
    assert ("ESPHOME_LOGGER_BOOT_LOG_BUFFER_SIZE 2048" in defines) == november
    assert ("ESPHOME_LOGGER_BOOT_LOG_LEVEL ESPHOME_LOG_LEVEL_WARN" in defines) == november
    assert ("add_connect_state_listener(zigbee_gateway_component)" in main) == december

    def package(overrides):
        (directory / "device.yaml").write_text(
            "packages:\n  base: !include yzg.yaml\n" + overrides
        )
        return "device.yaml"

    def reject(overrides, message):
        esphome(directory, "config", package(overrides), error=message)

    reject("zigbee_gateway:\n  usb_uart_id: uart_bus\n", "separate UARTs|already used")
    reject("logger:\n  baud_rate: 115200\n", "USB Bridged needs UART0")
    for bus in ("uart_bus", "usb_uart_bus"):
        reject(
            f"uart:\n  - id: !extend {bus}\n    debug:\n      dummy_receiver: true\n",
            "dummy_receiver (reads|would consume)",
        )
        reject(
            f"button:\n  - platform: uart\n    uart_id: {bus}\n"
            "    name: Competing device\n    data: [0x01]\n",
            "also used by 'button'",
        )

    # Passive debugging remains available. Omitting services removes their code.
    overrides = (
        "uart:\n  - id: !extend uart_bus\n    debug:\n      dummy_receiver: false\n"
        "ota: !remove\nmdns:\n  disabled: true\n"
        "zigbee_gateway:\n  replay_boot_logs: !remove\n"
    )
    defines = generate(package(overrides))
    for flag in (
        "USE_ZIGBEE_GATEWAY_OTA_LOCK",
        "USE_ZIGBEE_GATEWAY_MDNS",
        "USE_LOGGER_BOOT_LOG_BUFFER",
    ):
        assert flag not in defines, flag

    # Removing the optional catalog also removes its scheduled refresh and
    # its single outgoing HTTPS reservation.
    overrides = (
        "zigbee_gateway:\n  firmware_update: !remove\n"
        "time:\n  - id: !extend ha_time\n    on_time: !remove\n"
    )
    defines = generate(package(overrides))
    assert "USE_ZIGBEE_GATEWAY_OTA_LOCK" not in defines
    assert socket_limit() == sockets - 1
    if november:
        defines = generate(package("logger:\n  boot_log_buffer_size: 4096\n"))
        assert "ESPHOME_LOGGER_BOOT_LOG_BUFFER_SIZE 4096" in defines
    print(f"{version.strip()} passed gateway configuration tests ({sockets} sockets)")


if __name__ == "__main__":
    with TemporaryDirectory() as temp:
        run(Path(temp))

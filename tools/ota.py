"""Upload a G1/G2 application: ota.py --device IP_OR_HOSTNAME --firmware FILE."""
import argparse
import asyncio
import hashlib
import ipaddress
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

import yaml
from aioesphomeapi import APIClient
from esphome.espota2 import run_ota

ROOT = Path(__file__).resolve().parents[1]
TARGETS = {
    "daikin-g1": ("g1", "daikin_esphome.bry88aa151k"),
    "daikin-g2-pm2105": ("g2-pm2105", "daikin_esphome.bry88ab151k"),
    "daikin-g2-pm2005": ("g2-pm2005", "daikin_esphome.bry88ab151k"),
}
# Both application slots in partitions/4mb.csv have this size.
SLOT_BYTES = 0x1E0000


def device_address(value):
    """Accept IP addresses and DNS/mDNS names, never ESPHome serial selectors."""
    try:
        return str(ipaddress.ip_address(value))
    except ValueError:
        pass
    labels = value.rstrip(".").split(".")
    if (value.upper() == "OTA" or len(value) > 253
            or not all(re.fullmatch(r"[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?", label)
                       for label in labels)):
        raise argparse.ArgumentTypeError("--device must be an IP address or hostname")
    return value


def inspect_firmware(data):
    """Reject factory images and identify the application from its IDF descriptor."""
    if (len(data) < 288 or data[0] != 0xE9
            or struct.unpack_from("<H", data, 12)[0] != 0
            or data[3] >> 4 != 2
            or struct.unpack_from("<I", data, 32)[0] != 0xABCD5432):
        raise ValueError("Expected a 4 MiB ESP32 OTA application, not a factory image")
    if len(data) > SLOT_BYTES:
        raise ValueError("Firmware does not fit the OTA application slots")
    name = data[80:112].split(b"\0", 1)[0].decode("ascii")
    if name not in TARGETS:
        raise ValueError(f"Unsupported firmware device name: {name!r}")
    return name


async def identify(address, key, expected_name):
    client = APIClient(address, 6053, noise_psk=key,
                       expected_name=expected_name, provide_time=False)
    try:
        async with asyncio.timeout(20):
            await client.connect(login=True)
            info = await client.device_info()
            if (info.name != expected_name
                    or info.project_name != TARGETS[expected_name][1]):
                raise RuntimeError("Device identity does not match the firmware; upload stopped")
            print(f"Authenticated {info.name}; running version: {info.project_version}", flush=True)
    finally:
        await client.disconnect()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--device", required=True, type=device_address,
                        help="Device LAN IP address or hostname (e.g. daikin-g1.local)")
    parser.add_argument("--firmware", required=True, type=Path,
                        help="Path to the OTA application .bin file")
    parser.add_argument("--otapw", default=None,
                        help="Current OTA password; overrides secrets.yaml and skips API identity verification")
    args = parser.parse_args()
    try:
        address = args.device
        data = args.firmware.expanduser().read_bytes()
        name = inspect_firmware(data)
    except (OSError, ValueError) as err:
        parser.error(str(err))
    if args.otapw is None:
        try:
            secrets = yaml.safe_load((ROOT / "devices/secrets.yaml").read_text())
        except FileNotFoundError:
            parser.error("devices/secrets.yaml not found; provide --otapw for password-only OTA")
        asyncio.run(identify(address, secrets["api_encryption_key"], name))
    else:
        print("Using --otapw; API device identity verification skipped. "
              f"Confirm {address} is the intended {name} device.", flush=True)
    print(f"Firmware: {args.firmware}\nSHA-256: {hashlib.sha256(data).hexdigest()}", flush=True)
    env = os.environ | {
        "PLATFORMIO_CORE_DIR": str(ROOT / ".local/platformio"),
        "XDG_CACHE_HOME": str(ROOT / ".local/cache"),
    }
    # Freeze exactly the bytes checked above; never search for or build firmware.
    with tempfile.TemporaryDirectory(prefix="daikin-ota-") as directory:
        image = Path(directory) / "firmware.ota.bin"
        image.write_bytes(data)
        if args.otapw is not None:
            # Use ESPHome's uploader directly, without loading project YAML/secrets.
            returncode, _ = run_ota(address, 3232, args.otapw, image)
        else:
            command = [sys.executable, "-m", "esphome", "upload",
                       str(ROOT / "devices" / f"{TARGETS[name][0]}.yaml"),
                       "--device", address, "--ota-platform", "esphome", "--file", str(image)]
            returncode = subprocess.run(command, cwd=ROOT, env=env).returncode
    if returncode:
        raise SystemExit(returncode)
    print("OTA upload completed. Check the device in HA after it restarts.")


if __name__ == "__main__":
    main()

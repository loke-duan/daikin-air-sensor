"""Extend the installed ESPHome native page, without modifying upstream files."""
import base64
import gzip
import hashlib
from html import escape
from pathlib import Path
import re

import esphome


def build_page(key, version):
    source = (Path(esphome.__file__).parent / "components/captive_portal/captive_index.h").read_text()
    match = re.search(r"constexpr uint8_t INDEX_GZ\[\].*?=\s*\{(.*?)\};", source, re.S)
    if not match:
        raise ValueError("Native captive portal gzip asset not found; review ESPHome compatibility")
    page = gzip.decompress(bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", match[1]))).decode()
    marker = "<h1>OTA Update</h1>"
    if page.count(marker) != 1:
        raise ValueError("Native OTA section changed; review portal layout before building")
    # The existing Wi-Fi/OTA separator precedes marker. Add the key, another
    # separator, then the original OTA form. No wrapper, iframe or explanation.
    section = ('<label for="ha-key">HA 加密密钥（Noise PSK）</label><br>'
               '<input id="ha-key" readonly spellcheck="false" autocomplete="off" value="'
               + escape(str(key), quote=True) + '"><br><br><hr><br>'
               '<h1>OTA Update <small>' + escape(str(version)) + '</small></h1>')
    page = page.replace(marker, section)
    # Preserve browser zoom while retaining the native visual layout.
    page = page.replace(',user-scalable=no', '')
    scripts = re.findall(r"<script\b[^>]*>(.*?)</script>", page, re.S)
    if len(scripts) != 1:
        raise ValueError("Native portal scripts changed; review CSP hashes before building")
    script_hash = base64.b64encode(hashlib.sha256(scripts[0].encode()).digest()).decode()
    return gzip.compress(page.encode(), mtime=0), script_hash

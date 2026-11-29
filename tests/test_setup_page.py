"""Exercise native portal extension with changed keys and versions."""
import base64
import gzip
import hashlib
import importlib.util
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("setup_page", ROOT / "components/daikin_setup_info/page.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def test_page_uses_current_key_and_version_and_keeps_native_forms():
    old_key = base64.b64encode(bytes(range(32))).decode()
    new_key = base64.b64encode(bytes(reversed(range(32)))).decode()
    first, _ = module.build_page(old_key, "0.1.9-dev")
    second, script_hash = module.build_page(new_key, "0.1.10-dev")
    first, second = gzip.decompress(first).decode(), gzip.decompress(second).decode()
    assert old_key in first and new_key not in first
    assert new_key in second and old_key not in second
    assert "0.1.10-dev" in second and "0.1.9-dev" not in second
    assert second.index("action=/wifisave") < second.index('id="ha-key"') < second.index("action=/update")
    assert '<label for="ha-key">HA 加密密钥（Noise PSK）</label>' in second
    assert "<iframe" not in second and "固件升级" not in second
    assert 'fetch(`/config.json`)' in second
    script = re.search(r"<script\b[^>]*>(.*?)</script>", second, re.S)[1]
    assert script_hash == base64.b64encode(hashlib.sha256(script.encode()).digest()).decode()


def test_page_escapes_injected_values():
    page, _ = module.build_page('\"><script>bad()</script>', '<new>')
    page = gzip.decompress(page).decode()
    assert "<script>bad()" not in page
    assert "&lt;new&gt;" in page

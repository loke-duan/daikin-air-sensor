"""Exercise password-only OTA without network access or private credentials."""
import importlib.util
from pathlib import Path
import struct
import sys
from types import SimpleNamespace

import pytest


@pytest.fixture
def ota_tool(monkeypatch, tmp_path):
    spec = importlib.util.spec_from_file_location(
        "ota_tool", Path(__file__).resolve().parents[1] / "tools/ota.py"
    )
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    monkeypatch.setattr(module, "ROOT", tmp_path)
    data = bytearray(288)
    data[0] = 0xE9
    data[3] = 0x20
    struct.pack_into("<I", data, 32, 0xABCD5432)
    data[80:89] = b"daikin-g1"
    image = tmp_path / "firmware.bin"
    image.write_bytes(data)
    monkeypatch.setattr(sys, "argv", ["ota.py", "--device", "daikin-g1.local",
                                      "--firmware", str(image)])
    # Unexpected API or configuration uploads must fail before any network I/O.
    def unexpected(*args, **kwargs):
        pytest.fail("Unexpected API identity check or configuration upload")
    monkeypatch.setattr(module, "identify", unexpected)
    monkeypatch.setattr(module.subprocess, "run", unexpected)
    monkeypatch.setattr(module, "run_ota", unexpected)
    return module, image


@pytest.mark.parametrize("secrets_text", [None, "ota_password: different\n", "[invalid YAML"])
@pytest.mark.parametrize("password", ["manual-password", ""])
def test_manual_password_ignores_secrets(ota_tool, monkeypatch, capsys, secrets_text, password):
    tool, image = ota_tool
    if secrets_text is not None:
        (tool.ROOT / "devices").mkdir()
        (tool.ROOT / "devices/secrets.yaml").write_text(secrets_text)
    sys.argv.extend(["--otapw", password])
    calls = []

    def upload(address, port, actual_password, frozen):
        assert frozen.read_bytes() == image.read_bytes()
        calls.append((address, port, actual_password, frozen))
        return 0, address

    monkeypatch.setattr(tool, "run_ota", upload)
    tool.main()
    assert len(calls) == 1
    assert calls[0][:3] == ("daikin-g1.local", 3232, password)
    assert not calls[0][3].exists()
    output = capsys.readouterr().out
    assert "identity verification skipped" in output
    if password:
        assert password not in output


def test_default_keeps_identity_check_and_config_upload(ota_tool, monkeypatch):
    tool, _ = ota_tool
    (tool.ROOT / "devices").mkdir()
    (tool.ROOT / "devices/secrets.yaml").write_text(
        "api_encryption_key: test-key\nota_password: test-password\n"
    )
    calls = []

    async def identify(*args):
        calls.append(args)

    def upload(command, **kwargs):
        assert calls == [("daikin-g1.local", "test-key", "daikin-g1")]
        assert command[:4] == [sys.executable, "-m", "esphome", "upload"]
        assert command[4] == str(tool.ROOT / "devices/g1.yaml")
        assert Path(command[-1]).read_bytes() == (tool.ROOT / "firmware.bin").read_bytes()
        return SimpleNamespace(returncode=0)

    monkeypatch.setattr(tool, "identify", identify)
    monkeypatch.setattr(tool.subprocess, "run", upload)
    tool.main()


def test_missing_secrets_suggests_manual_password(ota_tool, capsys):
    tool, _ = ota_tool
    with pytest.raises(SystemExit) as error:
        tool.main()
    assert error.value.code == 2
    assert "provide --otapw" in capsys.readouterr().err


def test_upload_failure_propagates(ota_tool, monkeypatch, capsys):
    tool, _ = ota_tool
    sys.argv.extend(["--otapw", "manual-password"])
    monkeypatch.setattr(tool, "run_ota", lambda *args: (1, None))
    with pytest.raises(SystemExit) as error:
        tool.main()
    assert error.value.code == 1
    assert "OTA upload completed" not in capsys.readouterr().out


def test_invalid_firmware_stops_manual_upload(ota_tool):
    tool, image = ota_tool
    image.write_bytes(b"not an OTA application")
    sys.argv.extend(["--otapw", "manual-password"])
    with pytest.raises(SystemExit) as error:
        tool.main()
    assert error.value.code == 2

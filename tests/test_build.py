"""Build secrets selection without compiling or accessing private credentials."""
import importlib.util
from pathlib import Path
import subprocess
import sys

import pytest


@pytest.fixture
def build_tool(monkeypatch, tmp_path):
    spec = importlib.util.spec_from_file_location(
        "build_tool", Path(__file__).resolve().parents[1] / "tools/build.py"
    )
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    monkeypatch.setattr(module, "ROOT", tmp_path)
    (tmp_path / "devices").mkdir()
    monkeypatch.chdir(tmp_path)
    return module


def test_default_command_unchanged(build_tool, monkeypatch):
    (build_tool.ROOT / "devices/secrets.yaml").write_text("unused: private\n")
    calls = []
    monkeypatch.setattr(build_tool.subprocess, "run", lambda command, **kw: calls.append(command))
    monkeypatch.setattr(sys, "argv", ["build.py", "g1", "--config-only"])
    build_tool.main()
    assert calls == [[sys.executable, "-m", "esphome", "config",
                      str(build_tool.ROOT / "devices/g1.yaml")]]


@pytest.mark.parametrize("absolute", [False, True])
def test_selected_secrets_resolve_in_packages(build_tool, monkeypatch, absolute):
    devices = build_tool.ROOT / "devices"
    (devices / "secrets.yaml").write_text("marker: private\n")
    selected = build_tool.ROOT / "release.yaml"
    selected.write_text("marker: public\n")
    package = build_tool.ROOT / "package.yaml"
    package.write_text("value: !secret marker\n")
    config = devices / "g1.yaml"
    config.write_text("nested: !include ../package.yaml\n")
    calls = []
    monkeypatch.setattr(build_tool.subprocess, "run", lambda command, **kw: calls.append(command))
    path_arg = str(selected) if absolute else "release.yaml"
    monkeypatch.setattr(sys, "argv", ["build.py", "all", "--config-only", "--secrets", path_arg])
    build_tool.main()
    assert len(calls) == 3
    assert all(command[3] == str(selected) for command in calls)
    # Exercise the exact child bootstrap, replacing only ESPHome's entry point
    # with a small real YAML load so no firmware is compiled.
    bootstrap = calls[0][2].replace(
        "runpy.run_module('esphome', run_name='__main__')",
        "from esphome.core import CORE; CORE.config_path = __import__('pathlib').Path(sys.argv[-1]); "
        "assert yaml_util.load_yaml(CORE.config_path)['nested'].load()['value'] == 'public'",
    )
    subprocess.check_call([sys.executable, "-c", bootstrap, *calls[0][3:]])
    assert (devices / "secrets.yaml").read_text() == "marker: private\n"


def test_missing_selected_file_fails(build_tool, monkeypatch):
    (build_tool.ROOT / "devices/secrets.yaml").write_text("marker: private\n")
    monkeypatch.setattr(sys, "argv", ["build.py", "g1", "--secrets", "missing.yaml"])
    with pytest.raises(SystemExit) as error:
        build_tool.main()
    assert error.value.code == 2


def test_compile_and_export_use_selected_file_without_default(build_tool, monkeypatch):
    selected = build_tool.ROOT / "release.yaml"
    selected.write_text("marker: public\n")
    commands, exports = [], []
    monkeypatch.setattr(build_tool.subprocess, "run", lambda command, **kw: commands.append(command))
    monkeypatch.setattr(build_tool, "export_firmware", lambda *args: exports.append(args))
    monkeypatch.setattr(sys, "argv", ["build.py", "g1", "--secrets", str(selected)])
    build_tool.main()
    assert commands[0][-2] == "compile"
    assert exports == [(build_tool.ROOT / "devices/g1.yaml", selected)]


def test_export_restores_secrets_after_failure(build_tool, monkeypatch):
    from esphome import config, yaml_util

    original = yaml_util.SECRET_YAML
    selected = build_tool.ROOT / "release.yaml"

    def fail(_):
        assert yaml_util.SECRET_YAML == str(selected)
        raise RuntimeError("metadata unavailable")

    monkeypatch.setattr(config, "read_config", fail)
    with pytest.raises(RuntimeError, match="metadata unavailable"):
        build_tool.export_firmware(build_tool.ROOT / "devices/g1.yaml", selected)
    assert yaml_util.SECRET_YAML == original

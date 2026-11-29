"""Validate actual device packages using isolated, non-secret test credentials."""
import base64
from pathlib import Path

import pytest
from esphome.config import read_config
from esphome.core import CORE

ROOT = Path(__file__).resolve().parents[1]


@pytest.fixture
def device_config(tmp_path):
    devices = tmp_path / 'devices'
    devices.mkdir()
    for directory in ('packages', 'components', 'partitions'):
        (tmp_path / directory).symlink_to(ROOT / directory, target_is_directory=True)
    secrets = (ROOT / 'devices/secrets.example.yaml').read_text()
    secrets = secrets.replace('AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=', base64.b64encode(bytes(range(32))).decode())
    (devices / 'secrets.yaml').write_text(secrets)

    def load(model):
        path = devices / f'{model}.yaml'
        path.write_text((ROOT / 'devices' / path.name).read_text())
        CORE.reset()
        CORE.config_path = path
        config = read_config({})
        assert config is not None
        return config

    try:
        yield load
    finally:
        CORE.reset()

import importlib
from pathlib import Path
import sys

import pytest
from esphome import config_validation as cv
from esphome.core import CORE

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'components'))
cm = importlib.import_module('daikin_cm1106.sensor')
pm = importlib.import_module('daikin_pm.sensor')

def validate(module, data):
    CORE.reset()
    return module.CONFIG_SCHEMA(data)

@pytest.fixture(autouse=True)
def reset_core():
    CORE.reset()
    yield
    CORE.reset()

def test_cm_requires_explicit_protocol():
    with pytest.raises(cv.Invalid):
        validate(cm, {'co2': {'name': 'CO2'}})
    result = validate(cm, {'protocol': 'legacy_reserved', 'co2': {'name': 'CO2'}})
    assert result['protocol'] == 'legacy_reserved'
    with pytest.raises(cv.Invalid):
        validate(cm, {'protocol': 'guess', 'co2': {'name': 'CO2'}})

def test_pm_type_is_not_guessed():
    fields = {'pm_2_5': {'name': 'PM2.5'}, 'pm_10_0': {'name': 'PM10'}}
    with pytest.raises(cv.Invalid):
        validate(pm, fields)
    assert validate(pm, fields | {'type': 'pm2105'})['type'] == 'PM2105'
    with pytest.raises(cv.Invalid):
        validate(pm, fields | {'type': 'PM1006'})

@pytest.mark.parametrize('field', ['warmup_time', 'stale_after', 'update_interval'])
def test_nonpositive_timing_rejected(field):
    with pytest.raises(cv.Invalid):
        validate(pm, {'type': 'PM2005', 'pm_2_5': {'name': 'PM2.5'}, 'pm_10_0': {'name': 'PM10'}, field: '0s'})

@pytest.mark.parametrize('settings', [
    {'response_timeout': '5s'},
    {'stale_after': '5s'},
    {'warmup_time': '30d'},
])
def test_cm_timing_relationships(settings):
    with pytest.raises(cv.Invalid):
        validate(cm, {'protocol': 'legacy_reserved', 'co2': {'name': 'CO2'}} | settings)

def test_pm_polling_must_observe_cycles():
    with pytest.raises(cv.Invalid):
        validate(pm, {'type': 'PM2005', 'pm_2_5': {'name': 'PM2.5'}, 'pm_10_0': {'name': 'PM10'}, 'update_interval': '60s'})

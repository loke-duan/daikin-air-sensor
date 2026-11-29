"""Validation/code generation only: no C++ compiler or device connection."""
import pytest
from esphome.__main__ import generate_cpp_contents
from esphome.core import CORE


@pytest.mark.parametrize("model", ["g2-pm2105", "g2-pm2005"])
def test_g2_baseline_entities_and_codegen(device_config, model):
    config = device_config(model)
    driver = next(s for s in config["sensor"] if s["platform"] == "daikin_sgp30")
    assert not any(s["platform"] == "sgp30" for s in config["sensor"])
    assert driver["update_interval"].total_milliseconds == 1000
    assert config["time"][0]["platform"] == "homeassistant"
    for key in ("baseline_age", "baseline_status", "baseline_ready"):
        assert driver[key]["entity_category"] == "diagnostic"
        assert not driver[key]["disabled_by_default"]
    assert driver["tvoc"]["name"] == "TVOC"
    assert str(driver["tvoc"]["id"]) == "tvoc"
    CORE.config = config
    generate_cpp_contents(config)
    cpp = CORE.cpp_main_section
    assert "daikin_sgp30::DaikinSGP30" in CORE.cpp_global_section
    assert "set_clock(g2_baseline_clock)" in cpp
    assert "set_baseline_status(" in cpp
    assert "set_baseline_ready(" in cpp
    assert "set_baseline_age(" in cpp


def test_g1_has_no_new_clock_or_sgp30(device_config):
    config = device_config("g1")
    assert "time" not in config
    assert not any(s["platform"] == "daikin_sgp30" for s in config["sensor"])

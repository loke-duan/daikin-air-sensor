"""Shared provisioning must retain each model's wiring and connection policy."""
import pytest


@pytest.mark.parametrize('model,button_pin', [('g1', 19), ('g2-pm2105', 34), ('g2-pm2005', 34)])
def test_device_provisioning_policy_and_wiring(device_config, model, button_pin):
    config = device_config(model)
    wifi = config['wifi']
    assert not wifi.get('networks')
    assert wifi['post_connect_roaming'] is False
    assert str(wifi['ap']['ap_timeout']) == '30s'
    assert wifi['ap']['password'] == '12345678'
    assert 'daikin_setup_info' in config
    components = {name for source in config['external_components'] for name in source['components']}
    assert {'daikin_wifi_reset', 'daikin_setup_info'} <= components
    assert [b['name'] for b in config['button']] == ['Restart']
    button = next(b for b in config['binary_sensor'] if b['platform'] == 'gpio')
    assert str(button['id']) == f'physical_button_gpio{button_pin}_level'
    assert button['internal'] and button['trigger_on_initial_state']
    assert button['pin']['number'] == button_pin
    assert button['pin']['mode']['input']
    assert not button['pin']['mode']['pullup']
    assert not button['pin']['mode']['pulldown']
    assert str(button['filters'][0]['delayed_on_off']) == '30ms'
    lamp = next(o for o in config['output'] if str(o['id']) == 'wifi_indicator_output')
    assert lamp['pin']['number'] == 25
    assert not lamp['pin']['inverted']
    assert config['daikin_wifi_reset']['button_pressed_level'] is False

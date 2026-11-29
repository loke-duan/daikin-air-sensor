"""Same hardware; original corrections opt in only on G1/G2-PM2105."""
from copy import deepcopy

from esphome.yaml_util import dump


def test_g2_variants_share_hardware_not_compensation(device_config):
    configs = []
    for model, device_name, pm_type in (
        ('g2-pm2105', 'daikin-g2-pm2105', 'PM2105'),
        ('g2-pm2005', 'daikin-g2-pm2005', 'PM2005'),
    ):
        config = device_config(model)
        assert config['esphome']['name'] == device_name
        assert next(s for s in config['sensor'] if s['platform'] == 'daikin_pm')['type'] == pm_type
        assert not config.get('select')
        stock = model == 'g2-pm2105'
        switch = next(s for s in config['switch'] if str(s['id']) == 'voc_indicator_enabled')
        assert switch['name'] == ('TVOC Stock Indicator' if stock else 'TVOC Indicator')
        threshold_id = 'tvoc_stock_estimate_indicator_threshold' if stock else 'voc_indicator_threshold'
        threshold = next(n for n in config['number'] if str(n['id']) == threshold_id)
        assert threshold['name'] == ('TVOC Stock' if stock else 'VOC')
        assert threshold['unit_of_measurement'] == ('mg/m³' if stock else 'ppb')
        assert threshold['initial_value'] == (0.58 if stock else 300)
        assert threshold['max_value'] == (2 if stock else 65535)
        assert threshold['step'] == (0.01 if stock else 1)
        source = 'tvoc_stock_estimate' if stock else 'tvoc'
        assert f'id({source}).state' in dump(config['interval'])
        hardware = deepcopy({k: config[k] for k in ['uart','i2c','number','switch','output','wifi','button']})
        # Only the VOC controls differ with the selected stock algorithm.
        hardware['switch'] = [s for s in hardware['switch'] if str(s['id']) != 'voc_indicator_enabled']
        hardware['number'] = [n for n in hardware['number'] if str(n['id']) != threshold_id]
        configs.append(dump(hardware).replace(device_name, 'G2_DEVICE'))
        climate = next(s for s in config['sensor'] if s['platform'] == 'hdc1080')
        expected = model == 'g2-pm2105'
        assert any('lambda' in f for f in climate['temperature']['filters']) == expected
        assert ('TVOC Stock' in [s.get('name') for s in config['sensor']]) == expected
        assert config['esphome']['project']['version'] == '0.2.2-alpha.1'
        if expected:
            for field in ['temperature','humidity']:
                assert 'timeout' in climate[field]['filters'][-1]
                assert 'return {}' in climate[field]['filters'][-2]['lambda'].value
    assert configs[0] == configs[1]


def test_g1_stock_keeps_voltage_and_relative_score(device_config):
    c = device_config('g1')
    names = [s.get('name') for s in c['sensor']]
    assert all(name in names for name in ['Air Quality Voltage','VOC Relative Score','VOC Level'])
    level = next(s for s in c['sensor'] if s.get('name') == 'VOC Level')
    assert level.get('unit_of_measurement','') == ''
    assert level.get('device_class','') == ''
    assert c['esphome']['project']['version'] == '0.2.2-alpha.1'

    threshold = next(n for n in c['number'] if str(n['id']) == 'voc_stock_level_indicator_threshold')
    assert threshold['name'] == 'VOC Level'
    assert threshold['unit_of_measurement'] == ''
    assert threshold['initial_value'] == 2
    assert threshold['max_value'] == 4
    assert threshold['step'] == 1
    assert 'id(voc_stock_level).state' in dump(c['interval'])

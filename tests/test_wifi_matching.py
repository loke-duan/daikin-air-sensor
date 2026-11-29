"""Exercise the installed native scan matcher with the project's named-only policy."""
from pathlib import Path
import os
import subprocess
import sys
import esphome
import pytest

ROOT = Path(__file__).resolve().parents[1]


@pytest.mark.parametrize('model', ['g1', 'g2-pm2105', 'g2-pm2005'])
def test_native_initial_callback_arms_first_hold(tmp_path, device_config, model):
    config = device_config(model)
    assert not any(b.get('name') == 'Reset WiFi' for b in config.get('button', []))
    assert config['daikin_wifi_reset']['button_pressed_level'] is False
    button = next(b for b in config['binary_sensor'] if b['platform'] == 'gpio')
    initial = button.get('trigger_on_initial_state', False)
    source = (Path(esphome.__file__).parent / 'core/entity_base.h').read_text()
    start = source.index('template<typename T> class StatefulEntityBase')
    native = source[start:source.index('\n};', start) + 3]
    fixture = r'''
#include <optional>
#include <functional>
#include <vector>
#include <utility>
#include <cassert>
#include "components/daikin_wifi_reset/control_logic.h"
using std::optional; using std::nullopt;
struct EntityBase {
  struct {bool has_state=false;} flags_;
  bool has_state() const {return flags_.has_state;}
};
template<class> struct LazyCallbackManager;
template<class... Args> struct LazyCallbackManager<void(Args...)> {
  std::vector<std::function<void(Args...)>> callbacks;
  template<class F> void add(F f) {callbacks.emplace_back(f);}
  bool empty() const {return callbacks.empty();}
  void call(Args... args) {for(auto &f:callbacks) f(args...);}
};
NATIVE
struct Sensor:StatefulEntityBase<bool> {
  bool state=false,initial;
  explicit Sensor(bool value):initial(value){}
  const bool &get_state() const override {return state;}
  bool get_trigger_on_initial_state() const override {return initial;}
  void set_state_value(const bool &value) override {state=value;}
  void publish(bool value) {set_new_state(value);}
};
int main() {
  using esphome::daikin_wifi_reset::ButtonHold;
  // Actual upstream callback dispatch reproduces the old first-press failure.
  Sensor old(false);ButtonHold previous;previous.set_pressed_level(false);
  old.add_on_state_callback([&](bool x){previous.observe(x);});
  old.publish(true);assert(!previous.poll(0));
  old.publish(false);assert(!previous.poll(100));assert(!previous.poll(5100));
  old.publish(true);previous.poll(5200);
  old.publish(false);previous.poll(5300);assert(previous.poll(10300));
  Sensor fixed(INITIAL);ButtonHold current;current.set_pressed_level(false);
  fixed.add_on_state_callback([&](bool x){current.observe(x);});
  fixed.publish(true);assert(!current.poll(0));
  fixed.publish(false);assert(!current.poll(100));
  assert(!current.poll(5099));assert(current.poll(5100));assert(!current.poll(8000));
  Sensor held(INITIAL);ButtonHold guard;guard.set_pressed_level(false);
  held.add_on_state_callback([&](bool x){guard.observe(x);});
  held.publish(false);assert(!guard.poll(0));assert(!guard.poll(6000));
  held.publish(true);guard.poll(6100);
  held.publish(false);guard.poll(6200);assert(guard.poll(11200));
}
'''.replace('NATIVE', native).replace('INITIAL', 'true' if initial else 'false')
    path = tmp_path / 'initial.cpp'
    path.write_text(fixture)
    binary = tmp_path / 'initial'
    env = os.environ | {'ZIG_GLOBAL_CACHE_DIR': str(ROOT / '.local/zig-cache')}
    subprocess.run([sys.executable, '-m', 'ziglang', 'c++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                    f'-I{ROOT}', str(path), '-o', str(binary)], env=env, check=True)
    subprocess.run([str(binary)], check=True)

def test_native_wifi_matcher_never_gets_an_empty_saved_network(tmp_path):
    source = (Path(esphome.__file__).parent / 'components/wifi/wifi_component.cpp').read_text()
    start = source.index('bool WiFiScanResult::matches(')
    body_start = source.index('{', start)
    depth = 1
    end = body_start + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    native_matcher = source[start:end]
    fixture = r'''
#include <array>
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>
#include <cassert>
#include "components/daikin_wifi_reset/control_logic.h"
namespace esphome::wifi {
using BSSID = std::array<unsigned char,6>;
struct WiFiAP {
  std::string ssid_,password_;
  bool get_hidden() const {return false;}
  bool has_bssid() const {return false;}
  BSSID get_bssid() const {return {};}
  bool has_channel() const {return false;}
  unsigned char get_channel() const {return 1;}
};
struct WiFiScanResult {
  std::string ssid_;
  bool with_auth_,is_hidden_=false;
  BSSID bssid_{};
  unsigned char channel_=1;
  bool matches(const WiFiAP &config) const;
};
NATIVE_MATCHER
}
struct Saved { char ssid[33]{};char password[65]{}; };
int main() {
  using namespace esphome::wifi;
  using esphome::daikin_wifi_reset::has_named_network;
  WiFiScanResult neighbor{"unconfigured-open",false};
  WiFiScanResult wrong_locked{"other-secured",true};
  WiFiScanResult home{"home",true};
  WiFiAP wildcard;
  assert(neighbor.matches(wildcard)); // Reproduce 0.1.7: native empty SSID matches unrelated open AP.
  Saved empty{};
  std::vector<WiFiAP> configured;
  if(has_named_network(empty)) configured.push_back({empty.ssid,empty.password});
  assert(configured.empty());
  for(const auto &scan: {neighbor,wrong_locked,home})
    assert(std::none_of(configured.begin(),configured.end(),[&](const WiFiAP &ap){return scan.matches(ap);}));
  Saved saved{};std::strcpy(saved.ssid,"home");std::strcpy(saved.password,"secret");
  assert(has_named_network(saved));
  WiFiAP target{saved.ssid,saved.password};
  assert(home.matches(target) && !neighbor.matches(target) && !wrong_locked.matches(target));
  assert((!WiFiScanResult{"home",false}.matches(target)));
  WiFiAP explicit_open{"chosen-open",""};
  assert(!neighbor.matches(explicit_open));
  assert((WiFiScanResult{"chosen-open",false}.matches(explicit_open)));
}
'''.replace('NATIVE_MATCHER', native_matcher)
    path = tmp_path/'native_matcher.cpp'
    path.write_text(fixture)
    executable = tmp_path/'native_matcher'
    env = os.environ | {'ZIG_GLOBAL_CACHE_DIR': str(ROOT/'.local/zig-cache')}
    subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17','-Wall','-Wextra','-Werror',f'-I{ROOT}',str(path),'-o',str(executable)],env=env,check=True)
    subprocess.run([str(executable)],check=True)

#include "components/daikin_wifi_reset/control_logic.h"
#include <cassert>
#include <cstdint>
#include <map>
#include <cstring>
#include <string>
using namespace esphome::daikin_wifi_reset;
struct Record { char ssid[33]; char password[65]; };
struct Store {
  std::map<uint32_t,Record> values;
  bool save_ok=true,sync_ok=true,load_ok=true;
  unsigned saves=0,factories=0;
  struct Pref {
    Store *store;uint32_t key;
    bool save(const Record *r) {store->saves++; if(!store->save_ok)return false;store->values[key]=*r;return true;}
    bool load(Record *r) {if(!store->load_ok || store->values.find(key)==store->values.end())return false;*r=store->values[key];return true;}
  };
  template<typename T> Pref make_preference(uint32_t key,bool flash) {static_assert(sizeof(T)==98);assert(flash);factories++;return {this,key};}
  bool sync() {return sync_ok;}
};
int main() {
  HoldFiveSeconds hold;
  // Held at boot never triggers until first release. Short/repeated taps do not accumulate.
  assert(!hold.update(true,0)); assert(!hold.update(true,6000));
  assert(!hold.update(false,6100)); assert(!hold.update(true,7000));
  assert(!hold.update(true,11999));assert(hold.update(true,12000));assert(!hold.update(true,19000));
  hold.update(false,20000);hold.update(true,20100);hold.update(false,24999);
  hold.update(true,25000);assert(!hold.update(true,29999));assert(hold.update(true,30000));
  HoldFiveSeconds wrap;wrap.update(false,0);wrap.update(true,UINT32_MAX-2499);
  assert(!wrap.update(true,2499));assert(wrap.update(true,2500));
  // Regression: one press edge followed by steady low must still trigger.
  ButtonHold button;button.observe(true);assert(!button.poll(0));
  button.set_pressed_level(false);assert(!button.poll(100));
  button.observe(false);assert(!button.poll(1000));
  assert(!button.poll(5999));assert(button.poll(6000));assert(!button.poll(9000));
  button.observe(true);assert(!button.poll(9100));
  button.observe(false);assert(!button.poll(9200));
  button.observe(true);assert(!button.poll(14199)); // Release before five seconds: no action.
  assert(!button.poll(15000));
  ButtonHold boot_held;boot_held.set_pressed_level(false);boot_held.observe(false);
  assert(!boot_held.poll(0) && !boot_held.poll(6000));
  boot_held.observe(true);assert(!boot_held.poll(6100));
  boot_held.observe(false);assert(!boot_held.poll(7000));assert(boot_held.poll(12000));
  Store store;Record a{},b{};std::strcpy(a.ssid,"home");std::strcpy(a.password,"secret");std::strcpy(b.ssid,"unrelated setting");
  store.values[42]=a;store.values[99]=b;
  assert(clear_wifi_record<Record>(&store,42));
  Record empty{};assert(!std::memcmp(&store.values[42],&empty,sizeof(empty)));
  assert(!std::memcmp(&store.values[99],&b,sizeof(b))); // No reset of unrelated preferences.
  for(unsigned failure=0;failure<3;++failure) {
    Store failing;failing.save_ok=failure!=0;failing.sync_ok=failure!=1;failing.load_ok=failure!=2;
    ResetSequence flow;
    assert(!flow.request(100,[&](){return clear_wifi_record<Record>(&failing,42);}));
    assert(!flow.active() && !flow.flash_on(100) && !flow.claim_reboot(99999));
  }
  // First adoption chooses the most recent installed build, not a stale mirror.
  Store migration;Record newer{};std::strcpy(newer.ssid,"latest home");
  migration.values[10]=newer;migration.values[30]=a;migration.values[99]=b;
  Record selected{};unsigned erased=0;
  auto erase=[&](){erased++;migration.values.erase(20);return true;};
  assert(prepare_named_wifi_boot_record<Record>(&migration,20,30,10,false,erase,selected));
  assert(!std::memcmp(&migration.values[20],&newer,sizeof(newer)) && erased==0);
  // Later boots trust native portal saves, even if power failed before mirror.
  migration.values[20]=a;
  assert(prepare_named_wifi_boot_record<Record>(&migration,20,30,10,true,erase,selected));
  assert(!std::memcmp(&migration.values[30],&a,sizeof(a)));
  // Reset must remove native empty-SSID record, retaining the empty mirror as a tombstone.
  migration.values[20]=empty;migration.values[30]=empty;
  assert(prepare_named_wifi_boot_record<Record>(&migration,20,30,10,true,erase,selected));
  assert(erased==1 && migration.values.find(20)==migration.values.end() && !has_named_network(selected));
  assert(!std::memcmp(&migration.values[30],&empty,sizeof(empty)));
  assert(!std::memcmp(&migration.values[99],&b,sizeof(b)));
  // Legacy credentials cannot resurrect after reset/layout adoption.
  assert(prepare_named_wifi_boot_record<Record>(&migration,20,30,10,true,erase,selected));
  assert(!has_named_network(selected) && migration.values.find(20)==migration.values.end());
  Store absent;Record blank{};
  assert(prepare_named_wifi_boot_record<Record>(&absent,20,30,10,false,[&](){return true;},blank));
  assert(!has_named_network(blank) && absent.values.find(20)==absent.values.end());
  Record malformed{};std::memset(malformed.ssid,'x',sizeof(malformed.ssid));
  assert(!has_named_network(malformed));
  Record explicit_open{};std::strcpy(explicit_open.ssid,"user selected open");
  assert(has_named_network(explicit_open)); // Named, explicit open network is different from wildcard.
  Store erase_failure;assert(!prepare_named_wifi_boot_record<Record>(&erase_failure,20,30,10,true,[](){return false;},blank));
  Store failure;failure.values[10]=a;failure.sync_ok=false;
  assert(!prepare_named_wifi_boot_record<Record>(&failure,20,30,10,false,[](){return true;},blank));
  migration.values[20]=a;migration.values[30]=a;
  auto current_pref=migration.make_preference<Record>(20,true);
  auto stable_pref=migration.make_preference<Record>(30,true);
  const unsigned factories=migration.factories, saved_count=migration.saves;
  for(unsigned i=0;i<100;++i) assert(mirror_wifi_record_cached<Record>(&migration,current_pref,stable_pref));
  assert(migration.factories==factories && migration.saves==saved_count);
  ResetSequence sequence;unsigned clears=0;
  assert(sequence.request(UINT32_MAX-599,[&](){++clears;return true;}));
  assert(!sequence.request(0,[&](){++clears;return true;}) && clears==1);
  assert(sequence.flash_on(UINT32_MAX-599));assert(!sequence.flash_on(UINT32_MAX-399));
  assert(sequence.flash_on(UINT32_MAX-199));assert(!sequence.claim_reboot(599));
  assert(!sequence.flash_on(600));assert(sequence.claim_reboot(600));assert(!sequence.claim_reboot(2000));
}

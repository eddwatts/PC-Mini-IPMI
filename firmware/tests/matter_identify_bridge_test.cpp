#include <cassert>
#include <cstdio>
#include <functional>
#include "../MiniIPMIMatter/IdentifyPolicy.h"
uint32_t fakeNow=100;
uint32_t millis(){return fakeNow;}
#include "../MiniIPMIMatter/MatterIdentifyBridge.h"
struct FakeEndpoint {
  struct Request {bool fromTriggerEffect;};
  Request request={false};
  std::function<bool(bool)> callback;
  void onIdentify(std::function<bool(bool)> f){callback=f;}
  Request getIdentifyRequest()const{return request;}
};
int main(){
  FakeEndpoint power;
  FakeEndpoint status;
  registerMatterIdentify(power);registerMatterIdentify(status);
  assert(power.callback && status.callback);
  // IdentifyTime has a STOP event and a safety cap; independent endpoints
  // identify the same controller, not separate LEDs.
  power.request={false};assert(power.callback(true));
  assert(ipmi::identifyUntilMs.load()==fakeNow+ipmi::IDENTIFY_SESSION_LIMIT_MS);
  fakeNow=101;assert(power.callback(false));assert(ipmi::identifyUntilMs.load()==0);
  status.request={true};fakeNow=200;assert(status.callback(true));
  assert(ipmi::identifyUntilMs.load()==200+ipmi::IDENTIFY_EFFECT_DURATION_MS);
  assert(!ipmi::identifyingAt(ipmi::identifyUntilMs.load(),5200));
  status.callback(false);assert(ipmi::identifyUntilMs.load()==0);
  puts("PASS: Identify hooks on multiple Matter endpoints; one-shot/stop deadlines shared without GPIO operations");
}

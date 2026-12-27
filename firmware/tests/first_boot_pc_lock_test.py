"""Compile the actual loadThermalSettings() function against mocked Preferences.
Fresh namespace creation must unlock; saved locks must survive; failed NVS open
must fail closed. This is a host model, NOT an ESP32 physical validation.
"""
from pathlib import Path
import re,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'MiniIPMIMatter/ThermalRuntime.h').read_text()
match=re.search(r'void loadThermalSettings\(\)\s*\{.*?\n\}',source,re.S)
assert match
real_function=match.group(0)
assert 'prefs.begin("ipmi-thermal",false)' in real_function
cpp=r'''
#include <cassert>
#include <cstring>
#include <cstdio>
#include <cstdint>
#include <map>
#include <string>
using std::string;
namespace ipmi {
  struct PinSettings {};
  struct ThermalSettings {uint32_t marker=7;};
  const char* thermalSettingsError(const ThermalSettings&,const PinSettings&){return nullptr;}
}
static ipmi::PinSettings pinConfig;
static ipmi::ThermalSettings thermalConfig;
static bool thermalLatched=false,manualPcLocked=false,psuTripStorageFailed=false,thermalInputsOk=false;
static bool namespaceExists=false,storageAvailable=true;
static int writes=0,readOnlyAttempts=0;
static std::map<string,bool> saved;
struct Preferences {
  bool opened=false;
  bool begin(const char *name,bool readOnly){
    assert(!strcmp(name,"ipmi-thermal"));
    if(!storageAvailable)return false;
    if(readOnly)++readOnlyAttempts;
    if(readOnly && !namespaceExists)return false;
    namespaceExists=true;opened=true;return true;
  }
  size_t getBytesLength(const char*){assert(opened);return 0;}
  size_t getBytes(const char*,void*,size_t){assert(opened);return 0;}
  bool getBool(const char*key,bool fallback){assert(opened);auto it=saved.find(key);return it==saved.end()?fallback:it->second;}
  void end(){assert(opened);opened=false;}
};
'''+real_function+r'''
void reset(){namespaceExists=false;storageAvailable=true;saved.clear();writes=0;readOnlyAttempts=0;
    thermalLatched=manualPcLocked=psuTripStorageFailed=thermalInputsOk=false;thermalConfig={};}
int main(){
 reset();loadThermalSettings();
 assert(namespaceExists && !manualPcLocked && !thermalLatched && !psuTripStorageFailed && thermalInputsOk && readOnlyAttempts==0);
 // A second boot must leave the default state unchanged.
 loadThermalSettings();assert(!manualPcLocked && !thermalLatched && !psuTripStorageFailed);
 // A persisted manual PC lock must remain active.
 saved["manualLock"]=true;loadThermalSettings();assert(manualPcLocked && !psuTripStorageFailed);
 saved["manualLock"]=false;saved["latched"]=true;loadThermalSettings();assert(!manualPcLocked && thermalLatched);
 // An old existing namespace with missing manualLock must remain supported.
 saved.clear();loadThermalSettings();assert(!manualPcLocked && !thermalLatched);
 // A genuine failed storage open must still trigger the protective trip.
 storageAvailable=false;psuTripStorageFailed=false;loadThermalSettings();assert(psuTripStorageFailed);
 puts("PASS: fresh NVS creates namespace unlocked; persisted lock and thermal latch restored; storage errors fail closed");
}
'''
with tempfile.TemporaryDirectory() as d:
    src=Path(d)/'test.cpp';binary=Path(d)/'test';src.write_text(cpp)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',str(src),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)

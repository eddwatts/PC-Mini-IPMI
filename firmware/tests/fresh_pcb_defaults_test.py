from pathlib import Path
import re,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'MiniIPMIMatter/MiniIPMIMatter.ino').read_text()
actual=re.search(r'bool freshPinInstallation\(\) \{.*?\n\}',source,re.S).group(0)
cpp=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
using nvs_handle_t=int;using esp_err_t=int;
enum {ESP_OK=0,ESP_ERR_NVS_NOT_FOUND=1,ESP_ERR_NVS_OTHER=2,NVS_READONLY=3};
const char *present=nullptr;bool fail=false;int closed=0;
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *h){assert(mode==NVS_READONLY);
    if(fail)return ESP_ERR_NVS_OTHER;
    if(present&&!strcmp(ns,present)){*h=1;return ESP_OK;}
    return ESP_ERR_NVS_NOT_FOUND;}
void nvs_close(nvs_handle_t){++closed;}
'''+actual+r'''
int main(){assert(freshPinInstallation());
    const char *names[]={"ipmi-pins","ipmi-network","ipmi-thermal","ipmi-matter","ipmi-colours","ipmi-history"};
    for(auto ns:names){present=ns;assert(!freshPinInstallation());}
    assert(closed==6);present=nullptr;fail=true;assert(!freshPinInstallation());
    puts("PASS: fresh PCB auto-default only when all prior IPMI namespaces are provably absent; NVS errors fail safe");
}
'''
with tempfile.TemporaryDirectory() as d:
    src=Path(d)/'test.cpp';bin=Path(d)/'test';src.write_text(cpp)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',str(src),'-o',str(bin)],check=True)
    subprocess.run([str(bin)],check=True)

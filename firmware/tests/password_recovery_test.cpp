#include <cassert>
#include <cstring>
#include <cstdio>
#include "../MiniIPMIMatter/PasswordRecovery.h"

int main(){
    using namespace ipmi;
    PasswordResetChallenge c;
    assert(!c.consume(100,"ABCDEF23"));
    c.begin(0xfffffff0U,"ABCDEF23");
    assert(c.active);
    assert(c.consume(0x00000004U,"ABCDEF23")); // millis rollover
    assert(!c.active);
    c.begin(123,"ABCDEF23");
    assert(!c.consume(125,"wrong"));
    assert(!c.consume(126,"ABCDEF23")); // one attempt
    c.begin(0,"ABCDEF23");
    assert(!c.consume(PASSWORD_RESET_WINDOW_MS,"ABCDEF23"));
    c.begin(1,"ABCDEF23");c.cancel();assert(!c.consume(2,"ABCDEF23"));
    c.begin(10,"ABCDEF23");assert(c.consume(10+PASSWORD_RESET_WINDOW_MS-1,"ABCDEF23"));
    NamedNetworkSettings n;
    assert(!packNetworkRecord(n,"Home WiFi","12345678","home-user","old-password-with-length","Desk PC"));
    const auto previous=n;
    assert(!replaceDashboardPassword(n,"ABCD2345EFGH6789JKLM"));
    assert(!strcmp(n.network.webPassword,"ABCD2345EFGH6789JKLM"));
    assert(!strcmp(n.network.ssid,previous.network.ssid));
    assert(!strcmp(n.network.wifiPassword,previous.network.wifiPassword));
    assert(!strcmp(n.network.webUsername,previous.network.webUsername));
    assert(!strcmp(n.deviceName,previous.deviceName));
    assert(n.network.magic==previous.network.magic);
    assert(!validateNamedNetwork(n));
    n=previous;
    assert(replaceDashboardPassword(n,"short"));
    assert(!memcmp(&n,&previous,sizeof(n))); // invalid password never mutates
    n.magic=0;
    assert(replaceDashboardPassword(n,"ABCD2345EFGH6789JKLM"));
    puts("PASS: USB reset challenge, timeout/wraparound, single attempt, password-only NVS changes");
}

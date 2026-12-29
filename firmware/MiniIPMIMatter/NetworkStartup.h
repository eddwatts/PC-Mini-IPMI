#pragma once
// Arduino creates/caches its station interface before Matter begins, avoiding
// duplicate WIFI_STA_DEF. Matter is deferred to the main loop, after Wi-Fi has
// connected and IPv6 is usable. Disabled boots never start Matter.
bool startNormalNetwork() {
    stationNetworkReady=false;
    WiFi.setHostname(DEVICE_HOSTNAME);
    if(!WiFi.mode(WIFI_STA)) {
        logEvent("Arduino Wi-Fi station initialisation failed; Matter deferred");
        return false;
    }
    stationNetworkReady=true;
#if CONFIG_LWIP_IPV6
    if(matterBootPending())WiFi.enableIPv6(true);
#endif
    if(wifiConfigOk)startWifiAttempt(millis());
    return true;
}

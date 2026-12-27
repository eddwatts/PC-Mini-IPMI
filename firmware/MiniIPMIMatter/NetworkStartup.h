#pragma once
// Arduino must create/cache its station interface before any Matter endpoint
// begins. Otherwise Matter creates WIFI_STA_DEF first, and WiFi.begin() later
// tries to create another interface with that key, causing an ESP-IDF assert.
bool startNormalNetwork() {
    stationNetworkReady=false;
    WiFi.setHostname(DEVICE_HOSTNAME);
    if(!WiFi.mode(WIFI_STA)) {
        logEvent("Arduino Wi-Fi station initialisation failed; Matter deferred");
        return false;
    }
    stationNetworkReady=true;
    if(wifiConfigOk)startWifiAttempt(millis());
    // No connection wait: USB, the dashboard and BLE pairing stay responsive.
    setupMatter();
    return true;
}

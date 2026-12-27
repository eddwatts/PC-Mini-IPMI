#pragma once
#include <stdint.h>
#include <string.h>
#include "DeviceSettings.h"

namespace ipmi {
// This confirmation prevents accidental serial commands, not hostile software
// that already has access to the ESP32's USB CDC port.
constexpr uint32_t PASSWORD_RESET_WINDOW_MS=60000U;
constexpr unsigned PASSWORD_RESET_CODE_LENGTH=8;
constexpr unsigned PASSWORD_RESET_SECRET_LENGTH=20;
constexpr char PASSWORD_RESET_ALPHABET[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
static_assert(sizeof(PASSWORD_RESET_ALPHABET)-1==32,"Recovery alphabet must have 32 characters");

struct PasswordResetChallenge {
    uint32_t issuedAt=0;
    char code[PASSWORD_RESET_CODE_LENGTH+1]{};
    bool active=false;
    void cancel() {memset(code,0,sizeof(code));issuedAt=0;active=false;}
    void begin(uint32_t now,const char *challenge) {
        cancel();
        if(!challenge || strlen(challenge)!=PASSWORD_RESET_CODE_LENGTH)return;
        memcpy(code,challenge,PASSWORD_RESET_CODE_LENGTH);
        issuedAt=now;active=true;
    }
    bool consume(uint32_t now,const char *response) {
        // One try only; expiry is wraparound safe for the 60-second window.
        const bool accepted=active && uint32_t(now-issuedAt)<PASSWORD_RESET_WINDOW_MS &&
            response && strlen(response)==PASSWORD_RESET_CODE_LENGTH &&
            memcmp(code,response,PASSWORD_RESET_CODE_LENGTH)==0;
        cancel();return accepted;
    }
};

// Preserve every setting except the password. The existing record is revalidated
// before the caller is allowed to persist it.
inline const char *replaceDashboardPassword(NamedNetworkSettings &record,const char *replacement) {
    if(const char *error=validateNamedNetwork(record))return error;
    if(!replacement || strlen(replacement)!=PASSWORD_RESET_SECRET_LENGTH)
        return "Recovery password must have the expected length";
    memset(record.network.webPassword,0,sizeof(record.network.webPassword));
    memcpy(record.network.webPassword,replacement,PASSWORD_RESET_SECRET_LENGTH);
    return validateNamedNetwork(record);
}
}

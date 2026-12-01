#pragma once

#include <stdint.h>

// DEVKIT V1 GPIO0, sampled after setup. A low at boot cannot start a hold.
class BootWifiRecovery {
 public:
    bool poll(bool pressed,uint32_t now) {
        if(!sampled_||pressed!=pressed_) {
            sampled_=true;
            pressed_=pressed;
            changed_=now;
        }
        const uint32_t elapsed=now-changed_;
        if(!pressed_) {
            if(elapsed>=40)armed_=true;
            return false;
        }
        if(!armed_||elapsed<10000)return false;
        armed_=false;
        return true;
    }
 private:
    uint32_t changed_=0;
    bool sampled_=false,pressed_=false,armed_=false;
};

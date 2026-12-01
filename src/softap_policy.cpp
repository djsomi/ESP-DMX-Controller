#include "softap_policy.h"
#include <string.h>
#include <stdio.h>
namespace softap_policy {
namespace {
bool text(const char* p,size_t capacity,size_t minimum,size_t maximum) {
    if(!p) return false;
    const auto* end=static_cast<const char*>(memchr(p,0,capacity));
    if(!end || size_t(end-p)<minimum || size_t(end-p)>maximum) return false;
    for(;p!=end;++p) if(static_cast<unsigned char>(*p)<32 || static_cast<unsigned char>(*p)>126) return false;
    return true;
}
}
bool validSsid(const char* p,size_t capacity) {return text(p,capacity,1,32);}
void defaultSsid(char (&out)[33],const char* prefix,const uint8_t mac[6]) {
    snprintf(out,sizeof(out),"%s%02X%02X",prefix,unsigned(mac[4]),unsigned(mac[5]));
}
bool validPassword(const char* p,size_t capacity) {return text(p,capacity,8,63);}
namespace {
template<size_t N>
void factoryPassword(char (&out)[N], const uint8_t mac[6]) {
    static_assert(N>=12,"Factory password needs 11 characters and a terminator");
    snprintf(out,sizeof(out),"espdmx-%02x%02x",unsigned(mac[4]),unsigned(mac[5]));
}
}
bool usesFactoryPassword(const Credentials& config,const uint8_t mac[6]) {
    char expected[12];
    factoryPassword(expected,mac);
    return !strcmp(config.pass,expected);
}
void factory(const uint8_t mac[6],Credentials& c,Profile profile) {
    memset(&c,0,sizeof(c));c.version=2;c.origin=Origin::factory;
    defaultSsid(c.ssid,profile==Profile::lite?lite_prefix:"CoreS3SE-DMX-",mac);
    factoryPassword(c.pass,mac);
}
Decision select(const void* blob,size_t size,bool exists,bool reset,const uint8_t mac[6],Credentials& out,Profile profile) {
    memset(&out,0,sizeof(out));
    if(reset || !exists) {factory(mac,out,profile);return Decision::write_factory;}
    if(!blob) return Decision::invalid;
    if(profile==Profile::core&&size==sizeof(LegacyCredentials)) {
        LegacyCredentials old;memcpy(&old,blob,sizeof(old));
        if(old.version!=1 || !validSsid(old.ssid,sizeof(old.ssid)) || !validPassword(old.pass,sizeof(old.pass))) return Decision::invalid;
        out.version=2;out.origin=Origin::legacy;
        memcpy(out.ssid,old.ssid,sizeof(old.ssid));memcpy(out.pass,old.pass,sizeof(old.pass));
        return Decision::keep; // No origin marker: NEVER automatically replace this blob.
    }
    if(size!=sizeof(Credentials)) return Decision::invalid;
    Credentials current;memcpy(&current,blob,sizeof(current));
    if(current.version!=2 || !validSsid(current.ssid,sizeof(current.ssid)) || !validPassword(current.pass,sizeof(current.pass))) return Decision::invalid;
    if(current.origin==Origin::factory) {
        if(!usesFactoryPassword(current,mac))return Decision::invalid;
        if(profile==Profile::core) {
            char expected[33];defaultSsid(expected,"CoreS3SE-DMX-",mac);
            if(strcmp(current.ssid,expected))return Decision::invalid;
        }
    } else if(current.origin!=Origin::custom) return Decision::invalid;
    if(profile==Profile::lite&&usesFactoryPassword(current,mac))current.origin=Origin::factory;
    out=current;return Decision::keep;
}
bool Stations::contains(const uint8_t mac[6]) const {
    if(!mac)return false;
    for(unsigned i=0;i<count_;++i)if(!memcmp(macs_[i],mac,6))return true;
    return false;
}
bool Stations::connect(const uint8_t mac[6]) {
    if(!mac||contains(mac)||count_==DMX_WIFI_MAX_STATIONS)return false;
    memcpy(macs_[count_++],mac,6);return true;
}
bool Stations::disconnect(const uint8_t mac[6]) {
    if(!mac) return false;
    for(unsigned i=0;i<count_;++i) if(!memcmp(macs_[i],mac,6)) {
        --count_;memcpy(macs_[i],macs_[count_],6);return true;
    }
    return false;
}
void Stations::clear() {count_=0;memset(macs_,0,sizeof(macs_));}
}

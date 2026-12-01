#pragma once
#include "wifi_credential_transaction.h"
#include <nvs.h>

// Opened only by setup/recovery or the network worker. Never from a callback.
class WifiCredentialStore final : public wifi_credentials::Store {
 public:
    explicit WifiCredentialStore(bool write=true, bool lite=false):lite_(lite) {
        error_=nvs_open("dmxwifi",write?NVS_READWRITE:NVS_READONLY,&handle_);
    }
    ~WifiCredentialStore() override {if(handle_)nvs_close(handle_);}
    Read read(const char* key,void* output,size_t capacity,size_t& size) override {
        if(!handle_)return error_==ESP_ERR_NVS_NOT_FOUND?Read::missing:Read::error;
        key=physicalKey(key);
        size=0;auto rc=nvs_get_blob(handle_,key,nullptr,&size);
        if(rc==ESP_ERR_NVS_NOT_FOUND) {
#if defined(DMX_BOARD_ESP32LITE) || defined(DMX_LITE_STORAGE_TEST)
            if(lite_&&!absent(key))return Read::error;
#endif
            return Read::missing;
        }
        if(rc!=ESP_OK||!size||size>capacity){error_=rc==ESP_OK?ESP_ERR_INVALID_SIZE:rc;return Read::error;}
        error_=nvs_get_blob(handle_,key,output,&size);return error_==ESP_OK?Read::found:Read::error;
    }
    bool write(const char* key,const void* data,size_t size) override {
        if(!handle_)return false;
        error_=nvs_set_blob(handle_,physicalKey(key),data,size);if(error_==ESP_OK)error_=nvs_commit(handle_);return error_==ESP_OK;
    }
    bool remove(const char* key) override {
        if(!handle_)return false;
        error_=nvs_erase_key(handle_,physicalKey(key));if(error_==ESP_ERR_NVS_NOT_FOUND)return true;
        if(error_==ESP_OK)error_=nvs_commit(handle_);return error_==ESP_OK;
    }
    esp_err_t error() const {return error_;}
 private:
#if defined(DMX_BOARD_ESP32LITE) || defined(DMX_LITE_STORAGE_TEST)
    bool missing(esp_err_t rc) {
        if(rc==ESP_ERR_NVS_NOT_FOUND)return true;
        error_=rc==ESP_OK?ESP_ERR_NVS_TYPE_MISMATCH:rc;
        return false;
    }
    bool absent(const char* key) {
        // This SDK's blob lookup can report NOT_FOUND for an existing key of
        // another type. Check with nonallocating typed lookups before seeding.
        size_t length=0;
        uint8_t u8;int8_t i8;uint16_t u16;int16_t i16;
        uint32_t u32;int32_t i32;uint64_t u64;int64_t i64;
        return missing(nvs_get_str(handle_,key,nullptr,&length))&&
            missing(nvs_get_u8(handle_,key,&u8))&&missing(nvs_get_i8(handle_,key,&i8))&&
            missing(nvs_get_u16(handle_,key,&u16))&&missing(nvs_get_i16(handle_,key,&i16))&&
            missing(nvs_get_u32(handle_,key,&u32))&&missing(nvs_get_i32(handle_,key,&i32))&&
            missing(nvs_get_u64(handle_,key,&u64))&&missing(nvs_get_i64(handle_,key,&i64));
    }
#endif
    const char* physicalKey(const char* key) const {
        if(lite_) {
            if(!strcmp(key,"ap1"))return "lite_ap";
            if(!strcmp(key,"ap_try"))return "lite_try";
        }
        return key;
    }
    bool lite_;
    nvs_handle_t handle_=0;esp_err_t error_=ESP_OK;
};

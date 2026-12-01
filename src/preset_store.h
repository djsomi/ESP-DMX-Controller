#pragma once

#include <esp32-hal-log.h>
#include <esp_dmx.h>
#include <nvs.h>
#include <string.h>
#include "dmx_controller.h"
#include "preset_archive_store.h"
#include "owner_timing.h"

class PresetArchiveKv final : public preset_archive::Kv {
    nvs_handle_t handle_=0;esp_err_t opened_;esp_err_t* error_;
    static const char* bank(unsigned index){return index?"xbank1":"xbank0";}
    preset_archive::Io io(esp_err_t e){if(e!=ESP_OK&&e!=ESP_ERR_NVS_NOT_FOUND&&error_)*error_=e;if(e==ESP_OK)return preset_archive::Io::ok;if(e==ESP_ERR_NVS_NOT_FOUND)return preset_archive::Io::missing;log_e("preset archive NVS: %s",esp_err_to_name(e));return preset_archive::Io::error;}
 public:
    explicit PresetArchiveKv(bool write=false,esp_err_t* error=nullptr):opened_(nvs_open("dmxpreset",write?NVS_READWRITE:NVS_READONLY,&handle_)),error_(error){if(error_){*error_=ESP_OK;io(opened_);}}
    ~PresetArchiveKv(){if(opened_==ESP_OK)nvs_close(handle_);}
    preset_archive::Io selector(uint8_t& value) override {owner_timing::Scope measure(owner_timing::Phase::nvs_read);return opened_==ESP_OK?io(nvs_get_u8(handle_,"xactive",&value)):io(opened_);}
    bool select(uint8_t value) override {owner_timing::Scope measure(owner_timing::Phase::nvs_write);return opened_==ESP_OK&&io(nvs_set_u8(handle_,"xactive",value))==preset_archive::Io::ok;}
    preset_archive::Io read(unsigned b,uint8_t* out,size_t& size) override {owner_timing::Scope measure(owner_timing::Phase::nvs_read);return opened_==ESP_OK?io(nvs_get_blob(handle_,bank(b),out,&size)):io(opened_);}
    bool write(unsigned b,const uint8_t* data,size_t size) override {owner_timing::Scope measure(owner_timing::Phase::nvs_write);return opened_==ESP_OK&&io(nvs_set_blob(handle_,bank(b),data,size))==preset_archive::Io::ok;}
    bool erase(unsigned b) override {owner_timing::Scope measure(owner_timing::Phase::nvs_write);if(opened_!=ESP_OK)return false;return io(nvs_erase_key(handle_,bank(b)))!=preset_archive::Io::error;}
    bool commit() override {owner_timing::Scope measure(owner_timing::Phase::nvs_commit);return opened_==ESP_OK&&io(nvs_commit(handle_))==preset_archive::Io::ok;}
};

class PresetStore : public DmxPresetStorage {
 public:
    static constexpr uint8_t PRESET_COUNT=8;
    static_assert(DMX_MAX_PACKET_SIZE==packet_size,"Preset packet format must remain 513 bytes");
    using Name=preset_archive::Name;
    bool supportsPresetNames() const override {return true;}
    bool presetNames(preset_archive::Names& names) override {
        PresetArchiveKv kv;
        const auto state=archive_.load(kv);
        if(!readable(state)||!loadLegacyNames())return false;
        for(unsigned slot=0;slot<PRESET_COUNT;++slot)getName(slot,names[slot]);
        return true;
    }
    esp_err_t aliasResult() const {return last_error_;}
    bool rename(uint8_t slot,const char* name,bool& changed) override {
        changed=false;
        if(slot>=PRESET_COUNT||!validPresetRename(name)) {last_error_=ESP_ERR_INVALID_ARG;return false;}
        PresetArchiveKv kv(true,&last_error_);
        if(!readable(archive_.load(kv))||!loadLegacyNames())return false;
        Name previous{};getName(slot,previous);
        if(strcmp(name,previous)==0)return true;
        archive_.name(slot,name);
        changed=archive_.publish(kv,{})==preset_archive::Commit::ok;
        return changed;
    }
    bool noSpace() const override {return last_error_==ESP_ERR_NVS_NOT_ENOUGH_SPACE;}
    SlotState captureCollection(preset_archive::Collection& out) override {
        PresetArchiveKv kv;const auto state=archive_.load(kv);
        if(state==preset_archive::Store::State::corrupt)return SlotState::corrupt;
        if(state==preset_archive::Store::State::error)return SlotState::error;
        if(!loadLegacyNames())return SlotState::error;
        out.present=archive_.mask();out.named=true;
        for(unsigned slot=0;slot<PRESET_COUNT;++slot)getName(slot,out.names[slot]);
        for(unsigned i=0;i<PRESET_COUNT;++i)if(out.present&(1U<<i))memcpy(out.values[i],archive_.values(i),512);
        return SlotState::valid;
    }
    bool save(uint8_t slot,const uint8_t* packet) override {
        if(slot>=PRESET_COUNT||!packet)return false;
        PresetArchiveKv kv(true,&last_error_);const auto state=archive_.load(kv);
        if(state!=preset_archive::Store::State::active&&state!=preset_archive::Store::State::empty)return false;
        if((archive_.mask()&(1U<<slot))&&!memcmp(archive_.values(slot),packet+1,512))return true;
        if(!loadLegacyNames())return false;
        archive_.value(slot,packet+1);return archive_.publish(kv,{})==preset_archive::Commit::ok;
    }
    CopyResult copy(uint8_t source,uint8_t target) override {
        if(source>=PRESET_COUNT||target>=PRESET_COUNT||source==target)return CopyResult::read_failed;
        PresetArchiveKv kv(true,&last_error_);
        if(archive_.load(kv)!=preset_archive::Store::State::active||
           !(archive_.mask()&(1U<<source))||(archive_.mask()&(1U<<target))||!loadLegacyNames())
            return CopyResult::read_failed;
        Name canonical{};
        preset_archive::defaultName(target,canonical);
        const auto* name=archive_.name(source);
        archive_.name(target,name[0]?name:canonical);
        archive_.value(target,archive_.values(source));
        return archive_.publish(kv,{})==preset_archive::Commit::ok?CopyResult::ok:CopyResult::write_failed;
    }
    bool load(uint8_t slot,uint8_t* packet) override {
        if(slot>=PRESET_COUNT||!packet)return false;
        PresetArchiveKv kv;
        if(archive_.load(kv)!=preset_archive::Store::State::active||!(archive_.mask()&(1U<<slot)))return false;
        packet[0]=0;memcpy(packet+1,archive_.values(slot),512);return true;
    }
    void inspectAll(SlotState (&states)[PRESET_COUNT]) override {
        PresetArchiveKv kv;
        const auto state=archive_.load(kv);
        for(unsigned i=0;i<PRESET_COUNT;++i)
            states[i]=state==preset_archive::Store::State::corrupt?SlotState::corrupt:
                state==preset_archive::Store::State::error?SlotState::error:
                (archive_.mask()&(1U<<i))?SlotState::valid:SlotState::missing;
    }
    SlotState inspect(uint8_t slot) override {
        if(slot>=PRESET_COUNT)return SlotState::error;
        PresetArchiveKv kv;const auto state=archive_.load(kv);
        if(state==preset_archive::Store::State::corrupt)return SlotState::corrupt;
        if(state==preset_archive::Store::State::error)return SlotState::error;
        return archive_.mask()&(1U<<slot)?SlotState::valid:SlotState::missing;
    }
    bool erase(uint8_t slot) override {
        if(slot>=PRESET_COUNT)return false;
        PresetArchiveKv kv(true,&last_error_);
        if(archive_.load(kv)!=preset_archive::Store::State::active||!(archive_.mask()&(1U<<slot)))return false;
        if(!loadLegacyNames())return false;
        archive_.mask(uint8_t(archive_.mask()&~(1U<<slot)));
        return archive_.publish(kv,{})==preset_archive::Commit::ok;
    }
    preset_archive::Commit replaceAll(const preset_archive::Collection& collection,const preset_archive::Gate& gate) override {
        PresetArchiveKv kv(true,&last_error_);
        if(!readable(archive_.load(kv)))return preset_archive::Commit::failed;
        if(collection.named) {
            for(unsigned slot=0;slot<PRESET_COUNT;++slot) {
                if(!validPresetName(collection.names[slot]))return preset_archive::Commit::failed;
                archive_.name(slot,collection.names[slot]);
            }
        } else if(!loadLegacyNames())return preset_archive::Commit::failed;
        archive_.replaceValues(collection);
        return archive_.publish(kv,gate);
    }
 private:
    static bool readable(preset_archive::Store::State state) {
        return state==preset_archive::Store::State::empty||state==preset_archive::Store::State::active;
    }
    void getName(unsigned slot,Name& out) const {
        if(archive_.name(slot)[0])strcpy(out,archive_.name(slot));
        else preset_archive::defaultName(slot,out);
    }
    // DMP1 and an uninitialized archive keep reading the previous Lite namespace.
    // A single DMP2 bank publication migrates the effective aliases with the channels.
    bool loadLegacyNames() {
        if(archive_.named())return true;
        nvs_handle_t handle;
        const auto opened=nvs_open("dmxnames",NVS_READONLY,&handle);
        if(opened==ESP_ERR_NVS_NOT_FOUND)return true;
        if(opened!=ESP_OK){last_error_=opened;return false;}
        for(unsigned slot=0;slot<PRESET_COUNT;++slot) {
            const char key[]={'p',char('1'+slot),0};
            Name name{};
            size_t size=sizeof(name);
            const auto rc=nvs_get_blob(handle,key,name,&size);
            if(rc==ESP_ERR_NVS_NOT_FOUND||rc==ESP_ERR_NVS_INVALID_LENGTH||rc==ESP_ERR_NVS_TYPE_MISMATCH)continue;
            if(rc!=ESP_OK) {nvs_close(handle);last_error_=rc;return false;}
            if(size==sizeof(name)&&validPresetName(name))archive_.name(slot,name);
        }
        nvs_close(handle);
        return true;
    }
    preset_archive::Store archive_;
    esp_err_t last_error_=ESP_OK;
};

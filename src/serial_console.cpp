#include "serial_console.h"
#include "dmx_transport.h"
#include "owner_timing.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace usb_console {
void Console::reply(const char* format,...) {
    owner_timing::Scope measure(owner_timing::Phase::format);
    va_list args;
    va_start(args,format);
    const int length=vsnprintf(output_,sizeof(output_),format,args);
    va_end(args);
    output_offset_=0;
    output_length_=length>=0&&size_t(length)<sizeof(output_)?size_t(length):0;
}
bool Console::append(const char* format,...) {
    va_list args;
    va_start(args,format);
    const size_t room=sizeof(output_)-output_length_;
    const int length=vsnprintf(output_+output_length_,room,format,args);
    va_end(args);
    if(length<0||size_t(length)>=room)return false;
    output_length_+=size_t(length);
    return true;
}

void Console::appendTransport(const DmxTransport& transport) {
    const auto& t=transport.health();
    append("TX driver_generations requested=%llu published=%llu accepted=%llu started=%llu completed=%llu"
           " driver_completed_frames=%llu phase=%u errors=%u last_error=%u consecutive=%u"
           " stopped=%u barriers=%u cancelled=%u blackout=%u\n",
           static_cast<unsigned long long>(t.requested),static_cast<unsigned long long>(t.published),
           static_cast<unsigned long long>(t.accepted),static_cast<unsigned long long>(t.started),
           static_cast<unsigned long long>(t.completed),static_cast<unsigned long long>(t.completed_frames),
           unsigned(t.driver_phase),unsigned(t.errors),unsigned(t.last_error),unsigned(t.consecutive_failures),
           unsigned(t.fault_stopped),unsigned(transport.pendingBarriers()),unsigned(t.cancelled_barriers),
           unsigned(controller_.blackoutActive()));
}

bool Console::decimal(const char*& text,unsigned& value,unsigned limit) {
    if(*text<'0'||*text>'9')return false;
    value=0;
    do {
        const unsigned digit=unsigned(*text++-'0');
        if(digit>limit||value>(limit-digit)/10)return false;
        value=value*10+digit;
    } while(*text>='0'&&*text<='9');
    return true;
}

void Console::execute(ControllerCommand command) {
    if(const auto* error=guard_()) {reply("%s\n",error);return;}
    command.source=CommandSource::system;
    owner_timing::Scope measure(owner_timing::Phase::dispatch);
    const auto result=dispatcher_.executeLocal(command);
    switch(result.status) {
        case CommandStatus::applied: reply("OK applied; output changes are staged\n");break;
        case CommandStatus::no_change: reply("OK unchanged\n");break;
        case CommandStatus::busy: reply("BUSY retry manually\n");break;
        default: reply("ERR dispatcher=%u domain=%u; inspect before retry\n",
                       unsigned(result.status),unsigned(result.domain));
    }
}

void Console::listPresets() {
    using State=DmxPresetStorage::SlotState;
    State states[DmxController::preset_count]{};
    controller_.presetStates(states);
    reply("presets loaded=%u modified=%u\n",unsigned(controller_.loadedPreset()),unsigned(controller_.loadedPresetModified()));
    for(uint8_t slot=0;slot<DmxController::preset_count;++slot) {
        preset_archive::Name name{};
        const bool known=controller_.presetName(slot,name);
        const auto state=states[slot];
        const char* label=state==State::valid?"saved":state==State::missing?"empty":state==State::corrupt?"corrupt":"error";
        if(!append("P%u %s %s\n",unsigned(slot+1),label,known?name:"name unavailable"))break;
    }
}

void Console::preset(const char* args) {
    if(!strcmp(args,"list")){listPresets();return;}
    const auto* delimiter=strchr(args,' ');
    if(delimiter) {
        const size_t operation=size_t(delimiter-args);
        const char* rest=delimiter+1;
        unsigned slot;
        if(decimal(rest,slot,DmxController::preset_count)&&slot) {
            if(operation==6&&!strncmp(args,"rename",operation)&&*rest==' ') {
                ++rest;
                if(!validPresetRename(rest)) {
                    reply("ERR use 1-12 printable ASCII characters for the slot name\n");return;
                }
                ControllerCommand command;
                command.type=CommandType::rename_preset;
                command.payload.rename.slot=uint8_t(slot-1);
                strcpy(command.payload.rename.name,rest);
                execute(command);return;
            }
            if(!*rest) {
                static const struct {const char* name;CommandType type;} operations[]={
                    {"save",CommandType::save_preset},{"load",CommandType::load_preset},{"delete",CommandType::clear_preset}
                };
                for(const auto& entry:operations)
                    if(strlen(entry.name)==operation&&!strncmp(args,entry.name,operation)) {
                        execute(ControllerCommand::presetCommand(entry.type,slot-1));return;
                    }
            }
        }
    }
    reply("ERR use preset list, preset save/load/delete <1..8>, or preset rename <1..8> <name> (1-12 printable ASCII)\n");
}

void Console::command(const char* line) {
    if(!strcmp(line,"help")) {
        reply("help | status | mem status | mem app | lat status | lat reset\n"
              "wifi status | http status | nvs status | restart | restart status\n"
              "set <1..512> <0..255> | pattern | zero | blackout on/off\n"
              "preset list | preset save/load/delete <1..8> | preset rename <1..8> <name> (1-12 printable ASCII)\n");
        if(extra_help_)append("%s",extra_help_);
        return;
    }
    static const struct {const char* name;Report report;} reports[]={
        {"status",Report::status},{"mem status",Report::memory},{"mem app",Report::application_memory},
        {"lat status",Report::latency},{"lat reset",Report::reset_latency},{"wifi status",Report::network},
        {"http status",Report::network},{"nvs status",Report::nvs},{"restart",Report::restart},
        {"restart status",Report::restart_status}
    };
    for(const auto& entry:reports)if(!strcmp(line,entry.name)){report_(entry.report);return;}
    if(!strncmp(line,"preset ",7)) {preset(line+7);return;}
    if(!strcmp(line,"blackout on")||!strcmp(line,"blackout off")) {
        execute(ControllerCommand::blackoutCommand(!strcmp(line,"blackout on")));return;
    }
    if(!strcmp(line,"pattern")||!strcmp(line,"zero")) {
        if(controller_.blackoutActive()){reply("ERR release blackout before loading a test vector\n");return;}
        ControllerCommand command;
        command.type=CommandType::replace_universe;
        if(!strcmp(line,"pattern")) {
            command.payload.patch.count=3;
            command.payload.patch.values[0]={1,16};
            command.payload.patch.values[1]={256,32};
            command.payload.patch.values[2]={512,48};
        }
        execute(command);return;
    }
    if(!strncmp(line,"set ",4)) {
        const char* args=line+4;
        unsigned channel,value;
        if(decimal(args,channel,512)&&channel&&*args++==' '&&decimal(args,value,255)&&!*args)
            execute(ControllerCommand::channelCommand(CommandType::set_channel,channel,value));
        else reply("ERR use set <1..512> <0..255>\n");
        return;
    }
    if(!extra_||!extra_(line))reply("ERR unknown command; use help\n");
}
}

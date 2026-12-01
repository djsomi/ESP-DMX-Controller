#pragma once

#include "command_dispatcher.h"
#include "serial_input.h"

class DmxTransport;

namespace usb_console {
class Console {
 public:
    enum class Report { status, memory, application_memory, latency, reset_latency, network, nvs, restart, restart_status };
    using ReportHandler = void (*)(Report);
    using Guard = const char* (*)();
    using Extra = bool (*)(const char*);

    Console(DmxController& controller,CommandDispatcher& dispatcher,ReportHandler report,
            Guard guard,Extra extra=nullptr,const char* extra_help=nullptr)
        :controller_(controller),dispatcher_(dispatcher),report_(report),guard_(guard),
         extra_(extra),extra_help_(extra_help) {}

    template<class Port>
    void service(Port& port,uint32_t now) {
        if(pendingOutput()) {
            const int room=port.availableForWrite();
            if(room<=0)return;
            const size_t remaining=output_length_-output_offset_;
            size_t chunk=remaining<64?remaining:64;
            if(size_t(room)<chunk)chunk=size_t(room);
            output_offset_+=port.write(reinterpret_cast<const uint8_t*>(output_)+output_offset_,chunk);
            return;
        }
        if(uint32_t(now-last_command_ms_)<100)return;
        for(unsigned count=0;count<16&&port.available()>0;++count) {
            const int ch=port.read();
            if(ch<0)return;
            const auto result=input_.feed(ch);
            if(result==Input::Result::incomplete||result==Input::Result::empty)continue;
            if(result==Input::Result::line)command(input_.text());
            else reply("ERR invalid or overlong line; use printable ASCII\n");
            input_.clear();
            last_command_ms_=now;
            return;
        }
    }

    bool pendingOutput() const {return output_offset_<output_length_;}
    void reply(const char* format,...) __attribute__((format(printf,2,3)));
    bool append(const char* format,...) __attribute__((format(printf,2,3)));
    void appendTransport(const DmxTransport& transport);
    static bool decimal(const char*& text,unsigned& value,unsigned limit);

 private:
#if defined(DMX_BOARD_ESP32LITE)
    static constexpr size_t output_capacity=1536;
#else
    static constexpr size_t output_capacity=1024;
#endif
    using Input=SerialInput<112>;
    DmxController& controller_;
    CommandDispatcher& dispatcher_;
    ReportHandler report_;
    Guard guard_;
    Extra extra_;
    const char* extra_help_;
    Input input_;
    char output_[output_capacity]{};
    size_t output_offset_=0,output_length_=0;
    uint32_t last_command_ms_=0;

    void command(const char* line);
    void preset(const char* args);
    void listPresets();
    void execute(ControllerCommand command);
};
}

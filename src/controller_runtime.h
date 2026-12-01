#pragma once

#include "command_dispatcher.h"
#include "dmx_transport.h"

// Application-task sender wiring. The application owns Dispatcher mode gating,
// the Controller observer and the Dispatcher completion callback.
class ControllerRuntime final {
 public:
    ControllerRuntime(DmxController& controller, CommandDispatcher& dispatcher,
                      DmxTransport& transport);
    ControllerRuntime(const ControllerRuntime&) = delete;
    ControllerRuntime& operator=(const ControllerRuntime&) = delete;

    // The caller enables Dispatcher sender mode before entering.
    bool startSender();
    void stopSender() { transport_.requestSender(false); }
    bool serviceTx(int64_t now_us) { return transport_.serviceTx(now_us); }

 private:
    static int publish(void* context, const ControllerCommand& command);
    static bool admit(void* context, const ControllerCommand& command);

    DmxController& controller_;
    CommandDispatcher& dispatcher_;
    DmxTransport& transport_;
};

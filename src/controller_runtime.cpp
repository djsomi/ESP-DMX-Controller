#include "controller_runtime.h"

ControllerRuntime::ControllerRuntime(DmxController& controller, CommandDispatcher& dispatcher,
                                     DmxTransport& transport)
    : controller_(controller), dispatcher_(dispatcher), transport_(transport) {
    dispatcher_.setPublisher(publish, this);
    dispatcher_.setAdmission(admit, this);
}

bool ControllerRuntime::startSender() {
    transport_.requestSender(true);
    const auto reset = dispatcher_.executeLocal(ControllerCommand::resetSenderCommand());
    if ((reset.status == CommandStatus::applied || reset.status == CommandStatus::no_change) &&
        transport_.stage(controller_.outputPacket(), DmxController::packet_size)) return true;
    stopSender();
    return false;
}

int ControllerRuntime::publish(void* context, const ControllerCommand& command) {
    auto& runtime = *static_cast<ControllerRuntime*>(context);
    return runtime.transport_.stage(runtime.controller_.outputPacket(), DmxController::packet_size,
                                    command.type == CommandType::set_blackout) ? 0 : -1;
}

bool ControllerRuntime::admit(void* context, const ControllerCommand& command) {
    auto& runtime = *static_cast<ControllerRuntime*>(context);
    switch (command.type) {
        case CommandType::set_blackout: {
            const bool edge = (command.payload.blackout != 0) != runtime.controller_.blackoutActive();
            return runtime.transport_.canStage(edge);
        }
        case CommandType::set_channel:
        case CommandType::adjust_channel:
        case CommandType::set_channels:
        case CommandType::replace_universe:
        case CommandType::load_preset:
            return runtime.transport_.canStage(false);
        default:
            return true;
    }
}

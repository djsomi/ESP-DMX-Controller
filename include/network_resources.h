#pragma once

#include <stddef.h>
#include <stdint.h>

namespace network_service {
struct Resources {
    enum class Kind : uint8_t { display, headless_http };
    Kind kind;
    bool reserved;

    static constexpr Resources display(bool ready) { return {Kind::display, ready}; }
    static constexpr Resources headlessHttp(bool archive_ready) { return {Kind::headless_http, archive_ready}; }
};

// All profiles keep the baseline guard. CoreS3SE also retains its stronger
// preflight reserve; Lite re-checks its actual allocation before bringing up RF.
constexpr bool safeHeap(size_t internal, size_t dma_largest) {
    return internal >= 32768 && dma_largest >= 16384;
}
constexpr bool readyResources(Resources r, Resources::Kind target) {
    return r.kind == target && r.reserved;
}
}  // namespace network_service

#pragma once
#include <stddef.h>

namespace usb_console {
template<size_t Capacity>
class SerialInput {
 public:
    enum class Result { incomplete, empty, line, rejected };

    Result feed(int ch) {
        if (ch == '\r' || ch == '\n') {
            if (invalid_) return Result::rejected;
            return size_ ? Result::line : Result::empty;
        }
        if (invalid_) return Result::incomplete;
        if (ch == 8 || ch == 127) {
            if (size_) text_[--size_] = '\0';
        } else if (ch < 32 || ch > 126 || size_ == Capacity - 1) {
            invalid_ = true;
        } else {
            text_[size_++] = char(ch);
        }
        return Result::incomplete;
    }

    const char* text() const { return text_; }

    void clear() {
        // The line can contain a locally submitted password.
        volatile char* bytes = text_;
        for (size_t i = 0; i < Capacity; ++i) bytes[i] = '\0';
        size_ = 0;
        invalid_ = false;
    }

 private:
    char text_[Capacity]{};
    size_t size_ = 0;
    bool invalid_ = false;
};
}

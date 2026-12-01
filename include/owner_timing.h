#pragma once

#include <stdint.h>

namespace owner_timing {
enum class Phase : uint8_t {
    dmx, diagnostics, bridge, snapshot, dispatch, save, load, erase, rename,
    archive_read, archive_json, nvs_read, nvs_write, nvs_commit, serial,
    format, hardware, wifi, count
};

struct Sample {
    uint32_t count=0, last=0, maximum=0;
    void record(uint32_t us) {
        if(count!=UINT32_MAX)++count;
        last=us;
        if(us>maximum)maximum=us;
    }
};

struct Timing {
    static constexpr uint32_t long_frame_us=50000;
    Sample phases[unsigned(Phase::count)]{};
    Sample loop, work, frame_fifo, frame_observed;
    uint32_t gaps[4]{}, long_frames=0, epoch=0;
    uint32_t peak_work=0, peak_outside_work=0, peak_phase_us=0;
    Phase peak_phase=Phase::count;
    int64_t peak_at_us=0, frame_peak_at_us=0;
    void begin(int64_t now) {
        if(turn_>=0 && now>=turn_ && ended_>=turn_ && now>=ended_) {
            const auto elapsed=duration(turn_,now);
            const auto measured=duration(turn_,ended_);
            if(!loop.count||elapsed>loop.maximum) {
                peak_work=measured;
                peak_outside_work=duration(ended_,now);
                peak_at_us=now;
                peak_phase=turn_phase_;
                peak_phase_us=turn_phase_us_;
            }
            loop.record(elapsed);
            auto& bucket=gaps[elapsed<5000?0:elapsed<25000?1:elapsed<100000?2:3];
            if(bucket!=UINT32_MAX)++bucket;
        }
        turn_=now;ended_=-1;
        turn_phase_=Phase::count;turn_phase_us_=0;
    }
    void end(int64_t now) {
        if(turn_>=0 && now>=turn_) { ended_=now;work.record(duration(turn_,now)); }
    }
    void recordPhase(Phase phase, uint32_t us) {
        phases[unsigned(phase)].record(us);
        if(turn_>=0&&us>turn_phase_us_) { turn_phase_=phase;turn_phase_us_=us; }
    }
    void recordFrame(int64_t observed, int64_t fifo) {
        if(observed_>=0 && observed>observed_)frame_observed.record(duration(observed_,observed));
        if(fifo_>=0 && fifo>fifo_) {
            const auto delta=duration(fifo_,fifo);
            if(!frame_fifo.count||delta>frame_fifo.maximum)frame_peak_at_us=observed;
            frame_fifo.record(delta);
            if(delta>long_frame_us&&long_frames!=UINT32_MAX)++long_frames;
        }
        observed_=observed;fifo_=fifo;
    }
    void breakFrames() { observed_=fifo_=-1; }
    void reset() { const auto next=epoch+1;*this=Timing{};epoch=next; }
    static uint32_t duration(int64_t first,int64_t last) {
        if(first<0||last<first)return 0;
        const auto elapsed=uint64_t(last-first);
        return elapsed>UINT32_MAX?UINT32_MAX:uint32_t(elapsed);
    }
 private:
    int64_t turn_=-1, ended_=-1, observed_=-1, fifo_=-1;
    uint32_t turn_phase_us_=0;
    Phase turn_phase_=Phase::count;
};
}
#if defined(DMX_BOARD_ESP32LITE) && defined(ESP_PLATFORM)
#include <esp_timer.h>
namespace owner_timing {
Timing& stats(); // The Lite application task owns every access.
class Scope {
 public:
    explicit Scope(Phase phase):phase_(phase),epoch_(stats().epoch),started_(esp_timer_get_time()) {}
    ~Scope() {
        auto& timing=stats();
        if(epoch_==timing.epoch)timing.recordPhase(phase_,Timing::duration(started_,esp_timer_get_time()));
    }
 private:
    Phase phase_;
    uint32_t epoch_;
    int64_t started_;
};
}
#else
namespace owner_timing {
struct Scope { explicit Scope(Phase) {} };
}
#endif

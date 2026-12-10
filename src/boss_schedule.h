#pragma once
#include <cstdint>
#include "boss_catalog.h"

namespace bhl {

constexpr std::uint64_t NonVipBossShards(std::uint64_t mask) {
    // Displayed shards 31..40 occupy bits 30..39 in the server board.
    constexpr std::uint64_t vipMask=((std::uint64_t{1}<<10)-1)<<30;
    return mask & ~vipMask;
}

// Return a distinct key for the active start time, including windows across midnight.
constexpr std::uint64_t BossWindow(const BossEntry& boss,std::uint64_t unixSeconds){
    if(boss.signal!=BossSignal::Timed)return 1;
    const auto minute=unixSeconds/60+7*60;
    const auto today=minute/1440;
    for(unsigned offset=0;offset<=1&&offset<=today;++offset){
        const auto day=today-offset;
        const auto weekday=(day+4)%7;
        const auto& starts=(weekday==0||weekday==6)?boss.weekend:boss.weekday;
        for(auto t:starts){
            const auto start=day*1440+t;
            if(minute>=start&&minute-start<boss.durationMinutes)return start+1;
        }
    }
    return 0;
}

struct BossSchedule {
    std::uint64_t previous{}, baseline{}, candidates{}, lastTick{}, lastWindow{};
    bool initialized=false;

    std::uint64_t Observe(const BossEntry& boss, std::uint64_t mask, std::uint64_t unixSeconds, std::uint64_t tick) {
        const auto window=BossWindow(boss,unixSeconds);
        const bool fresh=initialized && tick-lastTick<=20000;
        if(!fresh || window!=lastWindow){
            baseline=fresh ? previous : mask;
            candidates=0;
        }
        baseline &= mask;
        candidates &= mask;
        if(window)
            candidates |= mask & ~baseline;
        initialized=true;previous=mask;lastWindow=window;lastTick=tick;
        return candidates;
    }
};
}

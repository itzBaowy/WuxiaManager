#pragma once
#include <cstdint>

namespace bhl {
enum class BossChoice { Any, SonTieu, KimHoan, HatVuong };

constexpr std::uint64_t NonVipBossShards(std::uint64_t mask) {
    // Displayed shards 31..40 occupy bits 30..39 in the server board.
    constexpr std::uint64_t vipMask=((std::uint64_t{1}<<10)-1)<<30;
    return mask & ~vipMask;
}

// HoursOf(BossDef.Kind) for the two base bosses on Liệt Dương Sa Mạc.
constexpr bool BossHour(BossChoice choice, unsigned hour) {
    constexpr unsigned son[] = {1,3,7,9,11,13,15,17,19,23};
    constexpr unsigned kim[] = {0,2,4,8,10,12,14,16,18,20,22};
    if(choice==BossChoice::SonTieu)for(auto h:son)if(h==hour)return true;
    if(choice==BossChoice::KimHoan)for(auto h:kim)if(h==hour)return true;
    return false;
}

struct BossSchedule {
    std::uint64_t previous{}, baseline{}, candidates{}, lastTick{}, currentHour{};
    bool initialized=false;

    std::uint64_t Observe(BossChoice choice, std::uint64_t mask, std::uint64_t unixSeconds, std::uint64_t tick) {
        if(choice==BossChoice::Any)return mask;
        const auto hour=unixSeconds/3600;
        const bool fresh=initialized && tick-lastTick<=20000;
        if(!fresh || hour!=currentHour){
            baseline=fresh && hour==currentHour+1 ? previous : mask;
            candidates=0;
        }
        baseline &= mask;
        candidates &= mask;
        if(BossHour(choice,static_cast<unsigned>((hour+7)%24)))
            candidates |= mask & ~baseline;
        initialized=true;previous=mask;currentHour=hour;lastTick=tick;
        return candidates;
    }
};
}

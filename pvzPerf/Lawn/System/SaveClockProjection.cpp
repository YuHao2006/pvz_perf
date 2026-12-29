#include "SaveClockProjection.h"
#include "LawnApp.h"
#include "Lawn/Board.h"
#include "Lawn/Pickup.h"
#include "Lawn/LawnMower.h"
#include "Lawn/SeedPacket.h"
#include "Lawn/MessageWidget.h"
#include "Lawn/System/Music.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/ReanimClock.h"
#include <algorithm>
#include <cstring>
namespace SaveClockProjection
{
namespace
{
enum class Kind { None, Raw, Start, End, InfiniteEnd, DormantStart, Refresh, SlotEnd };
template<class T, class F> void Fields(const T& v, F&& f)
{
#define CLOCK(field,kind) f(offsetof(T, field),Kind::kind)
    if constexpr(std::is_same_v<T,Pickup>) {
        CLOCK(mBirthTimeNs,Start); CLOCK(mFadeEndTimeNs,End); CLOCK(mDisappearStartTimeNs,DormantStart);
    } else if constexpr(std::is_same_v<T,LawnMower>) {
        CLOCK(mChompEndTimeNs,End); CLOCK(mSquishEndTimeNs,End); CLOCK(mRollingInStartTimeNs,Start);
    } else if constexpr(std::is_same_v<T,SeedPacket>) {
        CLOCK(mCooldownDurationNs,Raw); CLOCK(mRefreshStartTimeNs,Refresh); CLOCK(mSlotMachineEndTimeNs,SlotEnd);
    } else if constexpr(std::is_same_v<T,SeedBank>) {
        for(std::size_t i=0;i<10;++i) Fields(v.mSeedPackets[i],[&](std::size_t p,Kind k){f(offsetof(T,mSeedPackets)+i*sizeof(SeedPacket)+p,k);});
    } else if constexpr(std::is_same_v<T,MessageWidget>) {CLOCK(mDisplayDurationNs,Raw); CLOCK(mSlideDurationNs,Raw); CLOCK(mEndTimeNs,InfiniteEnd);}
    else if constexpr(std::is_same_v<T,Music>) {
        CLOCK(mBurstEndTimeNs,End); CLOCK(mDrumsEndTimeNs,End); CLOCK(mFadeOutEndTimeNs,End); CLOCK(mFadeOutDurationNs,Raw);
    }
#undef CLOCK
}
template<class T> Kind FieldKind(const T& v,std::size_t p) {
    Kind result=Kind::None; Fields(v,[&](std::size_t n,Kind k){if(n==p)result=k;}); return result;
}
template<class T> std::int64_t Now(const T& v,std::size_t p) {
    const auto visual=[&]{return Effects::animations ? Effects::animations->mVisualTimeNs : std::int64_t{0};};
    if constexpr(std::is_same_v<T,MessageWidget>) return v.mMessageStyle==MessageStyle::MESSAGE_STYLE_HOUSE_NAME ? visual() : UI::board ? static_cast<std::int64_t>(UI::board->mLevelTimeNs) : 0;
    else if constexpr(std::is_same_v<T,Music>) return App::applicationTimeNs;
    else if constexpr(std::is_same_v<T,LawnMower>) return p==offsetof(T,mRollingInStartTimeNs)?visual():v.mBoard?static_cast<std::int64_t>(v.mBoard->mLevelTimeNs):0;
    else return UI::board ? static_cast<std::int64_t>(UI::board->mLevelTimeNs) : visual();
}
bool StoresPacketTime(const SeedPacket& packet)
{
    // A conveyor card stores its deal time in the otherwise unused recharge clock.
    return packet.mRefreshing || (packet.mPacketType != SEED_NONE && UI::board && UI::board->HasConveyorBeltSeedBank());
}
template<class T> std::int64_t EncodeAt(const T& v,std::size_t p,std::int64_t raw, std::int64_t now) {
    const auto k=FieldKind(v,p);
    if(k==Kind::None||k==Kind::Raw)return raw;
    if (k == Kind::Refresh)
    {
        if constexpr (std::is_same_v<T, SeedPacket>)
        {
            if (!StoresPacketTime(v)) return 0;
        }
        else if constexpr (std::is_same_v<T, SeedBank>)
        {
            const auto index = (p - offsetof(T, mSeedPackets)) / sizeof(SeedPacket);
            if (!StoresPacketTime(v.mSeedPackets[index])) return 0;
        }
    }
    if(k==Kind::Start||k==Kind::Refresh||k==Kind::DormantStart) return k==Kind::DormantStart&&raw==INT64_MAX?0:ReanimClock::Subtract(now,raw);
    if(k==Kind::InfiniteEnd&&raw==INT64_MAX)return 100'000'000'000LL;
    // Zero is inactive. Preserve signed remaining time for an expired slot
    // that is still finishing its last turn. INT64_MIN encodes active exactly
    // at expiry, distinct from inactive; no runtime member or extra wire byte.
    if(k==Kind::SlotEnd)
    {
        if(raw==0)return 0;
        const auto remaining=ReanimClock::Subtract(raw,now);
        return remaining==0?INT64_MIN:remaining;
    }
    return raw==0?0:std::max<std::int64_t>(0,ReanimClock::Subtract(raw,now));
}
template<class T> std::int64_t DecodeAt(const T& v,std::size_t p,std::int64_t wire) {
    const auto k=FieldKind(v,p);
    if(k==Kind::Start||k==Kind::Refresh)return ReanimClock::Subtract(0,wire);
    if(k==Kind::DormantStart)return wire==0?INT64_MAX:ReanimClock::Subtract(0,wire);
    if(k==Kind::InfiniteEnd&&wire>=100'000'000'000LL)return INT64_MAX;
    return wire;
}
template<class T> void BindAt(T& v, std::int64_t battleNow = 0) {
    Fields(v,[&](std::size_t p,Kind k){
        if(k==Kind::None||k==Kind::Raw)return;
        std::int64_t raw;std::memcpy(&raw,reinterpret_cast<unsigned char*>(&v)+p,8);
        if((k==Kind::End||k==Kind::SlotEnd)&&raw==0)return;
        auto now = battleNow;
        if constexpr (!std::is_same_v<T, Pickup>)
            now = Now(v,p);
        if(k==Kind::SlotEnd&&raw==INT64_MIN)
        {
            raw=now;
            std::memcpy(reinterpret_cast<unsigned char*>(&v)+p,&raw,8);
            return;
        }
        if((k==Kind::InfiniteEnd||k==Kind::DormantStart)&&raw==INT64_MAX)return;
        raw=ReanimClock::Add(raw,now);std::memcpy(reinterpret_cast<unsigned char*>(&v)+p,&raw,8);
    });
}
}
bool IsRawTime(const Pickup& v,std::size_t p) {return FieldKind(v,p)!=Kind::None;}
std::int64_t Encode(const Pickup& v, std::size_t p, std::int64_t raw, std::int64_t battleNow) {return EncodeAt(v,p,raw,battleNow);}
std::int64_t Decode(const Pickup& v,std::size_t p,std::int64_t wire) {return DecodeAt(v,p,wire);}
void Bind(Pickup& v, std::int64_t battleNow) {BindAt(v, battleNow);}
bool IsRawTime(const LawnMower& v,std::size_t p) {return FieldKind(v,p)!=Kind::None;}
std::int64_t Encode(const LawnMower& v,std::size_t p,std::int64_t raw) {return EncodeAt(v,p,raw,Now(v,p));}
std::int64_t Decode(const LawnMower& v,std::size_t p,std::int64_t wire) {return DecodeAt(v,p,wire);}
void Bind(LawnMower& v) {BindAt(v);}
bool IsRawTime(const SeedPacket& v,std::size_t p) {return FieldKind(v,p)!=Kind::None;}
std::int64_t Encode(const SeedPacket& v,std::size_t p,std::int64_t raw) {return EncodeAt(v,p,raw,Now(v,p));}
std::int64_t Decode(const SeedPacket& v,std::size_t p,std::int64_t wire) {return DecodeAt(v,p,wire);}
void Bind(SeedPacket& v) {BindAt(v);}
bool IsRawTime(const SeedBank& v,std::size_t p) {return FieldKind(v,p)!=Kind::None;}
std::int64_t Encode(const SeedBank& v,std::size_t p,std::int64_t raw) {return EncodeAt(v,p,raw,Now(v,p));}
std::int64_t Decode(const SeedBank& v,std::size_t p,std::int64_t wire) {return DecodeAt(v,p,wire);}
void Bind(SeedBank& v) {BindAt(v);}
bool IsRawTime(const MessageWidget& v,std::size_t p) {return FieldKind(v,p)!=Kind::None;}
std::int64_t Encode(const MessageWidget& v,std::size_t p,std::int64_t raw) {return EncodeAt(v,p,raw,Now(v,p));}
std::int64_t Decode(const MessageWidget& v,std::size_t p,std::int64_t wire) {return DecodeAt(v,p,wire);}
void Bind(MessageWidget& v) {BindAt(v);}
bool IsRawTime(const Music& v,std::size_t p) {return FieldKind(v,p)!=Kind::None;}
std::int64_t Encode(const Music& v,std::size_t p,std::int64_t raw) {return EncodeAt(v,p,raw,Now(v,p));}
std::int64_t Decode(const Music& v,std::size_t p,std::int64_t wire) {return DecodeAt(v,p,wire);}
void Bind(Music& v) {BindAt(v);}
}

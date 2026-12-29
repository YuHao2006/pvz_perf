#pragma once
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include "ConstEnums.h"
class LawnMower;
class SeedPacket;
class SeedBank;
class MessageWidget;
class Music;
namespace SaveClockProjection
{
template<class T> inline constexpr bool Supported = std::is_same_v<T, Pickup> || std::is_same_v<T, LawnMower> || std::is_same_v<T, SeedPacket> || std::is_same_v<T, SeedBank> || std::is_same_v<T, MessageWidget> || std::is_same_v<T, Music>;
bool IsRawTime(const Pickup& value, std::size_t nativeOffset);
std::int64_t Encode(const Pickup& value, std::size_t nativeOffset, std::int64_t raw, std::int64_t battleNow);
std::int64_t Decode(const Pickup& value, std::size_t nativeOffset, std::int64_t wire);
void Bind(Pickup& value, std::int64_t battleNow);
bool IsRawTime(const LawnMower& value, std::size_t nativeOffset);
std::int64_t Encode(const LawnMower& value, std::size_t nativeOffset, std::int64_t raw);
std::int64_t Decode(const LawnMower& value, std::size_t nativeOffset, std::int64_t wire);
void Bind(LawnMower& value);
bool IsRawTime(const SeedPacket& value, std::size_t nativeOffset);
std::int64_t Encode(const SeedPacket& value, std::size_t nativeOffset, std::int64_t raw);
std::int64_t Decode(const SeedPacket& value, std::size_t nativeOffset, std::int64_t wire);
void Bind(SeedPacket& value);
bool IsRawTime(const SeedBank& value, std::size_t nativeOffset);
std::int64_t Encode(const SeedBank& value, std::size_t nativeOffset, std::int64_t raw);
std::int64_t Decode(const SeedBank& value, std::size_t nativeOffset, std::int64_t wire);
void Bind(SeedBank& value);
bool IsRawTime(const MessageWidget& value, std::size_t nativeOffset);
std::int64_t Encode(const MessageWidget& value, std::size_t nativeOffset, std::int64_t raw);
std::int64_t Decode(const MessageWidget& value, std::size_t nativeOffset, std::int64_t wire);
void Bind(MessageWidget& value);
bool IsRawTime(const Music& value, std::size_t nativeOffset);
std::int64_t Encode(const Music& value, std::size_t nativeOffset, std::int64_t raw);
std::int64_t Decode(const Music& value, std::size_t nativeOffset, std::int64_t wire);
void Bind(Music& value);
}

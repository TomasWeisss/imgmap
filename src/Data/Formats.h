#pragma once
#include "GUID.h"

namespace imgmap::format {

consteval u64 MakeMagic(std::span<const char, 9> str)
{
    u64 magic = 0;
    for (u8 i = 0; i < 8; i++)
        magic |= static_cast<u64>(static_cast<u8>(str[i])) << (i * 8);

    return magic;
}


struct Header
{
    u64 Magic;
    u64 Version;
    u64 HeaderSize;
    GUID Guid;
    u64 RecordCount;
    u64 RecordSize;
    u64 StringsSize;
};

static_assert(sizeof(Header) == 64);
static_assert(std::is_trivially_copyable_v<Header>);
static_assert(std::is_standard_layout_v<Header>);


template<typename T>
concept Record = std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T> && requires
{
    requires std::same_as<std::remove_cv_t<decltype(T::Magic)>, u64>;
    std::integral_constant<u64, T::Magic>{};
    requires std::same_as<std::remove_cv_t<decltype(T::Version)>, u64>;
    std::integral_constant<u64, T::Version>{};
};

struct ItemRecord
{
    static constexpr u64 Magic = MakeMagic("IMGMAPIM");
    static constexpr u64 Version = 1;

    u64 PathStringOffset;
    i64 LastModified;
    u64 FileSize;
    u32 Width;
    u32 Height;
};

static_assert(sizeof(ItemRecord) == 32);
static_assert(Record<ItemRecord>);

struct Half
{
    u16 Bytes;
};

struct EmbeddingRecord
{
    static constexpr u64 Magic = MakeMagic("IMGMAPEM");
    static constexpr u64 Version = 1;
    static constexpr u64 VectorLength = 768;

    Half Values[VectorLength];
};

static_assert(sizeof(EmbeddingRecord) == EmbeddingRecord::VectorLength * 2);
static_assert(Record<EmbeddingRecord>);


struct LayoutRecord
{
    static constexpr u64 Magic = MakeMagic("IMGMAPML");
    static constexpr u64 Version = 1;

    double X;
    double Y;
};

static_assert(sizeof(LayoutRecord) == 16);
static_assert(Record<LayoutRecord>);

}

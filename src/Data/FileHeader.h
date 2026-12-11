#pragma once
#include "GUID.h"

consteval u64 MakeMagic(std::span<const char, 9> str)
{
    u64 magic = 0;
    for (u8 i = 0; i < 8; i++)
        magic |= static_cast<u64>(static_cast<u8>(str[i])) << (i * 8);

    return magic;
}


struct FileHeader
{
    static constexpr u64 ItemsMagic = MakeMagic("IMGMAPIM");
    static constexpr u64 EmbeddingsMagic = MakeMagic("IMGMAPEM");
    static constexpr u64 LayoutMagic = MakeMagic("IMGMAPML");

    u64 Magic;
    u64 Version;
    u64 HeaderSize;
    GUID Guid;
    u64 RecordCount;
    u64 RecordSize;
    u64 StringsSize;
};

static_assert(sizeof(FileHeader) == 64);
static_assert(std::is_trivially_copyable_v<FileHeader>);
static_assert(std::is_standard_layout_v<FileHeader>);

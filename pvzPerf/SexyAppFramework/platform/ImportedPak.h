#pragma once

#include "SexyAppFramework/paklib/PakInterface.h"
#include "Sexy.TodLib/generated/SceneAtlasBindings.h"
#include <cstring>
#include <string_view>

// The renderer uses compiled UVs. A valid height alone also accepts older atlas layouts.
inline bool MatchesSceneAtlas(PakInterface& archive, const SceneAtlasBindings::Extent& extent, unsigned scale)
{
    PFILE* file = archive.FOpen(extent.image, "rb");
    if (!file) return false;
    unsigned char header[24];
    const auto count = archive.FRead(header, 1, sizeof(header), file);
    archive.FClose(file);
    constexpr char signature[] = "\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR";
    if (count != sizeof(header) || std::memcmp(header, signature, sizeof(signature) - 1) != 0)
        return false;
    const auto dimension = [&header](int offset) {
        return (unsigned(header[offset]) << 24) | (unsigned(header[offset + 1]) << 16) |
               (unsigned(header[offset + 2]) << 8) | header[offset + 3];
    };
    return dimension(16) == extent.width * scale && dimension(20) == extent.height * scale;
}

// Validate the staged copy with the game's ZIP reader before replacing the live archive.
inline bool IsUsableImportedPak(const std::string& path)
{
    PakInterface archive;
    if (!archive.AddPakFile(path)) return false;
    const auto resources = archive.mPakRecordMap.find("COMPILED\\RESOURCES.COMPILED");
    if (resources == archive.mPakRecordMap.end() || resources->second.mSize <= 0) return false;

    PFILE* file = archive.FOpen("compiled/render-height.txt", "rb");
    if (!file) return false;
    char bytes[32];
    const auto count = archive.FRead(bytes, 1, sizeof(bytes), file);
    archive.FClose(file);
    std::string_view height(bytes, count);
    const auto start = height.find_first_not_of(" \t\r\n");
    if (count == sizeof(bytes) || start == std::string_view::npos) return false;
    height = height.substr(start, height.find_last_not_of(" \t\r\n") - start + 1);
    unsigned scale;
    if (height == "600") scale = 1;
    else if (height == "1200") scale = 2;
    else if (height == "2400") scale = 4;
    else return false;
    for (const auto& extent : SceneAtlasBindings::Extents)
        if (!MatchesSceneAtlas(archive, extent, scale)) return false;
    return true;
}

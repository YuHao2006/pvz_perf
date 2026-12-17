#pragma once

#include "SexyAppFramework/paklib/PakInterface.h"
#include <string_view>

// Validate the staged copy with the game's ZIP reader before replacing the live archive.
inline bool IsUsableImportedPak(const std::string& path)
{
    PakInterface archive;
    if (!archive.AddPakFile(path) ||
        !archive.mPakRecordMap.contains("COMPILED\\ATLASES\\ALMANAC_UI.ATLAS.PNG"))
        return false;

    if (!archive.mPakRecordMap.contains("COMPILED\\RENDER-HEIGHT.TXT"))
        return true; // Original 600p packages predate the height marker.
    PFILE* file = archive.FOpen("compiled/render-height.txt", "rb");
    if (!file) return false;
    char bytes[32];
    const auto count = archive.FRead(bytes, 1, sizeof(bytes), file);
    archive.FClose(file);
    std::string_view height(bytes, count);
    const auto start = height.find_first_not_of(" \t\r\n");
    if (count == sizeof(bytes) || start == std::string_view::npos) return false;
    height = height.substr(start, height.find_last_not_of(" \t\r\n") - start + 1);
    return height == "600" || height == "1200" || height == "2400";
}

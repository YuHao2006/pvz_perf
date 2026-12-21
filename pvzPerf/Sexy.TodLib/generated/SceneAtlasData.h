// Generated scene atlas geometry and direct texture bindings.
#pragma once
#include "SexyAppFramework/graphics/GpuBackend.h"
#include "SexyAppFramework/graphics/TextureRegion.h"
#include <cstddef>
#include <cstdint>
namespace MagnetAtlas {
extern Sexy::GpuTexture* Texture;
enum class Sprite : std::uint16_t {
    REANIM_ZOMBIE_BUCKET1 = 0,
    REANIM_ZOMBIE_BUCKET2 = 1,
    REANIM_ZOMBIE_BUCKET3 = 2,
    REANIM_ZOMBIE_FOOTBALL_HELMET = 3,
    REANIM_ZOMBIE_FOOTBALL_HELMET2 = 4,
    REANIM_ZOMBIE_FOOTBALL_HELMET3 = 5,
    REANIM_ZOMBIE_SCREENDOOR1 = 6,
    REANIM_ZOMBIE_SCREENDOOR2 = 7,
    REANIM_ZOMBIE_SCREENDOOR3 = 8,
    ZOMBIEPOGO_1 = 9,
    ZOMBIEPOGO_2 = 10,
    ZOMBIEPOGO_3 = 11,
    REANIM_ZOMBIE_JACKBOX_BOX = 12,
    REANIM_ZOMBIE_LADDER_1 = 13,
    REANIM_ZOMBIE_LADDER_1_DAMAGE1 = 14,
    REANIM_ZOMBIE_LADDER_1_DAMAGE2 = 15,
    REANIM_ZOMBIE_LADDER_5 = 16,
    REANIM_COIN_SILVER_DOLLAR = 17,
    REANIM_COIN_GOLD_DOLLAR = 18,
    REANIM_DIAMOND = 19,
    REANIM_ZOMBIE_DIGGER_PICKAXE = 20,
    Count = 21,
};
inline constexpr std::size_t Count = 21;
extern const Sexy::TextureRegion Images[Count];
extern const Sexy::Rect Crops[Count];
extern const Sexy::Rect Canvases[Count];
extern const float Scales[Count];
void Load();
void Free();
}
namespace AlmanacAtlas {
extern Sexy::GpuTexture* Texture;
enum class Sprite : std::uint16_t {
    ALMANAC_INDEXBACK = 0,
    ALMANAC_PLANTBACK = 1,
    ALMANAC_ZOMBIEBACK = 2,
    ALMANAC_PAPER = 3,
    ALMANAC_INDEXPANELS = 4,
    ALMANAC_PLANTDECOR = 5,
    ALMANAC_ZOMBIEDECOR = 6,
    ALMANAC_INDEX_FRAME_TL = 7,
    ALMANAC_INDEX_FRAME_TOP = 8,
    ALMANAC_INDEX_FRAME_TR = 9,
    ALMANAC_INDEX_FRAME_LEFT = 10,
    ALMANAC_INDEX_FRAME_RIGHT = 11,
    ALMANAC_INDEX_FRAME_BL = 12,
    ALMANAC_INDEX_FRAME_BOTTOM = 13,
    ALMANAC_INDEX_FRAME_BR = 14,
    ALMANAC_PLANT_FRAME_TL = 15,
    ALMANAC_PLANT_FRAME_TOP = 16,
    ALMANAC_PLANT_FRAME_TR = 17,
    ALMANAC_PLANT_FRAME_LEFT = 18,
    ALMANAC_PLANT_FRAME_RIGHT = 19,
    ALMANAC_PLANT_FRAME_BL = 20,
    ALMANAC_PLANT_FRAME_BOTTOM = 21,
    ALMANAC_PLANT_FRAME_BR = 22,
    ALMANAC_ZOMBIE_FRAME_TL = 23,
    ALMANAC_ZOMBIE_FRAME_TOP = 24,
    ALMANAC_ZOMBIE_FRAME_TR = 25,
    ALMANAC_ZOMBIE_FRAME_LEFT = 26,
    ALMANAC_ZOMBIE_FRAME_RIGHT = 27,
    ALMANAC_ZOMBIE_FRAME_BL = 28,
    ALMANAC_ZOMBIE_FRAME_BOTTOM = 29,
    ALMANAC_ZOMBIE_FRAME_BR = 30,
    ALMANAC_PLANTCARD = 31,
    ALMANAC_ZOMBIECARD = 32,
    ALMANAC_ZOMBIEWINDOW = 33,
    ALMANAC_ZOMBIEWINDOW2 = 34,
    ALMANAC_ZOMBIEBLANK = 35,
    ALMANAC_CLOSEBUTTON = 36,
    ALMANAC_CLOSEBUTTONHIGHLIGHT = 37,
    ALMANAC_INDEXBUTTON = 38,
    ALMANAC_INDEXBUTTONHIGHLIGHT = 39,
    ALMANAC_IMITATER = 40,
    ALMANAC_COMMON_BACK = 41,
    Count = 42,
};
inline constexpr std::size_t Count = 42;
extern const Sexy::TextureRegion Images[Count];
extern const Sexy::Rect Crops[Count];
void Load();
void Free();
}
namespace AchievementsAtlas {
extern Sexy::GpuTexture* Texture;
enum class Sprite : std::uint16_t {
    ACHEESEMENTS_BACK_HIGHLIGHT = 0,
    ACHEESEMENTS_MORE_ROCK = 1,
    ACHEESEMENTS_MORE_BUTTON = 2,
    ACHEESEMENTS_MORE_BUTTON_HIGHLIGHT = 3,
    ACHEESEMENTS_TOP_BUTTON = 4,
    ACHEESEMENTS_TOP_BUTTON_HIGHLIGHT = 5,
    ICON_0 = 6,
    ICON_1 = 7,
    ICON_2 = 8,
    ICON_3 = 9,
    ICON_4 = 10,
    ICON_5 = 11,
    ICON_6 = 12,
    ICON_7 = 13,
    ICON_8 = 14,
    ICON_9 = 15,
    ICON_10 = 16,
    ICON_11 = 17,
    ICON_12 = 18,
    ICON_13 = 19,
    ICON_14 = 20,
    ICON_15 = 21,
    ICON_16 = 22,
    ICON_17 = 23,
    ICON_18 = 24,
    ICON_19 = 25,
    Count = 26,
};
inline constexpr std::size_t Count = 26;
extern const Sexy::TextureRegion Images[Count];
extern const Sexy::Rect Crops[Count];
inline constexpr std::size_t IconCount = 20;
extern const Sexy::TextureRegion Icons[IconCount];
void Load();
void Free();
}
namespace AchievementStripsAtlas {
extern Sexy::GpuTexture* Texture;
enum class Sprite : std::uint16_t {
    SELECTORSCREEN_ACHIEVEMENTS_BG = 0,
    ACHEESEMENTS_CHINA = 1,
    ACHEESEMENTS_HOLE_TILE = 2,
    ACHEESEMENTS_BEJEWELED = 3,
    ACHEESEMENTS_BOOKWORM = 4,
    ACHEESEMENTS_CHUZZLE = 5,
    ACHEESEMENTS_PEGGLE = 6,
    ACHEESEMENTS_PIPE = 7,
    ACHEESEMENTS_ZUMA = 8,
    Count = 9,
};
inline constexpr std::size_t Count = 9;
extern const Sexy::TextureRegion Images[Count];
extern const Sexy::Rect Crops[Count];
void Load();
void Free();
}
namespace DesktopUIAtlas {
extern Sexy::GpuTexture* Texture;
enum class Sprite : std::uint16_t {
    SEEDCHOOSER_BACKGROUND = 0,
    SEEDCHOOSER_IMITATERADDON = 1,
    SEEDPACKETSILHOUETTE = 2,
    Count = 3,
};
inline constexpr std::size_t Count = 3;
extern const Sexy::TextureRegion Images[Count];
void Load();
void Free();
}
namespace CommonUIAtlas {
extern Sexy::GpuTexture* Texture;
enum class Sprite : std::uint16_t {
    BUTTON_LEFT = 0,
    BUTTON_MIDDLE = 1,
    BUTTON_RIGHT = 2,
    BUTTON_DOWN_LEFT = 3,
    BUTTON_DOWN_MIDDLE = 4,
    BUTTON_DOWN_RIGHT = 5,
    DIALOG_TOPLEFT = 6,
    DIALOG_TOPMIDDLE = 7,
    DIALOG_TOPRIGHT = 8,
    DIALOG_CENTERLEFT = 9,
    DIALOG_CENTERMIDDLE = 10,
    DIALOG_CENTERRIGHT = 11,
    DIALOG_BOTTOMLEFT = 12,
    DIALOG_BOTTOMMIDDLE = 13,
    DIALOG_BOTTOMRIGHT = 14,
    DIALOG_BIGBOTTOMLEFT = 15,
    DIALOG_BIGBOTTOMMIDDLE = 16,
    DIALOG_BIGBOTTOMRIGHT = 17,
    DIALOG_HEADER = 18,
    SEEDCHOOSER_BUTTON = 19,
    SEEDCHOOSER_BUTTON_DISABLED = 20,
    SEEDCHOOSER_BUTTON_GLOW = 21,
    SEEDCHOOSER_BUTTON2 = 22,
    SEEDCHOOSER_BUTTON2_GLOW = 23,
    TOUCH_FRAME_TL = 24,
    TOUCH_FRAME_TR = 25,
    TOUCH_FRAME_BL = 26,
    TOUCH_FRAME_BR = 27,
    SEED_CARD_54 = 28,
    SEED_CARD_55 = 29,
    SEED_CARD_56 = 30,
    SEED_CARD_57 = 31,
    SEED_CARD_58 = 32,
    SEED_CARD_59 = 33,
    DIALOG_BAKED_NORMAL = 34,
    DIALOG_BAKED_TALL = 35,
    Count = 36,
};
inline constexpr std::size_t Count = 36;
extern const Sexy::TextureRegion Images[Count];
inline constexpr bool HasBakedDialogs=true;
extern const Sexy::TextureRegion BakedDialogs[2];
inline constexpr bool HasSeedCards=true;
extern const Sexy::TextureRegion SeedCards[60];
void Load();
void Free();
}
void LoadSceneAtlases();
void FreeSceneAtlases();

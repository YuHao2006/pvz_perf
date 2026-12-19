// Generated from authored half-open track intervals. Source order is preserved.
#pragma once
#include <cstdint>
struct ReanimRange { std::uint8_t begin, end; };
enum class ReanimLook : std::uint8_t {
    Asleep,
    Awake,
    Blink,
    BossPreview,
    Bucket,
    Butter,
    CarryingDoor,
    Cone,
    ContinueButton,
    DaveBlink,
    DaveEyes,
    Disgust,
    Flag,
    FreeHands,
    Headless,
    Helmet,
    Kernel,
    KernelReady,
    KeyShadow,
    LadderGone,
    LostArm,
    LostBox,
    LostBucket,
    LostChops,
    LostCone,
    LostDoor,
    LostFlag,
    LostGlasses,
    LostHardHat,
    LostHat,
    LostHelmet,
    LostPick,
    LostPole,
    LostSpike2,
    LostSpike3,
    MenuTransition,
    MineBody,
    MineLight,
    MountedHead,
    Mustache,
    NoKeyShadow,
    NoTongue,
    OpenEyes,
    PaperGone,
    Plain,
    Preview,
    Recovered,
    ReplacementHead,
    Selector,
    Shaved,
    ShortStem,
    StartButton,
    ThrownImp,
    Tongue,
    Tube,
    UsedBall1,
    UsedBall2,
    UsedBall3,
    UsedBall4,
};
namespace ReanimRanges {
namespace Zombie {
inline constexpr ReanimRange BehindDoor[] = {{0,20},{21,22},{23,30},};
inline constexpr ReanimRange AfterBite[] = {{0,20},{21,30},};
inline constexpr ReanimRange Door[] = {{20,21},};
inline constexpr ReanimRange Hand[] = {{22,23},};
}
namespace Zombie_paper {
inline constexpr ReanimRange Reader[] = {{0,2},{3,21},};
inline constexpr ReanimRange Paper[] = {{21,22},};
inline constexpr ReanimRange Hands[] = {{2,3},{22,23},};
}
namespace Pumpkin {
inline constexpr ReanimRange Back[] = {{0,1},};
inline constexpr ReanimRange Front[] = {{1,2},};
}
namespace Zombie_bungi {
inline constexpr ReanimRange Body[] = {{0,24},};
inline constexpr ReanimRange Arms[] = {{24,28},};
}
namespace Zombie_ladder {
inline constexpr ReanimRange Carrier[] = {{0,15},{18,20},};
inline constexpr ReanimRange Ladder[] = {{15,16},};
inline constexpr ReanimRange Hand[] = {{16,18},};
}
namespace Zombie_boss {
inline constexpr ReanimRange BackArm[] = {{0,13},};
inline constexpr ReanimRange BackLeg[] = {{13,17},};
inline constexpr ReanimRange FrontLeg[] = {{17,22},};
inline constexpr ReanimRange Body[] = {{22,49},};
}
namespace Zombie_boss_iceball {
inline constexpr ReanimRange Body[] = {{0,8},};
inline constexpr ReanimRange Glow[] = {{8,9},};
}
namespace Zombie_boss_fireball {
inline constexpr ReanimRange Body[] = {{0,4},};
inline constexpr ReanimRange Glow[] = {{4,6},};
}
namespace SelectorScreen {
inline constexpr ReanimRange Sky[] = {{0,1},};
inline constexpr ReanimRange Menu[] = {{1,31},};
}
namespace Zombie_hand {
inline constexpr ReanimRange Rocks[] = {{10,24},};
}
namespace treeofWisdom {
inline constexpr ReanimRange Trunk[] = {{0,10},};
inline constexpr ReanimRange Soil[] = {{10,11},};
inline constexpr ReanimRange Roots[] = {{11,56},};
}
namespace Credits_Main {
inline constexpr ReanimRange Background[] = {{0,2},};
inline constexpr ReanimRange Stage[] = {{2,13},};
inline constexpr ReanimRange Actors[] = {{13,17},};
inline constexpr ReanimRange Foreground[] = {{17,22},};
}
namespace Credits_Main2 {
inline constexpr ReanimRange Background[] = {{0,4},};
inline constexpr ReanimRange Stage[] = {{4,13},};
inline constexpr ReanimRange Actors[] = {{13,22},};
inline constexpr ReanimRange Foreground[] = {{22,25},};
}
namespace Credits_Main3 {
inline constexpr ReanimRange Background[] = {{0,4},};
inline constexpr ReanimRange Stage[] = {{4,12},};
inline constexpr ReanimRange Actors[] = {{12,58},};
inline constexpr ReanimRange Foreground[] = {{58,61},};
}
}

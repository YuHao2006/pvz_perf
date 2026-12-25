#pragma once
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "graphics/Graphics.h"
#include "GameConstants.h"

class Plant;
class Zombie;
void ProjectileLoadResources();
void ProjectileFreeResources();
namespace Sexy
{
    class Graphics;
};
using namespace Sexy;

class ProjectileDefinition
{
public:
    ProjectileType          mProjectileType;
    int                     mDamage;
};

enum class ProjectileDrawPhase : std::uint8_t { Boundary, Ground, LawnApproach, PlantLaunch, ZombieForeground, Flight, PostFlight, ScreenForeground };

struct ProjectileDrawPlacement
{
    ProjectileDrawPhase mPhase = ProjectileDrawPhase::Boundary;
    std::uint8_t mRowOrScreenPass = 0;
    int mPosition = 0;

    bool operator==(const ProjectileDrawPlacement&) const = default;
    BoardDrawPlacement Position() const;
    int LegacyOrder() const { return Position().LegacyOrder(); }
};

class Projectile
{
public:
    float mX = 0;
    float mY = 0;
    int mWidth = 0;
    int mHeight = 0;
    int mRow = -1;
    bool mVisible = true;

    ProjectileDrawPlacement mDrawPlacement;
    float                   mPosX;
    float                   mPosY;
    float                   mPosZ;
    ProjectileMotion        mMotionType;
    ProjectileType          mProjectileType;
    int                     mDamageRangeFlags;
    float                   mVelX;
    float                   mVelY;
    float                   mVelZ;
    float                   mAccZ;
    float                   mShadowY;
    float                   mRotation;
    float                   mRotationSpeed;
    AttachmentID            mAttachmentID = ATTACHMENTID_NULL;
    std::int64_t            mCreationTimeNs;

    struct CobTarget { float x; int row; };
    union
    {
        CobTarget           mCob;
        ZombieID            mTargetZombieID;
        int                 mHitTorchwoodGridX = -1;
    };
    int                     mLastPortalX;
    std::uint16_t           mFirstTorchSlot = 0;
    bool                    mOnHighGround;


    Projectile();
    Projectile(int x, int y, BoardDrawPlacement placement, int row, ProjectileType type, std::int64_t birthNs = -1);
    ~Projectile();

    void                    ProjectileInitialize(int theX, int theY, BoardDrawPlacement thePlacement, int theRow, ProjectileType theProjectileType, std::int64_t birthNs = -1);
    void                    RestoreLegacyPlacementOrder(int theOrder);
    int                     LegacyPlacementOrder() const { return mDrawPlacement.LegacyOrder(); }
    void                    SetDrawPlacement(BoardDrawPlacement thePlacement);
    void                    SetFlightDrawRow(int theRow);
    bool                    Update();
    void                    Draw(Graphics* g);
    void                    DrawShadow(Graphics* g);
    bool                    FinishFlight();
    bool                    DoImpact(Zombie* theZombie);
    bool                    UpdateMotion(float ticks = static_cast<float>(Sexy::gUpdateTicks));
    bool                    CheckForCollision();
    [[nodiscard]] Zombie*                 FindCollisionTarget();
    bool                    UpdateLobMotion(float ticks = static_cast<float>(Sexy::gUpdateTicks));
    bool                    CheckForHighGround();
    bool                    CantHitHighGround();
    void                    DoSplashDamage(Zombie* theZombie);
    ProjectileDefinition&   GetProjectileDef();
    unsigned int            GetNonSplashDamageFlags() const;
    inline Rect                    GetProjectileRect()
    {
        // B 形态 -> 常量表 kProjRectRows（原 5 支链合并；行序 = ProjectileType 枚举
        // 序 0..13，NUM_PROJECTILES 锚定）。mW/mH：正值 = 绝对宽/高；负值/0 =
        // mWidth/mHeight 增量（只可放大）；零槽 = 原默认 Rect(mX, mY, mWidth, mHeight)。
        // 表外特例（先行分发）：COBBIG 中心 230 方框；FIREBALL mWidth-10 收窄——
        // 增量编码无法表达负增量，2026-10-03 对拍代理 checksum DIFF 抓获（曾被
        // 编码成 mWidth+10 放大 20px；BUTTER 槽同批被误填豌豆族行，已归零槽）。
        if (mProjectileType == ProjectileType::PROJECTILE_COBBIG)
        {
            return Rect(mX + mWidth / 2 - 115, mY + mHeight / 2 - 115, 230, 230);
        }
        if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
        {
            return Rect(mX, mY, mWidth - 10, mHeight);
        }

        static constexpr struct { int mDX; int mDY; int mW; int mH; } kProjRectRows[(int)ProjectileType::NUM_PROJECTILES] = {
            { -15, 0, -15, 0 },  // 0 PEA
            { -15, 0, -15, 0 },  // 1 SNOWPEA（共体）
            {   0, 0,   0, 0 },  // 2 CABBAGE（原默认）
            {  20, 0,  60, 0 },  // 3 MELON
            {   0, 0,   0, 0 },  // 4 PUFF（原默认）
            {  20, 0,  60, 0 },  // 5 WINTERMELON（共体）
            {   0, 0,   0, 0 },  // 6 FIREBALL（表外特例：mWidth-10 收窄，增量编码不可表达）
            {   0, 0,   0, 0 },  // 7 STAR（原默认）
            { -25, 0, -25, 0 },  // 8 SPIKE
            {   0, 0,   0, 0 },  // 9 BASKETBALL（原默认）
            {   0, 0,   0, 0 },  // 10 KERNEL（原默认）
            {   0, 0,   0, 0 },  // 11 COBBIG（表外特例占位）
            {   0, 0,   0, 0 },  // 12 BUTTER（原链无此支=默认框；曾被误填豌豆族行，对拍抓获已改）
            { -15, 0, -15, 0 },  // 13 ZOMBIE_PEA（共体）
        };
        static_assert(sizeof(kProjRectRows) / sizeof(kProjRectRows[0]) == (int)ProjectileType::NUM_PROJECTILES,
            "kProjRectRows 槽位须与 ProjectileType 枚举同步");

        if ((unsigned)mProjectileType >= sizeof(kProjRectRows) / sizeof(kProjRectRows[0]))
        {
            return Rect(mX, mY, mWidth, mHeight);  // 原 else 兜底
        }

        const auto& aRow = kProjRectRows[(int)mProjectileType];
        const int aWidth = aRow.mW > 0 ? aRow.mW : mWidth - aRow.mW;
        const int aHeight = aRow.mH > 0 ? aRow.mH : mHeight - aRow.mH;
        return Rect(mX + aRow.mDX, mY + aRow.mDY, aWidth, aHeight);
    }
    bool                    UpdateNormalMotion(float ticks = static_cast<float>(Sexy::gUpdateTicks));
    [[nodiscard]] Plant*                  FindCollisionTargetPlant();
    void                    ConvertToFireball(int theGridX);
    void                    ConvertToPea(int theGridX);
    bool                    IsSplashDamage(Zombie* theZombie/* = nullptr*/);
    void                    PlayImpactSound(Zombie* theZombie);
    bool                    PeaAboutToHitTorchwood(const Rect& rect) const;
    void                    TouchTorchwood(int col, const Rect& attack);
    // Contacts run only during this shot's normal update.
    void                    CheckTorchwoods(const class PlantCollisionPass& pass);
    void                    CheckPortals();
    void                    CheckPortal(const class GridItem& entrance, const class GridItem& exit);

};


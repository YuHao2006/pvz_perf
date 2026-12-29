#include "Sexy.TodLib/PagedPool.inl"
#include "Board.h"
#include "Challenge.h"
#include "GridItem.h"
#include "Plant.h"
#include "Zombie.h"
#include "ZombieFlags.h"
#include "Projectile.h"
#include "LawnApp.h"
#include "Resources.h"
#include "GameConstants.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Widget/AchievementsWidget.h"
#include "ProjectileResources.h"
#include "Sexy.TodLib/DefinitionImageRegion.h"
#include "Sexy.TodLib/generated/GeneratedDefinitions.h"
#include "Sexy.TodLib/generated/ParticleEmitters.h"
#include "graphics/RenderInterface.h"
#include "graphics/TextureSource.h"
#include <bit>

namespace
{
auto& gProjectileResources = GeneratedDefinitions::Projectiles;
static_assert((int)ProjectileType::NUM_PROJECTILES == 14);

std::int64_t ProjectileNow()
{
	const auto now = UI::board->mLevelTimeNs;
	if (now > INT64_MAX) throw std::overflow_error("projectile timestamp exceeds clock range");
	return static_cast<std::int64_t>(now);
}
double ProjectileAge(const Projectile& projectile, std::int64_t now = ProjectileNow())
{
	return static_cast<double>(ReanimClock::Subtract(now, projectile.mCreationTimeNs)) /
		10'000'000.0;
}
}

void ProjectileLoadResources()
{
	GeneratedDefinitions::LoadProjectileImages();
}

void ProjectileFreeResources()
{
	GeneratedDefinitions::ReleaseProjectileImages();
}

static ProjectileDefinition gProjectileDefinition[] = {  //0x69F1C0
	{ ProjectileType::PROJECTILE_PEA,           20  },
	{ ProjectileType::PROJECTILE_SNOWPEA,       20  },
	{ ProjectileType::PROJECTILE_CABBAGE,       40  },
	{ ProjectileType::PROJECTILE_MELON,         80  },
	{ ProjectileType::PROJECTILE_PUFF,          20  },
	{ ProjectileType::PROJECTILE_WINTERMELON,   80  },
	{ ProjectileType::PROJECTILE_FIREBALL,      40  },
	{ ProjectileType::PROJECTILE_STAR,          20  },
	{ ProjectileType::PROJECTILE_SPIKE,         20  },
	{ ProjectileType::PROJECTILE_BASKETBALL,    75  },
	{ ProjectileType::PROJECTILE_KERNEL,        20  },
	{ ProjectileType::PROJECTILE_COBBIG,        300 },
	{ ProjectileType::PROJECTILE_BUTTER,        40  },
	{ ProjectileType::PROJECTILE_ZOMBIE_PEA,    20  }
};

Projectile::Projectile() = default;

Projectile::Projectile(int x, int y, BoardDrawPlacement placement, int row, ProjectileType type, std::int64_t birthNs)
{
    ProjectileInitialize(x, y, placement, row, type, birthNs);
}

BoardState::ProjectilePool::SlotIndex BoardState::ProjectilePool::Alloc(
    int x, int y, BoardDrawPlacement placement, int row, ProjectileType type, std::int64_t birthNs)
{
    const auto slot = Base::Alloc();
    drawsReady = false;
    try
    {
        (*this)[slot].ProjectileInitialize(x, y, placement, row, type, birthNs, slot);
    }
    catch (...)
    {
        Free(slot);
        throw;
    }
    return slot;
}

bool BoardState::ProjectilePool::Free(unsigned slot)
{
    drawsReady = false;
    return Base::Free(slot);
}

unsigned BoardState::ProjectilePool::RestoreAt(unsigned slot)
{
    drawsReady = false;
    return Base::RestoreAt(slot);
}

static void ReleaseShotEffect(Projectile& shot)
{
    if (!shot.mAttachments) return;
    if (shot.mProjectileType == PROJECTILE_FIREBALL)
        ReleaseAttachedAnimation(shot.mAttachments);
    else
        ReleaseAttachedParticle(shot.mAttachments);
}

static void UpdateShotEffect(Projectile& shot, std::int64_t nowNs, std::uint64_t delta)
{
    const float y = shot.mPosY + shot.mPosZ;
    if (shot.mProjectileType == PROJECTILE_FIREBALL)
    {
        auto& flame = Effects::animations->mAnimations[shot.mAttachments.slot];
        if (flame.mAnimation.UpdateAt(nowNs, delta))
        {
            ReleaseAttachedAnimation(shot.mAttachments);
            return;
        }
        const auto position = flame.mOffset * SexyVector2(shot.mPosX, y);
        flame.mAnimation.mOverlayMatrix.m02 = position.x;
        flame.mAnimation.mOverlayMatrix.m12 = position.y;
    }
    else if (auto* trail = UpdateAttachedParticle(shot.mAttachments, nowNs, delta))
        trail->SystemMove(shot.mPosX + trail->mOffset.x, y + trail->mOffset.y);
}

Projectile::~Projectile()
{
    ReleaseShotEffect(*this);
}

//0x46C730
void Projectile::ProjectileInitialize(int theX, int theY, BoardDrawPlacement thePlacement, int theRow, ProjectileType theProjectileType, std::int64_t birthNs, unsigned slot)
{
	mCreationTimeNs = birthNs < 0 ? ProjectileNow() : birthNs;
	int aGridX = UI::board->PixelToGridXKeepOnBoard(theX, theY);
	mProjectileType = theProjectileType;
	mPosX = theX;
	mPosY = theY;
	mPosZ = 0.0f;
	mVelX = 3.33f;
	mVelY = 0.0f;
	mVelZ = 0.0f;
	mAccZ = 0.0f;
	mShadowY = UI::board->GridToPixelY(aGridX, theRow) + 67.0f;
    const auto* pass = PlantCollisionPass::ForBoard(*UI::board);
    mFirstTorchSlot = pass ? pass->FirstTorchSlot() : 0;
    if (theProjectileType == PROJECTILE_COBBIG)
        mCob = {};
    else
        mHitTorchwoodGridX = -1;
	mMotionType = ProjectileMotion::MOTION_STRAIGHT;
	mRow = theRow;
	mDamageRangeFlags = 0;

	mAttachments = {};
	mOnHighGround = UI::board->mGridSquareType[aGridX][theRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND;
	// GOTY 1.2.0.1073 only raises the projectile shadow on the left roof slope.
	if (UI::board->StageHasRoof() && theX < 480)
	{
		mShadowY -= 12.0f;
	}
	SetDrawPlacement(thePlacement);
	mRotation = 0.0f;
	mRotationSpeed = 0.0f;
	mWidth = mProjectileType == ProjectileType::PROJECTILE_COBBIG ?
		gProjectileResources.mProjectiles[mProjectileType].mSource.mWidth : 40;
	mHeight = mProjectileType == ProjectileType::PROJECTILE_COBBIG ?
		gProjectileResources.mProjectiles[mProjectileType].mSource.mHeight : 40;

	// B 形态 -> 常量表 kProjInitRows（原 9 支链合并；行序 = ProjectileType 枚举序
	// 0..13，NUM_PROJECTILES 锚定）。mSpeedLo/mSpeedHi 双 0 槽 = 原链不改角速度
	// （亦不消耗 RNG）；FIREBALL 断言在表外，COBBIG 尺寸来自编译后的源矩形；零槽 =
	// 原链不匹配。
	static constexpr struct {
		float mRotation;            // 初始角（mRandomRot 时忽略）
		float mSpeedLo;             // 角速度区间；双 0 = 不赋值
		float mSpeedHi;
		float mShadowDY;            // mShadowY 修正；0 = 不修正
		ParticleEffect mTrail;      // 附加尾迹粒子；PARTICLE_NONE = 无
		float mTrailOffX;
		float mTrailOffY;
		bool mRandomRot;            // 初始角随机取 [0,2PI)
		bool mFlipSpeed;            // 50% 概率角速度取反
	} kProjInitRows[(int)ProjectileType::NUM_PROJECTILES] = {
		{ 0.0f,              0.0f,   0.0f,   0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 0 PEA
		{ 0.0f,              0.0f,   0.0f,   0.0f, ParticleEffect::PARTICLE_SNOWPEA_TRAIL, 8.0f, 13.0f, false, false },  // 1 SNOWPEA
		{ (float)(-7 * PI / 25), -0.08f, -0.02f,  0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 2 CABBAGE
		{ (float)(-2 * PI / 5),  -0.08f, -0.02f,  0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 3 MELON
		{ 0.0f,              0.0f,   0.0f,   0.0f, ParticleEffect::PARTICLE_PUFFSHROOM_TRAIL, 13.0f, 13.0f, false, false },  // 4 PUFF
		{ (float)(-2 * PI / 5),  -0.08f, -0.02f,  0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 5 WINTERMELON
		{ 0.0f,              0.0f,   0.0f,   0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 6 FIREBALL
		{ 0.0f,              0.05f,  0.1f,  15.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, true  },  // 7 STAR
		{ 0.0f,              0.0f,   0.0f,   0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 8 SPIKE
		{ 0.0f,              0.05f,  0.1f,   0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, true,  false },  // 9 BASKETBALL
		{ 0.0f,             -0.2f,  -0.08f,  0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 10 KERNEL
		{ (float)(PI / 2),   0.0f,   0.0f,   0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 11 COBBIG
		{ (float)(-7 * PI / 25), -0.08f, -0.02f,  0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 12 BUTTER
		{ 0.0f,              0.0f,   0.0f,   0.0f, ParticleEffect::PARTICLE_NONE,       0.0f,  0.0f, false, false },  // 13 ZOMBIE_PEA
	};
	static_assert(sizeof(kProjInitRows) / sizeof(kProjInitRows[0]) == (int)ProjectileType::NUM_PROJECTILES,
		"kProjInitRows 槽位须与 ProjectileType 枚举同步");

	if ((unsigned)mProjectileType < sizeof(kProjInitRows) / sizeof(kProjInitRows[0]))
	{
		const auto& aRow = kProjInitRows[(int)mProjectileType];
		mRotation = aRow.mRandomRot ? RandRangeFloat(0.0f, 2 * PI) : aRow.mRotation;
		if (aRow.mSpeedLo != 0.0f || aRow.mSpeedHi != 0.0f)
		{
			mRotationSpeed = RandRangeFloat(aRow.mSpeedLo, aRow.mSpeedHi);
			if (aRow.mFlipSpeed && Rand(2) == 0)
			{
				mRotationSpeed = -mRotationSpeed;
			}
		}
		if (aRow.mShadowDY != 0.0f)
		{
			mShadowY += aRow.mShadowDY;
		}
		if (aRow.mTrail != ParticleEffect::PARTICLE_NONE)
		{
			const auto aParticle = Effects::AddTodParticle(mPosX + aRow.mTrailOffX, mPosY + aRow.mTrailOffY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), aRow.mTrail, mCreationTimeNs, 0, ParticleOwner::Object);
			LinkParticle(mAttachments, aParticle, aRow.mTrailOffX, aRow.mTrailOffY,
                AttachmentHandle::ShotOwner | slot);
		}
	}

	// 表外特例：FIREBALL 不应经 ProjectileInitialize 产生（原链内联断言）
	if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
	{
		TOD_ASSERT(false);
	}

	mX = (int)mPosX;
	mY = (int)mPosY;
}

//0x46CAA0
Plant* Projectile::FindCollisionTargetPlant()
{
	return UI::board->FindProjectilePlant(mRow, GetProjectileRect(), mProjectileType == PROJECTILE_ZOMBIE_PEA);
}

void Projectile::CheckTorchwoods(const PlantCollisionPass& pass, unsigned slot)
{
    unsigned first = mFirstTorchSlot;
    mFirstTorchSlot = 0;
    if (first >= pass.FirstTorchSlot())
        return;
    const auto box = GetProjectileRect();
    while (auto* plant = pass.NextTorchwood(mRow, box, first, mHitTorchwoodGridX))
    {
        TouchTorchwood(plant->mPlantCol, plant->GetPlantAttackRect(), slot);
        if (mProjectileType == PROJECTILE_FIREBALL)
            return;
        first = UI::board->PlantSlotOf(plant) + 1;
    }
}

void BoardState::ProjectilePortals::Invalidate() noexcept
{
    routes.clear();
}

// Routes are directional. A closing gate can still be an exit, and the first
// other slot of the same shape wins in each direction during relocation.
void BoardState::ProjectilePortals::Prepare(Challenge& challenge)
{
    if (!routes.empty())
        return;

    const auto& gates = BoardState::gridItems.mPortalSlots;
    routes.resize(gates.size());
    first.fill(-1);
    // Prepend in reverse slot order. The common endpoint of two adjacent
    // intervals belongs to the lower slot, including the off-lawn column.
    for (int i = static_cast<int>(gates.size()) - 1; i >= 0; --i)
    {
        auto& gate = BoardState::gridItems[gates[i]];
        if (!gate.IsOpenPortal() || static_cast<unsigned>(gate.mGridY) >= first.size() ||
            static_cast<unsigned>(gate.mGridX) >= GRID_ITEM_COLUMNS)
            continue;
        const auto* exit = challenge.GetOtherPortal(&gate);
        if (!exit)
            continue;

        auto& head = first[gate.mGridY];
        routes[i] = {gate.mGridX * 80 + 15, exit->mGridX, exit->mGridY,
            static_cast<std::int16_t>(gate.mGridX), head};
        head = static_cast<std::int16_t>(i);
    }
}

void BoardState::ProjectilePortals::Cross(::Projectile& shot) const
{
    if (shot.mMotionType != MOTION_STRAIGHT || static_cast<unsigned>(shot.mRow) >= first.size())
        return;
    auto index = first[shot.mRow];
    if (index < 0)
        return;

    const Rect box = shot.GetProjectileRect();
    const int center = box.mX + box.mWidth / 2;
    for (; index >= 0; index = routes[index].next)
    {
        const auto& route = routes[index];
        if (route.column == shot.mLastPortalX || center < route.left || center > route.left + 80)
            continue;

        const int dy = (route.exitRow - shot.mRow) * 100;
        shot.mX += route.exitColumn * 80 - center + 60;
        shot.mPosX = shot.mX;
        shot.mRow = route.exitRow;
        shot.mY += dy;
        shot.mPosY = shot.mY;
        shot.mShadowY += dy;
        shot.mLastPortalX = route.exitColumn;
        shot.SetFlightDrawRow(shot.mRow);
        return;
    }
}

void Projectile::TouchTorchwood(int col, const Rect& attack, unsigned slot)
{
	if ((mProjectileType != PROJECTILE_PEA && mProjectileType != PROJECTILE_SNOWPEA) ||
		mHitTorchwoodGridX == col)
		return;
	const Rect shot = GetProjectileRect();
	if (shot.mX + shot.mWidth < attack.mX + 10 || shot.mX > attack.mX + attack.mWidth - 10)
		return;
	if (mProjectileType == PROJECTILE_PEA)
		ConvertToFireball(col, slot);
	else
		ConvertToPea(col);
}

//0x46CC30
bool Projectile::PeaAboutToHitTorchwood(const Rect& rect) const
{
	if (mMotionType != ProjectileMotion::MOTION_STRAIGHT)
		return false;

	if (mProjectileType != ProjectileType::PROJECTILE_PEA && mProjectileType != ProjectileType::PROJECTILE_SNOWPEA)
		return false;

	return UI::board->PeaOverlapsTorchwood(mRow, mHitTorchwoodGridX, rect);
}

// Collision tests only inspect the row. Resolve the object and its visual
// column from the same page, with no further slot-to-page lookup.
template<class Visit>
void BoardState::PagedZombiePool::ReadRow(unsigned row, bool charmed, Visit&& visit)
{
    const unsigned end = ActivePageCount() * PageSize;
    for (unsigned base = 0; base < end; base += PageSize)
    {
        auto& page = Storage(base);
        for (const auto local : page.IndexSlots(charmed, row))
            visit(base + local, page[local], page.visuals[local]);
    }
}

//0x46CD40
Zombie* Projectile::FindCollisionTarget()
{
	const Rect aProjectileRect = GetProjectileRect();
	if (PeaAboutToHitTorchwood(aProjectileRect))
		return nullptr;

	Zombie* aBestZombie = nullptr;
	int aMinX = 0;

	const int right = aProjectileRect.mX + aProjectileRect.mWidth;
	const bool ignoreDigger = mProjectileType == PROJECTILE_STAR && ProjectileAge(*this) < 25 && mVelX >= 0.0f;
	const auto consider = [&](unsigned slot, Zombie& zombie, const ZombieVisuals& view)
	{
		if (!zombie.MayOverlapX(aProjectileRect.mX, right, view.mX))
			return;
		if (aBestZombie && (view.mX > aMinX ||
			(view.mX == aMinX && slot > UI::board->ZombieSlotOf(aBestZombie))))
			return;
		if (ignoreDigger && view.mZombieType == ZOMBIE_DIGGER)
			return;
		if (view.mZombiePhase == PHASE_SNORKEL_WALKING_IN_POOL && mPosZ <= 45.0f)
			return;
		const Rect hit = zombie.GetHorizontalZombieRect();
		if (hit.mX <= right && hit.mX + hit.mWidth >= aProjectileRect.mX &&
			zombie.EffectedByDamage(mDamageRangeFlags, hit.mX))
		{
			aBestZombie = &zombie;
			aMinX = static_cast<int>(view.mX);
		}
	};

	if (static_cast<unsigned>(mRow) >= MAX_GRID_SIZE_Y)
		return nullptr;
	const bool charmed = DamageSide(mDamageRangeFlags) == ZombieSide::Charmed;
	BoardState::zombies.ReadRow(mRow, charmed, consider);
	for (const auto slot : UI::board->BossZombieSlots())
		consider(slot, BoardState::zombies[slot], BoardState::zombies.Visuals(slot));
	return aBestZombie;
}

namespace
{
bool OutsideBoard(const Projectile& shot)
{
    return shot.mPosX > WIDE_BOARD_WIDTH || shot.mPosX + shot.mWidth < 0.0f;
}

// Valid for one motion step only. Steering moves the projectile, not its target.
struct HomingTarget
{
    Zombie* zombie;
    Rect bounds;

    explicit HomingTarget(const Projectile& shot)
        : zombie(UI::board->ZombieTryToGet(shot.mTargetZombieID))
    {
        if (zombie && zombie->EffectedByDamage(static_cast<unsigned>(shot.mDamageRangeFlags)))
            bounds = zombie->GetZombieRect();
        else
            zombie = nullptr;
    }

    bool CheckImpact(Projectile& shot) const
    {
        // UpdateMotion commits mX/mY later. Only the vertical test uses the new position.
        if (zombie && GetRectOverlap(shot.GetProjectileRect(), bounds) >= 0 &&
            shot.mPosY > bounds.mY && shot.mPosY < bounds.mY + bounds.mHeight)
            return shot.DoImpact(zombie);
        return false;
    }
};
}

//0x46CE80
bool Projectile::CheckForCollision()
{
	if ((mMotionType == ProjectileMotion::MOTION_PUFF && ProjectileAge(*this) >= 75) || OutsideBoard(*this))
	{
		return FinishFlight();
	}

	if (mMotionType == ProjectileMotion::MOTION_HOMING)
	{
		return HomingTarget(*this).CheckImpact(*this);
	}

	if (mProjectileType == ProjectileType::PROJECTILE_STAR && (mPosY > 600.0f || mPosY < 40.0f))
	{
		return FinishFlight();
	}

	if ((mProjectileType == ProjectileType::PROJECTILE_PEA || mProjectileType == ProjectileType::PROJECTILE_STAR) && mShadowY - mPosY > 90.0f)
	{
		return false;
	}

	if (mMotionType == ProjectileMotion::MOTION_FLOAT_OVER)
	{
		return false;
	}

	if (mProjectileType == ProjectileType::PROJECTILE_ZOMBIE_PEA)
	{
		Plant* aPlant = FindCollisionTargetPlant();
		if (aPlant)
		{
			const ProjectileDefinition& aProjectileDef = GetProjectileDef();
			aPlant->TakeDamage(aProjectileDef.mDamage);
			aPlant->Appearance().mEatenFlashEndTimeNs = std::max(aPlant->Appearance().mEatenFlashEndTimeNs, static_cast<std::int64_t>(UI::board->mLevelTimeNs) + 250'000'000);

			Lawn::PlayFoley(FoleyType::FOLEY_SPLAT);
			Effects::AddTodParticle(mPosX - 3.0f, mPosY + 17.0f, mDrawPlacement.Position().Shifted(1), ParticleEffect::PARTICLE_PEA_SPLAT, static_cast<std::int64_t>(UI::board->mLevelTimeNs));
			return FinishFlight();
		}
		return false;
	}

	Zombie* aZombie = FindCollisionTarget();
	if (aZombie)
	{
		if (aZombie->Visuals().mOnHighGround && CantHitHighGround())
		{
			return false;
		}

		return DoImpact(aZombie);
	}
    return false;
}

//0x46D090
bool Projectile::CantHitHighGround()
{
	if (mMotionType == ProjectileMotion::MOTION_BACKWARDS || mMotionType == ProjectileMotion::MOTION_HOMING)
		return false;

	return (
		mProjectileType == ProjectileType::PROJECTILE_PEA ||
		mProjectileType == ProjectileType::PROJECTILE_SNOWPEA ||
		mProjectileType == ProjectileType::PROJECTILE_STAR ||
		mProjectileType == ProjectileType::PROJECTILE_PUFF ||
		mProjectileType == ProjectileType::PROJECTILE_FIREBALL
		) && !mOnHighGround;
}

//0x46D0D0
bool Projectile::CheckForHighGround()
{
	float aShadowDelta = mShadowY - mPosY;

	if (mProjectileType == ProjectileType::PROJECTILE_PEA ||
		mProjectileType == ProjectileType::PROJECTILE_SNOWPEA ||
		mProjectileType == ProjectileType::PROJECTILE_FIREBALL ||
		mProjectileType == ProjectileType::PROJECTILE_SPIKE ||
		mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		if (aShadowDelta < 28.0f)
		{
			return DoImpact(nullptr);
		}
	}

	if (mProjectileType == ProjectileType::PROJECTILE_PUFF && aShadowDelta < 0.0f)
	{
		return DoImpact(nullptr);
	}

	if (mProjectileType == ProjectileType::PROJECTILE_STAR && aShadowDelta < 23.0f)
	{
		return DoImpact(nullptr);
	}

	if (CantHitHighGround())
	{
		int aGridX = UI::board->PixelToGridXKeepOnBoard(mPosX + 30, mPosY);
		if (UI::board->mGridSquareType[aGridX][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND)
		{
			return DoImpact(nullptr);
		}
	}
    return false;
}

//0x46D1F0
bool Projectile::IsSplashDamage(Zombie* theZombie)
{
	if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL && theZombie && theZombie->IsFireResistant())
		return false;

	return
		mProjectileType == ProjectileType::PROJECTILE_MELON ||
		mProjectileType == ProjectileType::PROJECTILE_WINTERMELON ||
		mProjectileType == ProjectileType::PROJECTILE_FIREBALL;
}

//0x46D230
unsigned int Projectile::GetNonSplashDamageFlags() const
{
	unsigned int flags = 0;
	if (mMotionType == MOTION_LOBBED || mMotionType == MOTION_BACKWARDS ||
		(mMotionType == MOTION_STAR && mVelX < 0.0f))
		flags |= 1u << DAMAGE_BYPASSES_SHIELD;
	if (mProjectileType == PROJECTILE_SNOWPEA)
		flags |= 1u << DAMAGE_FREEZE;
	return flags;
}

//0x46D390
void Projectile::DoSplashDamage(Zombie* theZombie)
{
	const BoardState::ActorAction damagePass;
	const bool fire = mProjectileType == PROJECTILE_FIREBALL;
	const auto side = DamageSide(mDamageRangeFlags);
	const int reach = fire ? 0 : 1;
	const int firstRow = std::max(mRow - reach, 0);
	const int lastRow = std::min(mRow + reach, MAX_GRID_SIZE_Y - 1);
	const Rect splash = GetProjectileRect();
	const int right = splash.mX + (fire ? 100 : splash.mWidth);
	const auto hit = [&](Zombie* target)
	{
		if (fire && target->IsFireResistant())
			return false;
		const Rect box = target->GetHorizontalZombieRect();
		return box.mX <= right && box.mX + box.mWidth >= splash.mX &&
			target->EffectedByDamage(mDamageRangeFlags, box.mX);
	};

	// Damage can change a later target's eligibility, but dead slots remain
	// indexed throughout this impact. Reuse row views across both passes.
	ZombieRowSlots rows[3];
	const auto bosses = UI::board->BossZombieSlots();
	int candidates = static_cast<int>(bosses.size());
	for (int row = firstRow; row <= lastRow; ++row)
	{
		const auto slots = UI::board->ZombieSlotsInRow(row, side == ZombieSide::Charmed);
		rows[row - firstRow] = slots;
		candidates += static_cast<int>(slots.size());
	}
	const auto visit = [&](auto apply)
	{
		for (int row = firstRow; row <= lastRow; ++row)
			for (const auto slot : rows[row - firstRow])
				apply(&BoardState::zombies[slot]);
		for (const auto slot : bosses)
			apply(&BoardState::zombies[slot]);
	};

	const int directDamage = GetProjectileDef().mDamage;
	const int limit = fire ? directDamage : directDamage * 7;
	int splashDamage = directDamage / 3;
	if (splashDamage * candidates > limit)
	{
		int count = 0;
		visit([&](Zombie* target) {
			if (target != theZombie && hit(target))
				++count;
		});
		const int total = count * splashDamage;
		if (total > limit)
			splashDamage = std::max(1, directDamage * limit / (total * 3));
	}

	const unsigned flags = (1u << DAMAGE_HITS_SHIELD_AND_BODY) |
		(mProjectileType == PROJECTILE_WINTERMELON ? 1u << DAMAGE_FREEZE : 0u);
	const auto now = static_cast<std::int64_t>(UI::board->mLevelTimeNs);
	const auto visual = Effects::animations->mVisualTimeNs;
	const auto animationNow = now;
	visit([&](Zombie* target) {
		if (hit(target))
			target->TakeDamage(now, visual, animationNow, target == theZombie ? directDamage : splashDamage, flags);
	});
}

namespace
{
struct ProjectileStep
{
    const std::int64_t now = UI::board ? ProjectileNow() : 0;
    const std::uint64_t deltaNs = Sexy::gUpdateIntervalNs;
    const float ticks = static_cast<float>(Sexy::gUpdateTicks);
    const bool highGravity = Lawn::gameMode == GAMEMODE_LIMBO_HIGH_GRAVITY;

    float Delta(float speed) const { return speed * ticks; }

    void MoveWithShadow(Projectile& shot) const
    {
        const float dy = Delta(shot.mVelY);
        shot.mPosX += Delta(shot.mVelX);
        shot.mPosY += dy;
        shot.mShadowY += dy;
    }

    void ApplyHighGravity(Projectile& shot) const;
    bool UpdateHomingMotion(Projectile& shot) const;
    bool Normal(Projectile& shot) const;
    bool Lob(Projectile& shot) const;
    bool Advance(Projectile& shot, bool onRoof) const;
};

//0x46D490
// GOTY @Patoke: 0x471B41
bool ProjectileStep::Lob(Projectile& shot) const
{
	if (shot.mProjectileType == ProjectileType::PROJECTILE_COBBIG && shot.mVelZ < 0.0f && shot.mPosZ < -700.0f)
	{
		shot.mVelZ = 8.0f;
		shot.mRow = shot.mCob.row;
		shot.mPosX = shot.mCob.x;
		const int column = UI::board->PixelToGridXKeepOnBoard(shot.mCob.x, 0);
		shot.mPosY = UI::board->GridToPixelY(column, shot.mCob.row);
		shot.mShadowY = shot.mPosY + 67.0f;
		shot.mRotation = -PI / 2;
	}

	const float acceleration = Delta(shot.mAccZ);
	shot.mVelZ += acceleration;
	if (highGravity)
		shot.mVelZ += acceleration;
	shot.mPosX += Delta(shot.mVelX);
	shot.mPosY += Delta(shot.mVelY);
	shot.mPosZ += Delta(shot.mVelZ);

	const bool isRising = shot.mVelZ < 0.0f;
	if (isRising && (shot.mProjectileType == ProjectileType::PROJECTILE_BASKETBALL || shot.mProjectileType == ProjectileType::PROJECTILE_COBBIG))
	{
		return false;
	}
	if (ProjectileAge(shot, now) > 20)
	{
		if (isRising)
		{
			return false;
		}

		float aMinCollisionZ = 0.0f;

		// B 形态 -> 常量表 kProjMinCollisionZ（原 5 支链合并；行序 =
		// ProjectileType 枚举序 0..13，NUM_PROJECTILES 锚定；0 槽 = 原默认 0）
		static constexpr float kProjMinCollisionZ[(int)ProjectileType::NUM_PROJECTILES] = {
			0.0f,    // 0 PEA（原默认）
			0.0f,    // 1 SNOWPEA（原默认）
			-30.0f,  // 2 CABBAGE
			-35.0f,  // 3 MELON
			0.0f,    // 4 PUFF（原默认）
			-35.0f,  // 5 WINTERMELON（共体）
			0.0f,    // 6 FIREBALL（原默认）
			0.0f,    // 7 STAR（原默认）
			0.0f,    // 8 SPIKE（原默认）
			60.0f,   // 9 BASKETBALL
			-30.0f,  // 10 KERNEL（共体）
			-60.0f,  // 11 COBBIG
			-32.0f,  // 12 BUTTER
			0.0f,    // 13 ZOMBIE_PEA（原默认）
		};
		static_assert(sizeof(kProjMinCollisionZ) / sizeof(kProjMinCollisionZ[0]) == (int)ProjectileType::NUM_PROJECTILES,
			"kProjMinCollisionZ 槽位须与 ProjectileType 枚举同步");

		if ((unsigned)shot.mProjectileType < sizeof(kProjMinCollisionZ) / sizeof(kProjMinCollisionZ[0]))
		{
			aMinCollisionZ = kProjMinCollisionZ[(int)shot.mProjectileType];
		}
		if (UI::board->mPlantRow[shot.mRow] == PlantRowType::PLANTROW_POOL)
		{
			aMinCollisionZ += 40.0f;
		}

		if (shot.mPosZ <= aMinCollisionZ)
		{
			return false;
		}
	}

	Plant* aPlant = nullptr;
	Zombie* aZombie = nullptr;
	if (shot.mProjectileType == ProjectileType::PROJECTILE_BASKETBALL || shot.mProjectileType == ProjectileType::PROJECTILE_ZOMBIE_PEA)
	{
		aPlant = shot.FindCollisionTargetPlant();
	}
	else
	{
		aZombie = shot.FindCollisionTarget();
	}

	float aGroundZ = 80.0f;
	if (shot.mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		aGroundZ = -40.0f;
	}
	bool hitGround = shot.mPosZ > aGroundZ;
	if (aZombie == nullptr && aPlant == nullptr && !hitGround)
	{
		return false;
	}

	if (aPlant)
	{
		Plant* aUmbrellaPlant = UI::board->FindUmbrellaPlant(aPlant->mPlantCol, aPlant->mRow);
		if (aUmbrellaPlant)
		{
			if (aUmbrellaPlant->mState == PlantState::STATE_UMBRELLA_REFLECTING)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_SPLAT);
				auto aPlacement = BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 2);
				Effects::AddTodParticle(shot.mPosX + 20.0f, shot.mPosY + 20.0f, aPlacement, ParticleEffect::PARTICLE_UMBRELLA_REFLECT, now);
				return shot.FinishFlight();
			}
			else if (aUmbrellaPlant->mState != PlantState::STATE_UMBRELLA_TRIGGERED)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_UMBRELLA);
				aUmbrellaPlant->DoSpecial(now, Effects::animations->mVisualTimeNs, now);
			}
		}
		else
		{
			aPlant->TakeDamage(shot.GetProjectileDef().mDamage);
			aPlant->Appearance().mEatenFlashEndTimeNs = std::max(aPlant->Appearance().mEatenFlashEndTimeNs, now + 250'000'000);
			Lawn::PlayFoley(FoleyType::FOLEY_SPLAT);
			return shot.FinishFlight();
		}
	}
	else if (shot.mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		// @Patoke: implemented
		int aBeforeGargantuarCount = UI::board->GetLiveGargantuarCount();
		UI::board->KillAllZombiesInRadius(shot.mRow, shot.mPosX + 80, shot.mPosY + 40, 115, 1, true, shot.mDamageRangeFlags);
		int aAfterGargantuarCount = UI::board->GetLiveGargantuarCount();
		UI::board->mGargantuarsKillsByCornCob += aBeforeGargantuarCount - aAfterGargantuarCount;
		if (UI::board->mGargantuarsKillsByCornCob >= 2)
			ReportAchievement::GiveAchievement(PopcornParty, true);

		return shot.DoImpact(nullptr);
	}
	else
	{
		return shot.DoImpact(aZombie);
	}
    return false;
}

void ProjectileStep::ApplyHighGravity(Projectile& shot) const
{
    if (highGravity)
    {
        shot.mVelZ += Delta(shot.mMotionType == MOTION_FLOAT_OVER ? 0.004f : 0.2f);
        shot.mPosY += Delta(shot.mVelZ);
    }
}

bool ProjectileStep::UpdateHomingMotion(Projectile& shot) const
{
    const HomingTarget target(shot);
    if (target.zombie)
    {
        const Rect& rect = target.bounds;
        const SexyVector2 center(rect.mX + rect.mWidth / 2, rect.mY + rect.mHeight / 2);
        const SexyVector2 origin(shot.mPosX + shot.mWidth / 2, shot.mPosY + shot.mHeight / 2);
        const SexyVector2 toTarget = (center - origin).Normalize();
        SexyVector2 motion(shot.mVelX, shot.mVelY);
        motion += toTarget * Delta(0.001f * static_cast<float>(ProjectileAge(shot, now)));
        motion = motion.Normalize() * 2.0f;
        shot.mVelX = motion.x;
        shot.mVelY = motion.y;
        shot.mRotation = -atan2(shot.mVelY, shot.mVelX);
    }

    MoveWithShadow(shot);
    shot.mRow = UI::board->PixelToGridYKeepOnBoard(shot.mPosX, shot.mPosY);
    ApplyHighGravity(shot);
    if (OutsideBoard(shot))
        return shot.FinishFlight();
    return target.CheckImpact(shot);
}

//0x46D890
bool ProjectileStep::Normal(Projectile& shot) const
{
    switch (shot.mMotionType)
    {
    case ProjectileMotion::MOTION_THREEPEATER: {
        shot.mPosX += Delta(shot.mVelX);
        shot.mPosY += Delta(shot.mVelY);
        shot.mVelY *= std::max(0.0f, 1.0f - Delta(0.03f));
        shot.mShadowY += Delta(shot.mVelY);
        break;
    }
    case ProjectileMotion::MOTION_BEE: {
        if (ProjectileAge(shot, now) < 60)
            shot.mPosY -= Delta(0.5f);
        shot.mPosX += Delta(shot.mVelX);
        break;
    }
    case ProjectileMotion::MOTION_BEE_BACKWARDS: {
        if (ProjectileAge(shot, now) < 60)
            shot.mPosY -= Delta(0.5f);
        shot.mPosX -= Delta(std::fabs(shot.mVelX));
        break;
    }
    case ProjectileMotion::MOTION_BACKWARDS:
        shot.mPosX -= Delta(std::fabs(shot.mVelX));
        break;
    case ProjectileMotion::MOTION_STAR: {
        MoveWithShadow(shot);

        if (shot.mVelY != 0.0f)
        {
            shot.mRow = UI::board->PixelToGridYKeepOnBoard(shot.mPosX, shot.mPosY);
        }
        break;
    }
    case ProjectileMotion::MOTION_FLOAT_OVER: {
        if (shot.mVelZ < 0.0f)
        {
            shot.mVelZ += Delta(0.002f);
            shot.mVelZ = std::min(shot.mVelZ, 0.0f);
            shot.mPosY += Delta(shot.mVelZ);
            shot.mRotation = 0.3f - 0.7f * shot.mVelZ * PI * 0.25f;
        }
        shot.mPosX += Delta(0.4f);
        break;
    }
    case ProjectileMotion::MOTION_HOMING:
        return UpdateHomingMotion(shot) || shot.CheckForHighGround();
    default:
        shot.mPosX += Delta(shot.mVelX);
        break;
    }

    ApplyHighGravity(shot);
    return shot.CheckForCollision() || shot.CheckForHighGround();
}

//0x46DC70
bool ProjectileStep::Advance(Projectile& shot, bool onRoof) const
{
    const int oldRow = shot.mRow;
    // A flat row has constant Y. Roof movement uses the pre-impact row for both samples.
    const bool followsRoof = onRoof && shot.mProjectileType != PROJECTILE_COBBIG;
    const float oldRoofY = followsRoof ? UI::board->GetPosYBasedOnRow(shot.mPosX, oldRow) : 0.0f;
    const bool finished = shot.mMotionType == MOTION_LOBBED ? Lob(shot) : Normal(shot);

    if (followsRoof)
    {
        const float roofDelta = UI::board->GetPosYBasedOnRow(shot.mPosX, oldRow) - oldRoofY;
        if (shot.mMotionType == MOTION_FLOAT_OVER || shot.mMotionType == MOTION_LOBBED)
            shot.mPosY += roofDelta;
        if (shot.mMotionType == MOTION_LOBBED)
            shot.mPosZ -= roofDelta;
        shot.mShadowY += roofDelta;
    }

    shot.mX = (int)shot.mPosX;
    shot.mY = (int)(shot.mPosY + shot.mPosZ);
    return finished;
}
}

bool Projectile::UpdateMotion(bool onRoof)
{
    return ProjectileStep{}.Advance(*this, onRoof);
}

bool Projectile::UpdateLobMotion()
{
    return ProjectileStep{}.Lob(*this);
}

bool Projectile::UpdateNormalMotion()
{
    return ProjectileStep{}.Normal(*this);
}

//0x46DD30
void Projectile::PlayImpactSound(Zombie* theZombie)
{
	bool aPlayHelmSound = true;
	bool aPlaySplatSound = true;
	if (mProjectileType == ProjectileType::PROJECTILE_KERNEL)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_KERNEL_SPLAT);
		aPlayHelmSound = false;
		aPlaySplatSound = false;
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_BUTTER)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_BUTTER);
		aPlaySplatSound = false;
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL && IsSplashDamage(theZombie))
	{
		Lawn::PlayFoley(FoleyType::FOLEY_IGNITE);
		aPlayHelmSound = false;
		aPlaySplatSound = false;
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_MELON || mProjectileType == ProjectileType::PROJECTILE_WINTERMELON)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_MELONIMPACT);
		aPlaySplatSound = false;
	}

	if (aPlayHelmSound && theZombie)
	{
		if (theZombie->mHelmType == HELMTYPE_PAIL)
		{
			Lawn::PlayFoley(FoleyType::FOLEY_SHIELD_HIT);
			aPlaySplatSound = false;
		}
		else if (theZombie->mHelmType == HELMTYPE_TRAFFIC_CONE || theZombie->mHelmType == HELMTYPE_DIGGER || theZombie->mHelmType == HELMTYPE_FOOTBALL)
		{
			Lawn::PlayFoley(FoleyType::FOLEY_PLASTIC_HIT);
		}
	}

	if (aPlaySplatSound)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_SPLAT);
	}
}

//0x46E000
bool Projectile::DoImpact(Zombie* theZombie)
{
	const BoardState::ActorAction impact;
	PlayImpactSound(theZombie);

	if (IsSplashDamage(theZombie))
	{
		if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL && theZombie)
		{
			theZombie->RemoveColdEffects(static_cast<std::int64_t>(UI::board->mLevelTimeNs));
		}

		DoSplashDamage(theZombie);
	}
	else if (theZombie)
	{
		const unsigned int aDamageFlags = GetNonSplashDamageFlags();
		theZombie->TakeDamage(static_cast<std::int64_t>(UI::board->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(UI::board->mLevelTimeNs), GetProjectileDef().mDamage, aDamageFlags);
	}

	float aLastPosX = mPosX - Sexy::UpdateDelta(mVelX);
	float aLastPosY = mPosY + mPosZ - Sexy::UpdateDelta(mVelY + mVelZ);
	ParticleEffect aEffect = ParticleEffect::PARTICLE_NONE;

	float aSplatPosX = mPosX + 12.0f;
	float aSplatPosY = mPosY + 12.0f;

	// B 形态 -> 常量表 kProjSplatRows（原 10 支链中 6 支同构溅落合并；行序 =
	// ProjectileType 枚举序 0..13，NUM_PROJECTILES 锚定）。mFromLastPos = true
	// 时以 aLastPos 为基绝对改写（原 CABBAGE/BUTTER 支），否则以默认 aSplatPos
	// 为基做增量；NONE 槽 = 表外特例或原链不溅落。
	static constexpr struct { ParticleEffect mEffect; float mOffX; float mOffY; bool mFromLastPos; } kProjSplatRows[(int)ProjectileType::NUM_PROJECTILES] = {
		{ ParticleEffect::PARTICLE_PEA_SPLAT,      -15.0f,   0.0f, false },  // 0 PEA
		{ ParticleEffect::PARTICLE_SNOWPEA_SPLAT, -15.0f,   0.0f, false },  // 1 SNOWPEA
		{ ParticleEffect::PARTICLE_CABBAGE_SPLAT, -38.0f,  23.0f, true  },  // 2 CABBAGE
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 3 MELON（表外直加）
		{ ParticleEffect::PARTICLE_PUFF_SPLAT,    -20.0f,   0.0f, false },  // 4 PUFF
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 5 WINTERMELON（表外直加）
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 6 FIREBALL（表外加火苗）
		{ ParticleEffect::PARTICLE_STAR_SPLAT,     0.0f,   0.0f, false },  // 7 STAR
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 8 SPIKE（原链不匹配）
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 9 BASKETBALL（原链不匹配）
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 10 KERNEL（原链不匹配）
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 11 COBBIG（表外爆记）
		{ ParticleEffect::PARTICLE_BUTTER_SPLAT, -20.0f,  63.0f, true  },  // 12 BUTTER（ApplyButter 见表外）
		{ ParticleEffect::PARTICLE_NONE,           0.0f,   0.0f, false },  // 13 ZOMBIE_PEA（原链不匹配）
	};
	static_assert(sizeof(kProjSplatRows) / sizeof(kProjSplatRows[0]) == (int)ProjectileType::NUM_PROJECTILES,
		"kProjSplatRows 槽位须与 ProjectileType 枚举同步");

	if ((unsigned)mProjectileType < sizeof(kProjSplatRows) / sizeof(kProjSplatRows[0]))
	{
		const auto& aRow = kProjSplatRows[(int)mProjectileType];
		if (aRow.mEffect != ParticleEffect::PARTICLE_NONE)
		{
			aEffect = aRow.mEffect;
			if (aRow.mFromLastPos)
			{
				aSplatPosX = aLastPosX + aRow.mOffX;
				aSplatPosY = aLastPosY + aRow.mOffY;
			}
			else
			{
				aSplatPosX += aRow.mOffX;
				aSplatPosY += aRow.mOffY;
			}
		}
	}

	// 表外特例：MELON/WINTERMELON 无条件直加溅落；COBBIG 爆记 + 爆米花 + 音效 +
	// 震屏；FIREBALL 溅射命中时加火苗 reanim；BUTTER 命中僵尸上黄油。
	if (mProjectileType == ProjectileType::PROJECTILE_MELON)
	{
		Effects::AddTodParticle(aLastPosX + 30.0f, aLastPosY + 30.0f, mDrawPlacement.Position().Shifted(1), ParticleEffect::PARTICLE_MELONSPLASH, static_cast<std::int64_t>(UI::board->mLevelTimeNs));
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_WINTERMELON)
	{
		Effects::AddTodParticle(aLastPosX + 30.0f, aLastPosY + 30.0f, mDrawPlacement.Position().Shifted(1), ParticleEffect::PARTICLE_WINTERMELON, static_cast<std::int64_t>(UI::board->mLevelTimeNs));
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		auto aPlacement = BoardDrawPlacement::GroundRow(mCob.row, GroundDrawPosition::kIce);
		Effects::AddTodParticle(mPosX + 80.0f, mPosY + 40.0f, aPlacement, ParticleEffect::PARTICLE_BLASTMARK, static_cast<std::int64_t>(UI::board->mLevelTimeNs));
		Effects::AddTodParticle(mPosX + 80.0f, mPosY + 40.0f, mDrawPlacement.Position().Shifted(1), ParticleEffect::PARTICLE_POPCORNSPLASH, static_cast<std::int64_t>(UI::board->mLevelTimeNs));
		Lawn::PlaySample(SOUND_DOOMSHROOM);
		UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
		UI::board->mShakeAmountX = 3;
		UI::board->mShakeAmountY = -4;
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
	{
		if (IsSplashDamage(theZombie))
		{
			const auto aFireReanimID = Effects::NewReanimation(mPosX + 38.0f, mPosY - 20.0f, mDrawPlacement.Position().Shifted(1), ReanimationType::REANIM_JALAPENO_FIRE, Effects::animations->mVisualTimeNs);
			Reanimation* aFireReanim = Effects::ReanimationGet(aFireReanimID);
			aFireReanim->mReanimationHolder->InsertIndependent(aFireReanimID);
			aFireReanim->Seek(250);
			aFireReanim->ApplyRate(24.0f);
			aFireReanim->mOverlayMatrix.m00 = 0.7f;
			aFireReanim->mOverlayMatrix.m11 = 0.4f;
		}
	}

	if (mProjectileType == ProjectileType::PROJECTILE_BUTTER && theZombie)
	{
		theZombie->ApplyButter(static_cast<std::int64_t>(UI::board->mLevelTimeNs));
	}

	if (aEffect != ParticleEffect::PARTICLE_NONE)
	{
		if (theZombie)
		{
			float aPosX = aSplatPosX + 52.0f - (theZombie->Visuals().mX);
			float aPosY = aSplatPosY - (theZombie->Visuals().mY);
			if (theZombie->Visuals().mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL || theZombie->Visuals().mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL)
			{
				aPosY += 60.0f;
			}
			if (mMotionType == ProjectileMotion::MOTION_BACKWARDS)
			{
				aPosX -= 80.0f;
			}
			else if (mPosX > (theZombie->Visuals().mX) + 40 && mMotionType != ProjectileMotion::MOTION_LOBBED)
			{
				aPosX -= 60.0f;
			}

			aPosY = ClampFloat(aPosY, 20.0f, 100.0f);
			theZombie->AddAttachedParticle(static_cast<std::int64_t>(UI::board->mLevelTimeNs), aPosX, aPosY, aEffect);
		}
		else
		{
			Effects::AddTodParticle(aSplatPosX, aSplatPosY, mDrawPlacement.Position().Shifted(1), aEffect, static_cast<std::int64_t>(UI::board->mLevelTimeNs));
		}
	}

	return FinishFlight();
}

BoardDrawPlacement ProjectileDrawPlacement::Position() const
{
    using Stage = BoardDrawPlacement::Stage;
    const auto p = mRowOrScreenPass;
    switch (mPhase)
    {
    case ProjectileDrawPhase::Boundary: return {Stage::Boundary, p, mPosition};
    case ProjectileDrawPhase::Ground: return {Stage::Ground, p, mPosition};
    case ProjectileDrawPhase::LawnApproach: return {Stage::Approach, p, mPosition};
    case ProjectileDrawPhase::PlantLaunch: return {Stage::Plant, p, mPosition};
    case ProjectileDrawPhase::ZombieForeground: return {Stage::Zombie, p, mPosition};
    case ProjectileDrawPhase::Flight: return {Stage::PostFlight, p, 0};
    case ProjectileDrawPhase::PostFlight: return {Stage::PostFlight, p, mPosition};
    case ProjectileDrawPhase::ScreenForeground: return {Stage::Screen, p, mPosition};
    }
    return {Stage::Boundary, 0, 0};
}

void Projectile::RestoreLegacyPlacementOrder(int theOrder)
{
    SetDrawPlacement(BoardDrawPlacement::Decode(theOrder));
}

void Projectile::SetDrawPlacement(BoardDrawPlacement thePlacement)
{
    using Stage = BoardDrawPlacement::Stage;
    auto aPhase = ProjectileDrawPhase::Boundary;
    switch (thePlacement.mStage)
    {
    case Stage::Boundary: break;
    case Stage::Ground: aPhase = ProjectileDrawPhase::Ground; break;
    case Stage::Approach: aPhase = ProjectileDrawPhase::LawnApproach; break;
    case Stage::Plant: aPhase = ProjectileDrawPhase::PlantLaunch; break;
    case Stage::Zombie: aPhase = ProjectileDrawPhase::ZombieForeground; break;
    case Stage::PostFlight:
        aPhase = thePlacement.mPosition == 0 ? ProjectileDrawPhase::Flight : ProjectileDrawPhase::PostFlight;
        break;
    case Stage::Screen: aPhase = ProjectileDrawPhase::ScreenForeground; break;
    }
    mDrawPlacement = {aPhase, thePlacement.mPass, thePlacement.mPosition};
}

void Projectile::SetFlightDrawRow(int theRow)
{
    if (static_cast<unsigned>(theRow) < MAX_GRID_SIZE_Y)
        mDrawPlacement = {ProjectileDrawPhase::Flight, static_cast<std::uint8_t>(theRow), 0};
    else
        SetDrawPlacement(BoardDrawPlacement::LawnRow(theRow, BoardDrawPlacement::kProjectile));
}

// Field access by stage is documented in docs/research/projectile-update.md.
void BoardState::Projectile::Update(const PlantCollisionPass& plantPass, const ActorAction& updates)
{
    auto& pool = BoardState::projectiles;

	// 直飞弹种（出生即入弹道渲染层，无 20cs 延迟）：按 ProjectileType 槽位直查。
	// 行序 = 枚举序 0..13；原 10 连比较 OR 链退役。
	static constexpr bool kImmediateRender[] = {
		true,   // PROJECTILE_PEA          豌豆
		true,   // PROJECTILE_SNOWPEA      冰豌豆
		true,   // PROJECTILE_CABBAGE      卷心菜
		true,   // PROJECTILE_MELON        西瓜
		false,  // PROJECTILE_PUFF         孢子
		true,   // PROJECTILE_WINTERMELON  冰瓜
		false,  // PROJECTILE_FIREBALL     火豌豆
		false,  // PROJECTILE_STAR         星星
		true,   // PROJECTILE_SPIKE        尖刺
		false,  // PROJECTILE_BASKETBALL   篮球
		true,   // PROJECTILE_KERNEL       玉米粒
		true,   // PROJECTILE_COBBIG       玉米加农炮
		true,   // PROJECTILE_BUTTER       黄油
		true,   // PROJECTILE_ZOMBIE_PEA   僵尸豌豆
	};
	static_assert(sizeof(kImmediateRender) / sizeof(kImmediateRender[0]) == (int)ProjectileType::NUM_PROJECTILES,
		"直飞槽位须与 ProjectileType 枚举同步");
    const ProjectileStep step;
    // Each shot observes earlier impacts. Resolve torch contact before choosing its layer.
    const bool onRoof = UI::board->StageHasRoof();
    const auto advance = [&]<bool CheckPortals>() {
        for (const unsigned slot : AllocatedSlots(pool))
        {
            auto& shot = pool[slot];
            const auto oldPlacement = shot.mDrawPlacement;
            const int oldRow = shot.mRow;
            if (shot.mProjectileType == PROJECTILE_PEA || shot.mProjectileType == PROJECTILE_SNOWPEA)
                shot.CheckTorchwoods(plantPass, slot);

            const auto delay = kImmediateRender[shot.mProjectileType] ? 0LL : 200'000'000LL;
            if (ReanimClock::Subtract(step.now, shot.mCreationTimeNs) > delay)
                shot.SetFlightDrawRow(shot.mRow);

            shot.mRotation += shot.mRotationSpeed * step.ticks;
            if (step.Advance(shot, onRoof))
            {
                pool.Free(slot);
                updates.FinishActor();
                continue;
            }

            // Attachments follow the incoming trajectory, before a gate moves the shot.
            if (shot.mAttachments)
                UpdateShotEffect(shot, step.now, step.deltaNs);

            // An earlier impact may have invalidated the cached routes.
            if constexpr (CheckPortals)
            {
                auto& portals = gridItems.mProjectilePortals;
                portals.Prepare(*UI::board->mChallenge);
                portals.Cross(shot);
            }
            // Flight layering uses the pre-motion row. A portal, a homing shot
            // or a lob can move the shadow independently of the body.
            if (shot.mRow != oldRow || shot.mDrawPlacement != oldPlacement)
                pool.drawsReady = false;
        }
    };
    if (gridItems.mPortalSlots.size() >= 2 && !UI::board->mPaused && Lawn::gameScene == SCENE_PLAYING)
        advance.operator()<true>();
    else
        advance.operator()<false>();
}

//0x46E540
void Projectile::Draw(Graphics* g)
{
	const auto& aVisual = gProjectileResources.mProjectiles[mProjectileType];
	float aScale = aVisual.mScale;
	if (mProjectileType == ProjectileType::PROJECTILE_PUFF)
	{
		aScale = TodAnimateCurveNs(0, 300'000'000,
			ReanimClock::Subtract(ProjectileNow(), mCreationTimeNs), 0.3f, 1.0f, Curves::Linear) *
			(aVisual.mScale / 0.3f);
	}

	bool aMirror = false;
	if (mMotionType == ProjectileMotion::MOTION_BEE_BACKWARDS)
	{
		aMirror = true;
	}

	if (aVisual.mSource.mWidth != 0)
	{
		const TextureRegion& aSrcRect = aVisual.mSource;
		const TextureSource aTexture{gProjectileResources.mTexture, 0};
		if (FloatApproxEqual(mRotation, 0.0f) && FloatApproxEqual(aScale, 1.0f))
		{
			SexyTransform2D aTransform;
			TodScaleRotateTransformMatrix(aTransform,
				g->mTransX + aSrcRect.mWidth * 0.5f,
				g->mTransY + aSrcRect.mHeight * 0.5f,
				0.0f, aMirror ? -1.0f : 1.0f, 1.0f);
			const Color& aColor = g->mColorizeImages ? g->mColor : Color::White;
			if (!g->mDestImage || !g->mDestImage->IsGpuDrawTarget())
				throw NonScreenDrawError(DrawOperation::StretchBlt);
			auto& aRender = *g->mDestImage->mRenderOwner;
			aRender.SelectDrawSurface(g->mDestImage);
			aRender.BltTransformed(aTexture, &g->mClipRect, aColor, g->mDrawMode,
				aSrcRect, aTransform, 0.0f, 0.0f, true);
		}
		else
		{
			// TodBltMatrix takes absolute coordinates; BeginDraw already translated g by mX/mY.
			float aOffsetX = mPosX - mX + aSrcRect.mWidth * 0.5f + g->mTransX;
			float aOffsetY = mPosZ + mPosY - mY + aSrcRect.mHeight * 0.5f + g->mTransY;
			SexyTransform2D aTransform;
			TodScaleRotateTransformMatrix(aTransform, aOffsetX, aOffsetY, mRotation, aScale, aScale);
			TodBltMatrix(g, aTexture, aTransform, g->mClipRect, Color::White, g->mDrawMode, aSrcRect);
		}
	}

	if (mAttachments)
	{
		Graphics theParticleGraphics(*g);
		theParticleGraphics.TranslateF(-mX, -mY);
        if (mProjectileType == PROJECTILE_FIREBALL)
            Effects::animations->mAnimations[mAttachments.slot].mAnimation.Draw(&theParticleGraphics);
        else
            Effects::particles->mClusters[mAttachments.slot].Draw(&theParticleGraphics,
                UI::board ? ProjectileNow() : Effects::animations->mVisualTimeNs);
	}
}

//0x46E8C0
void Projectile::DrawShadow(Graphics* g)
{
	int aShadowFrame = 0;
	float aScale = 1.0f;
	float aStretch = 1.0f;
	float aOffsetX = mPosX - mX;
	float aOffsetY = mPosY - mY;

	int aGridX = UI::board->PixelToGridXKeepOnBoard(mX, mY);
	bool isHighGround = false;
	if (UI::board->mGridSquareType[aGridX][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND)
	{
		isHighGround = true;
	}
	if (mOnHighGround && !isHighGround)
	{
		aOffsetY += HIGH_GROUND_HEIGHT;
	}
	else if (!mOnHighGround && isHighGround)
	{
		aOffsetY -= HIGH_GROUND_HEIGHT;
	}

	if (UI::board->StageIsNight())
	{
		aShadowFrame = 1;
	}

	// 阴影参数：按 ProjectileType 槽位直查 {dx, dy, 缩放, 拉伸, 跳过}，行序 = 枚举序。
	// 孢子无影（skip）；缺省行 = 无修正。
	static constexpr struct { float mDX, mDY, mScale, mStretch; bool mSkip; } kShadowParams[] = {
		{  3,  0, 1.0f, 1.0f, false },  // PROJECTILE_PEA          豌豆
		{ -1,  0, 1.3f, 1.0f, false },  // PROJECTILE_SNOWPEA      冰豌豆
		{  3, 10, 1.6f, 1.0f, false },  // PROJECTILE_CABBAGE      卷心菜
		{  3, 10, 1.6f, 1.0f, false },  // PROJECTILE_MELON        西瓜
		{  0,  0, 1.0f, 1.0f, true  },  // PROJECTILE_PUFF         孢子（无影）
		{  3, 10, 1.6f, 1.0f, false },  // PROJECTILE_WINTERMELON  冰瓜
		{  0,  0, 1.4f, 1.0f, false },  // PROJECTILE_FIREBALL     火豌豆
		{  7,  0, 1.0f, 1.0f, false },  // PROJECTILE_STAR         星星
		{  0,  0, 1.0f, 1.0f, false },  // PROJECTILE_SPIKE        尖刺
		{  0,  0, 1.0f, 1.0f, false },  // PROJECTILE_BASKETBALL   篮球
		{  3, 10, 1.6f, 1.0f, false },  // PROJECTILE_KERNEL       玉米粒
		{ 57,  0, 1.0f, 3.0f, false },  // PROJECTILE_COBBIG       玉米加农炮
		{  3, 10, 1.6f, 1.0f, false },  // PROJECTILE_BUTTER       黄油
		{  3,  0, 1.0f, 1.0f, false },  // PROJECTILE_ZOMBIE_PEA   僵尸豌豆
	};
	static_assert(sizeof(kShadowParams) / sizeof(kShadowParams[0]) == (int)ProjectileType::NUM_PROJECTILES,
		"阴影槽位须与 ProjectileType 枚举同步");
	{
		const auto& aShadow = kShadowParams[mProjectileType];
		if (aShadow.mSkip)
			return;
		aOffsetX += aShadow.mDX;
		aOffsetY += aShadow.mDY;
		aScale = aShadow.mScale;
		aStretch = aShadow.mStretch;
	}

	if (mMotionType == ProjectileMotion::MOTION_LOBBED)
	{
		float aHeight = ClampFloat(-mPosZ, 0.0f, 200.0f);
		aScale *= 200.0f / (aHeight + 200.0f);
	}

	const TextureRegion& aSource = gProjectileResources.mShadows[aShadowFrame];
	const TextureSource aTexture{gProjectileResources.mTexture, 0};
	SexyTransform2D aTransform;
	TodScaleRotateTransformMatrix(aTransform,
		aOffsetX + g->mTransX + aSource.mWidth * 0.5f * aScale * aStretch,
		mShadowY - mPosY + aOffsetY + g->mTransY + aSource.mHeight * 0.5f * aScale,
		0.0f, aScale * aStretch, aScale);
	const Color& aColor = g->mColorizeImages ? g->mColor : Color::White;
	if (aScale * aStretch == 1.0f && aScale == 1.0f)
	{
		// The old unscaled shadow uses DrawImageF's linear sampling even
		// when the graphics object's transformed-image filter is nearest.
		if (!g->mDestImage || !g->mDestImage->IsGpuDrawTarget())
			throw NonScreenDrawError(DrawOperation::BltF);
		auto& aRender = *g->mDestImage->mRenderOwner;
		aRender.SelectDrawSurface(g->mDestImage);
		aRender.BltTransformed(aTexture, &g->mClipRect, aColor, g->mDrawMode,
			aSource, aTransform, 0.0f, 0.0f, true);
	}
	else
		TodBltMatrix(g, aTexture, aTransform, g->mClipRect, aColor, g->mDrawMode, aSource);
}

//0x46EB20
bool Projectile::FinishFlight()
{
    if (!mAttachments)
		return true;

	if (mProjectileType == ProjectileType::PROJECTILE_PUFF || mProjectileType == ProjectileType::PROJECTILE_SNOWPEA)
	{
		const auto now = UI::board ? ProjectileNow() : Effects::animations->mVisualTimeNs;
		using namespace ParticleEmitters;
		constexpr ParticleFade puff{PuffShroomTrail::unnamed.slot, PuffShroomTrail::fadeout.definition};
		constexpr ParticleFade snow{SnowPeaTrail::unnamed.slot, SnowPeaTrail::fadeout.definition};
		const auto previous = std::max(mCreationTimeNs,
			ReanimClock::Subtract(now, static_cast<std::int64_t>(Sexy::gUpdateIntervalNs)));
		DetachParticle(mAttachments, previous, now, mProjectileType == PROJECTILE_PUFF ? puff : snow);
	}
	else
	{
		ReleaseShotEffect(*this);
	}
    return true;
}

//0x46EBC0

//0x46ECB0
void Projectile::ConvertToFireball(int theGridX, unsigned slot)
{
	if (mHitTorchwoodGridX == theGridX)
		return;

    // A direct slot must be retired while its original projectile type is still known.
    ReleaseShotEffect(*this);
	mProjectileType = ProjectileType::PROJECTILE_FIREBALL;
	mHitTorchwoodGridX = theGridX;
	Lawn::PlayFoley(FoleyType::FOLEY_FIREPEA);

	float aOffsetX = -25.0f;
	float aOffsetY = -25.0f;
	const auto aFirePeaReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_FIRE_PEA, static_cast<std::int64_t>(UI::board->mLevelTimeNs));
	Reanimation* aFirePeaReanim = Effects::ReanimationGet(aFirePeaReanimID);
	if (mMotionType == ProjectileMotion::MOTION_BACKWARDS)
	{
		aFirePeaReanim->mOverlayMatrix.m00 = -1.0f;
		aFirePeaReanim->mOverlayMatrix.m11 = 1.0f;
		aOffsetX += 80.0f;
	}

	aFirePeaReanim->mOverlayMatrix.m02 = mPosX + aOffsetX;
	aFirePeaReanim->mOverlayMatrix.m12 = mPosY + aOffsetY;
	aFirePeaReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
	aFirePeaReanim->ApplyRate(RandRangeFloat(50.0f, 80.0f));
	LinkReanim(mAttachments, aFirePeaReanimID, aOffsetX, aOffsetY,
        AttachmentHandle::ShotOwner | slot);
}

//0x46EE00
void Projectile::ConvertToPea(int theGridX)
{
	if (mHitTorchwoodGridX == theGridX)
		return;

	ReleaseShotEffect(*this);
	mProjectileType = ProjectileType::PROJECTILE_PEA;
	mHitTorchwoodGridX = theGridX;
	Lawn::PlayFoley(FoleyType::FOLEY_THROW);
}

ProjectileDefinition& Projectile::GetProjectileDef()
{
	ProjectileDefinition& aProjectileDef = gProjectileDefinition[(int)mProjectileType];
	TOD_ASSERT(aProjectileDef.mProjectileType == mProjectileType);

	return aProjectileDef;
}

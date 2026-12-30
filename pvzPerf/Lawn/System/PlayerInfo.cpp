#include "DataSync.h"
#include "PlayerInfo.h"
#include "LevelSaveFormat.h"
#include "PendingSaveRecovery.h"
#include "SaveGame.h"
#include "Lawn/LawnCommon.h"
#include "Lawn/Widget/ChallengeScreen.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/TodCommon.h"
#include "misc/Buffer.h"
#include "SexyAppFramework/SexyAppBase.h"
#include <bit>

// v13（2026-10-08 用户裁决"存档值与枚举彻底相等，不留兼容层"）：
// mChallengeRecords 槽序改为 GameMode 直下标（v12 及以前=旧模式值-1 恒等式）；
// 旧 dat64 因版本门拒载（用户重造档；原版 dat 经转换器重转，转换器按
// 旧槽序→新槽序搬值——那是转换器的活，不是运行时兼容层）。
static int gUserVersion = 13;

namespace
{
constexpr size_t kGOTYFixedCoreSize = 820;
constexpr size_t kGOTYFixedTailSize = 66;
constexpr size_t kPottedPlantSize = 88;
constexpr size_t kLegacyRecordSize = 72;
constexpr int kMaxLegacyRecords = 100;
constexpr size_t kPottedPlantCountOffset = kGOTYFixedCoreSize - sizeof(int);

static_assert(sizeof(int) == 4, "GOTY save integers must remain 32-bit");
static_assert(sizeof(PlayerInfo::mPurchases) == 80 * 4, "GOTY purchase entries must remain 32-bit");
static_assert(sizeof(PlayerInfo::mLastStinkyChocolateTime) == 4, "GOTY snail timestamp must remain 32-bit");
static_assert(sizeof(PottedPlant) == kPottedPlantSize, "PottedPlant no longer matches the GOTY save layout");

bool ReadSaveInt(std::span<const unsigned char> bytes, size_t theOffset, int& theValue)
{
	if (theOffset + sizeof(theValue) > bytes.size())
		return false;

	memcpy(&theValue, bytes.data() + theOffset, sizeof(theValue));
	return true;
}

}

bool PlayerInfo::IsReadableDetails(std::span<const unsigned char> file)
{
    if (file.size() < LevelSaveFormat::USER64_HEADER_SIZE ||
        !std::equal(LevelSaveFormat::USER64_MAGIC.begin(), LevelSaveFormat::USER64_MAGIC.end(), file.begin()))
        return false;
    auto bytes = file.subspan(LevelSaveFormat::USER64_HEADER_SIZE);
    int version;
    if (!ReadSaveInt(bytes, 0, version) || version != gUserVersion) return false;
	const size_t aDataLen = bytes.size();
	if (aDataLen < kGOTYFixedCoreSize + kGOTYFixedTailSize)
		return false;

	int aNumPottedPlants = 0;
	if (!ReadSaveInt(bytes, kPottedPlantCountOffset, aNumPottedPlants) ||
		aNumPottedPlants < 0 || aNumPottedPlants > MAX_POTTED_PLANTS)
	{
		return false;
	}

	const size_t recordCountOffset = kGOTYFixedCoreSize +
		static_cast<size_t>(aNumPottedPlants) * kPottedPlantSize + 41;
	int records = 0;
	if (!ReadSaveInt(bytes, recordCountOffset, records) ||
		records < 0 || records > kMaxLegacyRecords)
	{
		return false;
	}

	const size_t anExpectedSize = kGOTYFixedCoreSize +
		static_cast<size_t>(aNumPottedPlants) * kPottedPlantSize +
		kGOTYFixedTailSize + static_cast<size_t>(records) * kLegacyRecordSize;
	return aDataLen == anExpectedSize;
}

PlayerInfo::PlayerInfo()
{
	Reset();
}

//0x468310
void PlayerInfo::SyncSummary(DataSync& theSync)
{
	theSync.SyncString(mName);
	theSync.SyncLong(mUseSeq);
	theSync.SyncLong(mId);
}

//0x468390
// GOTY @Patoke: 0x46BE80
bool PlayerInfo::SyncDetails(DataSync& theSync)
{
	if (theSync.mReader)
	{
		Reset();
	}

	int aVersion = gUserVersion;
	theSync.SyncLong(aVersion);
	theSync.mVersion = aVersion;
	// 版本门（2026-10-08 用户裁决：本体只支持 v13——槽序与 GameMode v3 彻底
	// 相等；v12 及更旧的原版/历史档一律由存档转换工具迁移（dat→dat64 方向
	// 规则不变：存在 dat 即全转 dat64，反向同理），本体不做运行时兼容层。
	if (aVersion != gUserVersion)
	{
		return false;
	}

	theSync.SyncLong(mLevel);
	theSync.SyncLong(mCoins);
	theSync.SyncLong(mFinishedAdventure);
	// The v13 arrays are contiguous 32-bit little-endian words.
	static_assert(std::endian::native == std::endian::little);
	theSync.SyncBytes(mChallengeRecords, sizeof(mChallengeRecords));
	theSync.SyncBytes(mPurchases, sizeof(mPurchases));
	theSync.SyncLong(mPlayTimeActivePlayer);
	theSync.SyncLong(mPlayTimeInactivePlayer);
	theSync.SyncLong(mHasUsedCheatKeys);
	theSync.SyncLong(mHasWokenStinky);
	theSync.SyncLong(mDidntPurchasePacketUpgrade);
	theSync.SyncLong(mLastStinkyChocolateTime);
	theSync.SyncLong(mStinkyPosX);
	theSync.SyncLong(mStinkyPosY);
	theSync.SyncLong(mHasUnlockedMinigames);
	theSync.SyncLong(mHasUnlockedPuzzleMode);
	theSync.SyncLong(mHasNewMiniGame);
	theSync.SyncLong(mHasNewScaryPotter);
	theSync.SyncLong(mHasNewIZombie);
	theSync.SyncLong(mHasNewSurvival);
	theSync.SyncLong(mHasUnlockedSurvivalMode);
	theSync.SyncLong(mNeedsMessageOnGameSelector);
	theSync.SyncLong(mNeedsMagicTacoReward);
	theSync.SyncLong(mHasSeenStinky);
	theSync.SyncLong(mHasSeenUpsell);
	theSync.SyncLong(mPlaceHolderPlayerStats);
	theSync.SyncLong(mNumPottedPlants);

	if (mNumPottedPlants < 0 || mNumPottedPlants > MAX_POTTED_PLANTS)
	{
		return false;
	}
	if (mNumPottedPlants)
		theSync.SyncBytes(mPottedPlant, mNumPottedPlants * sizeof(PottedPlant));

	// 1073 0046BE80 serializes earned/shown as a pair for each achievement.
	// The two arrays are separate in memory, not separate blocks on disk.
	for (int i = 0; i < 20; i++)
	{
		theSync.SyncBool(mEarnedAchievements[i]);
		theSync.SyncBool(mShownAchievements[i]);
	}

	theSync.SyncBool(mLegacyConsent);
	int records = static_cast<int>(mLegacyProfileData.size() / kLegacyRecordSize);
	theSync.SyncLong(records);
	if (records < 0 || records > kMaxLegacyRecords)
		return false;
	if (theSync.mReader)
		mLegacyProfileData.resize(records * kLegacyRecordSize);
	if (!mLegacyProfileData.empty())
		theSync.SyncBytes(mLegacyProfileData.data(), static_cast<unsigned>(mLegacyProfileData.size()));

	for (int i = 0; i < 20; i++)
	{
		theSync.SyncBool(mMiniGamesCompleted[i]);
	}

	theSync.SyncBool(mLegacyNotice);
	return true;
}

//0x469400
bool PlayerInfo::LoadDetails()
{
	SurvivalCheckpoint::Finish();
	// user<ID>.dat64 = 8 字节 PVZUSR64 魔数 + v13 明细字节流。旧版 user<ID>.dat
	//（v12，槽序=旧模式值-1）本体不再读取——迁移一律走独立转换器（铁律：
	// 无运行时兼容层）。
	Buffer aBuffer;
	std::string aFileName = GetAppDataFolder() + StrFormat("user%d.dat64", mId);
	if (!App::ReadBufferFromFile(aFileName, &aBuffer, false))
	{
		// Older builds could register a new user before writing its first details.
		if (FileExists(aFileName) || PendingSaves::Unavailable(aFileName)) mDetailsLoadRejected = true;
		return !mDetailsLoadRejected;
	}

	const unsigned char* aFileData = static_cast<const unsigned char*>(aBuffer.GetDataPtr());
	const int aFileLen = aBuffer.GetDataLen();
	if (!IsReadableDetails({aFileData, static_cast<size_t>(aFileLen)}))
	{
		mDetailsLoadRejected = true;
		TodTrace("Rejected unsupported player data without modifying it\n");
		return false;
	}

	try
	{
		PlayerInfo aLoadedPlayer;
		DataReader aReader;
		aReader.OpenMemory(aFileData + LevelSaveFormat::USER64_HEADER_SIZE, aFileLen - LevelSaveFormat::USER64_HEADER_SIZE, false);
		DataSync aSync(aReader);
		if (!aLoadedPlayer.SyncDetails(aSync))
		{
			mDetailsLoadRejected = true;
			TodTrace("Rejected unsupported player data without modifying it\n");
			return false;
		}

		aLoadedPlayer.mName = mName;
		aLoadedPlayer.mUseSeq = mUseSeq;
		aLoadedPlayer.mId = mId;
		*this = aLoadedPlayer;
		return true;
	}
	catch (DataReaderException&)
	{
		mDetailsLoadRejected = true;
		TodTrace("Rejected unsupported player data without modifying it\n");
		return false;
	}
}

//0x4695F0
// GOTY @Patoke: 0x46D750
bool PlayerInfo::SaveDetails(bool repick)
{
	if (mDetailsLoadRejected)
	{
		TodTrace("Refusing to overwrite unsupported player data\n");
		return false;
	}

	DataWriter aWriter;
	aWriter.OpenMemory(kGOTYFixedCoreSize + kGOTYFixedTailSize);
	DataSync aSync(aWriter);
	if (!SyncDetails(aSync))
	{
		TodTrace("Refusing to save out-of-range player data\n");
		return false;
	}

	// 魔数前缀 + v13 明细流，与 LoadDetails 的 user<ID>.dat64 布局对称。
	std::vector<unsigned char> aFileBytes(LevelSaveFormat::USER64_MAGIC.begin(),
		LevelSaveFormat::USER64_MAGIC.end());
	const unsigned char* aPayload = static_cast<const unsigned char*>(aWriter.GetDataPtr());
	aFileBytes.insert(aFileBytes.end(), aPayload, aPayload + aWriter.GetDataLen());

	std::string aFileName = GetAppDataFolder() + StrFormat("user%d.dat64", mId);
	if (!repick)
		SurvivalCheckpoint::Finish();
	const bool saved = repick
		? SurvivalCheckpoint::Submit(SurvivalCheckpoint::File::Profile, aFileName, std::move(aFileBytes))
		: App::WriteBytesToFile(aFileName, aFileBytes.data(), static_cast<unsigned int>(aFileBytes.size()));
	if (saved)
		return true;
	TodErrorMessageBox(("Could not save player progress to " + aFileName).c_str(), "Save failed");
	return false;
}

//0x469810
void PlayerInfo::DeleteUserFiles()
{
	SurvivalCheckpoint::Finish();
	if (!LoadDetails())
	{
		return;
	}

	std::string aFilename = GetAppDataFolder() + StrFormat("user%d.dat64", mId);
	App::EraseFile(aFilename);
	// 删号时把该档位的旧版 user<ID>.dat 一并清掉：它是同一玩家的遗留数据，
	// 留在目录里会被批量转换器再度转成 dat64"复活"已删除的档案。
	App::EraseFile(GetAppDataFolder() + StrFormat("user%d.dat", mId));

	for (int i = 0; i < (int)GameMode::NUM_GAME_MODES; i++)
	{
		std::string aFileName = GetSavedGameName((GameMode)i, mId);
		App::EraseFile(aFileName);
	}
}

//0x469940
// GOTY @Patoke: 0x46DBF0
void PlayerInfo::Reset()
{
	mLevel = 1;
	mCoins = 0;
	mFinishedAdventure = 0;
	memset(mChallengeRecords, 0, sizeof(mChallengeRecords));
	memset(mPurchases, 0, sizeof(mPurchases));
	mPlayTimeActivePlayer = 0;
	mPlayTimeInactivePlayer = 0;
	mHasUsedCheatKeys = 0;
	mHasWokenStinky = 0;
	mDidntPurchasePacketUpgrade = 0;
	mLastStinkyChocolateTime = 0;
	mStinkyPosX = 0;
	mStinkyPosY = 0;
	mHasUnlockedMinigames = 0;
	mHasUnlockedPuzzleMode = 0;
	mHasNewMiniGame = 0;
	mHasNewScaryPotter = 0;
	mHasNewIZombie = 0;
	mHasNewSurvival = 0;
	mHasUnlockedSurvivalMode = 0;
	mNeedsMessageOnGameSelector = 0;
	mNeedsMagicTacoReward = 0;
	mHasSeenStinky = 0;
	mHasSeenUpsell = 0;
	mLegacyConsent = false;
	mPlaceHolderPlayerStats = 0;

	for (int i = 0; i < 20; i++)
	{
		mEarnedAchievements[i] = false;
		mShownAchievements[i] = false;
	}

	mLegacyProfileData.clear();

	memset(mPottedPlant, 0, sizeof(mPottedPlant));
	mNumPottedPlants = 0;
	memset(mMiniGamesCompleted, 0, sizeof(mMiniGamesCompleted));
	mLegacyNotice = false;
	mDetailsLoadRejected = false;
}

void PlayerInfo::AddCoins(int theAmount)
{
	mCoins += theAmount;
	if (mCoins > 99999)
	{
		mCoins = 99999;
	}
	else if (mCoins < 0)
	{
		mCoins = 0;
	}
}

void PlayerInfo::ResetChallengeRecord(GameMode theGameMode)
{
	// 存档 v13：槽位=GameMode 直下标（1073 原式 mode-SURVIVAL_NORMAL_1 在
	// v1 下恰等于 mode-1；v3 枚举重排后该减式错槽，收归直下标）。
	int aGameMode = (int)theGameMode;
	TOD_ASSERT(aGameMode >= 0 && aGameMode < 100);
	mChallengeRecords[aGameMode] = 0;
}

//0x469A00
void PottedPlant::InitializePottedPlant(SeedType theSeedType)
{
	memset(this, 0, sizeof(PottedPlant));
	mSeedType = theSeedType;
	mDrawVariation = DrawVariation::VARIATION_NORMAL;
	mLastWateredTime = 0;
	mFacing = (FacingDirection)RandRangeInt((int)FacingDirection::FACING_RIGHT, (int)FacingDirection::FACING_LEFT);
	mPlantAge = PottedPlantAge::PLANTAGE_SPROUT;
	mTimesFed = 0;
	mWhichZenGarden = GardenType::GARDEN_MAIN;
	mFeedingsPerGrow = RandRangeInt(3, 5);
	mPlantNeed = PottedPlantNeed::PLANTNEED_NONE;
	mLastNeedFulfilledTime = 0;
	mLastFertilizedTime = 0;
	mLastChocolateTime = 0;
}

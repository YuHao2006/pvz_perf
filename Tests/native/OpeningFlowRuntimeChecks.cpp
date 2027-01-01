#include "OpeningFlowRuntimeChecks.h"
#include "LawnApp.h"
#include "Lawn/Board.h"
#include "Lawn/Cutscene.h"
#include "Lawn/Plant.h"
#include "Lawn/SeedPacket.h"
#include "Lawn/System/ReanimationLawn.h"
#include "Lawn/System/PlayerInfo.h"
#include "Lawn/System/PoolEffect.h"
#include "Lawn/ZenGarden.h"
#include "Lawn/Widget/GameButton.h"
#include "Lawn/Widget/LawnDialog.h"
#include "Lawn/Widget/SeedChooserScreen.h"
#include "Lawn/Widget/StoreScreen.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/Reanimator.h"
#include "SexyAppFramework/graphics/AtlasDraw.h"
#include "SexyAppFramework/graphics/DDInterface.h"
#include "SexyAppFramework/graphics/Graphics.h"
#include "SexyAppFramework/graphics/RenderInterface.h"
#include "SexyAppFramework/misc/MTRand.h"
#include "SexyAppFramework/widget/WidgetManager.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace Sexy;

void Check(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

struct Cleanup
{
    std::function<bool(bool*)>& pump;
    PlayerInfo* player=Lawn::playerInfo;
    ZenGarden* garden=Lawn::zenGarden;
    PoolEffect* pool=Lawn::poolEffect;
    GameMode mode=Lawn::gameMode;
    GameScenes scene=Lawn::gameScene;
    Rect bounds=App::screenBounds;
    BoardResult result=Lawn::boardResult;
    unsigned long long interval=gUpdateIntervalNs, legacyPhase=gLegacyTickPhaseNs;
    int whole=gWholeLegacyTicks;
    double ticks=gUpdateTicks,steps=gStepsPerLegacyTick;
    std::int64_t visual=Effects::animations->mVisualTimeNs;
    std::int64_t battle=Effects::animations->mBattleTimeNs;

    void Close()
    {
        pump={};
        UI::KillDialog(DIALOG_PURCHASE_PACKET_SLOT);
        UI::KillDialog(DIALOG_CHOOSER_WARNING);
        Lawn::KillBoard();
        App::ProcessSafeDeleteList();
    }

    ~Cleanup()
    {
        Close();
        Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
        Lawn::gameMode=mode;Lawn::gameScene=scene;App::screenBounds=bounds;Lawn::boardResult=result;
        gUpdateIntervalNs=interval;gLegacyTickPhaseNs=legacyPhase;gWholeLegacyTicks=whole;
        gUpdateTicks=ticks;gStepsPerLegacyTick=steps;
        Effects::animations->mVisualTimeNs=visual;
        Effects::animations->mBattleTimeNs=battle;
    }
};
}

void CheckOpeningFlows(std::function<bool(bool*)>& nestedPump)
{
    using namespace Sexy;
    Check(!UI::board&&!UI::seedChooserScreen,"Opening fixture requires an empty Board route");
    Cleanup restore{nestedPump};
    Lawn::reanimatorCache->PrebuildCacheFrames();
    constexpr std::array<unsigned long long,7> jitter{
        1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    auto& clocks=*Effects::animations;
    auto& render=*App::ddInterface->mRenderInterface;
    struct Target {Image* image;~Target(){delete image;}} target{render.CreateRenderImage(1400,600)};
    bool passed=true;
    int cases=0;
    const auto run=[&](GameMode mode,int level,bool replay,int stock,int answer,int hz)
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=50;profile.mLevel=level;profile.mFinishedAdventure=replay?1:0;
        profile.mCoins=answer>=0?99999:0;
        profile.mPurchases[STORE_ITEM_PACKET_UPGRADE]=stock;
        std::fill(std::begin(profile.mEarnedAchievements),std::end(profile.mEarnedAchievements),true);
        std::fill(std::begin(profile.mShownAchievements),std::end(profile.mShownAchievements),true);
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        App::screenBounds=Rect(-300,0,1400,600);
        clocks.mVisualTimeNs=456'789'012'000;clocks.mBattleTimeNs=0;
        gLegacyTickPhaseNs=0;SRand(0x0F1000+level+int(mode)*100);
        int sequence=0,offers=0,warnings=0,dialogue=0,shovels=0;
        unsigned long long elapsed=0,nestedElapsed=0,lastStep=0;
        const auto nextStep=[&]() {return hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()];};
        const auto draw=[&]() {
            GpuImageDrawScope scope(render,target.image);Graphics graphics(target.image);
            graphics.Translate(UI::board->mX-App::screenBounds.mX,UI::board->mY-App::screenBounds.mY);
            UI::board->Draw(&graphics);
        };
        nestedPump=[&](bool* updated) {
            nestedElapsed+=nextStep();
            Check(nestedElapsed<5'000'000'000ULL,"Opening confirmation did not finish within five simulated seconds");
            auto* dialog=static_cast<LawnDialog*>(App::GetDialog(DIALOG_PURCHASE_PACKET_SLOT));
            if(dialog) {
                ++offers;
                if(answer==2) profile.mCoins=0; // Balance can change while the offer is pending.
                dialog->ButtonDepress(answer==1?Dialog::ID_NO:Dialog::ID_YES);
            } else if((dialog=static_cast<LawnDialog*>(App::GetDialog(DIALOG_CHOOSER_WARNING)))) {
                ++warnings;dialog->ButtonDepress(Dialog::ID_YES);
            } else throw std::runtime_error("Opening waited on an unexpected dialog");
            if(updated) *updated=true;
            App::ProcessSafeDeleteList();return true;
        };
        try {
            std::cout<<"Opening begin mode="<<int(mode)<<" level="<<level<<" replay="<<replay
                <<" stock="<<stock<<" answer="<<answer<<" Hz="<<hz<<'\n';
            Lawn::PreNewGame(mode,false);
            auto& board=*UI::board;
            auto& movie=*board.mCutScene;
            const int initialDave=movie.mCrazyDaveDialogStart;
            const bool expectChooser=board.ChooseSeedsOnCurrentLevel();
            const bool bossLevel = Lawn::IsFinalBossLevel();
            int bossSteps = 0;
            bool checkedBossMotion = false;
            bool bossLanded = false;
            bool chooserUsed=false;
            const auto advance = [&] {
                lastStep=nextStep();ApplySimulationStep(lastStep);Lawn::UpdateFrames();elapsed+=lastStep;
                App::ProcessSafeDeleteList();
                Check(UI::board==&board,"Opening replaced its Board unexpectedly");
            };
            draw(); // CutScene deliberately waits until its Board has been drawn once.
            while(Lawn::gameScene==SCENE_LEVEL_INTRO&&elapsed<60'000'000'000ULL)
            {
                Check(board.mLevelTimeNs==0,"Opening advanced the Battle clock before StartPlaying");
                if(movie.IsInShovelTutorial()) {
                    const auto shovel=board.GetShovelButtonRect();
                    board.MouseDown(shovel.mX+shovel.mWidth/2,shovel.mY+shovel.mHeight/2,1);
                    if(board.mTutorialState==TUTORIAL_SHOVEL_DIG||board.mTutorialState==TUTORIAL_SHOVEL_KEEP_DIGGING) {
                        Plant* plant=nullptr;
                        for (unsigned slot = 0; slot < BoardState::plants.AllocationEnd(); ++slot)
                        {
                            if (!BoardState::plants.IsAllocated(slot))
                                continue;
                            if (BoardState::plants[slot].IsDead()) continue;
                            plant = &BoardState::plants[slot];
                            break;
                        }
                        Check(plant,"Shovel tutorial has no plant to dig");
                        auto* body = plant->BodyReanim();
                        auto* head = Effects::ReanimationTryToGet(plant->HeadID(0));
                        Check(body && head, "Shovel peashooter lost its body or head");
                        const auto bodyPhase = body->SamplePlayback().phaseNs;
                        const auto headPhase = head->SamplePlayback().phaseNs;
                        const auto launch = plant->NextLaunchTimeNs();
                        if (shovels == 0) {
                            board.Pause(true);
                            advance();
                            Check(body->SamplePlayback().phaseNs == bodyPhase && head->SamplePlayback().phaseNs == headPhase,
                                  "Shovel peashooter moved while the board was paused");
                            board.Pause(false);
                        }
                        advance();
                        Check(body->SamplePlayback().phaseNs != bodyPhase && head->SamplePlayback().phaseNs != headPhase,
                              "Shovel peashooter idle animation stopped while waiting for a dig");
                        if (shovels == 0) {
                            const auto deadline = elapsed + 8'000'000'000ULL;
                            while (plant->mBlinkReanimID == REANIMATIONID_NULL && elapsed < deadline)
                                advance();
                            Check(plant->mBlinkReanimID != REANIMATIONID_NULL, "Shovel peashooter never blinked");
                        }
                        Check(board.mLevelTimeNs == 0 && plant->NextLaunchTimeNs() == launch && !BoardState::projectiles.Size(),
                              "Shovel tutorial advanced combat while waiting for a dig");
                        board.MouseDown(int(plant->mX)+40,int(plant->mY)+40,1);
                        ++shovels;
                    }
                }
                else if(CrazyDave::messageIndex!=-1&&movie.IsShowingCrazyDave()) {
                    movie.KeyDown(KEYCODE_SPACE);++dialogue;
                }
                else if(movie.mSeedChoosing) {
                    auto* chooser=UI::seedChooserScreen;
                    Check(chooser&&chooser->mMouseVisible,"CutScene chose seeds without its visible chooser");
                    chooserUsed=true;
                    for(int seed=0;seed<NUM_SEEDS_IN_CHOOSER&&chooser->mSeedsInBank<board.mSeedBank->mNumPackets;++seed)
                        if(Lawn::SeedTypeAvailable(SeedType(seed))&&
                           chooser->mChosenSeeds[seed].mSeedState==SEED_IN_CHOOSER&&
                           !chooser->SeedNotAllowedToPick(SeedType(seed)))
                            chooser->ClickedSeedInChooser(chooser->mChosenSeeds[seed]);
                    Check(chooser->mSeedsInBank==board.mSeedBank->mNumPackets,"Available chooser cards cannot fill the bank");
                    if(chooser->mSeedsInFlight==0) chooser->ButtonDepress(chooser->mStartButton->mId);
                }
                if (auto* boss = bossLevel ? board.GetBossZombie() : nullptr) {
                    auto* body = boss->BodyReanim();
                    auto* driver = Effects::ReanimationTryToGet(boss->mBoss->driver);
                    Check(body && driver, "Boss entrance lost the robot or its driver");
                    const auto bodyPhase = body->SamplePlayback().phaseNs;
                    const auto driverPhase = driver->SamplePlayback().phaseNs;
                    const auto shakeEnd = board.mShakeCounter.mEndNs;
                    if (!checkedBossMotion) {
                        board.Pause(true);
                        advance();
                        Check(body->SamplePlayback().phaseNs == bodyPhase && driver->SamplePlayback().phaseNs == driverPhase,
                              "Pausing the boss entrance advanced the robot or driver");
                        board.Pause(false);
                    }
                    advance();
                    if (!checkedBossMotion) {
                        Check(body->SamplePlayback().phaseNs > bodyPhase && driver->SamplePlayback().phaseNs != driverPhase,
                              "Boss entrance froze while the battle clock was stopped");
                        checkedBossMotion = true;
                    }
                    if (Lawn::gameScene == SCENE_LEVEL_INTRO) {
                        if (board.mShakeCounter.mEndNs > shakeEnd)
                            ++bossSteps;
                        bossLanded = body->SamplePlayback().phaseNs == body->mPeriodNs;
                        Check(boss->mSummonCounter.mEndNs == 5'000'000'000LL, "Entrance consumed the first boss summon timer");
                    } else {
                        Check(boss->Visuals().mZombiePhase == PHASE_BOSS_IDLE, "Boss did not enter idle at battle start");
                        Check(driver->SamplePlayback().phaseNs == (driverPhase + std::int64_t(board.mLevelTimeNs)) % driver->mPeriodNs,
                              "Boss driver jumped when control passed to the battle clock");
                    }
                } else {
                    advance();
                }
            }
            if(Lawn::gameScene!=SCENE_PLAYING) {
                std::cerr<<"Opening timeout scene="<<int(Lawn::gameScene)<<" movie="<<movie.mCutsceneTimeNs
                    <<" dave="<<CrazyDave::messageIndex<<" tutorial="<<int(board.mTutorialState)
                    <<" choosing="<<movie.mSeedChoosing<<'\n';
                throw std::runtime_error("Opening failed to reach Playing within sixty simulated seconds");
            }
            Check(chooserUsed==expectChooser,"Opening skipped or invented its seed selection");
            if (bossLevel)
                Check(checkedBossMotion && bossLanded && bossSteps == 2, "Boss entrance missed its landing or footsteps");
            Check(!UI::seedChooserScreen,"Opening retained its chooser after StartPlaying");
            Check(board.mLevelTimeNs<=lastStep*(mode==GAMEMODE_MINIGAME_SPEED?2:1),
                "Opening leaked the introduction age into Battle time");
            Check(initialDave==-1||dialogue>0,"Opening bypassed its authored Dave dialogue");
            if(mode==GAMEMODE_ADVENTURE&&level==5&&!replay)
                Check(shovels==3&&board.mTutorialState==TUTORIAL_SHOVEL_COMPLETED,"First bowling opening bypassed shovel teaching");
            if(answer>=0) {
                const bool expectOffer=!(level==13&&stock==1);
                Check(offers==int(expectOffer),"Opening offered the wrong packet upgrade");
                const bool purchased=expectOffer&&answer==0;
                Check(profile.mPurchases[STORE_ITEM_PACKET_UPGRADE]==stock+int(purchased),"Packet confirmation granted the wrong stock");
                Check(profile.mDidntPurchasePacketUpgrade==int(expectOffer&&!purchased),"Packet rejection count is incorrect");
                Check(board.mSeedBank->mNumPackets==6+stock+int(purchased),"Packet purchase did not resize the bank");
                if(expectOffer&&answer==1) Check(profile.mCoins==99999,"Declined packet offer consumed coins");
                if(expectOffer&&answer==2) Check(profile.mCoins==0,"Unaffordable packet offer changed the zero balance");
                if(purchased) Check(profile.mCoins<99999&&profile.mCoins>=0,"Accepted packet offer failed to deduct its price");
            }
            draw();
            std::cout<<"Opening primary mode="<<int(mode)<<" level="<<level<<" replay="<<replay
                <<" stock="<<stock<<" answer="<<answer<<" Hz="<<hz<<" dave="<<initialDave
                <<" dialogue="<<dialogue<<" chooser="<<chooserUsed<<" offers="<<offers<<" warnings="<<warnings
                <<" shovels="<<shovels<<" elapsedNs="<<elapsed<<" ok=1\n";
        } catch(const std::exception& error) {
            passed=false;std::cerr<<"Opening failed mode="<<int(mode)<<" level="<<level<<" replay="<<replay
                <<" stock="<<stock<<" answer="<<answer<<" Hz="<<hz<<" message="<<error.what()<<'\n';
        }
        restore.Close();++cases;
    };
    for(bool replay:{false,true})
        for(int level=1;level<=50;++level)
            for(int hz:{100,30,240,0}) run(GAMEMODE_ADVENTURE,level,replay,0,-1,hz);
    for(int mode=1;mode<=int(GAMEMODE_TREE_OF_WISDOM);++mode)
        if(mode!=int(GAMEMODE_INTRO))
            for(int hz:{100,30,240,0}) run(GameMode(mode),50,true,0,-1,hz);
    for(const auto [level,stock]:{std::array{13,0},std::array{16,0},std::array{16,1}})
        for(int answer:{0,1,2})
            for(int hz:{100,30,240,0}) run(GAMEMODE_ADVENTURE,level,false,stock,answer,hz);
    for(int hz:{100,30,240,0}) run(GAMEMODE_ADVENTURE,13,false,1,0,hz);
    Check(cases==720,"Opening scenario coverage changed unexpectedly");
    Check(passed,"Opening routes have failed cases; inspect per-case output");
    std::cout<<"PASS actual opening flows: 720 contexts, authored Dave inputs, shovel, chooser and packet confirmations\n";
}

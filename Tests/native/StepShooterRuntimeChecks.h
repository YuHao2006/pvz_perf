#pragma once
#include "ScopedBoard.h"

// Real attack scheduling with immobile durable targets and unadvanced bullets.
// Include alongside StepActorEventRuntimeChecks.h and call after its resources
// have been initialized: CheckStepShooterEvents().
inline void CheckStepShooterEvents()
{
    using namespace Sexy;
    const auto require=[](bool value,const char* message) {
        if(!value)throw std::runtime_error(message);
    };
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;GameMode mode=Lawn::gameMode;GameScenes scene=Lawn::gameScene;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;
            Lawn::gameMode=mode;Lawn::gameScene=scene;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;
            Sexy::gWholeLegacyTicks=whole;Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;ZenGarden garden;
    profile.mLevel=31;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_PLAYING;
    struct Attack {SeedType seed;std::array<std::int64_t,4> events;int count;};
    constexpr Attack attacks[]{
        {SEED_PEASHOOTER,{1'340'000'000,0,0,0},1},
        {SEED_REPEATER,{1'000'000'000,1'250'000'000,0,0},2},
        {SEED_GATLINGPEA,{1'320'000'000,1'490'000'000,1'650'000'000,1'820'000'000},4},
        {SEED_WINTERMELON,{1'350'000'000,0,0,0},1}
    };
    for(const auto& attack:attacks)
    for(const std::uint64_t step:{10'000'000ULL,1'000'000'000ULL/30,1'000'000'000ULL/60,
        250'000'000ULL,500'000'000ULL,2'000'000'000ULL,3'500'000'000ULL}) {
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Sexy::gLegacyTickPhaseNs=0;
        {
            ScopedBoard board;board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;
            board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_1_DAY;
            for(int row=0;row<MAX_GRID_SIZE_Y;++row)
                board.mPlantRow[row]=row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
            auto* plant=board.NewPlant(2,2,attack.seed,SEED_NONE);
            auto* target=board.AddZombieInRow(ZOMBIE_NORMAL,2,0);
            target->Visuals().mX=650;target->mRootBindingGeneration=0;
            target->mBodyHealth=target->mBodyMaxHealth=1000000;
            plant->LaunchWindowStartNs()=0;plant->NextLaunchTimeNs()=1'000'000'000;
            const bool multipleCycles=step==3'500'000'000ULL;
            const std::uint64_t horizon=multipleCycles?3'500'000'000ULL:2'000'000'000ULL;
            plant->Ability().mLaunchPeriodNs=multipleCycles?1'500'000'000:100'000'000'000;
            plant->ShootingEndTimeNs()=0;
            require(plant->FindTargetZombie(2,WEAPON_PRIMARY)==target,
                "Shooter deadline fixture has no real target");
            while(board.mLevelTimeNs<horizon) {
                const auto delta=std::min<std::uint64_t>(step,horizon-board.mLevelTimeNs);
                Sexy::ApplySimulationStep(delta);board.mLevelTimeNs+=delta;
                const auto now=static_cast<std::int64_t>(board.mLevelTimeNs);
                clocks.mVisualTimeNs=clocks.mBattleTimeNs=now;
                for(const auto id:{plant->BodyReanimID(),plant->HeadID(0),plant->HeadID(1),plant->HeadID(2)})
                    if(auto* animation=Effects::ReanimationTryToGet(id))animation->PrepareTimeAt(now);
                plant->UpdateAbilities(now,now,now,delta);
                int actual=0,expected=0;Projectile* projectile=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::projectiles.IsAllocated(poolSlot))
                        continue;
                    projectile = &BoardState::projectiles[poolSlot];
                    ++actual;
                }
                for(int index=0;index<attack.count;++index)expected+=attack.events[index]<=now;
                // With a 1.5s period, launch two is in [2.36,2.5]s and
                // launch three in [3.72,4]s. At 3.5s exactly two volleys
                // have fully emitted, independent of the random draw.
                if(multipleCycles)expected=attack.count*2;
                if(actual!=expected)std::cout<<"Shooter interval seed="<<int(attack.seed)<<" delta="<<step
                    <<" now="<<now<<" expected="<<expected<<" actual="<<actual<<'\n';
                require(actual==expected,"Shooter action was delayed or overwritten across its true deadline");
            }
        }
    }
    const auto grabShooter = [&](Board& board, Plant* shooter) {
        auto* thief = board.AddZombieInRow(ZOMBIE_BUNGEE, 2, 0);
        require(thief != nullptr, "Missing bungee in rescue fixture");
        thief->SetRow(2);
        thief->mBungee.mTargetCol = shooter->mPlantCol;
        thief->Visuals().mX = shooter->mX;
        thief->Visuals().mAltitude = 0;
        thief->Visuals().mZombiePhase = PHASE_BUNGEE_AT_BOTTOM;
        thief->BungeeStealTarget(0);
        thief->Visuals().mZombiePhase = PHASE_BUNGEE_GRABBING;
        require(shooter->mOnBungeeState == GETTING_GRABBED_BY_BUNGEE, "Bungee missed the shooter");
    };
    // A 1073 grabbing bungee suspends both counters. Fire can release
    // the plant before or after its own slot advances on the rescue tick.
    for (const bool pepperFirst : {false, true})
    {
        clocks.mVisualTimeNs = clocks.mBattleTimeNs = 0;
        Sexy::gLegacyTickPhaseNs = 0;
        ScopedBoard board;
        board.mLevel = 31;
        board.mBackground = BACKGROUND_1_DAY;
        board.mPlantRow[2] = PLANTROW_NORMAL;
        auto* first = board.NewPlant(2, 2, pepperFirst ? SEED_JALAPENO : SEED_PEASHOOTER);
        auto* second = board.NewPlant(3, 2, pepperFirst ? SEED_PEASHOOTER : SEED_JALAPENO);
        auto* shooter = pepperFirst ? second : first;
        auto* pepper = pepperFirst ? first : second;
        grabShooter(board, shooter);

        constexpr std::int64_t tick = 10'000'000;
        const int heldTicks = pepperFirst ? 9 : 10;
        pepper->SpecialEndTimeNs() = 10 * tick;
        shooter->ShootingEndTimeNs() = 5 * tick;
        shooter->NextLaunchTimeNs() = 100 * tick;
        for (int frame = 1; frame <= 16; ++frame)
        {
            Sexy::ApplySimulationStep(tick);
            board.mLevelTimeNs = clocks.mVisualTimeNs = clocks.mBattleTimeNs = frame * tick;
            const BoardState::ActorAction updates;
            PlantCollisionPass pass(board);
            BoardState::Plants::Update(board, pass, updates, tick);
            if (frame == 10)
            {
                require(shooter->mOnBungeeState == NOT_ON_BUNGEE &&
                    shooter->ShootingEndTimeNs() == (5 + heldTicks) * tick &&
                    shooter->NextLaunchTimeNs() == (100 + heldTicks) * tick,
                    "Jalapeno rescue shifted the wrong part of the shooting interval");
            }
            require(BoardState::projectiles.Size() == unsigned(frame >= 4 + heldTicks),
                "Rescued shooter fired early, lost its pending shot or fired twice");
        }
    }
    // One long step covers both the morph and the new Jalapeno's fuse.
    // Place its free slot before the imitater, between it and the shooter, or last.
    for (unsigned childSlot : {0u, 1u, 2u})
    {
        clocks.mVisualTimeNs = clocks.mBattleTimeNs = 0;
        Sexy::gLegacyTickPhaseNs = 0;
        ScopedBoard board;
        board.mLevel = 31;
        board.mBackground = BACKGROUND_1_DAY;
        board.mPlantRow[2] = PLANTROW_NORMAL;
        auto* filler = childSlot == 0 ? board.NewPlant(0, 2, SEED_WALLNUT) : nullptr;
        auto* copy = board.NewPlant(2, 2, SEED_IMITATER, SEED_JALAPENO);
        if (childSlot == 1)
            filler = board.NewPlant(0, 2, SEED_WALLNUT);
        auto* shooter = board.NewPlant(3, 2, SEED_PEASHOOTER);
        if (filler)
            filler->Die(0, 0, 0);
        grabShooter(board, shooter);

        constexpr std::int64_t start = 123'456'789;
        copy->StateCountdown().mEndNs = start;
        copy->UpdateImitater(start, start, start);
        const auto now = copy->StateCountdown().mEndNs + 1'000'000'000;
        const auto launch = now + 1'000'000'000;
        shooter->NextLaunchTimeNs() = launch;
        Sexy::ApplySimulationStep(now);
        board.mLevelTimeNs = clocks.mVisualTimeNs = clocks.mBattleTimeNs = now;
        const BoardState::ActorAction updates;
        PlantCollisionPass pass(board);
        BoardState::Plants::Update(board, pass, updates, now);
        const auto delay = childSlot < shooter->mActorSlot ? 0 : now;
        require(shooter->mOnBungeeState == NOT_ON_BUNGEE && shooter->NextLaunchTimeNs() == launch + delay,
            "A newborn Jalapeno fired out of slot order or lost its birth interval");
    }
    std::cout<<"PASS shooter deadlines: actual-time projectile counts at 100/30/60Hz, 250/500ms and one/two-cycle steps\n";
}

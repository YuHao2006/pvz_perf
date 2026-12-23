#pragma once

// Include after the normal ImageRuntimeTests game headers. Resources, compiled
// definitions, portrait cache and dummy audio must already be initialized.
// Invoke CheckStepActorEvents(app); no player files are read or written.
inline void CheckStepActorEvents(LawnApp& app)
{
    using namespace Sexy;
    const auto require=[](bool value,const char* message) {
        if(!value)throw std::runtime_error(message);
    };
    auto& clocks=*app.mEffectSystem->mReanimationHolder;
    struct Restore {
        LawnApp& app;Board* board=app.mBoard;PlayerInfo* player=app.mPlayerInfo;
        ZenGarden* garden=app.mZenGarden;GameMode mode=app.mGameMode;GameScenes scene=app.mGameScene;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=app.mEffectSystem->mReanimationHolder->mVisualTimeNs;
        std::int64_t battle=app.mEffectSystem->mReanimationHolder->mBattleTimeNs;
        ~Restore() {
            app.mBoard=board;app.mPlayerInfo=player;app.mZenGarden=garden;
            app.mGameMode=mode;app.mGameScene=scene;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;
            Sexy::gWholeLegacyTicks=whole;Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            app.mEffectSystem->mReanimationHolder->mVisualTimeNs=visual;
            app.mEffectSystem->mReanimationHolder->mBattleTimeNs=battle;
        }
    } restore{app};
    PlayerInfo profile;ZenGarden garden;
    profile.mLevel=31;profile.mFinishedAdventure=1;
    app.mPlayerInfo=&profile;app.mZenGarden=&garden;
    app.mGameMode=GAMEMODE_ADVENTURE;app.mGameScene=SCENE_PLAYING;
    const auto initialize=[&](Board& board) {
        board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;
        board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_1_DAY;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row)
            board.mPlantRow[row]=row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
    };
    const auto resetClocks=[&] {
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Sexy::gLegacyTickPhaseNs=0;
    };
    const auto interval=[&](Board& board,Reanimation& animation,float before,float after) {
        animation.SeekRatio(before);
        const auto step=static_cast<std::uint64_t>(std::ceil(double(after-before)*animation.mPeriodNs));
        Sexy::ApplySimulationStep(step);board.mLevelTimeNs=step;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=step;
        animation.PrepareTimeAt(static_cast<std::int64_t>(step));
        return static_cast<std::int64_t>(step);
    };
    // The phase clock skips whole immobilized updates. A new status can
    // extend or shorten a prediction, and chill alone must not pause it.
    resetClocks();
    {
        Board board(&app);
        initialize(board);
        auto* zombie = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
        zombie->mPhaseCounter.Arm(0, 100);
        zombie->mGroanCounter.Arm(0, 100);
        const auto advance = [&](std::int64_t now) {
            const auto step = now - static_cast<std::int64_t>(board.mLevelTimeNs);
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs = now;
            clocks.mBattleTimeNs = clocks.mVisualTimeNs = now;
            zombie->Update(now, now, now, step);
        };
        zombie->SetImmobilization(0, 100'000'000, 0);
        advance(10'000'000);
        require(zombie->mPhaseCounter.mEndNs == 1'100'000'000, "Ice prepayment missed the first tick");
        advance(21'000'000);
        require(zombie->mPhaseCounter.mEndNs == 1'100'000'000, "Repeated ice compensation");
        zombie->SetImmobilization(21'000'000, 150'000'000, 0);
        advance(33'000'000);
        require(zombie->mPhaseCounter.mEndNs == 1'150'000'000, "Refreeze did not replace the prediction");
        zombie->SetImmobilization(33'000'000, 150'000'000, 72'000'000);
        advance(44'000'000);
        require(zombie->mPhaseCounter.mEndNs == 1'150'000'000, "Overlapping butter added twice");
        zombie->SetImmobilization(44'000'000, 0, 72'000'000);
        advance(60'000'000);
        require(zombie->mPhaseCounter.mEndNs == 1'072'000'000, "Early thaw discarded butter");
        zombie->mChilledEndTimeNs = 500'000'000;
        advance(80'000'000);
        advance(90'000'000);
        require(zombie->mPhaseCounter.Remaining(90'000'000) == 970'000'000 &&
            zombie->mGroanCounter.Remaining(90'000'000) == 910'000'000,
            "Release step, chill speed or independent groan clock changed");

        // Ice from a plant holds the current step. Butter from a projectile
        // holds only subsequent steps. Test the actual gameplay entry points.
        Sexy::ApplySimulationStep(10'000'000);
        board.mLevelTimeNs = 100'000'000;
        {
            PlantCollisionPass pass(board);
            zombie->HitIceTrap(100'000'000, 100'000'000, 100'000'000);
            pass.FinishPlants();
        }
        const auto iceEnd = zombie->mIceTrapEndTimeNs;
        require(iceEnd > 100'000'000 &&
            zombie->mPhaseCounter.Remaining(iceEnd) == 970'000'000,
            "Plant ice missed the current update");
        zombie->Update(100'000'000, 100'000'000, 100'000'000, 10'000'000);
        zombie->RemoveColdEffects(100'000'000);
        zombie->ApplyButter(100'000'000);
        require(zombie->mButteredEndTimeNs == 4'100'000'000 &&
            zombie->mPhaseCounter.Remaining(zombie->mButteredEndTimeNs) == 970'000'000,
            "Projectile butter compensated the current update twice");
        zombie->SetImmobilization(100'000'000, 114'000'000, 117'000'000);
        zombie->mPhaseCounter.Arm(zombie->ImmobilizedUntil(100'000'000), 50);
        advance(120'000'000);
        require(zombie->mPhaseCounter.Remaining(120'000'000) == 480'000'000,
            "Both statuses expired in one step and shifted a newly armed event twice");
    }
    app.mEffectSystem->ProcessDeleteQueue();
    for(const auto seed:{SEED_SPIKEWEED,SEED_SPIKEROCK}) {
        resetClocks();
        {
            Board board(&app);initialize(board);
            auto* plant=board.NewPlant(3,2,seed,SEED_NONE);
            auto* zombie=board.AddZombieInRow(ZOMBIE_NORMAL,2,0);
            zombie->mX=static_cast<float>(plant->mX);zombie->mRootBindingGeneration=0;
            zombie->mBodyHealth=zombie->mBodyMaxHealth=10000;
            plant->mState=STATE_SPIKEWEED_ATTACKING;plant->mStateCountdown.Arm(0, 80);
            Sexy::ApplySimulationStep(800'000'000);
            board.mLevelTimeNs=800'000'000;
            plant->UpdateSpikeweed(800'000'000,800'000'000,800'000'000);
            require(zombie->mBodyHealth==10000-(seed==SEED_SPIKEROCK?40:20),
                "Spike damage was discarded or merged when its interval also expired");
            require(plant->mState==STATE_NOTREADY,"Spike attack did not finish in the same interval");
        }
        app.mEffectSystem->ProcessDeleteQueue();
    }
    for(const auto type:{ZOMBIE_PEA_HEAD,ZOMBIE_GATLING_HEAD}) {
        resetClocks();
        {
            Board board(&app);initialize(board);
            auto* zombie=board.AddZombieInRow(type,2,0);
            zombie->mPhaseCounter.Arm(0, 110);
            Sexy::ApplySimulationStep(1'100'000'000);
            if(type==ZOMBIE_PEA_HEAD)zombie->UpdateZombiePeaHead(1'100'000'000);
            else zombie->UpdateZombieGatlingHead(1'100'000'000);
            int shots=0;Projectile* projectile=nullptr;
            for (unsigned poolSlot = 0; poolSlot < board.mProjectiles.AllocationEnd(); ++poolSlot)
            {
                if (!board.mProjectiles.IsAllocated(poolSlot))
                    continue;
                projectile = &board.mProjectiles[poolSlot];
                if (projectile->IsDead()) continue;
                ++shots;
            }
            require(shots==(type==ZOMBIE_PEA_HEAD?1:4),
                "Zombie head lost shots when preparation, firing and expiry crossed together");
            require(zombie->mPhaseCounter.Remaining(1'100'000'000)==TicksToNs(150),
                "Zombie head failed to reset its next cycle after firing");
        }
        app.mEffectSystem->ProcessDeleteQueue();
    }
    for(const auto type:{ZOMBIE_POLEVAULTER,ZOMBIE_DOLPHIN_RIDER})
    for(const bool complete:{false,true})
    for(const bool blocked:{false,true}) {
        resetClocks();
        {
            Board board(&app);initialize(board);
            Plant* target=blocked?board.NewPlant(5,2,SEED_TALLNUT,SEED_NONE):nullptr;
            auto* zombie=board.AddZombieInRow(type,2,0);
            zombie->mX=target?static_cast<float>(target->mX):500.0f;
            zombie->mY=zombie->GetPosYBasedOnRow(zombie->mRow);
            zombie->mRootBindingGeneration=0;
            zombie->mZombieAttackRect=Rect(0,0,80,120);
            zombie->mZombiePhase=type==ZOMBIE_POLEVAULTER?PHASE_POLEVAULTER_IN_VAULT:PHASE_DOLPHIN_IN_JUMP;
            zombie->PlayZombieReanim(0,type==ZOMBIE_POLEVAULTER?ReanimActions::Zombie_polevaulter::anim_jump:ReanimActions::Zombie_dolphinrider::anim_dolphinjump,
                REANIM_PLAY_ONCE_AND_HOLD,std::chrono::milliseconds{0},24.0f);
            if(blocked)require(zombie->FindPlantTarget(ATTACKTYPE_VAULT)==target,
                "Large-step jump fixture failed to align its Tall-nut target");
            auto* animation=app.ReanimationGet(zombie->mBodyReanimID);
            const auto now=interval(board,*animation,type==ZOMBIE_POLEVAULTER?.59f:.2f,
                complete?1.01f:(type==ZOMBIE_POLEVAULTER?.72f:.6f));
            const auto oldX=zombie->mX;
            if(type==ZOMBIE_POLEVAULTER)zombie->UpdateZombiePolevaulter(now);
            else zombie->UpdateZombieDolphinRider(now,now,now);
            const auto expectedPhase=blocked||complete
                ?(type==ZOMBIE_POLEVAULTER?PHASE_POLEVAULTER_POST_VAULT:PHASE_DOLPHIN_WALKING_IN_POOL)
                :(type==ZOMBIE_POLEVAULTER?PHASE_POLEVAULTER_IN_VAULT:PHASE_DOLPHIN_IN_JUMP);
            require(zombie->mZombiePhase==expectedPhase,
                "Jump did not process completion after crossing intermediate events");
            const float expected=blocked?static_cast<float>(target->mX)+(type==ZOMBIE_POLEVAULTER?0.0f:25.0f)
                :oldX-(complete?(type==ZOMBIE_POLEVAULTER?150.0f:94.0f):0.0f);
            require(std::abs(zombie->mX-expected)<.001f,
                "Normal jump completion overwrote a Tall-nut block, or a block was skipped");
            if(type==ZOMBIE_DOLPHIN_RIDER) {
                if(blocked||complete)require(zombie->mAltitude==(blocked?30.0f:0.0f),
                    "Dolphin completion lost the block altitude");
                // StartWalkAnim legitimately randomizes walking speed at
                // completion. The water-entry stop applies only mid-jump.
                if(!blocked&&!complete)require(zombie->mVelX==0.0f,
                    "Dolphin lost its crossed water-entry stop event");
            }
        }
        app.mEffectSystem->ProcessDeleteQueue();
    }
    resetClocks();
    {
        Board board(&app);initialize(board);
        auto* giant=board.AddZombieInRow(ZOMBIE_GARGANTUAR,2,0);
        giant->mZombiePhase=PHASE_ZOMBIE_DYING;
        giant->PlayZombieReanim(0,ReanimActions::Zombie_gargantuar::anim_death,REANIM_PLAY_ONCE_AND_HOLD,std::chrono::milliseconds{0},14.0f);
        auto* animation=app.ReanimationGet(giant->mBodyReanimID);
        const auto now=interval(board,*animation,.88f,.995f);
        giant->UpdateDeath(now,now,now);
        require(board.mShakeAmountY==1,"Gargantuar death discarded its later, smaller shake event");
    }
    app.mEffectSystem->ProcessDeleteQueue();
    std::cout<<"PASS actor event intervals: spikes, head volleys, jump blocks/completion and Gargantuar death\n";
}

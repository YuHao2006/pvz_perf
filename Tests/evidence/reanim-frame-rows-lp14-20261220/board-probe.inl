// Include in the ImageRuntimeTests.cpp test namespace before StorePauseClockRuntime.
// TestApp already has the real resource package, sound catalog and GPU context.
void MeasureReanimBoard(TestApp& app)
{
    using Timer = std::chrono::steady_clock;
    const auto elapsed = [](auto start, auto end) {
        return std::chrono::duration<double, std::nano>(end - start).count();
    };
    const auto processor = std::getenv("REANIM_CPU") ? std::atoi(std::getenv("REANIM_CPU")) : 14;
    Require(processor >= 0 && processor < 64 &&
            SetThreadAffinityMask(GetCurrentThread(), DWORD_PTR(1) << processor) != 0, "Unavailable CPU");
    const std::string shape = std::getenv("REANIM_SHAPE") ? std::getenv("REANIM_SHAPE") : "mixed";
    const int count = std::getenv("REANIM_ROUNDS") ? std::atoi(std::getenv("REANIM_ROUNDS")) : 192;
    const int hz = std::getenv("REANIM_HZ") ? std::atoi(std::getenv("REANIM_HZ")) : 100;
    Require(hz > 0 && count > 0, "Invalid timing");
    const auto step = 1'000'000'000ULL / hz;
    app.mReanimatorCache->PrebuildCacheFrames();
    Sexy::SRand(0xBB17);
    PlayerInfo profile;
    ZenGarden garden;
    profile.mLevel = 9;
    profile.mFinishedAdventure = 1;
    app.mPlayerInfo = &profile;
    app.mZenGarden = &garden;
    app.mGameMode = GAMEMODE_ADVENTURE;
    app.mGameScene = SCENE_PLAYING;
    auto& render = *app.mDDInterface->mRenderInterface;
    auto* screen = app.mDDInterface->mScreenImage;
    std::ofstream times("reanim.csv");
    std::ofstream state("clocks.bin", std::ios::binary);
    const auto save = [&](const auto& value) {
        state.write(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    {
        Board board(&app);
        app.mBoard = &board;
        garden.mBoard = &board;
        auto& holder = *app.mEffectSystem->mReanimationHolder;
        constexpr std::int64_t start = 1'000'000'000;
        holder.mVisualTimeNs = start;
        holder.mBattleTimeNs = start;
        board.mLevelTimeNs = start;
        board.mLevel = profile.mLevel;
        board.mBackground = BACKGROUND_1_DAY;
        board.mNumWaves = 20;
        Require(!board.HasConveyorBeltSeedBank(), "Wrong level for a regular seed bank");
        board.mSeedBank->UpdateWidth();
        for (int i = 0; i < board.mSeedBank->mNumPackets; ++i)
            board.mSeedBank->mSeedPackets[i].SetPacketType(static_cast<SeedType>(i), SEED_NONE);
        board.mNextZombieWaveTimeNs = start + 1'000'000'000'000LL;
        board.mSunCountDown.Arm(board.mFieldTimeNs, 100000);
        for (int row = 0; row < 6; ++row)
        {
            board.mPlantRow[row] = row == 5 ? PLANTROW_DIRT : PLANTROW_NORMAL;
            board.mIceMinX[row] = 1000;
            board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);
            board.mIceParticleID[row] = PARTICLECLUSTERID_NULL;
        }
        constexpr SeedType seeds[] = {
            SEED_PEASHOOTER, SEED_THREEPEATER, SEED_REPEATER, SEED_SNOWPEA, SEED_MELONPULT,
            SEED_SUNFLOWER, SEED_SPLITPEA, SEED_GLOOMSHROOM, SEED_WINTERMELON, SEED_GATLINGPEA};
        constexpr ZombieType types[] = {
            ZOMBIE_NORMAL, ZOMBIE_TRAFFIC_CONE, ZOMBIE_PAIL, ZOMBIE_POLEVAULTER, ZOMBIE_LADDER,
            ZOMBIE_FOOTBALL, ZOMBIE_NEWSPAPER, ZOMBIE_GARGANTUAR, ZOMBIE_DOOR, ZOMBIE_NORMAL,
            ZOMBIE_BALLOON, ZOMBIE_DIGGER, ZOMBIE_POGO, ZOMBIE_IMP, ZOMBIE_CATAPULT};
        const int plantCount = shape == "small" ? 3 : shape == "mid" ? 24 : 40;
        const int zombieCount = shape == "small" ? 6 : shape == "mid" || shape == "wave" ? 30 :
                                shape == "horde" ? 180 : 90;
        for (int i = 0; i < plantCount; ++i)
        {
            auto kind = seeds[i % std::size(seeds)];
            if (shape == "typical")
                kind = i < 12 ? SEED_WINTERMELON : SEED_GLOOMSHROOM;
            auto* plant = board.NewPlant(i % 8, i / 8, kind);
            Require(plant != nullptr, "Cannot create plant");
            if (kind == SEED_GLOOMSHROOM)
                plant->SetSleeping(start, start, false);
            auto* body = app.ReanimationGet(plant->mBodyReanimID);
            body->Seek((i * 71 + 9) % 991);
            plant->UpdateReanim(start, start);
            body->UpdateAt(start, 0);
        }
        for (int i = 0; i < zombieCount; ++i)
        {
            auto kind = types[i % std::size(types)];
            if (shape == "typical")
                kind = i % 5 == 1 ? ZOMBIE_GARGANTUAR : i % 4 == 1 ? ZOMBIE_PAIL : ZOMBIE_NORMAL;
            auto* zombie = board.AddZombieInRow(kind, (i * 3 + i / 15) % 5, 0);
            Require(zombie != nullptr, "Cannot create zombie");
            zombie->mX = 285 + (i * 137) % 427;
            zombie->mRootBindingGeneration = 0;
            auto* body = app.ReanimationGet(zombie->mBodyReanimID);
            body->Seek((i * 97 + 11) % 997);
            zombie->UpdateReanim(start, start, start);
            body->UpdateAt(start, 0);
        }
        constexpr int warmup = 16;
        int peakProjectiles = 0;
        int peakAnimations = 0;
        Sexy::gLegacyTickPhaseNs = 0;
        std::cout << "Full board " << shape << " CPU " << GetCurrentProcessorNumber()
                  << " start " << board.mPlants.Size() << ' ' << board.mZombies.Size() << '\n';
#if defined(REANIM_STEADY)
        struct FrameMeasure {
            double update, draw, cpu, frame, prepare, submit;
        };
        std::vector<FrameMeasure> measurements(count);
        Timer::time_point first, last;
#endif
        for (int r = -warmup; r < count; ++r)
        {
            const auto wait = Timer::now();
#if defined(REANIM_STEADY)
            if (r == 0)
                first = wait;
#endif
            app.mGpuContext->WaitForFrame();
            render.SelectDrawSurface(screen);
            Graphics g(screen);
            g.FillRect(0, 0, 800, 600);
            const auto begin = Timer::now();
            Sexy::ApplySimulationStep(step);
            holder.mVisualTimeNs += step;
            app.mDancerClockNs += step;
            if (shape == "wave" && r >= 0 && r % 36 == 0 && r < 144)
                for (int i = 0; i < 15; ++i)
                    Require(board.AddZombieInRow(types[i], i % 5, 0) != nullptr, "Spawn failed");
            board.Update();
            board.ProcessDeleteQueue();
            app.mEffectSystem->ProcessDeleteQueue();
            const auto draw = Timer::now();
            board.Draw(&g);
            const auto end = Timer::now();
            render.Flush();
            const auto flush = Timer::now();
            if (r >= 0)
#if defined(REANIM_STEADY)
                measurements[r] = {elapsed(begin, draw), elapsed(draw, end), elapsed(begin, end),
                    elapsed(wait, flush), elapsed(wait, begin), elapsed(end, flush)};
#else
            {
                times << "actors.tick," << r << ',' << elapsed(begin, draw) << '\n';
                times << "actors.draw," << r << ',' << elapsed(draw, end) << '\n';
                times << "actors.cpu," << r << ',' << elapsed(begin, end) << '\n';
                times << "host.wait-to-flush," << r << ',' << elapsed(wait, flush) << '\n';
            }
#endif
            peakProjectiles = std::max(peakProjectiles, int(board.mProjectiles.Size()));
            peakAnimations = std::max(peakAnimations, int(holder.mReanimations.Size()));
#if defined(REANIM_STEADY)
            // No file IO or object walk between consecutive display frames.
            if (r != count - 1)
                continue;
            last = flush;
#endif
            save(board.mLevelTimeNs);
            save(board.mZombies.Size());
            save(board.mPlants.Size());
            save(board.mProjectiles.Size());
            save(holder.mReanimations.Size());
            Zombie* zombie = nullptr;
            for (unsigned cursor = 0; board.mZombies.IterateLive(cursor, zombie);)
            {
                save(zombie->mZombieType);
                save(zombie->mX);
                save(zombie->mY);
                save(zombie->mBodyHealth);
                save(zombie->mZombiePhase);
            }
            Reanimation* animation = nullptr;
            for (unsigned cursor = 0; holder.mReanimations.IterateLive(cursor, animation);)
            {
                save(animation->mReanimationType);
                save(animation->mStartTimeNs);
                save(animation->mCurrentFrame);
                save(animation->mFrameAgeNs);
                save(animation->mVariant);
                save(animation->mRootDisplacement);
                save(animation->mOverlayMatrix);
                save(animation->mLoopCount);
            }
        }
#if defined(REANIM_STEADY)
        std::cout << "Steady ns/step " << std::fixed << std::setprecision(3) << elapsed(first,last)/count << '\n';
        for (int r=0; r<count; ++r)
        {
            const auto& t=measurements[r];
            times << "actors.tick," << r << ',' << t.update << '\n'
                  << "actors.draw," << r << ',' << t.draw << '\n'
                  << "actors.cpu," << r << ',' << t.cpu << '\n'
                  << "host.wait-to-flush," << r << ',' << t.frame << '\n'
                  << "prepare," << r << ',' << t.prepare << '\n'
                  << "submit," << r << ',' << t.submit << '\n';
        }
#endif
        Require(board.mLevelTimeNs == start + (warmup + count) * step, "Battle clock drift");
        std::cout << "Peaks " << peakProjectiles << ' ' << peakAnimations << '\n';
        std::cout << "End " << board.mPlants.Size() << ' ' << board.mZombies.Size()
                  << ' ' << holder.mReanimations.Size() << '\n';
    }
    app.mBoard = nullptr;
    app.mZenGarden = nullptr;
    app.mPlayerInfo = nullptr;
    std::cout << "PASS full board\n";
}

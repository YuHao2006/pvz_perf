#pragma once
#include "Lawn/SeedPacket.h"
#include "Lawn/System/SaveGame.h"
#include <filesystem>

// Caller supplies real loaded resources, definitions, portrait cache and audio.
// Only isolated fixture profiles/Boards are used; never read player saves.
inline void CheckBattleCards(LawnApp& app,void (*deletes)(LawnApp&)) {
    using namespace Sexy;
    const auto require=[](bool value,const char* message){if(!value)throw std::runtime_error(message);};
    const auto oldBounds=app.mScreenBounds;
    const auto oldLandscape=app.mLandscapeUI,oldActive=app.mLandscapeUIActive;
    PoolEffect pool;pool.PoolEffectInitialize();ZenGarden garden;
    auto* oldPool=Lawn::poolEffect;auto* oldGarden=Lawn::zenGarden;
    Lawn::poolEffect=&pool;Lawn::zenGarden=&garden;
    struct Restore {LawnApp& app;void (*deletes)(LawnApp&);Rect bounds;bool landscape,active;PoolEffect* pool;ZenGarden* garden;
        ~Restore(){app.KillBoard();deletes(app);app.mScreenBounds=bounds;app.mLandscapeUI=landscape;app.mLandscapeUIActive=active;Lawn::poolEffect=pool;Lawn::zenGarden=garden;}
    } restore{app,deletes,oldBounds,oldLandscape,oldActive,oldPool,oldGarden};
    auto& render=*app.mDDInterface->mRenderInterface;
    for(bool landscape:{false,true}) {
        app.mLandscapeUI=app.mLandscapeUIActive=landscape;
        app.mScreenBounds=Rect(-100,0,1000,600);
        Lawn::playerInfo->mLevel=50;Lawn::playerInfo->mFinishedAdventure=1;
        Lawn::playerInfo->mPurchases[STORE_ITEM_PACKET_UPGRADE]=4;
        for(bool conveyor:{false,true}) {
            app.PreNewGame(conveyor?GAMEMODE_ADVENTURE:GAMEMODE_SURVIVAL_ENDLESS_STAGE_3,false);
            auto& b=*app.mBoard;app.KillSeedChooserScreen();
            require(b.mLandscapeHud==landscape,"Battle card fixture created wrong layout");
            constexpr SeedType seeds[]{SEED_PEASHOOTER,SEED_WINTERMELON,SEED_IMITATER,SEED_TALLNUT,SEED_COBCANNON,SEED_POTATOMINE,SEED_GIANT_WALLNUT,SEED_SUNFLOWER,SEED_CHERRYBOMB,SEED_GLOOMSHROOM};
            if(!conveyor)for(int i=0;i<b.mSeedBank->mNumPackets;++i)b.mSeedBank->mSeedPackets[i].SetPacketType(seeds[i],seeds[i]==SEED_IMITATER?SEED_MELONPULT:SEED_NONE);
            app.StartPlaying();
            b.mSunMoney = 9990;
            const auto draw = [&](SeedPacket& packet, bool reference) {
                std::unique_ptr<Image> target(render.CreateRenderImage(90, 80, app.mResolution.height / 600));
                {
                    GpuImageDrawScope scope(render, target.get());
                    Graphics g(target.get());
                    g.mColor = Color(30, 70, 20);
                    g.FillRect(0, 0, 90, 80);
                    if (reference) {
                        const auto seed = packet.mPacketType;
                        const auto imitater = packet.mImitaterType;
                        const auto effective = seed == SEED_IMITATER ? imitater : seed;
                        const float dark = packet.mActive ? 0.0f : 0.37f;
                        const int gray = packet.mActive && b.Met(effective) ? 255 : 128;
                        const int x = landscape ? 0 : packet.mOffsetX;
                        g.ClipRect(x, 0, SEED_PACKET_WIDTH, SEED_PACKET_HEIGHT);
                        DrawSeedPacket(&g, x, 0, seed, imitater, dark, gray, !conveyor, true);
                    } else {
                        packet.Draw(&g);
                    }
                }
                render.Flush();
                return render.ReadImagePixels(*target).pixels;
            };
            const auto compare = [&](SeedPacket& packet, bool active) {
                packet.mActive = active;
                packet.mCooldownDurationNs = 1000000000;
                packet.mRefreshStartTimeNs = static_cast<std::int64_t>(b.mLevelTimeNs) - 630000000;
                const auto actual = draw(packet, false);
                require(actual == draw(packet, true), "Battle card differs from layered reference");
                return actual;
            };
            if (conveyor) {
                auto& packet = b.mSeedBank->mSeedPackets[0];
                for (auto seed : {SEED_WALLNUT, SEED_CABBAGEPULT, SEED_JALAPENO}) {
                    packet.SetPacketType(seed);
                    packet.mOffsetX = 7;
                    compare(packet, true);
                }
            } else {
                for (int i = 0; i < b.mSeedBank->mNumPackets; ++i) {
                    auto& packet = b.mSeedBank->mSeedPackets[i];
                    packet.mOffsetX = 0;
                    compare(packet, true);
                    compare(packet, false);
                }
                auto& winterMelon = b.mSeedBank->mSeedPackets[1];
                const auto before = compare(winterMelon, true);
                auto* melon = b.AddPlant(0, 0, SEED_WINTERMELON, SEED_NONE);
                require(before != compare(winterMelon, true), "Upgrade price did not change");
                const auto checkPrice = [&](SeedType seed) {
                    const int expected = Plant::GetCost(seed) + 50 * b.CountPlantByType(seed);
                    require(b.GetCurrentPlantCost(seed, SEED_NONE) == expected, "Stale endless card price");
                };
                checkPrice(SEED_WINTERMELON);
                winterMelon.SetPacketType(SEED_PEASHOOTER);
                checkPrice(SEED_WINTERMELON);
                b.mSeedBank->mSeedPackets[0].SetPacketType(SEED_WINTERMELON);
                checkPrice(SEED_WINTERMELON);
                b.NewPlant(1, 0, SEED_WINTERMELON, SEED_IMITATER);
                checkPrice(SEED_WINTERMELON);
                melon->Die(0, 0, 0);
                checkPrice(SEED_WINTERMELON);
                b.RebuildPlantCellBucket();
                checkPrice(SEED_WINTERMELON);
                checkPrice(SEED_GLOOMSHROOM);
                b.AddPlant(2, 0, SEED_MELONPULT, SEED_NONE);
                const auto collectSun = [&](PickupType type) {
                    auto* pickup = b.AddPickup(350, 200, type, PICKUP_MOTION_FROM_SKY);
                    pickup->Collect(*b.mApp, &b);
                    return pickup;
                };
                auto* large = collectSun(PICKUP_LARGESUN);
                large->Collect(*b.mApp, &b);
                require(b.mSunMoney == 9990 && b.AvailableSun() == 10040,
                        "Pending sun was capped, displayed early or counted twice");
                require(b.TakeSunMoney(10040) && b.mSunMoney == -50 && !b.CanTakeSunMoney(1),
                        "Could not spend above the balance cap exactly once");
                large->ScorePickup(*b.mApp, &b);
                b.FreePickup(BoardState::pickups.IndexOf(large));
                require(b.mSunMoney == 0 && b.AvailableSun() == 0, "Pending sun did not settle");
                auto* smallSun = collectSun(PICKUP_SMALLSUN);
                collectSun(PICKUP_SUN);
                require(b.AvailableSun() == 40, "Wrong small or normal sun credit");
                const auto smallSlot = BoardState::pickups.IndexOf(smallSun);
                b.FreePickup(smallSlot);
                b.FreePickup(smallSlot);
                require(b.AvailableSun() == 25, "Cancelled sun credit was not removed exactly once");
                b.ClearPickups();
                require(b.AvailableSun() == 0, "Clearing pickups retained sun credit");
                b.mSunMoney = 100;
                for (int i = 0; i < 3; ++i)
                    collectSun(PICKUP_LARGESUN);
                const int sun = b.mSunMoney;
                auto& ready = b.mSeedBank->mSeedPackets[0];
                ready.mRefreshing = false;
                ready.mActive = true;
                ready.MouseDown(0, 0, 1);
                require(b.GetSeedTypeInCursor() == SEED_WINTERMELON, "Could not select ready winter melon");
                b.MouseDownWithPlant(b.GridToPixelX(2, 0) + 20, b.GridToPixelY(2, 0) + 20, 1);
                require(b.mSunMoney == sun - Plant::GetCost(SEED_WINTERMELON) - 50,
                        "Wrong sun charge for second winter melon");
                require(b.mSunMoney < 0 && b.AvailableSun() == 0, "Planting did not spend pending sun");
                const auto save = (std::filesystem::current_path() / "pending-sun.dat64").string();
                const auto animationOwners = [&] {
                    auto& holder = *app.mEffectSystem->mReanimationHolder;
                    std::vector<std::pair<unsigned, bool>> owners;
                    Reanimation* animation = nullptr;
                    for (unsigned poolSlot = 0; poolSlot < holder.AllocationEnd(); ++poolSlot)
                    {
                        if (!holder.IsAllocated(poolSlot))
                            continue;
                        animation = &holder[poolSlot];
                        owners.emplace_back(holder.IDOf(animation),
                            holder.IsIndependent(*animation));
                    }
                    return owners;
                };
                const auto sunId = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN,
                    app.mEffectSystem->mReanimationHolder->mVisualTimeNs);
                const auto charredId = Effects::NewReanimation(0, 0,
                    BoardDrawPlacement::BeforeBackdrop(), REANIM_ZOMBIE_CHARRED_GARGANTUAR, app.mEffectSystem->mReanimationHolder->mVisualTimeNs);
                // The board keeps a control ID, while the scene advances the flame.
                const auto flameId = Effects::NewReanimation(0, 0,
                    BoardDrawPlacement::BeforeBackdrop(), REANIM_JALAPENO_FIRE,
                    app.mEffectSystem->mReanimationHolder->mVisualTimeNs);
                auto& animations = *app.mEffectSystem->mReanimationHolder;
                require(animations.InsertIndependent(sunId) && animations.InsertIndependent(charredId) &&
                        animations.InsertIndependent(flameId), "Cannot insert independent save probes");
                b.mFwooshID[0][0] = flameId;
                const auto beforeLoad = animationOwners();
                require(LawnSaveGame(&b, save), "Could not save in-flight sun");
                b.ClearPickups();
                require(LawnLoadGame(&b, save) && b.mSunMoney == -150 && b.AvailableSun() == 0,
                        "Loaded sun credit did not match the pending pickups");
                const auto* charred = Effects::ReanimationTryToGet(charredId);
                require(charred && charred->mStartTimeNs + charred->mFrameAgeNs == app.mEffectSystem->mReanimationHolder->mVisualTimeNs,
                        "Loaded charred gargantuar lost its visual timestamp");
                auto* flame = Effects::ReanimationTryToGet(b.mFwooshID[0][0]);
                require(b.mFwooshID[0][0] == flameId && flame && app.mEffectSystem->mReanimationHolder->IsIndependent(*flame),
                        "Restoring a board control ID changed the flame's update owner");
                require(animationOwners() == beforeLoad, "Load changed animation ownership");
                std::filesystem::remove(save);
                Pickup* pending = nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::pickups.IsAllocated(poolSlot))
                        continue;
                    pending = &BoardState::pickups[poolSlot];
                    if (pending->mIsBeingCollected && pending->IsSun())
                    {
                        pending->ScorePickup(*b.mApp, &b);
                        b.FreePickup(poolSlot);
                    }
                }
                require(b.mSunMoney == 0 && b.AvailableSun() == 0, "Loaded sun settled twice");
                checkPrice(SEED_WINTERMELON);
                b.InitSurvivalStage();
            }
            app.KillBoard();
            deletes(app);
            std::cout << "PASS battle cards landscape=" << landscape << " conveyor=" << conveyor << std::endl;
        }
    }
}

#pragma once
#include "Lawn/Challenge.h"
#include "Lawn/SeedPacket.h"
#include "Lawn/System/SaveGame.h"
#include <filesystem>

// Caller supplies real loaded resources, definitions, portrait cache and audio.
// Only isolated fixture profiles/Boards are used; never read player saves.
inline void CheckBattleCards() {
    using namespace Sexy;
    const auto require=[](bool value,const char* message){if(!value)throw std::runtime_error(message);};
    const auto oldBounds=App::screenBounds;
    const auto oldLandscape=App::landscapeUI,oldActive=App::landscapeUIActive;
    PoolEffect pool;pool.PoolEffectInitialize();ZenGarden garden;
    auto* oldPool=Lawn::poolEffect;auto* oldGarden=Lawn::zenGarden;
    Lawn::poolEffect=&pool;Lawn::zenGarden=&garden;
    struct Restore {Rect bounds;bool landscape,active;PoolEffect* pool;ZenGarden* garden;
        ~Restore(){Lawn::KillBoard();App::ProcessSafeDeleteList();App::screenBounds=bounds;App::landscapeUI=landscape;App::landscapeUIActive=active;Lawn::poolEffect=pool;Lawn::zenGarden=garden;}
    } restore{oldBounds,oldLandscape,oldActive,oldPool,oldGarden};
    auto& render=*App::ddInterface->mRenderInterface;
    for(bool landscape:{false,true}) {
        App::landscapeUI=App::landscapeUIActive=landscape;
        App::screenBounds=Rect(-100,0,1000,600);
        Lawn::playerInfo->mLevel=50;Lawn::playerInfo->mFinishedAdventure=1;
        Lawn::playerInfo->mPurchases[STORE_ITEM_PACKET_UPGRADE]=4;
        for(bool conveyor:{false,true}) {
            Lawn::PreNewGame(conveyor?GAMEMODE_ADVENTURE:GAMEMODE_SURVIVAL_ENDLESS_STAGE_3,false);
            auto& b=*UI::board;UI::KillSeedChooserScreen();
            require(b.mLandscapeHud==landscape,"Battle card fixture created wrong layout");
            constexpr SeedType seeds[]{SEED_PEASHOOTER,SEED_WINTERMELON,SEED_IMITATER,SEED_TALLNUT,SEED_COBCANNON,SEED_POTATOMINE,SEED_GIANT_WALLNUT,SEED_SUNFLOWER,SEED_CHERRYBOMB,SEED_GLOOMSHROOM};
            if(!conveyor)for(int i=0;i<b.mSeedBank->mNumPackets;++i)b.mSeedBank->mSeedPackets[i].SetPacketType(seeds[i],seeds[i]==SEED_IMITATER?SEED_MELONPULT:SEED_NONE);
            Lawn::StartPlaying();
            b.mSunMoney = 9990;
            const auto draw = [&](SeedPacket& packet, bool reference) {
                std::unique_ptr<Image> target(render.CreateRenderImage(90, 80, App::resolution.height / 600));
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
                    const int expected = Challenge::GetSeedCost(seed) + 50 * b.CountPlantByType(seed);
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
                    pickup->Collect(&b, BoardState::pickups.IndexOf(pickup));
                    return pickup;
                };
                auto* large = collectSun(PICKUP_LARGESUN);
                large->Collect(&b, BoardState::pickups.IndexOf(large));
                require(b.mSunMoney == 9990 && b.AvailableSun() == 10040,
                        "Pending sun was capped, displayed early or counted twice");
                require(b.TakeSunMoney(10040) && b.mSunMoney == -50 && !b.CanTakeSunMoney(1),
                        "Could not spend above the balance cap exactly once");
                large->ScorePickup(&b);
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
                require(b.mSunMoney == sun - Challenge::GetSeedCost(SEED_WINTERMELON) - 50,
                        "Wrong sun charge for second winter melon");
                require(b.mSunMoney < 0 && b.AvailableSun() == 0, "Planting did not spend pending sun");
                const auto save = (std::filesystem::current_path() / "pending-sun.dat64").string();
                const auto animationOwners = [&] {
                    auto& holder = *Effects::animations;
                    std::vector<std::pair<unsigned, bool>> owners;
                    for (const unsigned slot : AllocatedSlots(holder))
                        owners.emplace_back(slot, holder.IsIndependent(holder[slot]));
                    return owners;
                };
                const auto sunId = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN,
                    Effects::animations->mVisualTimeNs);
                // A paused parent may still hold the deleted child's ID when
                // the slot is reused and a save is requested in the same tick.
                auto& animations = *Effects::animations;
                auto* sunAnimation = animations.Find(sunId);
                auto* child = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(),
                    REANIM_SUN, animations.mVisualTimeNs);
                const auto removed = animations.IDOf(child);
                require(sunAnimation && child && sunAnimation->AttachReanimToTrackIndex(0, Effects::ReanimationGetID(child), 0, 0),
                        "Cannot attach save/reuse probe");
                Effects::RemoveReanimation(removed);
                const auto charredId = animations.AllocReanimation(0, 0,
                    BoardDrawPlacement::BeforeBackdrop(), REANIM_ZOMBIE_CHARRED_GARGANTUAR, Effects::animations->mVisualTimeNs);
                // The board keeps a control ID, while the scene advances the flame.
                // Put an independent animation and its child beyond page zero.
                auto restore = [&](unsigned slot, ReanimationType type) {
                    const auto id = static_cast<ReanimationID>(animations.RestoreAt(slot));
                    auto* animation = animations.Find(id);
                    require(animation, "Cannot reserve a paged animation");
                    animation->mReanimationHolder = &animations;
                    animation->ReanimationInitializeType(0, 0, type, animations.mVisualTimeNs);
                    animation->SetBoardDrawPlacement(BoardDrawPlacement::BeforeBackdrop());
                    return id;
                };
                const auto flameId = restore(0x10001, REANIM_JALAPENO_FIRE);
                const auto spark = restore(0x20003, REANIM_SUN);
                require(animations.Find(flameId)->AttachReanimToTrackIndex(0, spark, 0, 0),
                    "Cross-page attachment failed");
                require(removed != charredId && ReanimationHolder::SlotOf(removed) == ReanimationHolder::SlotOf(charredId),
                        "Save probe did not reuse the retired animation slot");
                require(animations.InsertIndependent(sunId) && animations.InsertIndependent(charredId) &&
                        animations.InsertIndependent(flameId), "Cannot insert independent save probes");
                b.mFwooshID[0][0] = flameId;
                const auto beforeLoad = animationOwners();
                require(LawnSaveGame(&b, save), "Could not save in-flight sun");
                b.ClearPickups();
                require(LawnLoadGame(&b, save) && b.mSunMoney == -150 && b.AvailableSun() == 0,
                        "Loaded sun credit did not match the pending pickups");
                require(!animations.Find(charredId), "Load retained an old attachment generation");
                const auto* charred = animations.Find(animations.PackedID(ReanimationHolder::SlotOf(charredId)));
                require(charred && charred->mStartTimeNs + charred->mFrameAgeNs == Effects::animations->mVisualTimeNs,
                        "Loaded charred gargantuar lost its visual timestamp");
                auto* flame = Effects::ReanimationTryToGet(b.mFwooshID[0][0]);
                require(animations.SlotOf(b.mFwooshID[0][0]) == animations.SlotOf(flameId) &&
                        flame && flame->mReanimationType == REANIM_JALAPENO_FIRE && animations.IsIndependent(*flame),
                        "Restoring a board control ID changed the flame's update owner");
                require(animationOwners() == beforeLoad, "Load changed animation ownership");
                require(FindReanimAttachment(flame->ReadTrack(0).mAttachments.Get()) ==
                        &animations[animations.SlotOf(spark)], "Lost a cross-page animation link");
                auto& restoredSun = animations[animations.SlotOf(sunId)];
                require(!FindReanimAttachment(restoredSun.ReadTrack(0).mAttachments.Get()),
                        "Load rebound a stale attachment to the replacement");
                const auto restoredCharred = animations.IDOf(charred);
                animations.Release(animations.IDOf(&restoredSun));
                require(animations.Find(restoredCharred) == charred, "Parent cleanup destroyed an unrelated animation");
                std::filesystem::remove(save);
                Pickup* pending = nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::pickups.IsAllocated(poolSlot))
                        continue;
                    pending = &BoardState::pickups[poolSlot];
                    if (pending->mIsBeingCollected && pending->IsSun())
                    {
                        pending->ScorePickup(&b);
                        b.FreePickup(poolSlot);
                    }
                }
                require(b.mSunMoney == 0 && b.AvailableSun() == 0, "Loaded sun settled twice");
                checkPrice(SEED_WINTERMELON);
                b.InitSurvivalStage();
            }
            Lawn::KillBoard();
            App::ProcessSafeDeleteList();
            std::cout << "PASS battle cards landscape=" << landscape << " conveyor=" << conveyor << std::endl;
        }
    }
}

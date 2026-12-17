#pragma once
#include "Lawn/SeedPacket.h"

// Caller supplies real loaded resources, definitions, portrait cache and audio.
// Only isolated fixture profiles/Boards are used; never read player saves.
inline void CheckBattleCards(LawnApp& app,void (*deletes)(LawnApp&)) {
    using namespace Sexy;
    const auto require=[](bool value,const char* message){if(!value)throw std::runtime_error(message);};
    const auto oldBounds=app.mScreenBounds;
    const auto oldLandscape=app.mLandscapeUI,oldActive=app.mLandscapeUIActive;
    PoolEffect pool;pool.PoolEffectInitialize();ZenGarden garden;
    auto* oldPool=app.mPoolEffect;auto* oldGarden=app.mZenGarden;
    app.mPoolEffect=&pool;app.mZenGarden=&garden;
    struct Restore {LawnApp& app;void (*deletes)(LawnApp&);Rect bounds;bool landscape,active;PoolEffect* pool;ZenGarden* garden;
        ~Restore(){app.KillBoard();deletes(app);app.mScreenBounds=bounds;app.mLandscapeUI=landscape;app.mLandscapeUIActive=active;app.mPoolEffect=pool;app.mZenGarden=garden;}
    } restore{app,deletes,oldBounds,oldLandscape,oldActive,oldPool,oldGarden};
    auto& render=*app.mDDInterface->mRenderInterface;
    for(bool landscape:{false,true}) {
        app.mLandscapeUI=app.mLandscapeUIActive=landscape;
        app.mScreenBounds=Rect(-100,0,1000,600);
        app.mPlayerInfo->mLevel=50;app.mPlayerInfo->mFinishedAdventure=1;
        app.mPlayerInfo->mPurchases[STORE_ITEM_PACKET_UPGRADE]=4;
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
                        if (landscape)
                            LandscapeHud::DrawPacket(&g, 0, 0, seed, imitater, dark, gray, !conveyor, true);
                        else {
                            g.ClipRect(packet.mOffsetX, 0, SEED_PACKET_WIDTH, SEED_PACKET_HEIGHT);
                            DrawSeedPacket(&g, packet.mOffsetX, 0, seed, imitater, dark, gray, !conveyor, true);
                        }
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
                b.AddPlant(0, 0, SEED_WINTERMELON, SEED_NONE);
                require(before != compare(winterMelon, true), "Upgrade price did not change");
                b.InitSurvivalStage();
            }
            app.KillBoard();
            deletes(app);
            std::cout << "PASS battle cards landscape=" << landscape << " conveyor=" << conveyor << std::endl;
        }
    }
}

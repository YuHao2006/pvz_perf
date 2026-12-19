// The parent movie owns the cast. Intervals refer to parent frames [first, end).
// An empty target removes the child. A gap keeps the previous child alive.
switch (movie.mReanimationType)
{
case REANIM_CREDITS_FOOTBALL:
{
    namespace tracks = ReanimTracks::Credits_Football;
    static constexpr Cue timeline_Zombie_football[] = {
        {0, 17, REANIM_ZOMBIE_FOOTBALL, ReanimActions::Zombie_football::anim_idle},
        {17, 82, REANIM_ZOMBIE_FOOTBALL, ReanimActions::Zombie_football::anim_walk, 12.0f, REANIM_LOOP, 17, 82},
        {82, 107, REANIM_ZOMBIE_FOOTBALL, ReanimActions::Zombie_football::anim_idle},
        {107, 149},
    };
    play(tracks::anchor_Zombie_football, timeline_Zombie_football);
    static constexpr Cue timeline_Zombie_charred[] = {
        {0, 106},
        {106, 149, REANIM_ZOMBIE_CHARRED, {}, 12.0f, REANIM_PLAY_ONCE},
    };
    play(tracks::anchor_Zombie_charred, timeline_Zombie_charred);
    static constexpr Cue timeline_Jalapeno[] = {
        {0, 98},
        {98, 107, REANIM_JALAPENO, ReanimActions::Jalapeno::anim_idle},
        {107, 149},
    };
    play(tracks::anchor_Jalapeno, timeline_Jalapeno);
    static constexpr Cue timeline_fire[] = {
        {0, 106},
        {106, 116, REANIM_JALAPENO_FIRE},
        {116, 149},
    };
    play(tracks::anchor_fire, timeline_fire);
    break;
}
case REANIM_CREDITS_JACKBOX:
{
    namespace tracks = ReanimTracks::Credits_Jackbox;
    static constexpr Cue timeline_Zombie_jackbox[] = {
        {0, 13, REANIM_JACKINTHEBOX, ReanimActions::Zombie_jackbox::anim_idle},
        {13, 94, REANIM_JACKINTHEBOX, ReanimActions::Zombie_jackbox::anim_walk, 12.0f, REANIM_LOOP, 13, 94},
        {94, 132, REANIM_JACKINTHEBOX, ReanimActions::Zombie_jackbox::anim_pop, 12.0f, REANIM_PLAY_ONCE_AND_HOLD},
        {132, 138},
    };
    play(tracks::anchor_Zombie_jackbox, timeline_Zombie_jackbox);
    break;
}
case REANIM_CREDITS_MAIN:
{
    namespace tracks = ReanimTracks::Credits_Main;
    static constexpr Cue timeline_Stage2[] = {
        {0, 204},
        {204, 265, REANIM_CREDITS_STAGE, {}, 12.25f},
        {265, 400},
    };
    play(tracks::anchor_Stage2, timeline_Stage2);
    static constexpr Cue timeline_Stage[] = {
        {0, 144},
        {144, 205, REANIM_CREDITS_STAGE, {}, 12.25f},
        {205, 400},
    };
    play(tracks::anchor_Stage, timeline_Stage);
    static constexpr Cue timeline_SunFlower[] = {
        {0, 64},
        {64, 205, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {205, 264},
        {264, 309, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {309, 338},
        {338, 371, REANIM_CREDITS_INFANTRY, {}, 7.0f, REANIM_PLAY_ONCE_AND_HOLD},
        {371, 400},
    };
    play(tracks::anchor_SunFlower, timeline_SunFlower);
    static constexpr Cue timeline_SunFlower2[] = {
        {0, 204},
        {204, 265, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {265, 286},
        {286, 309, REANIM_CREDITS_FLOWER_PETALS, {}, 7.0f, REANIM_PLAY_ONCE_AND_HOLD},
        {309, 370},
        {370, 383, REANIM_CREDITS_BIGBRAIN, {}, 22.0f},
        {383, 400},
    };
    play(tracks::anchor_SunFlower2, timeline_SunFlower2);
    static constexpr Cue timeline_ZombieArmy[] = {
        {0, 140},
        {140, 205, REANIM_CREDITS_ZOMBIEARMY1, {}, 7.0f},
        {205, 400},
    };
    play(tracks::anchor_ZombieArmy, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy2[] = {
        {0, 204},
        {204, 265, REANIM_CREDITS_ZOMBIEARMY2, {}, 7.0f},
        {265, 400},
    };
    play(tracks::anchor_ZombieArmy2, timeline_ZombieArmy2);
    static constexpr Cue timeline_Zombie2[] = {
        {0, 130},
        {130, 133, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {133, 134},
        {134, 137, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {137, 138},
        {138, 141, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {141, 142},
        {142, 145, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {145, 400},
    };
    play(tracks::anchor_Zombie2, timeline_Zombie2);
    static constexpr Cue timeline_Zombie1[] = {
        {0, 128},
        {128, 131, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {131, 132},
        {132, 135, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {135, 136},
        {136, 139, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {139, 140},
        {140, 143, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {143, 272},
        {272, 287, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {287, 308},
        {308, 327, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance4, 43.75f},
        {327, 400},
    };
    play(tracks::anchor_Zombie1, timeline_Zombie1);
    break;
}
case REANIM_CREDITS_MAIN2:
{
    namespace tracks = ReanimTracks::Credits_Main2;
    static constexpr Cue timeline_Stage2[] = {
        {0, 188},
        {188, 249, REANIM_CREDITS_STAGE, {}, 12.25f},
        {249, 384},
    };
    play(tracks::anchor_Stage2, timeline_Stage2);
    static constexpr Cue timeline_Stage[] = {
        {0, 124},
        {124, 189, REANIM_CREDITS_STAGE, {}, 12.25f},
        {189, 384},
    };
    play(tracks::anchor_Stage, timeline_Stage);
    static constexpr Cue timeline_SunFlower[] = {
        {0, 124},
        {124, 189, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {189, 248},
        {248, 270, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {270, 384},
    };
    play(tracks::anchor_SunFlower, timeline_SunFlower);
    static constexpr Cue timeline_SunFlower2[] = {
        {0, 188},
        {188, 249, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {249, 384},
    };
    play(tracks::anchor_SunFlower2, timeline_SunFlower2);
    static constexpr Cue timeline_ZombieArmy[] = {
        {0, 124},
        {124, 189, REANIM_CREDITS_ZOMBIEARMY1, {}, 7.0f},
        {189, 384},
    };
    play(tracks::anchor_ZombieArmy, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy2[] = {
        {0, 188},
        {188, 249, REANIM_CREDITS_ZOMBIEARMY2, {}, 7.0f},
        {249, 384},
    };
    play(tracks::anchor_ZombieArmy2, timeline_ZombieArmy2);
    static constexpr Cue timeline_Zombie3[] = {
        {0, 62},
        {62, 125},
        {125, 126},
        {126, 189, REANIM_CREDITS_DISCOLIGHTS},
        {189, 384},
    };
    play(tracks::anchor_Zombie3, timeline_Zombie3);
    static constexpr Cue timeline_Zombie32[] = {
        {0, 62},
        {62, 125, REANIM_ZOMBIE_CREDITS_SCREEN_DOOR, ReanimActions::Zombie_credits_screendoor::anim_idle},
        {125, 126},
        {126, 189, REANIM_CREDITS_DISCOLIGHTS},
        {189, 384},
    };
    play(tracks::anchor_Zombie32, timeline_Zombie32);
    static constexpr Cue timeline_Zombie2[] = {
        {0, 31},
        {31, 125},
        {125, 188},
        {188, 249, REANIM_CREDITS_DISCOLIGHTS},
        {249, 320},
        {320, 337, REANIM_CREDITS_TOMBSTONES, {}, 7.0f, REANIM_PLAY_ONCE_AND_HOLD},
        {337, 352},
        {352, 384, REANIM_CREDITS_ANYHOUR, {}, 7.0f, REANIM_PLAY_ONCE_AND_HOLD},
    };
    play(tracks::anchor_Zombie2, timeline_Zombie2);
    static constexpr Cue timeline_Zombie22[] = {
        {0, 31},
        {31, 125, REANIM_ZOMBIE_CREDITS_CONEHEAD, ReanimActions::Zombie_credits_conehead::anim_idle},
        {125, 188},
        {188, 249, REANIM_CREDITS_DISCOLIGHTS},
        {249, 320},
        {320, 337, REANIM_CREDITS_TOMBSTONES, {}, 7.0f, REANIM_PLAY_ONCE_AND_HOLD},
        {337, 352},
        {352, 384, REANIM_CREDITS_ANYHOUR, {}, 7.0f, REANIM_PLAY_ONCE_AND_HOLD},
    };
    play(tracks::anchor_Zombie22, timeline_Zombie22);
    static constexpr Cue timeline_Zombie1[] = {
        {0, 125},
        {125, 268},
        {268, 321, REANIM_CREDITS_THROAT, {}, 10.5f, REANIM_PLAY_ONCE_AND_HOLD},
        {321, 384},
    };
    play(tracks::anchor_Zombie1, timeline_Zombie1);
    static constexpr Cue timeline_Zombie12[] = {
        {0, 125, REANIM_ZOMBIE_FOOTBALL, ReanimActions::Zombie_football::anim_idle},
        {125, 268},
        {268, 321, REANIM_CREDITS_THROAT, {}, 10.5f, REANIM_PLAY_ONCE_AND_HOLD},
        {321, 384},
    };
    play(tracks::anchor_Zombie12, timeline_Zombie12);
    static constexpr Cue timeline_undead[] = {
        {0, 92},
        {92, 125, REANIM_CREDITS_WEARETHEUNDEAD, ReanimActions::Credits_WeAreTheUndead::anim_undead, 10.5f, REANIM_PLAY_ONCE_AND_HOLD},
        {125, 336},
        {336, 356, REANIM_CREDITS_SOLARPOWER, {}, 7.0f, REANIM_PLAY_ONCE_AND_HOLD},
        {356, 384},
    };
    play(tracks::anchor_undead, timeline_undead);
    break;
}
case REANIM_CREDITS_MAIN3:
{
    namespace tracks = ReanimTracks::Credits_Main3;
    static constexpr Cue timeline_Stage2[] = {
        {0, 216},
        {216, 300, REANIM_CREDITS_STAGE, {}, 12.25f},
        {300, 330},
    };
    play(tracks::anchor_Stage2, timeline_Stage2);
    static constexpr Cue timeline_Stage[] = {
        {0, 124},
        {124, 217, REANIM_CREDITS_STAGE, {}, 12.25f},
        {217, 330},
    };
    play(tracks::anchor_Stage, timeline_Stage);
    static constexpr Cue timeline_SunFlower[] = {
        {0, 124},
        {124, 217, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {217, 330},
    };
    play(tracks::anchor_SunFlower, timeline_SunFlower);
    static constexpr Cue timeline_SunFlower2[] = {
        {0, 216},
        {216, 300, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {300, 330},
    };
    play(tracks::anchor_SunFlower2, timeline_SunFlower2);
    static constexpr Cue timeline_ZombieArmy[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy2[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance4, 43.75f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy2, timeline_ZombieArmy2);
    static constexpr Cue timeline_ZombieArmy3[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance5, 22.75f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy3, timeline_ZombieArmy3);
    static constexpr Cue timeline_ZombieArmy4[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance6, 21.875f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy4, timeline_ZombieArmy4);
    static constexpr Cue timeline_ZombieArmy5[] = {
        {0, 124},
        {124, 217, REANIM_CREDITS_CRAZYDAVE, {}, 15.75f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy5, timeline_ZombieArmy5);
    static constexpr Cue timeline_ZombieArmy6[] = {
        {0, 124},
        {124, 217, REANIM_CREDITS_BOSSDANCE, {}, 31.5f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy6, timeline_ZombieArmy6);
    static constexpr Cue timeline_ZombieArmy7[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy7, timeline_ZombieArmy7);
    static constexpr Cue timeline_ZombieArmy8[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance10, 29.3125f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy8, timeline_ZombieArmy8);
    play(tracks::anchor_ZombieArmy9, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy10, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy11, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy12, timeline_ZombieArmy3);
    play(tracks::anchor_ZombieArmy13, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy14, timeline_ZombieArmy3);
    play(tracks::anchor_ZombieArmy15, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy16, timeline_ZombieArmy7);
    for (int track = tracks::anchor_ZombieArmy17; track <= tracks::anchor_ZombieArmy18; ++track)
        play(track, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy19, timeline_ZombieArmy7);
    play(tracks::anchor_ZombieArmy20, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy21, timeline_ZombieArmy7);
    static constexpr Cue timeline_ZombieArmy22[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance9, 50.75f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy22, timeline_ZombieArmy22);
    play(tracks::anchor_ZombieArmy23, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy24, timeline_ZombieArmy7);
    play(tracks::anchor_ZombieArmy25, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy26, timeline_ZombieArmy3);
    play(tracks::anchor_ZombieArmy27, timeline_ZombieArmy2);
    static constexpr Cue timeline_ZombieArmy28[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance8, 44.1899986f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy28, timeline_ZombieArmy28);
    play(tracks::anchor_ZombieArmy29, timeline_ZombieArmy3);
    play(tracks::anchor_ZombieArmy30, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy31, timeline_ZombieArmy3);
    static constexpr Cue timeline_ZombieArmy32[] = {
        {0, 124},
        {124, 217, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance3, 25.59375f},
        {217, 330},
    };
    play(tracks::anchor_ZombieArmy32, timeline_ZombieArmy32);
    play(tracks::anchor_ZombieArmy33, timeline_ZombieArmy22);
    play(tracks::anchor_ZombieArmy34, timeline_ZombieArmy28);
    play(tracks::anchor_ZombieArmy35, timeline_ZombieArmy7);
    play(tracks::anchor_ZombieArmy36, timeline_ZombieArmy3);
    play(tracks::anchor_ZombieArmy37, timeline_ZombieArmy4);
    static constexpr Cue timeline_ZombieArmyFinale[] = {
        {0, 124},
        {124, 173, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
        {173, 216},
        {216, 300, REANIM_CREDITS_ZOMBIEARMY1, {}, 7.0f},
        {300, 330},
    };
    play(tracks::anchor_ZombieArmyFinale, timeline_ZombieArmyFinale);
    static constexpr Cue timeline_DiscoLights[] = {
        {0, 216},
        {216, 257, REANIM_CREDITS_DISCOLIGHTS},
        {257, 330},
    };
    play(tracks::anchor_DiscoLights, timeline_DiscoLights);
    static constexpr Cue timeline_Zombie22[] = {
        {0, 31},
        {31, 125, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 0.0f},
        {125, 252},
        {252, 300},
        {300, 330},
    };
    play(tracks::anchor_Zombie22, timeline_Zombie22);
    static constexpr Cue timeline_Zombie12[] = {
        {0, 125, REANIM_DIGGER, ReanimActions::Zombie_digger::anim_idle},
        {125, 240},
        {240, 300},
        {300, 330},
    };
    play(tracks::anchor_Zombie12, timeline_Zombie12);
    static constexpr Cue timeline_undead[] = {
        {0, 92},
        {92, 125, REANIM_CREDITS_WEARETHEUNDEAD, ReanimActions::Credits_WeAreTheUndead::anim_so_undead, 10.5f, REANIM_PLAY_ONCE_AND_HOLD},
        {125, 330},
    };
    play(tracks::anchor_undead, timeline_undead);
    break;
}
case REANIM_CREDITS_INFANTRY:
{
    namespace tracks = ReanimTracks::Credits_Infantry;
    static constexpr Cue timeline_anim_sunflower[] = {
        {0, 31, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
    };
    play(tracks::anchor_anim_sunflower, timeline_anim_sunflower);
    static constexpr Cue timeline_anim_sun1[] = {
        {0, 12},
        {12, 20, REANIM_SUN},
        {20, 31},
    };
    play(tracks::anchor_anim_sun1, timeline_anim_sun1);
    static constexpr Cue timeline_anim_sun2[] = {
        {0, 14},
        {14, 22, REANIM_SUN},
        {22, 31},
    };
    play(tracks::anchor_anim_sun2, timeline_anim_sun2);
    static constexpr Cue timeline_anim_peashooter1[] = {
        {0, 18},
        {18, 31, REANIM_PEASHOOTER, ReanimActions::PeaShooterSingle::anim_full_idle},
    };
    play(tracks::anchor_anim_peashooter1, timeline_anim_peashooter1);
    static constexpr Cue timeline_anim_peashooter2[] = {
        {0, 20},
        {20, 31, REANIM_PEASHOOTER, ReanimActions::PeaShooterSingle::anim_full_idle},
    };
    play(tracks::anchor_anim_peashooter2, timeline_anim_peashooter2);
    static constexpr Cue timeline_anim_peashooter3[] = {
        {0, 24},
        {24, 31, REANIM_PEASHOOTER, ReanimActions::PeaShooterSingle::anim_full_idle},
    };
    play(tracks::anchor_anim_peashooter3, timeline_anim_peashooter3);
    static constexpr Cue timeline_anim_peashooter4[] = {
        {0, 26},
        {26, 31, REANIM_PEASHOOTER, ReanimActions::PeaShooterSingle::anim_full_idle},
    };
    play(tracks::anchor_anim_peashooter4, timeline_anim_peashooter4);
    break;
}
case REANIM_CREDITS_ZOMBIEARMY1:
{
    namespace tracks = ReanimTracks::Credits_ZombieArmy1;
    static constexpr Cue timeline_ZombieArmy[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
    };
    play(tracks::anchor_ZombieArmy, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy2[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance5, 22.75f},
    };
    play(tracks::anchor_ZombieArmy2, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy3, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy4[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance6, 21.875f},
    };
    play(tracks::anchor_ZombieArmy4, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy5, timeline_ZombieArmy);
    for (int track = tracks::anchor_ZombieArmy6; track <= tracks::anchor_ZombieArmy7; ++track)
        play(track, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy8, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy9, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy10, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy11[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
    };
    for (int track = tracks::anchor_ZombieArmy11; track <= tracks::anchor_ZombieArmy13; ++track)
        play(track, timeline_ZombieArmy11);
    play(tracks::anchor_ZombieArmy14, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy15[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance4, 43.75f},
    };
    play(tracks::anchor_ZombieArmy15, timeline_ZombieArmy15);
    play(tracks::anchor_ZombieArmy16, timeline_ZombieArmy11);
    static constexpr Cue timeline_ZombieArmy17[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance3, 25.59375f},
    };
    play(tracks::anchor_ZombieArmy17, timeline_ZombieArmy17);
    play(tracks::anchor_ZombieArmy18, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy19, timeline_ZombieArmy15);
    play(tracks::anchor_ZombieArmy20, timeline_ZombieArmy11);
    play(tracks::anchor_ZombieArmy21, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy22, timeline_ZombieArmy11);
    play(tracks::anchor_ZombieArmy23, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy24, timeline_ZombieArmy2);
    static constexpr Cue timeline_ZombieArmy25[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance9, 50.75f},
    };
    play(tracks::anchor_ZombieArmy25, timeline_ZombieArmy25);
    play(tracks::anchor_ZombieArmy26, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy27, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy28, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy29, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy30, timeline_ZombieArmy11);
    play(tracks::anchor_ZombieArmy31, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy32, timeline_ZombieArmy11);
    play(tracks::anchor_ZombieArmy33, timeline_ZombieArmy4);
    for (int track = tracks::anchor_ZombieArmy34; track <= tracks::anchor_ZombieArmy35; ++track)
        play(track, timeline_ZombieArmy);
    static constexpr Cue timeline_ZombieArmy36[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance10, 29.3125f},
    };
    play(tracks::anchor_ZombieArmy36, timeline_ZombieArmy36);
    play(tracks::anchor_ZombieArmy37, timeline_ZombieArmy);
    play(tracks::anchor_ZombieArmy38, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy39, timeline_ZombieArmy4);
    play(tracks::anchor_ZombieArmy40, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy41, timeline_ZombieArmy15);
    play(tracks::anchor_ZombieArmy42, timeline_ZombieArmy2);
    play(tracks::anchor_ZombieArmy43, timeline_ZombieArmy11);
    play(tracks::anchor_ZombieArmy44, timeline_ZombieArmy4);
    static constexpr Cue timeline_ZombieArmy45[] = {
        {0, 2, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance8, 44.1899986f},
    };
    play(tracks::anchor_ZombieArmy45, timeline_ZombieArmy45);
    break;
}
case REANIM_CREDITS_ZOMBIEARMY2:
{
    namespace tracks = ReanimTracks::Credits_ZombieArmy2;
    static constexpr Cue timeline_ZombieArmy2[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance7, 21.0f},
    };
    for (int track = tracks::anchor_ZombieArmy2; track <= tracks::anchor_ZombieArmy22; ++track)
        play(track, timeline_ZombieArmy2);
    static constexpr Cue timeline_ZombieArmy23[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance11, 21.875f},
    };
    play(tracks::anchor_ZombieArmy23, timeline_ZombieArmy23);
    for (int track = tracks::anchor_ZombieArmy24; track <= tracks::anchor_ZombieArmy25; ++track)
        play(track, timeline_ZombieArmy2);
    static constexpr Cue timeline_ZombieArmy26[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance10, 29.3125f},
    };
    play(tracks::anchor_ZombieArmy26, timeline_ZombieArmy26);
    static constexpr Cue timeline_ZombieArmy27[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
    };
    play(tracks::anchor_ZombieArmy27, timeline_ZombieArmy27);
    static constexpr Cue timeline_ZombieArmy28[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance6, 21.875f},
    };
    play(tracks::anchor_ZombieArmy28, timeline_ZombieArmy28);
    static constexpr Cue timeline_ZombieArmy29[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance5, 22.75f},
    };
    play(tracks::anchor_ZombieArmy29, timeline_ZombieArmy29);
    static constexpr Cue timeline_ZombieArmy210[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
    };
    play(tracks::anchor_ZombieArmy210, timeline_ZombieArmy210);
    static constexpr Cue timeline_ZombieArmy211[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance8, 44.1899986f},
    };
    play(tracks::anchor_ZombieArmy211, timeline_ZombieArmy211);
    play(tracks::anchor_ZombieArmy212, timeline_ZombieArmy210);
    play(tracks::anchor_ZombieArmy213, timeline_ZombieArmy28);
    play(tracks::anchor_ZombieArmy214, timeline_ZombieArmy211);
    play(tracks::anchor_ZombieArmy215, timeline_ZombieArmy210);
    play(tracks::anchor_ZombieArmy216, timeline_ZombieArmy211);
    static constexpr Cue timeline_ZombieArmy217[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance9, 50.75f},
    };
    play(tracks::anchor_ZombieArmy217, timeline_ZombieArmy217);
    play(tracks::anchor_ZombieArmy218, timeline_ZombieArmy27);
    play(tracks::anchor_ZombieArmy219, timeline_ZombieArmy210);
    play(tracks::anchor_ZombieArmy220, timeline_ZombieArmy27);
    static constexpr Cue timeline_ZombieArmy221[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance4, 43.75f},
    };
    play(tracks::anchor_ZombieArmy221, timeline_ZombieArmy221);
    play(tracks::anchor_ZombieArmy222, timeline_ZombieArmy29);
    play(tracks::anchor_ZombieArmy223, timeline_ZombieArmy221);
    for (int track = tracks::anchor_ZombieArmy224; track <= tracks::anchor_ZombieArmy225; ++track)
        play(track, timeline_ZombieArmy29);
    play(tracks::anchor_ZombieArmy226, timeline_ZombieArmy27);
    play(tracks::anchor_ZombieArmy227, timeline_ZombieArmy28);
    static constexpr Cue timeline_ZombieArmy228[] = {
        {0, 1, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance3, 25.59375f},
    };
    play(tracks::anchor_ZombieArmy228, timeline_ZombieArmy228);
    play(tracks::anchor_ZombieArmy229, timeline_ZombieArmy27);
    play(tracks::anchor_ZombieArmy230, timeline_ZombieArmy29);
    play(tracks::anchor_ZombieArmy231, timeline_ZombieArmy28);
    play(tracks::anchor_ZombieArmy232, timeline_ZombieArmy210);
    play(tracks::anchor_ZombieArmy233, timeline_ZombieArmy221);
    break;
}
case REANIM_CREDITS_TOMBSTONES:
{
    namespace tracks = ReanimTracks::Credits_Tombstones;
    static constexpr Cue timeline_Zombie1[] = {
        {0, 3},
        {3, 16, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
    };
    for (int track = tracks::anchor_Zombie1; track <= tracks::anchor_Zombie2; ++track)
        play(track, timeline_Zombie1);
    static constexpr Cue timeline_Zombie3[] = {
        {0, 3},
        {3, 14, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {14, 16},
    };
    play(tracks::anchor_Zombie3, timeline_Zombie3);
    break;
}
case REANIM_CREDITS_SOLARPOWER:
{
    namespace tracks = ReanimTracks::Credits_SolarPower;
    static constexpr Cue timeline_anim_sunflower[] = {
        {0, 17, REANIM_SUNFLOWER, ReanimActions::SunFlower::anim_idle, 21.875f},
        {17, 21},
    };
    play(tracks::anchor_anim_sunflower, timeline_anim_sunflower);
    static constexpr Cue timeline_anim_sun1[] = {
        {0, 13},
        {13, 19, REANIM_SUN, ReanimActions::Sun::Sun1},
        {19, 21},
    };
    play(tracks::anchor_anim_sun1, timeline_anim_sun1);
    static constexpr Cue timeline_anim_sun2[] = {
        {0, 5},
        {5, 14, REANIM_SUN},
        {14, 21},
    };
    for (int track = tracks::anchor_anim_sun2; track <= tracks::anchor_anim_sun210; ++track)
        play(track, timeline_anim_sun2);
    static constexpr Cue timeline_anim_sun3[] = {
        {0, 8},
        {8, 16, REANIM_SUN},
        {16, 21},
    };
    for (int track = tracks::anchor_anim_sun3; track <= tracks::anchor_anim_sun310; ++track)
        play(track, timeline_anim_sun3);
    break;
}
case REANIM_CREDITS_ANYHOUR:
{
    namespace tracks = ReanimTracks::Credits_AnyHour;
    static constexpr Cue timeline_Plants22[] = {
        {0, 15},
        {15, 30, REANIM_WALLNUT, ReanimActions::Wallnut::anim_idle},
    };
    play(tracks::anchor_Plants22, timeline_Plants22);
    play(tracks::anchor_Plants24, timeline_Plants22);
    play(tracks::anchor_Plants26, timeline_Plants22);
    play(tracks::anchor_Plants28, timeline_Plants22);
    play(tracks::anchor_Plants210, timeline_Plants22);
    static constexpr Cue timeline_Plants228[] = {
        {0, 15},
        {15, 30, REANIM_FUMESHROOM, ReanimActions::FumeShroom::anim_idle},
    };
    for (int track = tracks::anchor_Plants228; track <= tracks::anchor_Plants231; ++track)
        play(track, timeline_Plants228);
    static constexpr Cue timeline_Plants232[] = {
        {0, 15},
        {15, 30, REANIM_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle},
    };
    for (int track = tracks::anchor_Plants232; track <= tracks::anchor_Plants239; ++track)
        play(track, timeline_Plants232);
    static constexpr Cue timeline_Plants240[] = {
        {0, 15},
        {15, 30, REANIM_SUNSHROOM, ReanimActions::SunShroom::anim_idle},
    };
    for (int track = tracks::anchor_Plants240; track <= tracks::anchor_Plants244; ++track)
        play(track, timeline_Plants240);
    static constexpr Cue timeline_Plants12[] = {
        {0, 20, REANIM_TALLNUT, ReanimActions::Tallnut::anim_idle},
        {20, 30},
    };
    play(tracks::anchor_Plants12, timeline_Plants12);
    play(tracks::anchor_Plants14, timeline_Plants12);
    play(tracks::anchor_Plants16, timeline_Plants12);
    play(tracks::anchor_Plants18, timeline_Plants12);
    play(tracks::anchor_Plants110, timeline_Plants12);
    static constexpr Cue timeline_Plants128[] = {
        {0, 20, REANIM_SNOWPEA, ReanimActions::SnowPea::anim_full_idle},
        {20, 30},
    };
    for (int track = tracks::anchor_Plants128; track <= tracks::anchor_Plants131; ++track)
        play(track, timeline_Plants128);
    static constexpr Cue timeline_Plants132[] = {
        {0, 20, REANIM_REPEATER, ReanimActions::PeaShooter::anim_full_idle},
        {20, 30},
    };
    for (int track = tracks::anchor_Plants132; track <= tracks::anchor_Plants139; ++track)
        play(track, timeline_Plants132);
    static constexpr Cue timeline_Plants140[] = {
        {0, 20, REANIM_KERNELPULT, ReanimActions::Cornpult::anim_full_idle},
        {20, 30},
    };
    for (int track = tracks::anchor_Plants140; track <= tracks::anchor_Plants144; ++track)
        play(track, timeline_Plants140);
    break;
}
case REANIM_CREDITS_WEARETHEUNDEAD:
{
    namespace tracks = ReanimTracks::Credits_WeAreTheUndead;
    static constexpr Cue timeline_Zombie1[] = {
        {0, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
    };
    play(tracks::anchor_Zombie1, timeline_Zombie1);
    static constexpr Cue timeline_Zombie2[] = {
        {0, 2},
        {2, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {44, 46},
        {46, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
    };
    play(tracks::anchor_Zombie2, timeline_Zombie2);
    static constexpr Cue timeline_Zombie3[] = {
        {0, 4},
        {4, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {44, 48},
        {48, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
    };
    play(tracks::anchor_Zombie3, timeline_Zombie3);
    static constexpr Cue timeline_Zombie4[] = {
        {0, 6},
        {6, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance5, 22.75f},
        {44, 50},
        {50, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance5, 22.75f},
    };
    play(tracks::anchor_Zombie4, timeline_Zombie4);
    static constexpr Cue timeline_Zombie5[] = {
        {0, 9},
        {9, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance5, 22.75f},
        {44, 53},
        {53, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance5, 22.75f},
    };
    play(tracks::anchor_Zombie5, timeline_Zombie5);
    static constexpr Cue timeline_Zombie6[] = {
        {0, 11},
        {11, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance6, 21.875f},
        {44, 55},
        {55, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance6, 21.875f},
    };
    play(tracks::anchor_Zombie6, timeline_Zombie6);
    static constexpr Cue timeline_Zombie62[] = {
        {0, 11},
        {11, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance8, 44.1899986f},
        {44, 55},
        {55, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance8, 44.1899986f},
    };
    play(tracks::anchor_Zombie62, timeline_Zombie62);
    static constexpr Cue timeline_Zombie7[] = {
        {0, 13},
        {13, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
        {44, 57},
        {57, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance2, 21.0f},
    };
    play(tracks::anchor_Zombie7, timeline_Zombie7);
    static constexpr Cue timeline_Zombie72[] = {
        {0, 13},
        {13, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
        {44, 57},
        {57, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
    };
    play(tracks::anchor_Zombie72, timeline_Zombie72);
    static constexpr Cue timeline_Zombie8[] = {
        {0, 17},
        {17, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
        {44, 61},
        {61, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance1, 21.0f},
    };
    play(tracks::anchor_Zombie8, timeline_Zombie8);
    static constexpr Cue timeline_Zombie92[] = {
        {0, 20},
        {20, 44, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance6, 21.875f},
        {44, 64},
        {64, 88, REANIM_ZOMBIE_CREDITS_DANCE, ReanimActions::Zombie_credits_dance::anim_dance6, 21.875f},
    };
    play(tracks::anchor_Zombie92, timeline_Zombie92);
    break;
}
default: break;
}

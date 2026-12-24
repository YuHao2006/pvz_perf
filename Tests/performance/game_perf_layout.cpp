#include "LawnApp.h"
#include "Lawn/Board.h"
#include "Lawn/Plant.h"
#include "Lawn/Zombie.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Lawn/Widget/GameSelector.h"
#include "Lawn/Widget/CreditScreen.h"
#include "Lawn/Widget/ContinueDialog.h"
#include "Lawn/Widget/NewOptionsDialog.h"
#include "Lawn/Widget/AwardScreen.h"
#include "Lawn/System/PlayerInfo.h"
#include <cstddef>
#include <cstdio>

int main()
{
    std::printf("{\"pointerBytes\":%zu,\"boardCounterBytes\":%zu", sizeof(void*),
        sizeof(Board::mLevelTimeNs));
    std::printf(",\"plantBytes\":%zu,\"zombieBytes\":%zu,\"reanimTrackBytes\":%zu",
        sizeof(Plant), sizeof(Zombie), sizeof(ReanimatorTrackInstance));
    // These symbols belong to the running executable. The layout tool has its
    // own image base, so it only publishes names for the platform readers.
    std::printf(R"(,"globals":{"sessionOpen":"Sexy::App::sessionOpen")"
                R"(,"mDrawCount":"Sexy::App::drawCount","mUpdateCount":"Sexy::App::updateCount")"
                R"(,"mHWnd":"Sexy::App::window")"
                R"(,"mHasFocus":"Sexy::App::hasFocus","mScreenBounds":"Sexy::App::screenBounds")"
                R"(,"mBoard":"UI::board","mCreditScreen":"UI::creditScreen")"
                R"(,"mGameSelector":"UI::gameSelector","mTitleScreen":"UI::titleScreen")"
                R"(,"mAwardScreen":"UI::awardScreen")"
                R"(,"mGameMode":"Lawn::gameMode","mGameScene":"Lawn::gameScene","mPlayerInfo":"Lawn::playerInfo"})");
    std::printf(",\"board\":{\"paused\":%zu,\"counter\":%zu,\"wave\":%zu,"
                "\"waves\":%zu,\"sun\":%zu},\"selector\":{\"options\":%zu,"
                "\"survival\":%zu},\"widget\":{\"x\":%zu,\"y\":%zu,"
                "\"width\":%zu,\"height\":%zu,\"parent\":%zu},"
                "\"continueButton\":%zu,\"creditsButton\":%zu,\"awardStart\":%zu}\n",
        offsetof(Board, mPaused), offsetof(Board, mLevelTimeNs),
        offsetof(Board, mCurrentWave), offsetof(Board, mNumWaves),
        offsetof(Board, mSunMoney), offsetof(GameSelector, mOptionsButton),
        offsetof(GameSelector, mSurvivalButton), offsetof(Sexy::Widget, mX),
        offsetof(Sexy::Widget, mY), offsetof(Sexy::Widget, mWidth),
        offsetof(Sexy::Widget, mHeight), offsetof(Sexy::Widget, mParent),
        offsetof(ContinueDialog, mContinueButton),
        offsetof(NewOptionsDialog, mBackToMainButton), offsetof(AwardScreen, mStartButton));
}

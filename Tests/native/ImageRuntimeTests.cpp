#include "Lawn/Widget/ActorDemo.h"
#include "Lawn/Widget/CreditsPlayback.h"
#include "GameConstants.h"
#include "Lawn/BoardTouch.h"
#include "Lawn/LandscapeHud.h"
#include "SexyAppFramework/graphics/GameViewport.h"
#include "Lawn/System/SaveGame.h"
#include "ReanimClock.h"
#include "SexyAppFramework/SexyAppBase.h"
#include "SexyAppFramework/platform/windows/WindowApi.h"
#include "SexyAppFramework/graphics/DDInterface.h"
#include "SexyAppFramework/graphics/Graphics.h"
#include "SexyAppFramework/graphics/AtlasDraw.h"
#include "SexyAppFramework/graphics/ImageFont.h"
#include "SexyAppFramework/graphics/RenderInterface.h"
#include "SexyAppFramework/paklib/PakInterface.h"
#include "Sexy.TodLib/TodCommon.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "Sexy.TodLib/TodParticle.h"
#include "ParticleDrawReference.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/Definition.h"
#include "Sexy.TodLib/generated/GeneratedDefinitions.h"
#include "Sexy.TodLib/generated/NumericResourceBindings.h"
#include "Sexy.TodLib/generated/SceneAtlasData.h"
#include "Resources.h"
#include "LawnApp.h"
#include "ScopedBoard.h"
#include "Lawn/MessageWidget.h"
#include "Lawn/Challenge.h"
#include "Lawn/CutScene.h"
#include "Lawn/GridItem.h"
#include "Lawn/Pickup.h"
#include "Lawn/ZenGarden.h"
#include "Lawn/Projectile.h"
#include "Lawn/Plant.h"
#include "Lawn/ProjectileResources.h"
#include "Lawn/Zombie.h"
#include "Lawn/SeedPacket.h"
#include "Lawn/CursorObject.h"
#include "Lawn/LawnMower.h"
#include "Lawn/Widget/GameButton.h"
#include "SexyAppFramework/widget/WidgetManager.h"
#include "SexyAppFramework/widget/WidgetLifetimeHold.h"
#include "Lawn/System/PlayerInfo.h"
#include "Lawn/System/ProfileMgr.h"
#include "Lawn/System/Music.h"
#include "Lawn/System/ReanimationLawn.h"
#include "Lawn/Widget/StoreScreen.h"
#include "Lawn/Widget/SeedChooserScreen.h"
#include "Lawn/Widget/ImitaterDialog.h"
#include "Lawn/Widget/NewOptionsDialog.h"
#include "widget/Checkbox.h"
#include "Lawn/Widget/TitleScreen.h"
#include "Lawn/Widget/CreditScreen.h"
#include "Lawn/Widget/ContinueDialog.h"
#include "Lawn/Widget/LawnDialog.h"
#include "Lawn/Widget/AchievementsWidget.h"
#include "Lawn/Widget/Almanac.h"
#include "Lawn/Widget/AwardScreen.h"
#include "Lawn/Widget/ChallengeScreen.h"
#include "Lawn/ToolTipWidget.h"
#include "Lawn/Widget/GameSelector.h"
#include <chrono>
#include "SexyAppFramework/widget/HyperlinkWidget.h"
#include "SexyAppFramework/widget/ListWidget.h"
#include "SexyAppFramework/widget/ListListener.h"
#include "SexyAppFramework/widget/ButtonWidget.h"
#include "SexyAppFramework/widget/ButtonListener.h"
#include "SexyAppFramework/misc/MTRand.h"
#include "Sexy.TodLib/TodFoley.h"
#include "SexyAppFramework/imagelib/ImageLib.h"
#include "SexyAppFramework/sound/SoundManager.h"
#include "SexyAppFramework/sound/SoundDecode.h"
#include "SexyAppFramework/sound/DummyMusicInterface.h"
#include "PoolGpuChecks.h"
#include "ParticleRuntimeDrawChecks.h"
#include "Lawn/System/PoolEffect.h"
#include "Lawn/System/V7SaveSchema.h"
#include "Lawn/System/SaveClockProjection.h"
#include "Lawn/System/TimeFields.h"
#include "Lawn/System/SaveRecordMapping.h"
#include "Lawn/LawnCommon.h"
#include "QuitDialogRuntimeChecks.h"
#include "OpeningFlowRuntimeChecks.h"
#include "BattleCardRuntimeChecks.h"
#include "Sexy.TodLib/generated/ReanimSprites.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <fstream>
#include "Lawn/System/Dat64TimeSchema.h"
#include <iostream>
#include <DbgHelp.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include "StepActorEventRuntimeChecks.h"
#include "StepUiEventRuntimeChecks.h"
#include "StepShooterRuntimeChecks.h"
#include "StepCueRuntimeChecks.h"
#include "StepCollectionRuntimeChecks.h"
#include "StepProductionRuntimeChecks.h"
#include "StepBoardTerminalRuntimeChecks.h"
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "dbghelp.lib")
#include <stdexcept>
#include <string_view>
#include <vector>
#include <utility>
#include <set>

using namespace std::chrono_literals;

// Only nested modal loops are driven by synthetic events in this fixture.
std::function<bool(bool*)> fixtureNestedPump;

static bool gAwardLightOnly=false;
static bool gVramOnly=false,gBattleCardsOnly=false,gStepEventsOnly=false;
namespace
{
using namespace Sexy;
bool gPlantCatalogOnly=false;
bool gZombieCatalogOnly=false;
bool gIce3Only=false;
bool gMinigameRulesOnly=false;
bool gPuzzleRulesOnly=false;
bool gSurvivalRulesOnly=false;
bool gAdventureRulesOnly=false;
bool gHiddenRulesOnly=false;
bool gGardenRulesOnly=false;
bool gIntroRulesOnly=false;
bool gUiRulesOnly=false;
bool gAwardRulesOnly=false;
bool gAlmanacClockOnly=false;
bool gActorBirthOnly=false;
bool gCreditsOnly=false;
bool gLossRulesOnly=false;
bool gOpeningRulesOnly=false;
bool gLifecycleRulesOnly=false;
bool gGraveRulesOnly=false;
bool gHudSeamsOnly=false;
bool gTouchOnly=false;
bool gLandscapeOnly=false;
bool gTouchPerf=false;

LONG CALLBACK SuppressFixtureCrashDialogs(EXCEPTION_POINTERS* exception)
{
    const DWORD code=exception->ExceptionRecord->ExceptionCode;
    if (code==EXCEPTION_ACCESS_VIOLATION || code==EXCEPTION_IN_PAGE_ERROR ||
        code==EXCEPTION_ILLEGAL_INSTRUCTION || code==EXCEPTION_STACK_OVERFLOW ||
        code==EXCEPTION_INT_DIVIDE_BY_ZERO)
    {
        std::fprintf(stderr,"FAIL image runtime fixture: hardware exception %08lX\n",code);
        SymInitialize(GetCurrentProcess(), nullptr, TRUE);
        alignas(SYMBOL_INFO) char storage[sizeof(SYMBOL_INFO)+MAX_SYM_NAME]{};
        auto* symbol=reinterpret_cast<SYMBOL_INFO*>(storage);
        symbol->SizeOfStruct=sizeof(SYMBOL_INFO);
        symbol->MaxNameLen=MAX_SYM_NAME;
        DWORD64 displacement=0;
        if (SymFromAddr(GetCurrentProcess(),
            reinterpret_cast<DWORD64>(exception->ExceptionRecord->ExceptionAddress),&displacement,symbol))
            std::fprintf(stderr,"Fault: %s + %llX\n",symbol->Name,displacement);
        void* frames[24]{};
        const auto count=CaptureStackBackTrace(0,24,frames,nullptr);
        for (USHORT frame=0;frame<count;++frame)
            if (SymFromAddr(GetCurrentProcess(),reinterpret_cast<DWORD64>(frames[frame]),&displacement,symbol))
                std::fprintf(stderr,"Frame: %s + %llX\n",symbol->Name,displacement);
        std::fflush(stderr);
        TerminateProcess(GetCurrentProcess(),code);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}


void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

void RequireExhausted(auto allocate)
{
    try
    {
        allocate();
    }
    catch (const std::bad_alloc&)
    {
        return;
    }
    throw std::runtime_error("Exhausted paged pool did not throw");
}

void CheckSelectorKeyboard()
{
    Require(UI::gameSelector && App::widgetManager->mFocusWidget == UI::gameSelector,
        "Expected keyboard focus on the selector");
    const auto coins = Lawn::playerInfo->mCoins;
    const auto completed = Lawn::playerInfo->mFinishedAdventure;
    const auto locked = UI::gameSelector->mMinigamesLocked;
    const auto key = [](UINT message, WPARAM value) {
        App::ProcessMessageNow(message, value, 0, App::window);
    };
    const auto toggleDiagnostics = [&] {
        key(WM_KEYDOWN, VK_CONTROL);
        key(WM_SYSKEYDOWN, VK_MENU);
        key(WM_SYSKEYDOWN, 'D');
        key(WM_SYSKEYUP, 'D');
        key(WM_SYSKEYUP, VK_MENU);
        key(WM_KEYUP, VK_CONTROL);
    };
    const auto pressF3 = [&] {
        key(WM_KEYDOWN, VK_F3);
        key(WM_KEYUP, VK_F3);
    };
    pressF3();
    Require(!App::showFPS, "F3 was active before Ctrl+Alt+D");
    key(WM_KEYDOWN, VK_CONTROL);
    key(WM_KEYDOWN, VK_SHIFT);
    key(WM_KEYDOWN, 'D');
    key(WM_KEYUP, 'D');
    key(WM_KEYUP, VK_SHIFT);
    key(WM_KEYUP, VK_CONTROL);
    pressF3();
    Require(!App::showFPS, "Ctrl+Shift+D enabled a non-retail shortcut");
    toggleDiagnostics();
    pressF3();
    Require(App::showFPS, "Ctrl+Alt+D did not enable the FPS overlay");
    App::DrawDirtyStuff();
    pressF3();
    Require(!App::showFPS, "F3 did not hide the overlay");
    key(WM_KEYDOWN, VK_SHIFT);
    pressF3();
    Require(App::showFPS, "Shift+F3 did not enable the coordinate overlay");
    App::DrawDirtyStuff();
    pressF3();
    key(WM_KEYUP, VK_SHIFT);
    pressF3();
    toggleDiagnostics();
    pressF3();
    Require(!App::showFPS, "Ctrl+Alt+D did not disable diagnostics");
    toggleDiagnostics();
    key(WM_CHAR, 'c');
    key(WM_CHAR, 'u');
    Require(Lawn::playerInfo->mCoins == coins && Lawn::playerInfo->mFinishedAdventure == completed &&
        UI::gameSelector->mMinigamesLocked == locked && !Lawn::playerInfo->mHasUsedCheatKeys,
        "Keyboard input changed unlocks or player progress");

    const bool future = Cheats::futureMode;
    for (bool expected : {!future, future})
    {
        for (char letter : std::string_view("FUTURE"))
        {
            key(WM_KEYDOWN, letter);
            key(WM_KEYUP, letter);
        }
        Require(Cheats::futureMode == expected, "Retail typing sequence stopped working");
    }
}

void SurvivalCheckpointRestart()
{
    const auto interval = Sexy::gUpdateIntervalNs;
    Lawn::PreNewGame(GAMEMODE_SURVIVAL_ENDLESS_STAGE_3, false);
    auto& board = *UI::board;
    for (int i = 0; i < board.mSeedBank->mNumPackets; ++i)
        board.mSeedBank->mSeedPackets[i].SetPacketType(static_cast<SeedType>(i), SEED_NONE);
    Lawn::StartPlaying();
    const int sun = board.mSunMoney;
    board.KeyChar('9');
    Require(board.mSunMoney == sun, "Typing a number changed the sun balance");
    board.mLevelTimeNs = 2'291'960'000'000ULL;
    Effects::animations->mBattleTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs);
    const auto checkpointTime = board.mLevelTimeNs;
    const int stage = board.mChallenge->mSurvivalStage;

    // A normal interruption during the banner must resume the remaining wait.
    board.mNextSurvivalStageCounter.Arm(board.mEndSequenceTimeNs, 250);
    board.TryToSaveGame();
    Lawn::KillBoard();
    App::ProcessSafeDeleteList();
    const auto resume = [] {
        Require(Lawn::TryLoadGame(), "Survival checkpoint missing or invalid");
        auto* dialog = static_cast<ContinueDialog*>(App::GetDialog(DIALOG_CONTINUE));
        Require(dialog, "Survival checkpoint skipped the continue dialog");
        dialog->ButtonDepress(ContinueDialog::ContinueDialog_Continue);
    };
    resume();
    Require(Lawn::gameScene == SCENE_PLAYING && !UI::seedChooserScreen &&
        UI::board->mNextSurvivalStageCounter.Remaining(UI::board->mEndSequenceTimeNs) == Sexy::TicksToNs(250),
        "Continue skipped the active survival banner");

    // A delayed native frame can cross more than the whole browser step limit.
    Sexy::gUpdateIntervalNs = 250'000'000;
    UI::board->mNextSurvivalStageCounter.Arm(UI::board->mEndSequenceTimeNs, 20);
    UI::board->UpdateLevelEndSequence();
    Lawn::CheckForGameEnd();
    for (auto step : {4'166'667ULL, 10'000'000ULL, 33'333'333ULL})
    {
        Lawn::KillBoard();
        App::ProcessSafeDeleteList();
        Sexy::gUpdateIntervalNs = step;
        resume();
        Require(UI::seedChooserScreen && Lawn::gameScene == SCENE_LEVEL_INTRO &&
            UI::board->mChallenge->mSurvivalStage == stage + 1, "Continue did not enter the next chooser");
        UI::board->Update();
        Require(UI::board->mLevelTimeNs == checkpointTime &&
            Effects::animations->mBattleTimeNs == static_cast<std::int64_t>(checkpointTime),
            "Continuing the same checkpoint advanced the battle clock");
        UI::board->TryToSaveGame();
    }
    Lawn::KillBoard();
    App::ProcessSafeDeleteList();
    Sexy::gUpdateIntervalNs = interval;
    std::cout << "PASS repeated survival Continue preserves the checkpoint clock across frame rates\n";
}

// Run the production loader with the fixture's own command line. In particular,
// the archive path and case name must never be parsed as game options.
void SessionRestart(const char* archive, const std::filesystem::path& userData)
{
    Require(NativeWindowsWindowApi::EnableSystemDpiAwareness(), "Cannot initialize test DPI");
    Require(_putenv_s("PVZ_APPDATA_DIR", userData.string().c_str()) == 0 &&
        _putenv_s("PVZ_SETTINGS_FILE", (userData / "settings.json").string().c_str()) == 0 &&
        _putenv_s("PVZ_RESOURCE_ARCHIVE", std::filesystem::absolute(archive).string().c_str()) == 0,
        "Cannot isolate the test session");
    gTodStringFormats = gLawnStringFormats;
    gTodStringFormatCount = gLawnStringFormatCount;

    auto run = [](bool cancel)
    {
        Lawn::Initialize();
        struct ReleaseSession
        {
            ~ReleaseSession() { Lawn::Release(); Pak::Reset(); }
        } release;
        Require(!App::loadingThreadStarted && !App::loadingFailed && !App::closeRequested &&
            !App::loaded && !UI::titleScreen && !Effects::animations, "Stale session on restart");
        App::onlyAllowOneCopyToRun = false;
        App::noSoundNeeded = true;
        Lawn::Load();
        App::StartLoadingThread();
        if (!cancel)
        {
            const auto deadline = std::chrono::steady_clock::now() + 90s;
            while (!App::loaded && !App::loadingFailed)
            {
                Lawn::UpdateApp();
                Require(std::chrono::steady_clock::now() < deadline, "Resource loader timed out");
            }
            App::WaitForLoadingThread();
            App::RethrowLoadingThreadError();
            Require(!App::loadingFailed, "Loading failed after cancellation");
            Require(Lawn::cacheFramesPrebuilt, "Resource warmup did not finish");
            if (!Lawn::playerInfo)
                Lawn::playerInfo = Profiles::manager->AddProfile("SessionTest");
            Lawn::LoadingCompleted();
            CheckSelectorKeyboard();
            UI::KillGameSelector();
            App::ProcessSafeDeleteList();
            SurvivalCheckpointRestart();
            UI::ShowCreditScreen();
            auto& credits = *UI::creditScreen;
            auto* movie = credits.PlayReanim(1);
            movie->Seek(230, movie->Definition()->mTracks.frameCount - 1);
            credits.UpdateMovie(100'000'000);
            Require(Effects::ParticleTryToGet(credits.mPoolSparklyParticleID),
                "No live particle at credits shutdown");
        }
        Lawn::CloseRequestAsync();
        Lawn::Shutdown();
    };
    for (bool cancel : {true, false})
    {
        run(cancel);
        Require(!App::sessionOpen && !App::loadingThread.joinable() && !App::window &&
            !UI::titleScreen && !UI::creditScreen && !Effects::particles && !Effects::animations,
            "Session teardown retained a screen, worker or effect pool");
    }
    std::cout << "PASS restart after loader cancellation and exit during credits pool sparkles\n";
}

class HiddenWindow
{
public:
    HWND handle = nullptr;
    HiddenWindow()
    {
        WNDCLASSW type{};
        type.style=CS_OWNDC;
        type.lpfnWndProc=DefWindowProcW;
        type.hInstance=GetModuleHandleW(nullptr);
        type.lpszClassName=L"PvzImageRuntimeTests";
        Require(RegisterClassW(&type)!=0,"Cannot register hidden test window");
        handle=CreateWindowExW(0,type.lpszClassName,L"Image runtime tests",
            WS_POPUP,0,0,64,64,nullptr,nullptr,type.hInstance,nullptr);
        Require(handle!=nullptr,"Cannot create hidden test window");
    }
    ~HiddenWindow()
    {
        if (handle) DestroyWindow(handle);
        UnregisterClassW(L"PvzImageRuntimeTests",GetModuleHandleW(nullptr));
    }
};

void Pixel(const ImagePixels& image,int x,unsigned expected,int tolerance=1)
{
    const auto actual=image.pixels.at(x);
    for (int shift:{0,8,16,24})
        Require(std::abs(int((actual>>shift)&255)-int((expected>>shift)&255))<=tolerance,
            "Public image draw lost alpha or produced incorrect colors");
}

void SourceRectangleDraws()
{
    auto& render=*App::ddInterface->mRenderInterface;
    Image source;
    // A nonzero origin on both axes, four distinguishable pixels, and a
    // conspicuous surrounding border catch source-offset and UV mistakes.
    std::array<unsigned,30> pixels;
    pixels.fill(0xffff00ffu);
    constexpr std::array<unsigned,4> colors{
        0xffff0000u,0xff00ff00u,0xff0000ffu,0xffffffffu};
    pixels[8]=colors[0];pixels[9]=colors[1];
    pixels[14]=colors[2];pixels[15]=colors[3];
    source.SetBits(pixels.data(),6,5);
    const Rect region(2,1,2,2);
    constexpr int targetWidth=18,targetHeight=16;
    std::unique_ptr<Image> target(render.CreateRenderImage(targetWidth,targetHeight));

    enum Method { Direct, Float, Scaled, ScaledFloat, CenterScaledFloat,
        Mirror, ScaledMirror, ScaledFloatUnit, CenterScaledFloatUnit };
    for (const auto method:{Direct,Float,Scaled,ScaledFloat,CenterScaledFloat,
        Mirror,ScaledMirror,ScaledFloatUnit,CenterScaledFloatUnit})
    {
        const bool scaled=method==Scaled || method==ScaledFloat ||
            method==CenterScaledFloat || method==ScaledMirror;
        const bool mirrored=method==Mirror || method==ScaledMirror;
        const int scaleX=scaled ? 2 : 1,scaleY=scaled ? 3 : 1;
        // Scaling around the original 2x2 center moves the upper-left corner
        // left by one and up by two. Other helpers keep the requested origin.
        const int left=method==CenterScaledFloat ? 6 : 7;
        const int top=method==CenterScaledFloat ? 5 : 7;
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics graphics(target.get());
            graphics.mColor=Color::Black;
            graphics.FillRect(Rect(0,0,targetWidth,targetHeight));
            graphics.Translate(1,2);
            switch (method)
            {
            case Direct: graphics.DrawImage(&source,6,5,region); break;
            case Float: TodDrawImageRectF(&graphics,&source,6.f,5.f,region); break;
            case Scaled: TodDrawImageRectScaled(&graphics,&source,6,5,region,2,3); break;
            case ScaledFloat: TodDrawImageRectScaledF(&graphics,&source,6.f,5.f,region,2,3); break;
            case CenterScaledFloat: TodDrawImageRectCenterScaledF(&graphics,&source,6.f,5.f,region,2,3); break;
            case Mirror: graphics.DrawImageMirror(&source,6,5,region); break;
            case ScaledMirror: graphics.DrawImageMirror(&source,Rect(6,5,4,6),region); break;
            case ScaledFloatUnit: TodDrawImageRectScaledF(&graphics,&source,6.f,5.f,region,1,1); break;
            case CenterScaledFloatUnit: TodDrawImageRectCenterScaledF(&graphics,&source,6.f,5.f,region,1,1); break;
            }
        }
        render.Flush();
        const auto actual=render.ReadImagePixels(*target);
        // Check the full target, including untouched pixels around every edge.
        // Sample the entire source sheet at destination pixel centers. The
        // surrounding magenta texels contribute at the edges of scaled crops.
        for (int y=0;y<targetHeight;++y)
            for (int x=0;x<targetWidth;++x)
            {
                unsigned expected=0xff000000u;
                if (x>=left && x<left+2*scaleX && y>=top && y<top+2*scaleY)
                {
                    const float u = (x - left + 0.5f) / scaleX;
                    const float sx = region.mX + (mirrored ? 2.0f - u : u) - 0.5f;
                    const float sy = region.mY + (y - top + 0.5f) / scaleY - 0.5f;
                    const int col = static_cast<int>(sx), row = static_cast<int>(sy);
                    for (int shift : {0, 8, 16}) {
                        const auto sample = [&](int dx, int dy) {
                            return float((pixels[(row + dy) * 6 + col + dx] >> shift) & 255);
                        };
                        const float upper = std::lerp(sample(0,0), sample(1,0), sx - col);
                        const float lower = std::lerp(sample(0,1), sample(1,1), sx - col);
                        expected |= unsigned(std::lround(std::lerp(upper, lower, sy - row))) << shift;
                    }
                }
                try { Pixel(actual,y*targetWidth+x,expected); }
                catch (...)
                {
                    std::cerr<<"Rectangle method "<<method<<" mismatched pixel "<<x<<","<<y<<"\n";
                    throw;
                }
            }
    }
    // Repack the entire 6x5 sheet at a second nonzero origin. Its internal
    // 2x2 view must preserve all existing source-relative draw semantics.
    Image packed;
    std::array<unsigned,90> packedPixels;
    packedPixels.fill(0xff00ffffu);
    for (int y=0;y<5;++y)
        for (int x=0;x<6;++x)
            packedPixels[(y+2)*10+x+1]=pixels[y*6+x];
    packed.SetBits(packedPixels.data(),10,9);
    {
        GpuImageDrawScope destination(render,target.get());
        Graphics graphics(target.get());
        graphics.DrawImage(&packed,0,0);
    }
    render.Flush();
    Require(packed.mTexture!=nullptr,"Atlas test sheet was not uploaded");
    TextureSource packedTexture{packed.mTexture,0};
    const TextureRegion packedSheet{1.f/10,2.f/9,7.f/10,7.f/9,6,5};
    const TextureRegion packedView{3.f/10,3.f/9,5.f/10,5.f/9,2,2};
    for (bool atlas : {false, true}) {
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics g(target.get());
            g.mColor=Color::Black;
            g.FillRect(0,0,targetWidth,targetHeight);
            g.TranslateF(0.5f,0.5f);
            if (atlas) DrawAtlasImage(&g,packedTexture,packedView,6,5);
            else g.DrawImage(&source,6,5,region);
        }
        render.Flush();
        // Half a texel on both axes averages red, green, blue and white.
        Pixel(render.ReadImagePixels(*target),6*targetWidth+7,0xff808080u);
    }
    std::unique_ptr<Image> expectedTarget(render.CreateRenderImage(targetWidth,targetHeight));
    for (int method=0;method<4;++method)
        for (int style=0;style<4;++style)
            for (bool alternate:{false,true})
            {
                const auto draw=[&](Image* output,bool useAtlas) {
                    GpuImageDrawScope destination(render,output);
                    Graphics graphics(output);
                    graphics.mColor=Color(11,17,23);
                    graphics.FillRect(Rect(0,0,targetWidth,targetHeight));
                    graphics.ClipRect(5,7,6,6);
                    graphics.Translate(1,2);
                    graphics.mColorizeImages=(style&1)!=0;
                    graphics.mColor=Color(113,197,83,137);
                    graphics.mDrawMode=(style&2) ? Graphics::DRAWMODE_ADDITIVE :
                        Graphics::DRAWMODE_NORMAL;
                    // Exercise two different fractional extents.
                    if (method==1) graphics.SetScale(alternate ? 1.75f : 1.5f,
                        alternate ? 2.75f : 2.5f,3.f,2.f);
                    if (method<=1)
                    {
                        if (useAtlas) DrawAtlasImage(&graphics,packedTexture,packedView,6.f,5.f);
                        else graphics.DrawImage(&source,6,5,region);
                    }
                    else if (method==2)
                    {
                        const Rect outputRectangle(3,4,alternate ? 8 : 7,8);
                        if (useAtlas)
                            DrawAtlasImage(&graphics,packedTexture,packedSheet,outputRectangle,region);
                        else graphics.DrawImage(&source,outputRectangle,region);
                    }
                    else
                    {
                        const float y = alternate ? 3.25f : 3.5f;
                        if (useAtlas)
                            DrawAtlasImageScaled(&graphics,packedTexture,packedView,4.25f,y,1.5f,2.f);
                        else TodDrawImageRectScaledF(&graphics,&source,4.25f,y,region,1.5f,2.f);
                    }
                };
                draw(expectedTarget.get(),false);
                draw(target.get(),true);
                render.Flush();
                const auto expected=render.ReadImagePixels(*expectedTarget);
                const auto actual=render.ReadImagePixels(*target);
                bool touched=false;
                for (int pixel=0;pixel<targetWidth*targetHeight;++pixel)
                {
                    touched=touched || expected.pixels[pixel]!=0xff0b1117u;
                    try { Pixel(actual,pixel,expected.pixels[pixel]); }
                    catch (...)
                    {
                        std::cerr<<"Atlas helper method "<<method<<" style "<<style
                            <<" alternate "<<alternate<<" mismatched pixel "<<pixel<<"\n";
                        throw;
                    }
                }
                Require(touched,"Atlas helper comparison clipped away the complete draw");
            }
    std::cout<<"PASS nonzero source rectangles and repacked whole-sheet atlas views: translation, "
        "scale origins, clipping, tint, additive, local-source views and floating scales\n";
}


void NecessaryLocalClipDraws()
{
    auto& render=*App::ddInterface->mRenderInterface;
    constexpr int width=16,height=12;
    constexpr unsigned background=0xff030507u, solid=0xff113355u;
    std::array<unsigned,8> colors{0xffff0000u,0xff00ff00u,0xff0000ffu,0xffffffffu,
        0xffffff00u,0xffff00ffu,0xff00ffffu,0xff805020u};
    Image source;
    source.SetBits(colors.data(),4,2);
    const Rect region(1,0,2,2);
    const TextureRegion uv{.25f,0,.75f,1,2,2};
    std::unique_ptr<Image> target(render.CreateRenderImage(width,height));
    enum Method { Fill,Outline,FullImage,SourceImage,MirrorImage,MatrixImage,
        MatrixTexture,ParticleQuad,ConvexPolygon };
    for(const auto method:{Fill,Outline,FullImage,SourceImage,MirrorImage,MatrixImage,
        MatrixTexture,ParticleQuad,ConvexPolygon})
    for(const auto origin:{Point(2,3),Point(-1,-1)})
    for(const int clipCase:{0,1,2,3})
    {
        const bool empty=clipCase>=2;
        const Rect clip=clipCase==0 ? Rect(10,8,1,1) : clipCase==1 ?
            Rect(origin.mX+1,origin.mY+1,1,1) : clipCase==2 ? Rect(0,0,0,4) : Rect(0,0,4,0);
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics g(target.get());
            g.mColor=Color(3,5,7,255);
            g.FillRect(0,0,width,height);
            g.mClipRect=clip;
            g.mColor=Color(17,51,85,255);
            switch(method)
            {
            case Fill:g.FillRect(origin.mX,origin.mY,4,2);break;
            case Outline:g.DrawRect(origin.mX,origin.mY,4,2);break;
            case FullImage:g.DrawImage(&source,origin.mX,origin.mY);break;
            case SourceImage:g.DrawImage(&source,origin.mX,origin.mY,region);break;
            case MirrorImage:g.DrawImageMirror(&source,origin.mX,origin.mY,region,true);break;
            case MatrixImage:case MatrixTexture:case ParticleQuad:
            {
                SexyMatrix3 matrix;matrix.LoadIdentity();
                matrix.m02=origin.mX+1;matrix.m12=origin.mY+1;
                const TextureSource texture{render.CreateImageTexture(&source),0};
                if(method==MatrixImage)
                    TodBltMatrix(&g,&source,matrix,clip,Color::White,g.mDrawMode,region);
                else if(method==MatrixTexture)
                    TodBltMatrix(&g,texture,matrix,clip,Color::White,g.mDrawMode,uv);
                else {
                    TodQuadGroup triangles;
                    triangles.AddQuad(&g,texture,matrix,clip,Color::White,g.mDrawMode,uv);
                    triangles.DrawGroup(&g);
                }
                break;
            }
            case ConvexPolygon:
            {
                const Point polygon[]{origin,Point(origin.mX+4,origin.mY),
                    Point(origin.mX+4,origin.mY+2),Point(origin.mX,origin.mY+2)};
                g.PolyFill(polygon,4,true);
                break;
            }
            }
        }
        render.Flush();
        const auto actual=render.ReadImagePixels(*target);
        for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
            unsigned expected=background;
            const int column=x-origin.mX,row=y-origin.mY;
            if(!empty && x>=clip.mX && x<clip.mX+clip.mWidth &&
                y>=clip.mY && y<clip.mY+clip.mHeight) {
                if(method==Outline) {
                    if(column>=0 && column<=4 && row>=0 && row<=2 &&
                        (column==0 || column==4 || row==0 || row==2)) expected=solid;
                } else {
                    const bool plain=method==FullImage;
                    const bool shape=method==Fill || method==ConvexPolygon;
                    const int drawnWidth=shape || plain ? 4 : 2;
                    if(column>=0 && column<drawnWidth && row>=0 && row<2)
                        expected=shape ? solid : colors[row*4+(plain ? column :
                            1+(method==MirrorImage ? 1-column : column))];
                }
            }
            try {Pixel(actual,y*width+x,expected,0);}
            catch(...) {
                std::cerr<<"Necessary-local-clip method="<<method<<" case="<<clipCase
                    <<" origin="<<origin.mX<<','<<origin.mY<<" pixel="<<x<<','<<y<<'\n';
                throw;
            }
        }
    }
    // A native line's edge-coverage convention is backend-specific. Compare
    // exact bytes with the same geometry under the full target clip, and require
    // that reference to be visible; no tolerance or relaxed pixel comparison.
    for(const bool negative:{false,true}) {
        const auto line=[&](const Rect& clip,bool explicitClippedEndpoints=false) {
            {
                GpuImageDrawScope destination(render,target.get());
                Graphics g(target.get());
                g.mColor=Color(3,5,7,255);g.FillRect(0,0,width,height);
                g.mClipRect=clip;g.mColor=Color::White;
                g.DrawLine(explicitClippedEndpoints ? 4 : negative ? -3 : 2,4,explicitClippedEndpoints ? 5 : 8,4);
                g.DrawLineAA(explicitClippedEndpoints ? 4 : negative ? -2 : 3,7,explicitClippedEndpoints ? 5 : 9,7);
            }
            render.Flush();
            return render.ReadImagePixels(*target).pixels;
        };
        const auto reference=line(Rect(0,0,width,height));
        Require(std::any_of(reference.begin(),reference.end(),[](unsigned p){return p!=background;}),
            "Unclipped line reference did not draw");
        const auto outside=line(Rect(12,9,1,1));
        Require(std::all_of(outside.begin(),outside.end(),[](unsigned p){return p==background;}),
            "Disjoint clip did not suppress native lines");
        const Rect partial(4,0,2,height);
        const auto clipped=line(partial);
        // Legacy line clipping ends at the last integer coordinate (5),
        // while native triangle coverage excludes that endpoint. Compare to
        // independently submitted explicit endpoints, not a scissored long line.
        Require(clipped==line(Rect(0,0,width,height),true),
            "Partial line clip differs from its exact historical endpoint geometry");
        const auto hidden=line(Rect(0,0,0,height));
        Require(std::all_of(hidden.begin(),hidden.end(),[](unsigned p){return p==background;}),
            "Empty clip did not suppress line drawing");
    }
    std::cout<<"PASS necessary local-clip contract: independent full-pixel rect/image/source/mirror/"
        "matrix/particle/convex oracles, disjoint/partial/empty clips and negative framebuffer crossings\n";
}

void AtlasButtonStates()
{
    auto& render=*App::ddInterface->mRenderInterface;
    std::array<Image,5> original{Image(),Image(),Image(),Image(),Image()};
    constexpr std::array<unsigned,5> colors{
        0xffb02010u,0xff20a030u,0xff3040d0u,0xffb09020u,0x80607080u};
    std::array<unsigned,132> packedPixels;
    packedPixels.fill(0xffff00ffu);
    std::array<Rect,5> rectangles;
    std::array<TextureRegion,5> regions;
    for (int state=0;state<5;++state)
    {
        unsigned pixels[]{colors[state],colors[state]^0x00101010u,
            colors[state]^0x00080808u,colors[state]};
        original[state].SetBits(pixels,2,2);
        rectangles[state]=Rect(2+state*4,2,2,2);
        regions[state]=PixelSourceToUv(rectangles[state],22,6);
        // Match the one-texel extruded gutter of a loaded UI atlas.
        for (int y=-1;y<=2;++y)
            for (int x=-1;x<=2;++x)
                packedPixels[(2+y)*22+2+state*4+x]=pixels[std::clamp(y,0,1)*2+std::clamp(x,0,1)];
    }
    Image packed;
    packed.SetBits(packedPixels.data(),22,6);
    std::unique_ptr<Image> actualTarget(render.CreateRenderImage(12,10));
    std::unique_ptr<Image> expectedTarget(render.CreateRenderImage(12,10));
    {
        GpuImageDrawScope destination(render,actualTarget.get());
        Graphics graphics(actualTarget.get());
        graphics.DrawImage(&packed,0,0);
    }
    render.Flush();
    TextureSource texture{packed.mTexture,0};
    struct MouseRestore {
        WidgetManager& manager;
        int x,y;
        ~MouseRestore() { manager.mLastMouseX=x;manager.mLastMouseY=y; }
    } restore{*App::widgetManager,App::widgetManager->mLastMouseX,App::widgetManager->mLastMouseY};
    // Normal, hover, explicit press, disabled, fading highlight, glow,
    // pressed glow, pressed hover fallback, normal fallback, and hidden.
    for (int state=0;state<10;++state)
    {
        GameButton oldButton(100),atlasButton(101);
        for (GameButton* button:{&oldButton,&atlasButton})
        {
            button->mX=4;button->mY=3;button->mWidth=2;button->mHeight=2;
            button->mLabel.clear();
            button->mButtonOffsetX=1;
            button->mButtonOffsetY=1;
            button->mIsOver=state==2 || state==6 || state==7 || state==8;
            button->mIsDown=button->mIsOver;
            button->mDisabled=state==3;
            button->mOverAlpha=state==4 ? 0.4 : 0;
            button->mBtnNoDraw=state==9;
        }
        const bool hovered=state==1 || state==2 || state==5 ||
            state==6 || state==7 || state==8;
        App::widgetManager->mLastMouseX=hovered ? 5 : -100;
        App::widgetManager->mLastMouseY=hovered ? 4 : -100;
        oldButton.mButtonImage=&original[0];
        oldButton.mOverImage=&original[1];
        oldButton.mDownImage=&original[2];
        oldButton.mDisabledImage=&original[3];
        atlasButton.mNormalRegion=PixelSourceToUv(rectangles[0],22,6);
        atlasButton.mOverRegion=PixelSourceToUv(rectangles[1],22,6);
        atlasButton.mDownRegion=PixelSourceToUv(rectangles[2],22,6);
        atlasButton.mDisabledRegion=PixelSourceToUv(rectangles[3],22,6);
        if (state==7 || state==8)
        {
            oldButton.mDownImage=nullptr;
            atlasButton.mDownRegion=TextureRegion{};
        }
        if (state==8)
        {
            oldButton.mOverImage=nullptr;
            atlasButton.mOverRegion=TextureRegion{};
        }
        const bool glow=state==5 || state==6;
        oldButton.mOverOverlayImage=glow ? &original[4] : nullptr;
        const auto draw=[&](Image* target,bool useAtlas) {
            GpuImageDrawScope destination(render,target);
            Graphics graphics(target);
            graphics.mColor=Color(11,17,23);
            graphics.FillRect(Rect(0,0,12,10));
            graphics.TranslateF(1.1f,2.3f);
            if (useAtlas)
                atlasButton.DrawAtlas(&graphics,texture,glow ? &regions[4] : nullptr);
            else oldButton.Draw(&graphics);
            Require(graphics.mTransX==1.1f && graphics.mTransY==2.3f,
                "Button drawing failed to restore the caller's translation");
        };
        draw(expectedTarget.get(),false);
        draw(actualTarget.get(),true);
        render.Flush();
        const auto expected=render.ReadImagePixels(*expectedTarget);
        const auto actual=render.ReadImagePixels(*actualTarget);
        bool touched=false;
        for (int pixel=0;pixel<120;++pixel)
        {
            touched=touched || expected.pixels[pixel]!=0xff0b1117u;
            try { Pixel(actual,pixel,expected.pixels[pixel]); }
            catch (...)
            {
                std::cerr<<"GameButton atlas state "<<state<<" mismatched pixel "<<pixel<<"\n";
                throw;
            }
        }
        Require(touched==(state!=9),"Button state comparison had no visible coverage");
    }
    std::cout<<"PASS actual GameButton atlas states: normal, hover, press/fallbacks, disabled, "
        "overAlpha, additive glow, translation/offsets and hidden state match independent images\n";
}

void WrappedTextMeasurements()
{
    struct CountingFont final : _Font {
        int draws=0;
        CountingFont() { mAscent=7;mHeight=10;mLineSpacingOffset=2; }
        int CharWidth(SexyChar ch) override { return ch=='\n' ? 0 : ch==' ' ? 3 : 5; }
        int StringWidth(std::string_view text) override {
            int width=0;
            for (auto ch:text) width+=CharWidth(ch);
            return width;
        }
        void DrawString(Graphics*,int,int,std::string_view,const Color&,const Rect&) override { ++draws; }
        _Font* Duplicate() override { return new CountingFont(*this); }
    } font;
    for (bool colored:{false,true})
        for (int width:{5,20,60})
            for (const SexyString text:{"","word","word word word","longunbrokenword",
                "first\nsecond\n","^ff0000^colored words","many   spaces"})
            {
                Graphics measure(nullptr),drawing(nullptr);
                measure.mFont=drawing.mFont=&font;
                measure.mWriteColoredString=drawing.mWriteColoredString=colored;
                measure.mColor=drawing.mColor=Color(17,31,47,191);
                drawing.mClipRect=Rect(0,0,10000,10000);
                int measuredWidth=0,drawnWidth=0;
                font.draws=0;
                int standaloneWidth=0;
                const int standaloneHeight=Graphics::MeasureWordWrappedHeight(
                    font,width,text,-1,&standaloneWidth,colored);
                Require(font.draws==0,"Standalone text measurement invoked glyph drawing");
                const int height=measure.GetWordWrappedHeight(width,text,-1,&measuredWidth);
                Require(font.draws==0,"Wrapped text measurement invoked glyph drawing");
                const int reference=drawing.WriteWordWrapped(Rect(0,0,width,0),text,-1,-1,&drawnWidth);
                Require(height==reference && standaloneHeight==reference &&
                    standaloneWidth==drawnWidth && measuredWidth==drawnWidth &&
                    measure.mColor==Color(17,31,47,191),
                    "Pure wrapped measurement changed line breaking, width or color state");
            }
    Graphics invisible(nullptr);
    invisible.mColor=Color::White;
    invisible.FillRect(0,0,20,20);
    std::cout<<"PASS pure wrapped text measurement: wrapping, newlines, color tags, no glyph draws and empty fill\n";
}

void FontUploadAndCopies()
{
    auto& render=*App::ddInterface->mRenderInterface;
    Image source;
    unsigned pixels[]{0x00ffffffu,0x80ffffffu,0xffffffffu};
    source.SetBits(pixels,3,1,false);
    Require(source.mBitsChanged && !source.mTexture,"Source was not deferred");

    ImageFont font(&source);
    auto& layer=font.mFontData->mFontLayerList.front();
    layer.mPointSize=0;
    layer.mAscent=1;
    layer.mHeight=1;
    auto& glyph=layer.mCharData['A'];
    glyph.mImageRect={0,0,1,1,3,1};
    glyph.mWidth=3;
    {
        Graphics measuring(nullptr);
        int measuredWidth=0;
        RectList areas;
        font.DrawStringEx(&measuring,0,1,"AA",Color::White,&areas,&measuredWidth);
        Require(areas.size()==2 && areas[0].mX==0 && areas[1].mX==3 && measuredWidth==6,
            "Glyph rectangles lost their order");
        font.DrawStringEx(&measuring,0,1,"A",Color::White,&areas,&measuredWidth);
        Require(areas.size()==1 && areas.front().mWidth==3, "Stale glyph rectangles");
        Require(measuredWidth==3 && !source.mTexture,
            "Text measurement required a GPU draw target or uploaded glyphs");
    }

    Image* target=render.CreateRenderImage(3,1);
    try
    {
        const auto draw=[&] {
            GpuImageDrawScope destination(render,target);
            Graphics graphics(target);
            graphics.mColor=Color::Black;
            graphics.FillRect(Rect(0,0,3,1));
            font.DrawString(&graphics,0,1,"A",Color::White,graphics.mClipRect);
        };
        draw();
        render.Flush();
        Require(source.mTexture && !source.mPendingDecoded && !source.mBitsChanged,
            "Font upload did not consume and commit the loading payload");
        Require(source.mHasTrans && source.mHasAlpha,"Font alpha flags were not analyzed");
        const auto first=render.ReadImagePixels(*target);
        Pixel(first,0,0xff000000u);
        Pixel(first,1,0xff808080u);
        Pixel(first,2,0xffffffffu);
        auto* uploaded=source.mTexture;
        draw();
        render.Flush();
        Require(source.mTexture==uploaded,"Second font draw reuploaded the source");
        Require(render.ReadImagePixels(*target).pixels==first.pixels,"Repeated font draw changed pixels");

        SexyTransform2D translated;
        translated.Translate(1,0);
        render.PushTransform(translated);
        {
            GpuImageSamplingScope filter{std::uint32_t(GpuImageColorFilter::White)};
            Image copy(*target);
            Require(copy.mRenderTarget,"Render-target copy lost writable target capability");
            Require(render.ReadImagePixels(copy).pixels==first.pixels,
                "Render-target copy inherited caller transforms or filters");
            Require(RenderState::imageSamplingFlags==std::uint32_t(GpuImageColorFilter::White),"Copy did not restore sampling state");
        }
        Require(render.mTransformStack.size()==1,"Copy damaged the caller transform stack");
        render.PopTransform();

        Image deferred;
        deferred.SetBits(pixels,3,1,false);
        Image copy(deferred);
        Require(copy.mHasTrans && copy.mHasAlpha && !deferred.mPendingDecoded,
            "Copy retained stale deferred alpha metadata");
        Require(copy.mTexture!=deferred.mTexture,"Image copy aliased an owning GPU texture");
        Require(render.ReadImagePixels(copy).pixels==render.ReadImagePixels(deferred).pixels,
            "Image copy changed source pixels");
    }
    catch (...) { delete target; throw; }
    delete target;
    // A nonzero glyph origin exercises the UV-only persistent source through
    // the loading-time pixel-exact resampler. Its oracle supplies the original
    // integer texel coordinates directly, independently of glyph UV storage.
    {
        Image glyphSheet;
        std::array<unsigned,15> sheetPixels;
        sheetPixels.fill(0xffff00ffu);
        std::copy(std::begin(pixels),std::end(pixels),sheetPixels.begin()+6);
        glyphSheet.SetBits(sheetPixels.data(),5,3,false);
        ImageFont scaledFont(&glyphSheet);
        auto& scaledLayer=scaledFont.mFontData->mFontLayerList.front();
        scaledLayer.mPointSize=0;
        scaledLayer.mAscent=1;
        scaledLayer.mHeight=1;
        auto& scaledGlyph=scaledLayer.mCharData['A'];
        scaledGlyph.mImageRect={1.f/5,1.f/3,4.f/5,2.f/3,3,1};
        scaledGlyph.mWidth=3;
        scaledFont.SetScale(2);
        scaledFont.GenerateActiveFontLayers();
        Require(scaledFont.mActiveLayerList.size()==1,"Missing scaled font UV layer");
        const auto& active=scaledFont.mActiveLayerList.front();
        Require(active.mOwnsImage && active.mScaledImage->mWidth==6 &&
            active.mScaledImage->mHeight==2,"Scaled font UV geometry changed");
        Image* expected=render.CreateRenderImage(6,2);
        try
        {
            const GpuFontGlyph oldPixelGlyph{1,1,3,1,0,0,6,2};
            render.RenderFontAtlas(expected,&glyphSheet,std::span(&oldPixelGlyph,1),false);
            render.Flush();
            Require(render.ReadImagePixels(*expected).pixels==
                render.ReadImagePixels(*active.mScaledImage).pixels,
                "Scaled font UV origin changed pixel-exact resampling");
            const auto& region=active.mScaledCharImageRects['A'];
            Require(region.mU0==0 && region.mV0==0 && region.mU1==1 && region.mV1==1 &&
                region.mWidth==6 && region.mHeight==2,"Scaled font kept pixel source coordinates");
        }
        catch (...) { delete expected; throw; }
        delete expected;
    }
    std::cout<<"PASS public font upload: deferred alpha, upload-and-discard, texture reuse, independent copies\n";
}

void SharedReferences()
{
    auto* source=new Image();
    const unsigned before=App::sharedImageMap.size();
    {
        auto first=App::SetSharedImage("image-runtime-fixture",0,source,nullptr);
        Require(first.mImage==source,"New shared-image reference missed the published image");
        auto second=App::GetSharedImage("image-runtime-fixture");
        Require(second.mImage==source,"Cached reference missed the direct image snapshot");
        SharedImageRef third(second);
        Require(third.mImage==source && third.mSharedImage->mRefCount==3,
            "Shared reference copy changed image or lifetime accounting");
        first=source;
        Require(first.mSharedImage && first.mImage==source,
            "Same-image rebind dropped its owning cache reference");
    }
    Require(App::sharedImageMap.size()==before+1 &&
        App::sharedImageMap.find({"IMAGE-RUNTIME-FIXTURE",0})->second.mRefCount==0,
        "Shared reference release lost its cache node or count");
    std::cout<<"PASS direct shared-image snapshots and reference lifetime\n";
}

void ReanimationAppearancePixels()
{
    auto& render=*App::ddInterface->mRenderInterface;
    ReanimatorLoadDefinitions(gLawnReanimationArray,static_cast<int>(ReanimationType::NUM_REANIMS));
    struct CatalogCleanup { ~CatalogCleanup() { ReanimatorFreeDefinitions(); } } catalogCleanup;
    GeneralReanimation lookup;
    lookup.mReanimationType=ReanimationType::REANIM_GARLIC;
    const int face=lookup.FindTrackIndex(ReanimTrackId::anim_face);
    const int stem=lookup.FindTrackIndex(ReanimTrackId::Garlic_stem1);
    // This custom fixture also stands in for the complete boss back arm.
    const int trackCount=std::max({face+1,stem+1,int(ReanimRanges::Zombie_boss::BackArm[0].end)});
    std::vector<ReanimatorTrack> tracks(trackCount);
    std::vector<ReanimatorTransform> transforms(trackCount);
    tracks[face].mTrackId=ReanimTrackId::anim_face;
    tracks[stem].mTrackId=ReanimTrackId::Garlic_stem1;
    transforms[face].mTransX=4.5f;
    transforms[face].mTransY=4.5f;
    transforms[face].mFrame=0;
    transforms[face].mImageSlot=1;
    transforms[stem].mTransX=10.5f;
    transforms[stem].mTransY=4.5f;
    transforms[stem].mFrame=0;
    transforms[stem].mImageSlot=5;

    Image base,alternate;
    std::array<unsigned,12*8> basePixels;
    std::array<unsigned,16*10> alternatePixels;
    basePixels.fill(0xffff00ffu);
    alternatePixels.fill(0xffff00ffu);
    for (int y=2;y<4;++y)
        for (int x=2;x<4;++x)
        {
            basePixels[y*12+x]=0xffff0000u;
            alternatePixels[y*16+x]=0xffff0000u;
        }
    for (int y=2;y<4;++y)
        for (int x=6;x<8;++x)
            basePixels[y*12+x]=0xff0000ffu;
    for (int y=5;y<7;++y)
        for (int x=7;x<11;++x)
            alternatePixels[y*16+x]=0xff00ff00u;
    base.SetBits(basePixels.data(),12,8);
    alternate.SetBits(alternatePixels.data(),16,10);
    render.CreateImageTexture(&base);
    render.CreateImageTexture(&alternate);
    GpuTexture* textures[]{base.mTexture,base.mTexture,alternate.mTexture,alternate.mTexture};
    const ReanimRegion red{2.f/12,2.f/8,4.f/12,4.f/8,2,2};
    const ReanimRegion alternateRed{2.f/16,2.f/10,4.f/16,4.f/10,2,2};
    const ReanimRegion blue{6.f/12,2.f/8,8.f/12,4.f/8,2,2};
    constexpr ReanimRegion green{{7.f/16,5.f/10,11.f/16,7.f/10,4,2},-1.0f,0.0f};
    const ReanimRegion rectangles[]{
        {}, // No image.
        red, {}, alternateRed, {},
        blue, blue, green, green};
    std::array<std::uint32_t,16> transitions;
    std::vector<std::uint32_t> starts(trackCount),counts(trackCount),options(4*trackCount);
    starts[face]=0;counts[face]=2;
    starts[stem]=2;counts[stem]=2;
    for (unsigned v=0;v<4;++v)
    {
        transitions[v*4]=v&~1u;
        transitions[v*4+1]=v|1u;
        transitions[v*4+2]=v&~2u;
        transitions[v*4+3]=v|2u;
        options[v*trackCount+face]=v&1u;
        options[v*trackCount+stem]=v>>1;
    }
    ReanimatorDefinition definition;
    definition.mTracks={tracks.data(),trackCount,1,transforms.data()};
    definition.mVariantCount=4;
    definition.mImageRegionCount=std::size(rectangles);
    definition.mVariantActionCount=4;
    definition.mVariantTextures=textures;
    definition.mSplitAtlas=true;
    definition.mImageRects=rectangles;
    definition.mVariantTransitions=transitions.data();
    definition.mVariantActionStarts=starts.data();
    definition.mVariantActionCounts=counts.data();
    definition.mVariantOptions=options.data();
    Effects::Session session;
    GeneralReanimation animation;
    animation.mReanimationType=ReanimationType::REANIM_GARLIC;
    animation.ReanimationInitialize(0,0,&definition, 0);
    // Use the actual pools and attached animation draw path. The child keeps its default
    // appearance below the parent, and must honor the parent's visibility flag.
    const auto testId = Effects::animations->AllocateBlank();
    auto* child = Effects::animations->Find(testId);
    Require(child, "No test animation slot");
    child->mReanimationType=ReanimationType::REANIM_GARLIC;
    child->ReanimationInitialize(0,4,&definition, 0);
    auto* attachment=animation.AttachReanimToTrackIndex(face, Effects::ReanimationGetID(child), 0, 0);
    Require(attachment && animation.ReadTrack(face).mAttachments,
        "A parent outside the animation pool failed to retain its attachment");
    attachment->mDontDrawIfParentHidden=true;
    animation.SetVariantOption(ReanimTrackId::anim_face,1);
    animation.SetVariantOption(ReanimTrackId::Garlic_stem1,1);
    Require(animation.mVariant==3 && animation.VariantOption(ReanimTrackId::anim_face)==1 &&
        animation.VariantOption(ReanimTrackId::Garlic_stem1)==1,
        "Independent appearance options overwrote one another");
    animation.SetVariantOption(ReanimTrackId::anim_face,0);
    Require(animation.mVariant==2 && animation.VariantOption(ReanimTrackId::Garlic_stem1)==1,
        "Resetting one appearance option reset another track");
    std::unique_ptr<Image> target(render.CreateRenderImage(20,12));
    for (unsigned v=0;v<4;++v)
    {
        animation.SelectVariant(v);
        SexyTransform2D center;
        animation.GetTrackMatrix(stem,center);
        Require(center.m02==11 && center.m12==5,
            "Replacement dimensions changed the original track center");
        animation.GetTrackMatrix(face,center);
        Require(center.m02==5 && center.m12==5,
            "Blank appearance changed attachment track geometry");
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics graphics(target.get());
            graphics.mColor=Color::Black;
            graphics.FillRect(Rect(0,0,20,12));
            animation.Draw(&graphics);
        }
        render.Flush();
        const auto pixels=render.ReadImagePixels(*target);
        for (int y=0;y<12;++y)
            for (int x=0;x<20;++x)
            {
                unsigned expected=0xff000000u;
                if (!(v&1) && x>=4 && x<6 && y>=4 && y<6) expected=0xffff0000u;
                if (v&2)
                {
                    if (x>=9 && x<13 && y>=4 && y<6) expected=0xff00ff00u;
                }
                else if (x>=10 && x<12 && y>=4 && y<6) expected=0xff0000ffu;
                if (x>=4 && x<6 && y>=8 && y<10) expected=0xffff0000u;
                if (x>=10 && x<12 && y>=8 && y<10) expected=0xff0000ffu;
                Pixel(pixels,y*20+x,expected);
            }
    }
    const ReanimRange faceRange[] = {{static_cast<std::uint8_t>(face), static_cast<std::uint8_t>(face + 1)}};
    // A single track changes pictures across keys. Mid-frame appearance changes
    // must use the preceding key's region run and the selected texture page.
    {
        auto sequence=transforms;
        sequence.insert(sequence.end(),transforms.begin(),transforms.end());
        sequence[trackCount+face].mImageSlot=transforms[stem].mImageSlot;
        definition.mTracks={tracks.data(),trackCount,2,sequence.data()};
        for (unsigned v=0;v<4;++v)
        {
            animation.SelectVariant(v);
            const ReanimatorFrameTime first{0.75f,0,1}, second{0,1,1};
            {
                GpuImageDrawScope destination(render,target.get());
                Graphics graphics(target.get());
                graphics.mColor=Color::Black;
                graphics.FillRect(Rect(0,0,20,12));
                animation.DrawRanges(&graphics, faceRange, first);
                graphics.Translate(8,0);
                animation.DrawRanges(&graphics, faceRange, second);
            }
            render.Flush();
            const auto pixels=render.ReadImagePixels(*target);
            Pixel(pixels,5*20+5,(v&1) ? 0xff000000u : 0xffff0000u);
            Pixel(pixels,5*20+13,(v&2) ? 0xff00ff00u : 0xff0000ffu);
        }
        definition.mTracks={tracks.data(),trackCount,1,transforms.data()};
    }
    // The blue child stem is visible only when the parent passes the visibility checks.
    {
        Image glyphImage;
        unsigned glyphPixels[]{0xffffffffu, 0xffffffffu, 0xffffffffu};
        glyphImage.SetBits(glyphPixels,3,1,false);
        ImageFont font(&glyphImage);
        auto& layer=font.mFontData->mFontLayerList.front();
        layer.mPointSize=0; layer.mAscent=1; layer.mHeight=1;
        auto& glyph=layer.mCharData['A'];
        glyph.mImageRect={0,0,1,1,3,1}; glyph.mWidth=3;
        const auto original=transforms[face];
        const auto originalVariant=animation.mVariant;
        const bool originalTruncation=animation.ReadTrack(face).mTruncateDisappearingFrames;
        ReanimatorFrameTime time{0,0,0};
        const auto check=[&](bool expected,const char* message) {
            {
                GpuImageDrawScope destination(render,target.get());
                Graphics graphics(target.get());
                graphics.mColor=Color::Black;
                graphics.FillRect(Rect(0,0,20,12));
                animation.DrawRanges(&graphics, faceRange, time);
            }
            render.Flush();
            const auto pixels=render.ReadImagePixels(*target);
            Require(pixels.pixels.size()==240,"Metadata fixture changed target size");
            Require(pixels.pixels[9*20+11] == (expected ? 0xff0000ffu : 0xff000000u), message);
        };
        transforms[face].mImageSlot=0;
        ReanimatorFrameText label;
        tracks[face].mText=&label;
        check(false,"Control track incorrectly reports visible");
        label.mText="attacher__Garlic";
        check(false,"Attacher metadata incorrectly draws as text");
        label.mFont=&font; label.mText=nullptr;
        check(false,"Font without text incorrectly reports visible");
        label.mText="A";
        check(true,"Font/text track was rejected by metadata fast path");
        label.mText="";
        check(true,"Empty but non-null text changed visibility");
        label.mText="A"; transforms[face].mAlpha=0;
        check(false,"Zero-alpha text incorrectly reports visible");
        transforms[face].mAlpha=1; transforms[face].mFrame=-1;
        check(false,"Hidden text incorrectly reports visible");
        tracks[face].mText=nullptr;
        transforms[face]=original;
        animation.SelectVariant(1);
        check(true,"Blank appearance incorrectly hides attachment parent");
        transforms[face].mAlpha=0;
        check(false,"Zero-alpha blank appearance incorrectly reports visible");
        transforms[face]=original;
        auto fade=transforms;
        fade.insert(fade.end(),transforms.begin(),transforms.end());
        fade[trackCount+face].mFrame=-1;
        definition.mTracks={tracks.data(),trackCount,2,fade.data()};
        time={.5f,0,1};
        animation.EditTrack(face).mTruncateDisappearingFrames=true;
        check(false,"Disappearing truncated track incorrectly reports visible");
        animation.EditTrack(face).mTruncateDisappearingFrames=false;
        check(true,"Nontruncated disappearing track lost its visible frame");
        definition.mTracks={tracks.data(),trackCount,1,transforms.data()};
        animation.SelectVariant(originalVariant);
        animation.EditTrack(face).mTruncateDisappearingFrames=originalTruncation;
    }
    // A genuinely hidden track must still hide this same attachment, so the
    // visible child above cannot pass merely because parentHidden was ignored.
    transforms[face].mAlpha=0;
    {
        GpuImageDrawScope destination(render,target.get());
        Graphics graphics(target.get());
        graphics.mColor=Color::Black;
        graphics.FillRect(Rect(0,0,20,12));
        animation.Draw(&graphics);
    }
    render.Flush();
    const auto hidden=render.ReadImagePixels(*target);
    Pixel(hidden,8*20+4,0xff000000u);
    Pixel(hidden,8*20+10,0xff000000u);
    transforms[face].mAlpha=1;
    {
        StandaloneZombie bossStorage{};
        Zombie& boss = bossStorage;
        boss.Visuals().mFromWave=Zombie::ZOMBIE_WAVE_UI;
        boss.ResetTypeState(ZombieType::ZOMBIE_BOSS);
        boss.Visuals().mFadeEndTimeNs=-1;
        boss.mBodyHealth=boss.mBodyMaxHealth=1000;
        boss.Visuals().mShieldType=ShieldType::SHIELDTYPE_NONE;
        boss.BindStandaloneBody(Effects::animations->IDOf(child));
        child->mOverlayMatrix.m02=0.1f;
        child->mOverlayMatrix.m12=-0.3f;
        const auto original=child->mOverlayMatrix;
        ZombieDrawPosition drawPosition{};
        drawPosition.mClipHeight=CLIP_HEIGHT_OFF;
        std::unique_ptr<Image> bossTarget(render.CreateRenderImage(256,128));
        const ZombiePhase phases[]{PHASE_BOSS_DROP_RV,PHASE_BOSS_BUNGEES_ENTER,
            PHASE_BOSS_BUNGEES_DROP,PHASE_BOSS_BUNGEES_LEAVE};
        for (const auto phase:phases)
        {
            boss.Visuals().mZombiePhase=phase;
            boss.mBoss->mTargetCol=1;
            boss.mBoss->mTargetRow=2;
            // Independent expected draw: apply the intended attack offset,
            // then restore by assignment before exercising the Zombie method.
            child->mOverlayMatrix.m02=original.m02+(phase==PHASE_BOSS_DROP_RV?80.f:57.f);
            child->mOverlayMatrix.m12=original.m12+(phase==PHASE_BOSS_DROP_RV?65.f:0.f);
            {
                GpuImageDrawScope destination(render,bossTarget.get());
                Graphics graphics(bossTarget.get());
                graphics.mColor=Color::Black;
                graphics.FillRect(Rect(0,0,256,128));
                child->Draw(&graphics);
            }
            render.Flush();
            const auto expected=render.ReadImagePixels(*bossTarget);
            Require(std::any_of(expected.pixels.begin(),expected.pixels.end(),
                [](unsigned pixel) { return pixel!=0xff000000u; }),
                "Boss back-arm reference did not draw a visible track");
            child->mOverlayMatrix=original;
            {
                GpuImageDrawScope destination(render,bossTarget.get());
                Graphics graphics(bossTarget.get());
                graphics.mColor=Color::Black;
                graphics.FillRect(Rect(0,0,256,128));
                boss.DrawBossBackArm(0, &graphics, drawPosition);
                Require(child->mOverlayMatrix.m02==original.m02 &&
                    child->mOverlayMatrix.m12==original.m12,
                    "Boss back-arm drawing changed the shared animation's fractional translation");
            }
            render.Flush();
            Require(render.ReadImagePixels(*bossTarget).pixels==expected.pixels,
                "Boss back-arm drawing changed its attack offset pixels");
        }
        {
            GpuImageDrawScope destination(render,bossTarget.get());
            Graphics graphics(bossTarget.get());
            for (int i=0;i<1024;++i)
            {
                boss.Visuals().mZombiePhase=phases[i%4];
                boss.mBoss->mTargetCol=i%3;
                boss.mBoss->mTargetRow=i%4;
                boss.DrawBossBackArm(0, &graphics, drawPosition);
                Require(child->mOverlayMatrix.m02==original.m02 &&
                    child->mOverlayMatrix.m12==original.m12,
                    "Repeated boss back-arm drawing accumulated animation translation rounding");
            }
        }
        render.Flush();
        std::cout<<"PASS actual boss back-arm drawing: four attack offsets, reference pixels, "
            "1024 exact shared-animation translation restorations\n";
    }
    bool rejected=false;
    try { animation.SelectVariant(4); } catch (const std::out_of_range&) { rejected=true; }
    Require(rejected && animation.mVariant==3,"Invalid appearance selection damaged the current row");
    std::cout<<"PASS reanimation appearances: independent options, image slots, atlas dimensions, "
        "original centers and actual attachment visibility pixels\n";
}

void ReanimationFullscreenPixels()
{
    auto& render=*App::ddInterface->mRenderInterface;
    ReanimatorLoadDefinitions(gLawnReanimationArray,static_cast<int>(ReanimationType::NUM_REANIMS));
    struct CatalogCleanup { ~CatalogCleanup() { ReanimatorFreeDefinitions(); } } cleanup;
    GeneralReanimation lookup;
    lookup.mReanimationType=ReanimationType::REANIM_ZOMBIES_WON;
    const int fullscreen=lookup.FindTrackIndex(ReanimTrackId::fullscreen);
    std::vector<ReanimatorTrack> tracks(fullscreen+1);
    std::vector<ReanimatorTransform> transforms(fullscreen+1);
    for (int t=0;t<=fullscreen;++t)
    {
        transforms[t].mScaleX=transforms[t].mScaleY=1;
        transforms[t].mAlpha=0.5f;
        transforms[t].mFrame=-1;
    }
    auto& transform=transforms[fullscreen];
    transform.mFrame=0;
    transform.mTransX=12345; transform.mTransY=-7654;
    transform.mSkewX=37; transform.mSkewY=-91;
    transform.mScaleX=-17; transform.mScaleY=23;
    ReanimRegion empty{};
    ReanimatorDefinition definition;
    definition.mTracks={tracks.data(),int(tracks.size()),1,transforms.data()};
    definition.mImageRects=&empty;
    GeneralReanimation animation;
    animation.mReanimationType=lookup.mReanimationType;
    animation.ReanimationInitialize(0,0,&definition, 0);
    animation.mColorOverride=Color(200,120,220,200);
    auto& instance=animation.EditTrack(fullscreen);
    instance.mTrackColor=Color(90,160,210,180);
    std::unique_ptr<Image> target(render.CreateRenderImage(20,12));
    for (bool hidden:{false,true})
    for (bool transparent:{false,true})
    for (int mode:{Graphics::DRAWMODE_NORMAL,Graphics::DRAWMODE_ADDITIVE})
    for (bool ignoreClip:{false,true})
    {
        transform.mFrame=hidden ? -1 : 0;
        transform.mAlpha=transparent ? 0 : 0.5f;
        instance.mIgnoreClipRect=ignoreClip;
        std::vector<unsigned> expected;
        for (bool reference:{true,false})
        {
            {
                GpuImageDrawScope destination(render,target.get());
                Graphics graphics(target.get());
                graphics.mColor=Color::White;
                graphics.FillRect(Rect(0,0,20,12));
                graphics.mTransX=2.25f; graphics.mTransY=-1.5f;
                graphics.mClipRect=Rect(3,2,11,7);
                graphics.mDrawMode=mode;
                graphics.mColorizeImages=true;
                const Color original(140,220,160,128);
                graphics.mColor=original;
                if (reference && !hidden && !transparent)
                {
                    Color color=ColorsMultiply(ColorsMultiply(instance.mTrackColor,
                        animation.mColorOverride),original);
                    color.mAlpha=FloatRoundToInt(color.mAlpha*0.5f);
                    graphics.mColor=color;
                    graphics.FillRect(-graphics.mTransX,-graphics.mTransY,20,12);
                }
                if (!reference)
                {
                    animation.Draw(&graphics);
                    Require(graphics.mColor==original,"Fullscreen track did not restore Graphics color");
                }
            }
            render.Flush();
            const auto pixels=render.ReadImagePixels(*target);
            if (reference) expected=pixels.pixels;
            else Require(pixels.pixels==expected,
                "Fullscreen reanimation differs from destination fill after matrix bypass");
        }
    }
    std::cout<<"PASS fullscreen reanimation: destination fill pixels, hidden/zero alpha, "
        "color modulation, both blend modes, translation and effective clip without track matrices\n";
}

void ReanimationAppearanceDefinitions()
{
    ReanimatorLoadDefinitions(gLawnReanimationArray,static_cast<int>(ReanimationType::NUM_REANIMS));
    struct CatalogCleanup {
        ~CatalogCleanup() { ReanimatorFreeDefinitions(); DefinitionFreeAtlasImages(); }
    } catalogCleanup;
    for (const auto type : {REANIM_PEASHOOTER, REANIM_REPEATER, REANIM_SNOWPEA, REANIM_GATLINGPEA,
                            REANIM_SPLITPEA, REANIM_SUNFLOWER, REANIM_MARIGOLD, REANIM_BLOVER})
    {
        ReanimatorEnsureDefinitionLoaded(type, false);
        const auto& tracks = GeneratedDefinitions::Reanimations[type].mTracks;
        const auto stemId = type == REANIM_BLOVER ? ReanimTrackId::Blover_stem1 : ReanimTrackId::stalk_bottom;
        const auto* stem = std::find_if(tracks.tracks, tracks.tracks + tracks.count,
            [stemId](const auto& track) { return track.mTrackId == stemId; });
        Require(stem != tracks.tracks + tracks.count, "Merged stem track missing");
        bool visible=false;
        const auto index=stem-tracks.tracks;
        for (int f=0;f<tracks.frameCount;++f)
            visible |= tracks.Frame(f)[index].mFrame >= 0;
        Require(visible,
            "Merged stem never becomes visible");
    }
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_GARLIC,false);
    GeneralReanimation first, second;
    first.ReanimationInitializeType(0,0,ReanimationType::REANIM_GARLIC, 0);
    second.ReanimationInitializeType(0,0,ReanimationType::REANIM_GARLIC, 0);
    Require(first.Definition()==second.Definition() && first.Definition()->mVariantCount==3,
        "Garlic appearances duplicated shared animation definitions");
    const auto& timeline=first.Definition()->mTracks;
    const auto* sharedTracks=timeline.tracks;
    for (int track=0;track<first.Definition()->mTracks.count;++track)
        for (int frame=0;frame<timeline.frameCount;++frame)
            Require(timeline.Frame(frame)[track].mFrame!=-10000.0f,
                "Loaded Garlic retained an unresolved cel placeholder");
    const int face=second.FindTrackIndex(ReanimTrackId::anim_face);
    const int blink=second.FindTrackIndex(ReanimTrackId::Garlic_blink);
    const auto blinkFrame=[&](int f) { return timeline.Frame(f)[blink].mFrame; };
    Require(blinkFrame(0)==-1 && blinkFrame(1)==0 &&
        blinkFrame(2)==0 && blinkFrame(4)==-1 && blinkFrame(5)==-1,
        "Cel inheritance changed Garlic's explicit or inherited hidden frames");
    auto& render=*App::ddInterface->mRenderInterface;
    std::unique_ptr<Image> target(render.CreateRenderImage(128,128));
    const ReanimRange faceRange[] = {{static_cast<std::uint8_t>(face), static_cast<std::uint8_t>(face + 1)}};
    for (int frame=0;frame<timeline.frameCount;++frame)
    {
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics graphics(target.get());
            graphics.mColor = Color::Black;
            graphics.FillRect(Rect(0,0,128,128));
            const ReanimatorFrameTime time{0.0f,frame,frame};
            second.DrawRanges(&graphics, faceRange, time);
        }
        render.Flush();
        const auto pixels = render.ReadImagePixels(*target);
        const bool visible = std::any_of(pixels.pixels.begin(), pixels.pixels.end(),
            [](unsigned pixel) { return pixel != 0xff000000u; });
        Require(visible == (frame >= 4),
            "Garlic cel inheritance hid a visible face frame or exposed a hidden frame");
    }
    first.SetVariantOption(ReanimTrackId::anim_face,2);
    Require(first.VariantOption(ReanimTrackId::anim_face)==2 && second.mVariant==0 &&
        first.Definition()->mTracks.tracks==sharedTracks,
        "Appearance selection modified another instance or copied shared tracks");
    for (unsigned v=0;v<first.Definition()->mVariantCount;++v)
    {
        first.SelectVariant(v);
        Require(first.Definition()->AtlasForRow(v),"Appearance atlas binding was not uploaded");
        for (int track=0;track<first.Definition()->mTracks.count;++track)
        {
            const auto count=first.Definition()->mVariantActionCounts[track];
            if (!count) continue;
            const auto id=first.Definition()->mTracks.tracks[track].mTrackId;
            const auto original=first.VariantOption(id);
            for (unsigned option=0;option<count;++option)
            {
                first.SelectVariant(v);
                first.SetVariantOption(id,option);
                Require(first.VariantOption(id)==option,
                    "Loaded appearance transition disagrees with its constant-time option table");
            }
            first.SelectVariant(v);
            Require(first.VariantOption(id)==original,"Appearance option lookup changed state");
        }
    }
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_GARGANTUAR,false);
    GeneralReanimation giant;
    giant.ReanimationInitializeType(0,0,ReanimationType::REANIM_GARGANTUAR, 0);
    Require(giant.AppearanceStateCount()==144 && giant.Definition()->mVariantCount==4,
        "Logical Gargantuar states must be independent of physical atlas rows");
    giant.SelectVariant(143);
    for (int track=0; track<giant.Definition()->mTracks.count; ++track)
        Require(giant.AppearanceRow(track)<giant.Definition()->mVariantCount,
            "Logical appearance selected an invalid atlas row");
    Require(giant.VariantOption(ReanimTrackId::anim_head1)==3 &&
        giant.VariantOption(ReanimTrackId::Zombie_gargantuar_telephonepole)==2,
        "Last Gargantuar state lost its mixed-radix track options");
    giant.SelectVariant(0);
    giant.SetVariantOption(ReanimTrackId::Zombie_gargantuar_telephonepole,2);
    giant.SetVariantOption(ReanimTrackId::anim_head1,1);
    giant.SetVariantOption(ReanimTrackId::Zombie_gargantua_body1,2);
    Require(giant.VariantOption(ReanimTrackId::Zombie_gargantuar_telephonepole)==2 &&
        giant.VariantOption(ReanimTrackId::anim_head1)==1 &&
        giant.VariantOption(ReanimTrackId::Zombie_gargantua_body1)==2,
        "Loaded independent damage/weapon/head combinations lost previous state");
    giant.SetVariantOption(ReanimTrackId::Zombie_gargantua_body1,0);
    Require(giant.VariantOption(ReanimTrackId::Zombie_gargantuar_telephonepole)==2 &&
        giant.VariantOption(ReanimTrackId::anim_head1)==1,
        "Resetting loaded body damage reset the selected weapon or red eyes");
    std::cout<<"PASS production RAV7/IDT6 body-first: cel inheritance and hidden-frame draws, "
        "shared definitions, all Garlic rows, uploaded bindings, "
        "derived option tables and Gargantuar independent damage/weapon/head transitions\n";
}

// Exercise the production decoder without creating a playback device or channels.
class DecodeOnlySoundManager final : public SoundManager
{
public:
    SoundDecoderLease decoder;
    struct Slot { bool live=false; double volume=-1; int pan=0; };
    std::array<Slot,MAX_SOURCE_SOUNDS> slots{};
    std::array<unsigned int,MAX_SOURCE_SOUNDS> playbackRequests{};
    std::vector<ResourceManager::SoundRes> expected;
    unsigned nextExpected=0,loads=0,releases=0,volumeCalls=0,panCalls=0,invalidReleases=0;
    bool allowSilentPlayback=false;

    bool LoadSound(unsigned id,const std::string& path) override
    {
        Require(id<slots.size() && !slots[id].live && nextExpected<expected.size(),
            "Sound load reused a live handle or exceeded its group plan");
        const auto& metadata=expected[nextExpected++];
        Require(path==metadata.mPath,"Generated sound binding consumed the wrong plan record");
        DecodedSound pcm;
        if (!DecodeSound(path,pcm)) return false;
        Require(!pcm.samples.empty() && pcm.frequency && (pcm.channels==1 || pcm.channels==2),
            "Production sound decoder returned invalid PCM");
        slots[id]={true,metadata.mVolume,metadata.mPanning};
        ++loads;
        return true;
    }
    int LoadSound(const std::string& path) override
    {
        const int id=GetFreeSoundId();
        return id>=0 && LoadSound(unsigned(id),path) ? id : -1;
    }
    void ReleaseSound(unsigned id) override
    {
        if (id>=slots.size() || !slots[id].live) { ++invalidReleases; return; }
        slots[id]={}; ++releases;
    }
    void SetVolume(double) override {}
    bool SetBaseVolume(unsigned id,double volume) override
    {
        Require(id<slots.size() && slots[id].live && slots[id].volume==volume,
            "Sound base volume was applied to the wrong handle or value");
        ++volumeCalls; return true;
    }
    bool SetBasePan(unsigned id,int pan) override
    {
        Require(id<slots.size() && slots[id].live && slots[id].pan==pan,
            "Sound pan was applied to the wrong handle or value");
        ++panCalls; return true;
    }
    SoundInstance* GetSoundInstance(unsigned id) override
    {
        if (allowSilentPlayback) {
            if(id<playbackRequests.size()) ++playbackRequests[id];
            return nullptr;
        }
        throw std::runtime_error("Resource loading unexpectedly requested sound playback");
    }
    void ReleaseSounds() override
    {
        for (unsigned id=0;id<slots.size();++id) if (slots[id].live) ReleaseSound(id);
    }
    void ReleaseChannels() override {}
    void Flush() override {}
    void SetCooperativeWindow(NativeWindowHandle) override {}
    void StopAllSounds() override {}
    int GetFreeSoundId() override
    {
        for (unsigned id=0;id<slots.size();++id) if (!slots[id].live) return int(id);
        return -1;
    }
    int GetNumSounds() override
    {
        return int(std::count_if(slots.begin(),slots.end(),[](const auto& slot){return slot.live;}));
    }
};

void FrameDivisionSampleRuntime()
{
    GeneralReanimation animation;

    animation.mFrameCount=9;
    animation.mFramePeriodNs=17'000'003;
    constexpr std::int64_t base=9'000'000'000;
    unsigned int checked=0;
    for(int kind=0;kind<6;++kind) {
        animation.mLoopType=static_cast<ReanimLoopType>(kind);
        const bool full=kind==1 || kind==4 || kind==5;
        const int intervals=full?9:8;
        animation.mPeriodNs=animation.mFramePeriodNs*intervals;
        const auto q=animation.mFramePeriodNs;
        const bool looping=kind<2;
        for(float rate:{-30.0f,0.0f,30.0f}) for(int cached:{0,1,intervals-1,intervals})
            for(std::int64_t age:{0LL,1LL,q/2,q-1}) {
                const bool reverse=rate<0;
                if(age && ((reverse && cached==0) || (!reverse && cached==intervals))) continue;
                animation.mAnimRate=rate;animation.mCurrentFrame=cached;
                animation.mStartTimeNs=base-age;animation.mFrameAgeNs = (base) - animation.mStartTimeNs;
                for(std::int64_t delta:{-3*animation.mPeriodNs-7,-q-1,-q,-1LL,0LL,1LL,q-1,q,q+1,2*q,3*animation.mPeriodNs+7})
                    for(std::int64_t offset:{-1LL,0LL,1LL}) {
                        const auto now=base+delta;
                        auto phase=std::int64_t(cached)*q;
                        std::int64_t cycles=0;
                        const auto sampleAge=(rate==0?base:now+offset)-animation.mStartTimeNs;
                        ReanimClock::Advance(phase,cycles,animation.mPeriodNs,reverse?-1:1,sampleAge);
                        ReanimFramePosition expected;
                        if(!looping && cycles) expected={0,cycles>0?intervals:0,0};
                        else {
                            const auto frame=phase/q,remainder=phase%q;
                            expected={cycles,int(frame+(reverse && remainder!=0)),
                                reverse && remainder!=0?q-remainder:remainder};
                        }
                        const auto actual=animation.SampleFrameAt(now,offset);
                        Require(actual.frame==expected.frame && actual.ageNs==expected.ageNs && actual.cycles==expected.cycles,
                            "Division frame sample changed reverse/hold/endpoint/offset semantics");
                        ++checked;
                    }
            }
    }
    std::cout<<"PASS division frame samples: "<<checked<<" exact forward/reverse/stopped, loop/hold/endpoint and retrospective/offset queries\n";
    unsigned int heldChecks=0;
    for (const auto kind : {REANIM_PLAY_ONCE_AND_HOLD,REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD})
        for (const float rate : {-30.0f,0.0f,30.0f})
    {
        GeneralReanimation held;
        held.mFrameCount=9;held.mLoopType=kind;held.mAnimRate=rate;
        held.mFramePeriodNs=17'000'003;
        const int intervals=kind==REANIM_PLAY_ONCE_AND_HOLD?8:9;
        held.mPeriodNs=held.mFramePeriodNs*intervals;
        held.Seek(rate<0?1:0,1);
        if (rate!=0) held.Advance(held.mPeriodNs*3+7);
        else held.Seek(1,1);
        const auto endpoint=rate<0?0:held.mPeriodNs;
        for (int i=0;i<256;++i)
        {
            held.Advance((i%3==0?133'333'333:1'234'567)+i);
            Require(held.SamplePlayback().phaseNs==endpoint &&
                held.mLastFrameNs==endpoint && held.mStartTimeNs==(held.mStartTimeNs + held.mFrameAgeNs) &&
                held.SampleFrameAt((held.mStartTimeNs + held.mFrameAgeNs)).ageNs==0,
                "Held endpoint accumulated age beyond its animation period");
            Require(held.TimedEventCount(1,2)==0 && held.TimedEventCount(1,1)==0,
                "Held endpoint emitted a repeated animation event");
            std::array<unsigned char,72> state{};
            V7SaveSchema::Write(state,4,held.mStartTimeNs,8);
            V7SaveSchema::Write(state,12,held.mCurrentFrame,4);
            V7SaveSchema::Write(state,16,held.mFramePeriodNs,8);
            V7SaveSchema::Write(state,24,held.mPeriodNs,8);
            V7SaveSchema::Write(state,40,held.mLastFrameNs,8);
            V7SaveSchema::Write(state,56,held.mHasLastFrame,1);
            V7SaveSchema::Write(state,64,held.mFrameAgeNs,8);
            V7SaveSchema::Validate(LevelSaveFormat::RecordKind::Reanimation,state);
            ++heldChecks;
        }

    }
    std::cout<<"PASS held endpoint cache/save: "<<heldChecks
        <<" forward/reverse/stopped samples, repeated updates and no duplicate events\n";

}

void CheckAnimationRanges()
{
    for (unsigned type = 0; type < GeneratedDefinitions::ActiveReanimatorCount; ++type)
    {
        GeneralReanimation animation;
        animation.mReanimationType = static_cast<ReanimationType>(type);
        const auto& tracks = animation.Definition()->mTracks;
        const auto& root = animation.Definition()->mRootMotion;
        const int frameCount = tracks.frameCount;
        Require(root.x && root.start >= 0 && root.end <= frameCount, "Invalid root timeline");
        if (!animation.HasRootMotion())
        {
            animation.mFrameCount = frameCount;
            Require(std::all_of(root.x, root.x + frameCount, [](float x) { return x == 0; }) &&
                animation.RootMotion() == 0 && animation.RootMotionClamped(1, 50) == 0,
                "Stationary definition must have a zero root curve");
        }
        for (int index = 0; index < tracks.count; ++index)
        {
            const auto id = tracks.tracks[index].mTrackId;
            const auto* first = std::find_if(tracks.tracks, tracks.tracks + index,
                [id](const auto& track) { return track.mTrackId == id; });
            if (first != tracks.tracks + index) continue;

            Require(animation.FindTrackIndex(id) == index, "Wrong first drawable track");
        }
    }
    constexpr auto sleep = ReanimActions::SunShroom::anim_sleep;
    constexpr auto blink = ReanimActions::Tanglekelp::anim_blink;
    static_assert(sleep.start == 17 && sleep.count == 10);
    static_assert(blink.start == 0 && blink.count == 5);
    GeneralReanimation lookup;
    lookup.mReanimationType = REANIM_ZOMBIE_NEWSPAPER;
    constexpr auto gaspRange = ReanimActions::Zombie_paper::anim_gasp;
    Require(gaspRange.start == 132 && gaspRange.count == 13 && !lookup.TrackExists(ReanimTrackId::anim_gasp),
        "Newspaper gasp must use a standalone range");
    const int gasp = 0;
    ReanimatorTransform keys[2];
    keys[1].mFrame = 0;
    std::vector<ReanimatorTrack> tracks(gasp + 1);
    tracks[gasp].mTrackId = ReanimTrackId::anim_gasp;
    ReanimatorDefinition definition;
    definition.mTracks = {tracks.data(), gasp + 1, 2, keys};
    GeneralReanimation custom;
    custom.mReanimationType = lookup.mReanimationType;
    custom.ReanimationInitialize(0, 0, &definition, 0);
    custom.SetFramesForLayerIndex(custom.FindTrackIndex(ReanimTrackId::anim_gasp));
    Require(custom.mFrameStart == 1 && custom.mFrameCount == 1,
        "Custom animation used the static playback range");
    // A valid range for another definition can address past this two-frame
    // timeline. Reject it before changing the current pose or starting a blend.
    const auto generation = custom.mPlaybackGeneration;
    const auto rate = custom.mAnimRate;
    try
    {
        custom.PlayReanim(gaspRange, REANIM_PLAY_ONCE_AND_HOLD, 200ms, 5.0f);
        Require(false, "Out-of-range action accepted");
    }
    catch (const std::out_of_range&) {}
    Require(custom.mPlaybackGeneration == generation && custom.mAnimRate == rate &&
        custom.mFrameStart == 1 && custom.mFrameCount == 1 && !custom.ReadTrack(0).mBlendEndTimeNs,
        "Rejected action changed live playback");
    try
    {
        custom.SetBasePoseFromAnim({2, 1});
        Require(false, "Out-of-range attachment base accepted");
    }
    catch (const std::out_of_range&) {}
    Require(custom.mFrameBasePose == -1, "Rejected base pose changed the attachment basis");
    std::cout << "PASS animation ranges and duplicate track priority\n";
}

void CheckTransformBindings()
{
    ReanimatorTrack track;
    ReanimatorTransform keys[2];
    keys[0].mFrame = 3;
    keys[0].mImageSlot = UINT16_MAX;
    keys[1].mFrame = 4;
    keys[1].mTransX = 8;
    keys[1].mImageSlot = 5;
    ReanimatorDefinition definition;
    definition.mTracks = {&track, 1, 2, keys};
    GeneralReanimation animation;
    animation.ReanimationInitialize(0, 0, &definition, 0);
    animation.ChangeLoopType(REANIM_PLAY_ONCE_AND_HOLD);
    const ReanimatorFrameTime halfway{0.5f, 0, 1};
    ReanimatorTransform pose;
    animation.GetCurrentTransform(0, &pose, &halfway);
    Require(pose.mTransX == 4 && pose.mAlpha == 1 && pose.mFrame == 3 && pose.mImageSlot == UINT16_MAX,
        "Interpolation changed the discrete cel or texture binding");
    animation.StartBlend(100ms);
    animation.Seek(1, 1);
    animation.GetCurrentTransform(0, &pose);
    Require(pose.mTransX == 0 && pose.mFrame == 4 && pose.mImageSlot == 5,
        "An active blend kept the outgoing texture");

    // Two original frames share a numeric row but only the second has a text baseline.
    Image image;
    ImageFont font(&image);
    font.mAscent = 11;
    ReanimatorFrameText labels[2] = {{}, {&font, "A"}};
    const std::uint16_t rows[] = {0, 0};
    keys[0].mImageSlot = 0;
    track.mText = labels;
    definition.mTracks.rows = rows;
    SexyTransform2D matrix;
    animation.GetTrackMatrix(0, matrix);
    Require(std::abs(matrix.m12 - 10.5f) < 0.00001f, "Shared numeric row selected the wrong caption");
    animation.Seek(0, 1);
    animation.GetTrackMatrix(0, matrix);
    Require(matrix.m12 == -0.5f, "A caption leaked into a blank frame");
}

void CheckInterruptedBlendDeadlines()
{
    constexpr std::int64_t start = 1'000'000'000;
    constexpr std::int64_t tick = 10'000'000;
    for (bool hiddenExpiresFirst : {false, true})
    {
        ReanimatorTrack tracks[2];
        ReanimatorTransform keys[4];
        for (auto& key : keys)
            key.mFrame = 0;
        keys[2].mFrame = -1;
        ReanimatorDefinition definition;
        definition.mTracks = {tracks, 2, 2, keys};
        GeneralReanimation animation;
        animation.ReanimationInitialize(0, 0, &definition, start);
        animation.ChangeLoopType(REANIM_PLAY_ONCE_AND_HOLD);
        animation.StartBlend(hiddenExpiresFirst ? 50ms : 300ms);
        animation.UpdateAt(start + tick, tick);
        animation.Seek(1000);
        animation.StartBlend(hiddenExpiresFirst ? 290ms : 40ms);

        // The second blend replaces only track 1. The hidden track keeps
        // its own deadline, including across a clock change and reload.
        const unsigned earlyIndex = hiddenExpiresFirst ? 0 : 1;
        const unsigned lateIndex = hiddenExpiresFirst ? 1 : 0;
        Require(animation.ReadTrack(earlyIndex).mBlendEndTimeNs == start + 5 * tick && animation.ReadTrack(lateIndex).mBlendEndTimeNs == start + 30 * tick,
            "An interrupted blend replaced a hidden track");
        animation.RebaseTime(2 * start + tick);
        animation.UpdateAt(2 * start + 5 * tick, 4 * tick);
        Graphics graphics(nullptr);
        Require(animation.StoredTrackCount() == 2, "Update reclaimed a blend before drawing");
        animation.Draw(&graphics);
        Require(!animation.ReadTrack(earlyIndex).mBlendEndTimeNs && animation.ReadTrack(lateIndex).mBlendEndTimeNs == 2 * start + 30 * tick,
            "The first blend deadline did not expire independently");
        animation.UpdateAt(2 * start + 30 * tick, 25 * tick);
        animation.Draw(&graphics);
        Require(animation.StoredTrackCount() == 0, "Drawing retained an expired blend");

        animation.Seek(0);
        animation.mFrameBasePose = 1;
        SexyTransform2D before, after;
        animation.GetAttachmentOverlayMatrix(1, before);
        keys[3].mTransX = 20;
        animation.GetAttachmentOverlayMatrix(1, after);
        Require(std::abs(before.m02 - after.m02 - 20.0f) < 0.001f,
            "Attachment reused stale data from an edited final-frame base pose");

        constexpr auto duration = 1ms + 7ns;
        const auto now = animation.mStartTimeNs + animation.mFrameAgeNs;
        animation.PlayReanim({0, 2}, REANIM_LOOP, duration, 12.0f);
        const auto& precise = animation.ReadTrack(1);
        Require(precise.mBlendDurationNs == 1'000'007 && precise.mBlendEndTimeNs == now + 1'000'007,
            "Animation blend lost sub-millisecond precision");
        animation.UpdateAt(now + 1'000'006, 1'000'006);
        Require(precise.mBlendEndTimeNs != 0, "Animation blend ended one nanosecond early");
        animation.UpdateAt(now + 1'000'007, 1);
        animation.SetTrackClipOverride(0, true);
        animation.Draw(&graphics);
        Require(!animation.FindTrack(1), "Expired blend-only state was not released");
        animation.Draw(&graphics);
        Require(animation.StoredTrackCount() == 1 && animation.ReadTrack(0).mIgnoreClipRect &&
            !animation.ReadTrack(0).mBlendEndTimeNs, "Repeated drawing lost a clip override");
    }
}

void ExplicitReanimationOwnerTime()
{
    CheckAnimationRanges();
    CheckTransformBindings();
    CheckInterruptedBlendDeadlines();
    auto& holder=*Effects::animations;
    struct RestoreClocks {
        ReanimationHolder& holder;
        std::int64_t visual, battle;
        ~RestoreClocks() { holder.mVisualTimeNs=visual; holder.mBattleTimeNs=battle; }
    } restore{holder,holder.mVisualTimeNs,holder.mBattleTimeNs};
    constexpr std::int64_t start=5'123'456'789;
    holder.mVisualTimeNs=900'000'000'000;
    holder.mBattleTimeNs=-800'000'000'000;
    auto* first=Effects::NewReanimationPtr(0,0,BoardDrawPlacement::BeforeBackdrop(),REANIM_PEASHOOTER,start);
    first->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(first));
    holder.mVisualTimeNs=-700'000'000'000;
    holder.mBattleTimeNs=600'000'000'000;
    auto* second=Effects::NewReanimationPtr(0,0,BoardDrawPlacement::BeforeBackdrop(),REANIM_PEASHOOTER,start);
    second->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(second));
    struct RemoveAnimations {
        ReanimationID first, second;
        ~RemoveAnimations() { Effects::RemoveReanimation(first); Effects::RemoveReanimation(second); }
    } remove{Effects::ReanimationGetID(first),Effects::ReanimationGetID(second)};
    Require((first->mStartTimeNs + first->mFrameAgeNs)==start && (second->mStartTimeNs + second->mFrameAgeNs)==start,
        "Explicit animation creation read a holder clock");
    for (auto* animation:{first,second})
        animation->PlayReanim(ReanimActions::Common::anim_idle(animation->mReanimationType),REANIM_LOOP,0ms,12);
    for (const std::int64_t elapsed:{17'123'457LL,321'987'654LL,2'345'678'901LL})
    {
        const auto previous=first->SamplePlayback().phaseNs;
        holder.mVisualTimeNs+=37'000'000'000;
        holder.mBattleTimeNs-=41'000'000'000;
        Require(first->SamplePlayback().phaseNs==previous,
            "Changing a holder clock changed an unadvanced animation query");
        first->UpdateAt(start+elapsed, Sexy::gUpdateIntervalNs);
        holder.mVisualTimeNs=-holder.mVisualTimeNs;
        holder.mBattleTimeNs=-holder.mBattleTimeNs;
        second->UpdateAt(start+elapsed, Sexy::gUpdateIntervalNs);
        ReanimatorFrameTime a{}, b{};
        first->GetFrameTime(&a); second->GetFrameTime(&b);
        Require(first->SamplePlayback().phaseNs==second->SamplePlayback().phaseNs &&
            a.mAnimFrameBeforeInt==b.mAnimFrameBeforeInt && a.mFraction==b.mFraction,
            "Supplied animation time produced holder-dependent phases or frame queries");
    }
    constexpr auto prepared=start+2'567'890'123;
    first->PrepareTimeAt(prepared);
    const auto preparedPhase=first->SamplePlayback().phaseNs;
    holder.mVisualTimeNs=1'234'567'890'123;
    first->ApplyRate(7.5f);
    second->PrepareTimeAt(prepared);
    holder.mVisualTimeNs=-1'234'567'890'123;
    second->ApplyRate(7.5f);
    Require((first->mStartTimeNs + first->mFrameAgeNs)==prepared && (second->mStartTimeNs + second->mFrameAgeNs)==prepared &&
        first->SamplePlayback().phaseNs==second->SamplePlayback().phaseNs && preparedPhase>0,
        "Rate mutation did not use the prepared owner time");
    first->Seek(1,3);
    holder.mVisualTimeNs+=999'000'000'000;
    second->Seek(1,3);
    const auto phase=first->SamplePlayback().phaseNs;
    Require(phase==first->mPeriodNs/3 && second->SamplePlayback().phaseNs==phase &&
        (first->mStartTimeNs + first->mFrameAgeNs)==prepared && (second->mStartTimeNs + second->mFrameAgeNs)==prepared,
        "Seek rebound playback to a holder clock instead of prepared owner time");
    constexpr std::int64_t destination=90'123'456'789;
    first->RebaseTime(destination);
    Require((first->mStartTimeNs + first->mFrameAgeNs)==destination && first->SamplePlayback().phaseNs==phase,
        "Switching clock domains changed the animation phase");
    constexpr std::int64_t delta=123'456'789;
    first->UpdateAt(destination+delta, Sexy::gUpdateIntervalNs);
    second->UpdateAt(prepared+delta, Sexy::gUpdateIntervalNs);
    Require(first->SamplePlayback().phaseNs==second->SamplePlayback().phaseNs,
        "Clock switching changed subsequent advancement");
    const auto switchedPhase=first->SamplePlayback().phaseNs;
    first->RebaseTime(-7'654'321'987);
    Require(first->SamplePlayback().phaseNs==switchedPhase,
        "Switching back to a differently based visual clock changed phase");
    // v5 blend time is an absolute owner-clock deadline, not a per-step
    // counter. Repeated draws/updates at one time cannot consume it twice.
    first->StartBlend(250ms);
    int blendTrack=-1;
    for(int i=0;i<first->Definition()->mTracks.count;++i)
        if(first->ReadTrack(i).mBlendEndTimeNs!=0){blendTrack=i;break;}
    Require(blendTrack>=0,"Blend fixture has no visible track");
    auto& blend=first->ReadTrack(blendTrack);
    Require(blend.mBlendDurationNs==250'000'000,"Blend duration is not nanoseconds");
    const auto blendStart=(first->mStartTimeNs + first->mFrameAgeNs),blendEnd=blend.mBlendEndTimeNs;
    first->UpdateAt(blendStart+60'123'456, Sexy::gUpdateIntervalNs);
    first->UpdateAt(blendStart+60'123'456, Sexy::gUpdateIntervalNs);
    Require(blend.mBlendEndTimeNs==blendEnd,"Update mutated blend deadline");
    const auto remaining=blend.mBlendEndTimeNs-(first->mStartTimeNs + first->mFrameAgeNs);
    first->RebaseTime(123'000'000'000);
    Require(blend.mBlendEndTimeNs-(first->mStartTimeNs + first->mFrameAgeNs)==remaining,
        "Rebase changed blend progress");
    first->UpdateAt((first->mStartTimeNs + first->mFrameAgeNs)+remaining, Sexy::gUpdateIntervalNs);
    Require(first->ReadTrack(blendTrack).mBlendEndTimeNs==123'000'000'000 + remaining,
        "Update unexpectedly changed a deferred blend deadline");
    first->RebaseTime(-9'000'000'000);
    Require(first->ReadTrack(blendTrack).mBlendEndTimeNs==0,"Inactive blend revived after backward rebase");
    // Interrupt a reverse blend between keys. The new blend must begin at
    // the displayed pose, including the previous transition still in flight.
    first->PlayReanim(ReanimActions::Common::anim_idle(first->mReanimationType), REANIM_LOOP, 200ms, -12.0f);
    first->Advance(43'000'000);
    const auto switchTime = first->mStartTimeNs + first->mFrameAgeNs;
    const auto tracks = first->Definition()->mTracks.count;
    std::vector<ReanimatorTransform> poses(tracks);
    for (int i = 0; i < tracks; ++i)
        first->GetCurrentTransform(i, &poses[i]);
    first->PlayReanim(ReanimActions::Common::anim_idle(first->mReanimationType), REANIM_PLAY_ONCE_AND_HOLD, 100ms, 8.0f);
    Require(first->mStartTimeNs == switchTime && first->mFrameAgeNs == 0 && first->mCurrentFrame == 0,
        "Switching from reverse playback moved the owner clock");
    for (int i = 0; i < tracks; ++i)
    {
        const auto& pose = poses[i];
        if (pose.mFrame < 0) continue;
        const auto& track = first->ReadTrack(i);
        const auto& saved = track.mBlendTransform;
        Require(track.mBlendEndTimeNs == switchTime + 100'000'000 &&
            pose.mTransX == saved.mTransX && pose.mTransY == saved.mTransY &&
            pose.mScaleX == saved.mScaleX && pose.mScaleY == saved.mScaleY &&
            pose.mSkewX == saved.mSkewX && pose.mSkewY == saved.mSkewY &&
            pose.mFrame == saved.mFrame && pose.mAlpha == saved.mAlpha && saved.mImageSlot == 0,
            "Interrupted blend did not preserve the sampled pose");
    }
    std::cout<<"PASS v5 blend deadlines: repeated updates, exact expiry, clock rebase and inactive state\n";
    std::cout<<"PASS explicit reanimation owner time: creation, prepared rate/seek, frame queries and clock switching\n";
}

void BoardlessPlantPreviewRuntime()
{
    auto& holder=*Effects::animations;
    struct RestorePreviewContext {
        Board* board;
        std::int64_t visual, battle;
        ~RestorePreviewContext() {
            UI::board=board;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{UI::board,holder.mVisualTimeNs,holder.mBattleTimeNs};
    UI::board=nullptr;
    auto& render=*App::ddInterface->mRenderInterface;
    std::unique_ptr<Image> target(render.CreateRenderImage(256,256));
    {
        GpuImageDrawScope destination(render,target.get());
        Graphics graphics(target.get());
        constexpr std::int64_t start=37'123'456'789;
        for (const auto seed:{SEED_PEASHOOTER,SEED_SUNFLOWER,SEED_MAGNETSHROOM})
        {
            holder.mVisualTimeNs=-800'000'000'000;
            holder.mBattleTimeNs=900'000'000'000;
            StandalonePlant previewStorage;
            Plant& preview = previewStorage;
            preview.mIsOnBoard=false;
            preview.PlantInitialize(start,start,start,0,0,seed,SEED_NONE);
            Require(UI::board==nullptr && !preview.mIsOnBoard,
                "Boardless preview unexpectedly acquired a Board");
            auto* body=Effects::ReanimationGet(preview.BodyReanimID());
            Require((body->mStartTimeNs + body->mFrameAgeNs)==start && !holder.IsIndependent(*body),
                "Boardless preview initialization ignored explicit visual time");
            const auto phase=body->SamplePlayback().phaseNs;
            for (const std::int64_t elapsed:{10'000'000LL,123'456'789LL,987'654'321LL})
            {
                const auto now=start+elapsed;
                holder.mVisualTimeNs+=101'000'000'000;
                holder.mBattleTimeNs-=103'000'000'000;
                preview.Update(now,now,now,0);
                preview.Draw(now,&graphics);
                if (seed==SEED_MAGNETSHROOM)
                    preview.DrawMagnetItems(now,&graphics);
                Require(UI::board==nullptr && (body->mStartTimeNs + body->mFrameAgeNs)==now &&
                    !holder.IsIndependent(*body),
                    "Boardless preview update/draw did not retain its explicit visual timeline");
            }
            Require(body->SamplePlayback().phaseNs!=phase,
                "Boardless preview pose did not advance with supplied visual time");
            for (const auto id:{preview.BodyReanimID(),preview.HeadID(0),
                preview.HeadID(1),preview.HeadID(2),preview.mBlinkReanimID,
                preview.LightID(),preview.mSleepingReanimID})
                Effects::RemoveReanimation(id);
        }
    }
    render.Flush();
    std::cout<<"PASS Boardless Plant previews: explicit visual init/update/draw including Magnet-shroom items\n";
}

void CreditsMovieOwnerClockRuntime()
{
    auto& clocks=*Effects::animations;
    PoolEffect pool;
    pool.PoolEffectInitialize();
    struct RestoreCreditsContext {
        CreditScreen* credits;
        PoolEffect* pool;
        Board* board;
        GameScenes scene;
        Rect bounds;
        std::int64_t visual, battle;
        unsigned long long interval;
        double ticks, steps;
        ~RestoreCreditsContext() {
            UI::creditScreen=credits;
            Lawn::poolEffect=pool;
            UI::board=board;
            Lawn::gameScene=scene;
            App::screenBounds=bounds;
            Effects::FreeAll();
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
            Sexy::gUpdateIntervalNs=interval;
            Sexy::gUpdateTicks=ticks;
            Sexy::gStepsPerLegacyTick=steps;
        }
    } restore{UI::creditScreen,Lawn::poolEffect,UI::board,Lawn::gameScene,App::screenBounds,
        clocks.mVisualTimeNs,clocks.mBattleTimeNs,Sexy::gUpdateIntervalNs,
        Sexy::gUpdateTicks,Sexy::gStepsPerLegacyTick};
    Lawn::poolEffect=&pool;
    UI::board=nullptr;
    Lawn::gameScene=GameScenes::SCENE_CREDIT;
    Sexy::gUpdateIntervalNs=10'000'000;
    Sexy::gUpdateTicks=1;
    Sexy::gStepsPerLegacyTick=1;
    CreditScreen credits;
    UI::creditScreen=&credits;
    credits.Resize(0,0,800,600);
    auto& render=*App::ddInterface->mRenderInterface;
    std::unique_ptr<Image> target(render.CreateRenderImage(800,600));
    const auto beforeDraw=clocks.mVisualTimeNs;
    credits.Update();
    Require(credits.mUpdateCount==0 && clocks.mVisualTimeNs==beforeDraw,
        "Credits advanced before its first loading draw");
    {
        GpuImageDrawScope destination(render,target.get());
        Graphics graphics(target.get());
        credits.Draw(&graphics);
    }
    credits.Update();
    Require(credits.mPreloaded && credits.mUpdateCount==1 &&
        credits.mCreditsReanimID!=ReanimationID::REANIMATIONID_NULL,
        "Credits first draw did not enter the original movie initialization path");
    credits.mDontSync=true;
    auto* movie=Effects::ReanimationGet(credits.mCreditsReanimID);
    const auto start=clocks.mVisualTimeNs;
    const auto firstExpected=movie->SamplePlaybackAt(start+10'000'000).phaseNs;
    credits.UpdateMovie();
    Require(clocks.mVisualTimeNs==start+10'000'000 &&
        (movie->mStartTimeNs + movie->mFrameAgeNs)==clocks.mVisualTimeNs &&
        movie->SamplePlayback().phaseNs==firstExpected,
        "First Credits movie step did not own its supplied time");
    const auto firstPhase=movie->SamplePlayback().phaseNs;
    const auto secondExpected=movie->SamplePlaybackAt(start+20'000'000).phaseNs;
    credits.UpdateMovie();
    Require(clocks.mVisualTimeNs==start+20'000'000 &&
        movie->SamplePlayback().phaseNs==secondExpected && secondExpected!=firstPhase,
        "Credits catch-up iterations reused one absolute animation timestamp");

    // Use the actual singer. The words track no longer hosts a cast.
    movie->Seek(70, movie->Definition()->mTracks.frameCount - 1);
    credits.UpdateMovie();
    auto* sunflower = credits.mCast.Find(REANIM_SUNFLOWER);
    Require(sunflower, "The opening scene failed to place its sunflower");
    credits.mBlinkCountdown.Arm(credits.mBlinkTimeNs, 0);
    credits.UpdateMovie();
    auto* blink=FindReanimAttachment(
        sunflower->ReadTrack(sunflower->FindTrackIndex(ReanimTrackId::anim_idle)).mAttachments.Get());
    Require(blink && blink->mReanimationType==REANIM_SUNFLOWER &&
        blink->mLoopType==REANIM_PLAY_ONCE_FULL_LAST_FRAME,
        "Credits blink fixture failed to attach its real one-shot animation");
    const auto blinkId=Effects::ReanimationGetID(blink);
    const auto blinkDuration=blink->mPeriodNs;
    const int blinkSteps=static_cast<int>(blinkDuration/10'000'000)+3;
    Require(blinkSteps<600,"Credits blink fixture would cross the next scheduled blink");
    for (int step=0;step<blinkSteps;++step) credits.UpdateMovie();
    Require(!Effects::ReanimationTryToGet(blinkId) && credits.mBlinkCountdown.Pending(credits.mBlinkTimeNs),
        "Credits blink countdown advanced while its attached blink remained frozen");

    credits.mCreditsPaused=true;
    const auto pausedTime=clocks.mVisualTimeNs;
    const auto pausedPhase=movie->SamplePlayback().phaseNs;
    const auto pausedBlink=credits.mBlinkCountdown.Remaining(credits.mBlinkTimeNs);
    for (int step=0;step<250;++step)
    {
        Lawn::UpdateFrames();
        credits.Update();
    }
    Require(clocks.mVisualTimeNs==pausedTime && (movie->mStartTimeNs + movie->mFrameAgeNs)==pausedTime &&
        movie->SamplePlayback().phaseNs==pausedPhase &&
        credits.mBlinkCountdown.Remaining(credits.mBlinkTimeNs)==pausedBlink,
        "Paused Credits advanced its movie clock, pose or blink schedule");
    const auto resumeExpected=movie->SamplePlaybackAt(
        pausedTime+static_cast<std::int64_t>(Sexy::gUpdateIntervalNs)).phaseNs;
    credits.mCreditsPaused=false;
    Lawn::UpdateFrames();
    credits.Update();
    Require(clocks.mVisualTimeNs==pausedTime+static_cast<std::int64_t>(Sexy::gUpdateIntervalNs) &&
        movie->SamplePlayback().phaseNs==resumeExpected,
        "Resuming Credits consumed paused wall time or double-advanced the movie step");
    Require(!Effects::ReanimationTryToGet(blinkId),
        "Completed Credits blink became continuously active after pause/resume");
    {
        GpuImageDrawScope destination(render,target.get());
        Graphics graphics(target.get());
        credits.Draw(&graphics);
    }
    render.Flush();
    std::cout<<"PASS Credits movie owner clock: distinct catch-up steps, one-shot blink, paused app updates and single-step resume\n";
    // Credits owns one ordinary PoolSparkly system, outside the global
    // particle update/draw pass. Drawing itself must not create or age it.
    for (const auto shot : {std::pair{CreditsPhase::CREDITS_MAIN1,230},
            std::pair{CreditsPhase::CREDITS_MAIN1,320},
            std::pair{CreditsPhase::CREDITS_MAIN2,95},
            std::pair{CreditsPhase::CREDITS_MAIN2,210}})
    {
        movie=credits.PlayReanim(shot.first==CreditsPhase::CREDITS_MAIN1?1:2);
        credits.mCreditsPhase=shot.first;credits.mCreditsPaused=false;
        movie->Seek(shot.second,movie->Definition()->mTracks.frameCount-1);
        for(int step=0;step<3;++step)credits.UpdateMovie(100'000'000);
        auto* sparkle=Effects::ParticleTryToGet(credits.mPoolSparklyParticleID);
        Require(sparkle&&sparkle->mIsAttachment,
            "Credits visible pool has no separately owned sparkle system");
        Require(sparkle->EmitterRosterCount()>0,"Credits sparkle system has no emitters");
        auto* emitter=sparkle->EmitterRosterEmitterAt(0);
        Require(emitter->mParticlesSpawned>0,"Credits pool sparkles did not spawn");
        const auto birth=emitter->mBirthTimeNs;const auto spawned=emitter->mParticlesSpawned;
        const auto now=clocks.mVisualTimeNs;
        credits.mCreditsPaused=true;
        for(int step=0;step<12;++step){Lawn::UpdateFrames();credits.Update();}
        Require(clocks.mVisualTimeNs==now&&emitter->mBirthTimeNs==birth&&emitter->mParticlesSpawned==spawned,
            "Paused Credits updated its pool sparkle clock");
        const auto captureSparkles=[&] {
            {GpuImageDrawScope destination(render,target.get());Graphics g(target.get());credits.Draw(&g);}
            render.Flush();return render.ReadImagePixels(*target).pixels;
        };
        const auto first=captureSparkles(),second=captureSparkles();
        Require(first==second&&emitter->mBirthTimeNs==birth&&emitter->mParticlesSpawned==spawned,
            "Credits draw created or advanced pool sparkles");
        if(shot.first==CreditsPhase::CREDITS_MAIN1&&shot.second==230) {
            const auto sparkleID = credits.mPoolSparklyParticleID;
            credits.mPoolSparklyParticleID = PARTICLECLUSTERID_NULL;
            const auto without = captureSparkles();
            credits.mPoolSparklyParticleID = sparkleID;
            const auto map = CreditsPlayback::SampleScenery(*movie).front;
            const Rect water(int(map.x)+255,279,720,159);int changed=0;
            for(int y=0;y<600;++y)for(int x=0;x<800;++x)if(first[y*800+x]!=without[y*800+x]) {
                Require(water.Contains(x,y),"Credits sparkle escaped the moving pool clip");++changed;
            }
            Require(changed>0,"Credits pool sparkles produced no visible pixels");
            Require(ImageLib::WritePNGImage("credits-pool-sparkles.png",800,600,first),"Cannot write Credits sparkle proof");
        }
        const auto retiring=credits.mPoolSparklyParticleID;
        credits.PlayReanim(1);
        Require(credits.mPoolSparklyParticleID==ParticleClusterID::PARTICLECLUSTERID_NULL&&
            !Effects::ParticleTryToGet(retiring),
            "Changing Credits shot retained its pool sparkle system");
    }
    movie=credits.PlayReanim(1);credits.mCreditsPhase=CreditsPhase::CREDITS_MAIN1;
    movie->Seek(230,movie->Definition()->mTracks.frameCount-1);credits.UpdateMovie(100'000'000);
    const auto retiredPool=credits.mPoolSparklyParticleID;
    movie->Seek(280,movie->Definition()->mTracks.frameCount-1);credits.UpdateMovie(10'000'000);
    Require(credits.mPoolSparklyParticleID==ParticleClusterID::PARTICLECLUSTERID_NULL&&
        !Effects::ParticleTryToGet(retiredPool),
        "Leaving Credits water shot retained its pool sparkles");
    movie = credits.PlayReanim(2);
    credits.mCreditsPhase = CREDITS_MAIN2;
    movie->Seek(353, movie->Definition()->mTracks.frameCount - 1);
    credits.UpdateMovie(10'000'000);
    Require(Lawn::plantDemos.Size() == 22, "Credits did not allocate the day cast");
    for (int step = 0; step < 23; ++step)
        credits.UpdateMovie(100'000'000);
    Require(Lawn::plantDemos.Size() == 44, "Credits lost a cast during the day/night transition");
    credits.PlayReanim(3);
    Require(!Lawn::plantDemos.Size(), "Credits retained plant handles across a scene change");
    std::cout<<"PASS Credits pool sparkles: four water shots, visible clipped pixels, pause, pure repeated draw and shot cleanup\n";
    std::unique_ptr<Image> wide(render.CreateRenderImage(1400,600));
    credits.mCreditsPaused=true;
    int extendedScenes=0;
    struct Scene { CreditsPhase phase; int frame; };
    for (const auto scene : {Scene{CreditsPhase::CREDITS_MAIN1,230},
            Scene{CreditsPhase::CREDITS_MAIN1,320}, Scene{CreditsPhase::CREDITS_MAIN2,50},
            Scene{CreditsPhase::CREDITS_MAIN2,95}, Scene{CreditsPhase::CREDITS_MAIN3,95},
            Scene{CreditsPhase::CREDITS_MAIN2,150},
            Scene{CreditsPhase::CREDITS_MAIN2,210}, Scene{CreditsPhase::CREDITS_MAIN3,50},
            Scene{CreditsPhase::CREDITS_MAIN3,250}, Scene{CreditsPhase::CREDITS_MAIN3,256},
            Scene{CreditsPhase::CREDITS_MAIN3,280}, Scene{CreditsPhase::CREDITS_MAIN3,299},
            Scene{CreditsPhase::CREDITS_END,1}})
    {
        Effects::FreeAll();
        movie=credits.PlayReanim(scene.phase==CreditsPhase::CREDITS_END ? 3 : int(scene.phase)+1);
        credits.mCreditsPhase=scene.phase;
        movie->Seek(scene.frame,movie->Definition()->mTracks.frameCount-1);
        credits.mCast.Update(*movie, clocks.mVisualTimeNs, Sexy::gUpdateIntervalNs);
        auto hideTrack = [&](int index) {
            auto& track = movie->EditTrack(index);
            track.mTrackColor.mAlpha = 0;
            AttachmentDie(track.mAttachments.Get());
        };
        credits.mDrawCount=10;
        const bool isolatedDisco=scene.phase==CreditsPhase::CREDITS_MAIN2 && scene.frame==150;
        if(isolatedDisco) {
            // Keep the scene timing/visibility that enables DrawDisco, while
            // removing sprites and attachments that could hide a shape change.
            credits.mCast.Clear();
            movie->mColorOverride.mAlpha = 0;
            for(int i=0;i<movie->Definition()->mTracks.count;++i)
                hideTrack(i);
        }
        App::screenBounds=Rect(0,0,800,600);
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics graphics(target.get());
            credits.Draw(&graphics);
        }
        const auto reference=render.ReadImagePixels(*target);
        if(isolatedDisco)
            Require(ImageLib::WritePNGImage("credits-disco-800.png",800,600,reference.pixels),
                "Cannot write isolated original-size disco proof");
        App::screenBounds=Rect(-300,0,1400,600);
        {
            GpuImageDrawScope destination(render,wide.get());
            Graphics graphics(wide.get());
            graphics.mTransX=300;
            const auto originalClip=graphics.mClipRect;
            credits.Draw(&graphics);
            Require(graphics.mClipRect==originalClip && graphics.mTransX==300,
                "Credits movie draw changed the caller's clip or translation");
        }
        const auto actual=render.ReadImagePixels(*wide);
        int differences=0,outsidePixels=0;
        for (int y=0;y<600;++y) for (int x=0;x<1400;++x)
        {
            const auto pixel=actual.pixels[y*1400+x];
            if (x<300 || x>=1100)
            {
                outsidePixels+=pixel!=0xff000000u;
            }
            else
            {
                const auto expected=reference.pixels[y*800+x-300];
                for (const int shift:{0,8,16,24})
                    if (std::abs(int((pixel>>shift)&255)-int((expected>>shift)&255))>4)
                    { ++differences; break; }
            }
        }
        Require(differences<1440,"Credits viewport width changed the centered movie's drawing offsets");
        if(isolatedDisco) {
            const auto visible=std::count_if(reference.pixels.begin(),reference.pixels.end(),
                [](unsigned int pixel){return (pixel&0x00ffffff)!=0;});
            Require(visible>100 && differences<16,
                "Widescreen changed isolated ground-light geometry, UVs or pixel dimensions");
            std::cout<<"PASS isolated Credits disco: 800/wide translation-only comparison, changedPixels="
                <<differences<<" visiblePixels="<<visible<<'\n';
        }
        extendedScenes+=outsidePixels>100;
        Require(ImageLib::WritePNGImage("credits-wide-"+std::to_string(int(scene.phase))+"-"+
            std::to_string(scene.frame)+".png",1400,600,actual.pixels),"Cannot write widescreen Credits proof");
        if(scene.phase==CreditsPhase::CREDITS_MAIN3 && scene.frame>=256 && scene.frame<300) {
            Require(outsidePixels==0,"Credits closing iris left the widescreen background exposed");
            if(scene.frame==280) {
                int opening=0;
                for(int y=60;y<350;++y)for(int x=580;x<850;++x)
                    opening+=(actual.pixels[y*1400+x]&0x00ffffff)!=0;
                Require(opening>100,"Extending the black iris border covered the original circular opening");
            }
        }
        if(scene.frame==95) {
            // Isolate the montage background layer. Each yard belongs inside
            // its moving white frame; comparing 800/wide alone misses spill
            // when both renders make the same composition mistake.
            credits.mCast.Clear();
            std::vector<Rect> panels;
            for(int i=0;i<movie->Definition()->mTracks.count;++i) {
                const auto id = movie->GetTrackId(i);
                if (id != ReanimTrackId::WindowRight && id != ReanimTrackId::WindowBottom &&
                    id != ReanimTrackId::WindowLeft) {
                    hideTrack(i);
                    continue;
                }
                ReanimatorTransform transform;movie->GetCurrentTransform(i,&transform);
                if(transform.mFrame<0 || !transform.mImageSlot)continue;
                const auto& region=movie->Definition()->mImageRects[transform.mImageSlot];
                panels.emplace_back(int(transform.mTransX)+300-3,int(transform.mTransY)-3,
                    region.mWidth+6,region.mHeight+6);
            }
            {GpuImageDrawScope destination(render,wide.get());Graphics graphics(wide.get());
             graphics.mTransX=300;credits.Draw(&graphics);}
            const auto montage=render.ReadImagePixels(*wide);
            int visible=0;
            for(int y=0;y<600;++y)for(int x=0;x<1400;++x) {
                const auto pixel=montage.pixels[y*1400+x];
                visible+=pixel!=0xff000000u;
                if(std::none_of(panels.begin(),panels.end(),[&](const Rect& panel){return panel.Contains(x,y);}))
                    Require(pixel==0xff000000u,"Credits montage background spilled outside its own moving frame");
            }
            Require(visible>10000,"Credits montage test hid every panel instead of composing their backgrounds");
        }
        credits.Update(); // Paused layout still follows the physical window edge.
        Require(credits.mReplayButton->mX==-290,"Credits Replay did not follow the whole-window left edge");
    }
    Require(extendedScenes>=3,"Credits backgrounds/effects are still confined to the original 800x600 frame");
    std::cout<<"PASS Credits full viewport: background extensions, isolated montage frames, full-window closing iris with unchanged circular opening, centered offsets, pool/disco and window-left Replay\n";

    // The cue changes after child updates, so movement starts on the next tick.
    for (const auto phase : {CreditsPhase::CREDITS_MAIN2, CreditsPhase::CREDITS_MAIN3})
    {
        Effects::FreeAll();
        movie = credits.PlayReanim(int(phase) + 1);
        credits.mCreditsPhase = phase;
        credits.mCreditsPaused = false;
        movie->Seek(91, movie->Definition()->mTracks.frameCount - 1);
        bool atRest = false, moved = false;
        for (int tick = 0; tick < 48; ++tick)
        {
            credits.UpdateMovie(100'000'000);
            if (auto* child = credits.mCast.Find(REANIM_CREDITS_WEARETHEUNDEAD))
            {
                const auto& text = child->ReadTrack(ReanimTracks::Credits_WeAreTheUndead::ShakyText);
                if (text.mShakeOverride == 0)
                    atRest = true;
                else if (text.mShakeX != 0 || text.mShakeY != 0)
                    moved = true;
            }
        }
        Require(atRest && moved, "Credits text never transitioned from rest to shake");
    }
}

void PottedGiftPickupRuntime(Board& board)
{
    PlayerInfo profile;
    profile.mLevel=50;
    ZenGarden garden;
    struct Restore {
        PlayerInfo* profile;
        ZenGarden* garden;
        Board* board;
        ~Restore() { Lawn::playerInfo=profile; Lawn::zenGarden=garden; UI::board=board; }
    } restore{Lawn::playerInfo,Lawn::zenGarden,UI::board};
    Lawn::playerInfo=&profile;
    Lawn::zenGarden=&garden;
    UI::board=&board;
    garden.mBoard=nullptr; // Normal combat has never entered Zen Garden.
    auto& cache=*Lawn::reanimatorCache;
    for (const auto seed:{SEED_PEASHOOTER,SEED_TANGLEKELP,SEED_FLOWERPOT})
        if (!cache.mPlantImages[seed]) cache.mPlantImages[seed]=cache.MakeCachedPlantFrame(seed,VARIATION_NORMAL);
    for (const auto variation:{VARIATION_ZEN_GARDEN,VARIATION_ZEN_GARDEN_WATER})
    {
        auto*& image=cache.mImageVariations.At(SEED_FLOWERPOT,variation);
        if (!image) { image=cache.MakeCachedPlantFrame(SEED_FLOWERPOT,variation); ++cache.mImageVariations.mCount; }
    }
    auto*& kelp=cache.mImageVariations.At(SEED_TANGLEKELP,VARIATION_AQUARIUM);
    if (!kelp) { kelp=cache.MakeCachedPlantFrame(SEED_TANGLEKELP,VARIATION_AQUARIUM); ++cache.mImageVariations.mCount; }
    auto& render=*App::ddInterface->mRenderInterface;
    std::unique_ptr<Image> target(render.CreateRenderImage(240,200));
    for (const auto kind:{PICKUP_PRESENT_PLANT,PICKUP_AWARD_PRESENT})
        for (const auto seed:{SEED_PEASHOOTER,SEED_TANGLEKELP})
        {
            Pickup gift;
            gift.PickupInitialize(&board, 60,80,kind,PICKUP_MOTION_TOSS);
            gift.GiftPlant(&board)->mSeedType=seed;
            gift.GiftPlant(&board)->mPlantAge=PLANTAGE_FULL;
            gift.GiftPlant(&board)->mDrawVariation=VARIATION_NORMAL;
            const int before=profile.mNumPottedPlants;
            gift.Collect(&board, UINT32_MAX);
            Require(gift.mIsBeingCollected && profile.mNumPottedPlants==before+1 && !garden.mBoard,
                "Gift pickup required entering Zen Garden or failed to store the plant");
            {
                GpuImageDrawScope destination(render,target.get());
                Graphics graphics(target.get());
                graphics.mColor=Color::Black;
                graphics.FillRect(0,0,240,200);
                gift.Draw(&board, &graphics, UINT32_MAX);
            }
            const auto pixels=render.ReadImagePixels(*target);
            Require(std::count_if(pixels.pixels.begin(),pixels.pixels.end(),
                [](unsigned p) { return (p&0xffffffu)!=0; })>20,
                "Collected garden gift did not draw its plant icon");
            gift.ResetTypeState(&board, PICKUP_NONE);
        }
    std::cout<<"PASS collected garden gifts: both present types, ordinary/aquatic plants, real Collect/Draw with null garden Board\n";
}

bool ParticleCacheMatchesTime(TodParticleCluster* system, std::int64_t now)
{
    const auto fraction = [now](std::int64_t birth, std::int64_t duration) {
        const auto age = ParticleLifeAgeAt(now,birth,duration);
        return age<0 ? -1.0 : double(age)/std::max<std::int64_t>(1,duration);
    };
    for (int i=0;i<system->EmitterRosterCount();++i) {
        const auto* emitter=system->EmitterRosterEmitterAt(i);
        if (emitter->mLifeFraction != fraction(emitter->mBirthTimeNs,emitter->mSystemDurationNs)) return false;
        for (int j=0;j<emitter->ParticleRosterCount();++j) {
            const auto* particle=emitter->ParticleRosterParticleAt(j);
            if (particle->mLifeFraction != fraction(particle->mBirthTimeNs,particle->mParticleDurationNs)) return false;
        }
    }
    return true;
}

void SurvivalOwnerClockRuntime(int hz)
{
    auto& holder=*Effects::animations;
    // Burning a real zombie also rolls loot, even in a clock-only scenario.
    ZenGarden garden;
    struct Restore {
        Board* board;
        ZenGarden* garden;
        GameMode mode;
        GameScenes scene;
        std::int64_t visual, battle;
        std::uint64_t interval=Sexy::gUpdateIntervalNs;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        ~Restore() {
            UI::board=board; Lawn::zenGarden=garden; Lawn::gameMode=mode; Lawn::gameScene=scene;
            auto& holder=*Effects::animations;
            holder.mVisualTimeNs=visual; holder.mBattleTimeNs=battle;
            Sexy::gUpdateIntervalNs=interval; Sexy::gUpdateTicks=ticks; Sexy::gStepsPerLegacyTick=steps;
        }
    } restore{UI::board,Lawn::zenGarden,Lawn::gameMode,Lawn::gameScene,holder.mVisualTimeNs,holder.mBattleTimeNs};
    Lawn::zenGarden=&garden;
    Lawn::gameMode=GAMEMODE_SURVIVAL_ENDLESS_STAGE_3;
    Lawn::gameScene=SCENE_PLAYING;
    ScopedBoard board;
    UI::board=&board;
    for (const auto& cloud : board.mChallenge->mCloudsCounter)
        Require(cloud.mEndNs == 0, "A fresh survival save inherited a Wisdom Tree cloud deadline");
    board.mLevelTimeNs=123'456'000'000;
    holder.mBattleTimeNs=static_cast<std::int64_t>(board.mLevelTimeNs);
    holder.mVisualTimeNs=987'654'000'000;
    board.mNumWaves=20;
    board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (100000) * 10'000'000LL;
    board.mSunCountDown.Arm(board.mFieldTimeNs, 100000);
    auto* plant=board.NewPlant(2,2,SEED_PEASHOOTER,SEED_NONE);
    auto* body=Effects::ReanimationGet(plant->BodyReanimID());
    auto battleTime=board.mLevelTimeNs;
    auto phase=body->SamplePlayback().phaseNs;
    auto deadline=plant->NextLaunchTimeNs();
    board.mNextSurvivalStageCounter.Arm(board.mEndSequenceTimeNs, 500);
    const auto step=1'000'000'000ULL/hz;
    Sexy::gUpdateIntervalNs=step;
    Sexy::gUpdateTicks=100.0/hz;
    Sexy::gStepsPerLegacyTick=hz/100.0;
    for (int frame=0;frame<30;++frame) {
        holder.mVisualTimeNs+=step;
        board.Update();
    }
    Require(board.mLevelTimeNs==battleTime+30*step && holder.mBattleTimeNs==static_cast<std::int64_t>(battleTime+30*step) &&
        body->SamplePlayback().phaseNs!=phase &&
        board.mNextSurvivalStageCounter.Remaining(board.mEndSequenceTimeNs)==5'000'000'000LL-30*static_cast<std::int64_t>(step),
        "Survival round-end wait froze battle time/animation or failed to advance its countdown");
    board.mNextSurvivalStageCounter.Arm(board.mEndSequenceTimeNs, 0);
    auto* victim = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
    victim->ApplyBurn(holder.mBattleTimeNs, holder.mVisualTimeNs, holder.mBattleTimeNs);
    auto remainsId = ReanimationID::REANIMATIONID_NULL;
    holder.ForEachIndependent([&](unsigned, Reanimation& animation) {
        if (animation.mReanimationType == REANIM_ZOMBIE_CHARRED)
            remainsId = Effects::ReanimationGetID(&animation);
    });
    const auto remainsAt = [&](std::int64_t time) {
        auto* remains = Effects::ReanimationTryToGet(remainsId);
        return remains && remains->mStartTimeNs + remains->mFrameAgeNs == time;
    };
    Require(remainsAt(holder.mVisualTimeNs), "Burn did not start at the visual timestamp");
    auto* retainedSun = board.AddPickup(200, 150, PICKUP_SUN, PICKUP_MOTION_TOSS);
    const auto born = static_cast<std::int64_t>(board.mLevelTimeNs);
    retainedSun->mDisappearStartTimeNs = born - 150'000'000;
    retainedSun->mFadeEndTimeNs = born + 100'000'000;
    const auto pausedAt = holder.mVisualTimeNs;
    board.Pause(true);
    holder.mVisualTimeNs += step;
    board.Update();
    Require(remainsAt(pausedAt), "Paused board advanced the charred zombie");
    board.Pause(false);
    board.mChallenge->mSurvivalStage=1;
    Lawn::gameScene=SCENE_LEVEL_INTRO;
    board.mDrawCount=0; // Keep the real cutscene from starting the chooser in this hidden fixture.
    battleTime=board.mLevelTimeNs;
    deadline=plant->NextLaunchTimeNs();
    phase=body->SamplePlayback().phaseNs;
    // Retail stops immediately on the PLAYING -> LEVEL_INTRO transition,
    // before the camera moves. Verify the stationary and scrolling portions.
    for (const int introTime : {0,1490,1500,3500}) {
        board.mCutScene->mCutsceneTimeNs=std::int64_t(introTime) * 1'000'000;
        holder.mVisualTimeNs+=step;
        board.Update();
        Require(board.mLevelTimeNs==battleTime &&
            holder.mBattleTimeNs==static_cast<std::int64_t>(battleTime),
            "Survival intro advanced Board time before/during camera movement");
        Require(retainedSun->mBirthTimeNs == born &&
            retainedSun->mDisappearStartTimeNs == born - 150'000'000 &&
            retainedSun->mFadeEndTimeNs == born + 100'000'000,
            "Visual time moved pickup deadlines during pause or repick");
        Require(remainsAt(holder.mVisualTimeNs), "Charred zombie froze with retained actors during repick");
        Require(body->SamplePlayback().phaseNs==phase,
            "Survival intro advanced retained animation before camera movement");
        Require(plant->NextLaunchTimeNs()==deadline,
            "Survival intro changed the inactive plant attack deadline");
    }
    board.FreePickup(BoardState::pickups.IndexOf(retainedSun));
    Require(!BoardState::zombies.HasPending(), "Repick still has a pending burned actor");
    const auto actorCount = BoardState::zombies.Size();
    const auto streetCount = Lawn::zombieDemos.Size();
    const auto rowZeroCount = board.ZombieRowRangeSize(0, 0);
    board.mCutScene->PlaceAZombie(ZOMBIE_NORMAL, 1, 2);
    board.mCutScene->PlaceAZombie(ZOMBIE_BUNGEE, 2, 2);
    Require(board.ZombieRowRangeSize(0, 0) == rowZeroCount, "New street previews entered battle row zero");
    Require(board.RebuildZombieRowBucket() && board.ZombieRowRangeSize(0, 0) == rowZeroCount,
            "Restored street previews entered battle row zero");
    Require(BoardState::zombies.Size() == actorCount && Lawn::zombieDemos.Size() == streetCount + 2,
        "Street previews allocated battle actors");
    const auto& preview = Lawn::zombieDemos[streetCount];
    const auto streetBodyID = preview.mBodyReanimID;
    auto* previewBody=Effects::ReanimationGet(streetBodyID);
    Require(!holder.IsIndependent(*previewBody) &&
        (previewBody->mStartTimeNs + previewBody->mFrameAgeNs)==holder.mVisualTimeNs,
        "Street preview was created in the battle epoch");
    const auto previewPhase=previewBody->SamplePlayback().phaseNs;
    TodParticleCluster* cutsceneParticle=nullptr;
    std::int64_t cutsceneParticleBirth=0;
    auto* gate = board.AddGridItem(GRIDITEM_PORTAL_CIRCLE, 2, 2);
    Require(gate, "Cannot register portal for the owner clock test");
    auto& portal = *gate;
    portal.OpenPortal(board);
    Effects::ReanimationGet(portal.mGridItemReanimID)->mLoopCount=1;
    Require(!portal.UpdatePortal(board), "Open portal requested retirement");
    auto* portalParticle=Effects::ParticleGet(portal.mGridItemParticleID);
    const auto portalParticleBirth=portalParticle->EmitterRosterEmitterAt(0)->mBirthTimeNs;
    Require(portalParticleBirth==static_cast<std::int64_t>(battleTime) && !portalParticle->mIsAttachment,
        "Portal particle did not use the battle clock");
    for (int frame=0;frame<30;++frame) {
        // PeaSplat lives 200 ms; create it late enough to remain alive at every tested rate.
        if (frame==20) {
            cutsceneParticle=Effects::ParticleTryToGet(board.mCutScene->AddVisualParticle(0,0,BoardDrawPlacement::BeforeBackdrop(),PARTICLE_PEA_SPLAT));
            cutsceneParticleBirth=cutsceneParticle->EmitterRosterEmitterAt(0)->mBirthTimeNs;
            Require(cutsceneParticleBirth==holder.mVisualTimeNs && cutsceneParticle->mIsAttachment &&
                std::find(board.mCutScene->mVisualParticleIDs.begin(),board.mCutScene->mVisualParticleIDs.end(),
                    cutsceneParticle->ID())!=board.mCutScene->mVisualParticleIDs.end(),
                "Cutscene particle did not register with its visual owner");
        }
        holder.mVisualTimeNs+=step;
        board.Update();
    }
    Require(board.mLevelTimeNs==battleTime, "Repick advanced Board time during camera movement");
    Require(!holder.IsIndependent(*body),
        "Repick rebound retained actors to visual time");
    Require(body->SamplePlayback().phaseNs==phase, "Repick advanced retained animation phase");
    Require(plant->NextLaunchTimeNs()==deadline, "Repick changed the plant launch deadline");
    Require(!holder.IsIndependent(*previewBody) &&
        (previewBody->mStartTimeNs + previewBody->mFrameAgeNs)==holder.mVisualTimeNs &&
        previewBody->SamplePlayback().phaseNs!=previewPhase,
        "Street preview did not consume the Board-supplied visual time");
    Require(ParticleCacheMatchesTime(cutsceneParticle, holder.mVisualTimeNs) &&
        cutsceneParticle->EmitterRosterEmitterAt(0)->mBirthTimeNs==cutsceneParticleBirth,
        "Cutscene particle froze with the held Board clock or changed its visual birth");
    Require(ParticleCacheMatchesTime(portalParticle, static_cast<std::int64_t>(battleTime)) &&
        portalParticle->EmitterRosterEmitterAt(0)->mBirthTimeNs==portalParticleBirth,
        "Portal particle aged while Board time was held");
    auto* particle=Effects::ParticleTryToGet(Effects::AddTodParticle(0,0,BoardDrawPlacement::BeforeBackdrop(),PARTICLE_PEA_SPLAT,
        static_cast<std::int64_t>(battleTime), 0, ParticleOwner::Object));
    auto* visualParticle=Effects::ParticleTryToGet(Effects::AddTodParticle(0,0,BoardDrawPlacement::BeforeBackdrop(),PARTICLE_PEA_SPLAT,
        holder.mVisualTimeNs, 0, ParticleOwner::Object));
    Require(ParticleCacheMatchesTime(particle, static_cast<std::int64_t>(battleTime)) &&
        particle->EmitterRosterEmitterAt(0)->mBirthTimeNs==static_cast<std::int64_t>(battleTime),
        "Battle particle creation did not use the Board clock");
    const auto particleBirth=particle->EmitterRosterEmitterAt(0)->mBirthTimeNs;
    auto* boardParticle=Effects::ParticleTryToGet(Effects::AddTodParticle(0,0,BoardDrawPlacement::BeforeBackdrop(),PARTICLE_PEA_SPLAT,
        static_cast<std::int64_t>(battleTime)));
    const auto visualParticleBirth=visualParticle->EmitterRosterEmitterAt(0)->mBirthTimeNs;
    AttachmentRef attachment;
    LinkParticle(attachment,particle->ID(),0,0);
    holder.mVisualTimeNs+=step;
    Effects::UpdateAt(holder.mVisualTimeNs, static_cast<std::int64_t>(battleTime), static_cast<std::int64_t>(battleTime), Sexy::gUpdateIntervalNs, 0, 0);
    AttachmentUpdateAndMoveAt(attachment.Get(), 0, 0, static_cast<std::int64_t>(battleTime), Sexy::gUpdateIntervalNs);
    Require(!visualParticle->Update(step,holder.mVisualTimeNs,holder.mVisualTimeNs-step), "Visual particle expired early");
    Require(ParticleCacheMatchesTime(particle, static_cast<std::int64_t>(battleTime)) &&
        particle->EmitterRosterEmitterAt(0)->mBirthTimeNs==particleBirth &&
        ParticleCacheMatchesTime(boardParticle, static_cast<std::int64_t>(battleTime)) &&
        static_cast<std::int64_t>(battleTime)-particleBirth==0 &&
        holder.mVisualTimeNs-visualParticleBirth==static_cast<std::int64_t>(step) &&
        ParticleCacheMatchesTime(visualParticle, holder.mVisualTimeNs),
        "Battle particle birth or attachment update consumed the visual epoch");
    AttachmentDie(attachment.Get());
    visualParticle->mParticleHolder->FreeParticleCluster(visualParticle->ID());
    boardParticle->mParticleHolder->FreeParticleCluster(boardParticle->ID());
    // An almanac can open over the chooser and outlive the street.
    Lawn::ZombieDemoHandle portrait;
    portrait.emplace(ZOMBIE_NORMAL, holder.mVisualTimeNs);
    const auto portraitID = portrait->mBodyReanimID;
    board.RemoveCutsceneZombies();
    Require(Lawn::zombieDemos.Size() == 1 && !holder.Find(streetBodyID) && holder.Find(portraitID),
        "Street cleanup crossed into the almanac or retained a preview");
    const auto portraitPhase = holder.Find(portraitID)->SamplePlayback().phaseNs;
    holder.mVisualTimeNs += step;
    Lawn::UpdateStreetZombies();
    Require(holder.Find(portraitID)->SamplePlayback().phaseNs == portraitPhase,
        "Street update drove the almanac portrait");
    portrait.reset();
    Require(!Lawn::zombieDemos.Size() && !holder.Find(portraitID), "Almanac portrait leaked");
    Lawn::gameScene=SCENE_PLAYING;
    holder.mVisualTimeNs+=step;
    board.Update();
    Require(board.mLevelTimeNs==battleTime+step && !holder.IsIndependent(*body) &&
        (body->mStartTimeNs + body->mFrameAgeNs)==static_cast<std::int64_t>(board.mLevelTimeNs) &&
        body->SamplePlayback().phaseNs!=phase,
        "Resuming survival did not advance exactly one battle step");
    Require(ParticleCacheMatchesTime(portalParticle, static_cast<std::int64_t>(board.mLevelTimeNs)) &&
        portalParticle->EmitterRosterEmitterAt(0)->mBirthTimeNs==portalParticleBirth,
        "Portal particle did not resume with its grid item");
    const auto oldPortal = portal.mGridItemParticleID;
    board.FreeGridItem(BoardState::gridItems.IndexOf(gate));
    Require(!Effects::ParticleTryToGet(oldPortal), "Freeing portal did not release its emitters");
    std::cout<<"PASS survival owner clocks "<<hz<<" Hz: intermission, immediate intro freeze, pre-pan/scroll, retained actors, visual preview/effects and resume\n";
}

void PoolSparkleOwnerClockRuntime(int hz)
{
    auto& holder=*Effects::animations;
    struct Restore {
        Board* board;
        PoolEffect* pool;
        GameMode mode;
        GameScenes scene;
        std::int64_t visual, battle;
        std::uint64_t interval=Sexy::gUpdateIntervalNs;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        ~Restore() {
            UI::board=board; Lawn::poolEffect=pool; Lawn::gameMode=mode; Lawn::gameScene=scene;
            auto& holder=*Effects::animations;
            holder.mVisualTimeNs=visual; holder.mBattleTimeNs=battle;
            Sexy::gUpdateIntervalNs=interval; Sexy::gUpdateTicks=ticks; Sexy::gStepsPerLegacyTick=steps;
        }
    } restore{UI::board,Lawn::poolEffect,Lawn::gameMode,Lawn::gameScene,holder.mVisualTimeNs,holder.mBattleTimeNs};
    Lawn::gameMode=GAMEMODE_SURVIVAL_ENDLESS_STAGE_3;
    Lawn::gameScene=SCENE_LEVEL_INTRO;
    PoolEffect pool;
    pool.PoolEffectInitialize();
    Lawn::poolEffect=&pool;
    ScopedBoard board;
    // These focused fixtures skip InitLevel; initialize its ice rows explicitly
    // rather than interpreting recycled Board storage as an active ice trail.
    for (int row=0;row<MAX_GRID_SIZE_Y;++row) {
        board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);
        board.mIceMinX[row]=BOARD_ICE_START;
        board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
    }
    UI::board=&board;
    board.mBackground=BACKGROUND_3_POOL;
    board.mDrawCount=0; // Keep the chooser UI out of this owner-clock fixture.
    holder.mVisualTimeNs=900'000'000'000;
    holder.mBattleTimeNs=0;
    const auto step=1'000'000'000ULL/hz;
    Sexy::gUpdateIntervalNs=step;
    Sexy::gUpdateTicks=100.0/hz;
    Sexy::gStepsPerLegacyTick=hz/100.0;
    board.mNumWaves=20;
    board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (1'000'000) * 10'000'000LL;
    // This fixture constructs Board without InitLevel/InitZombieWaves. Seed all
    // scheduler inputs explicitly; recycled heap contents must not spawn a wave.
    board.mZombieWaveCountdownDurationNs = board.mNextZombieWaveTimeNs - static_cast<long long>(board.mLevelTimeNs);
    board.mCurrentWave=0;
    board.mHugeWaveCueLimitNs=0;
    board.mRiseFromGraveCounter.Arm(board.mFieldTimeNs, 0);
    board.mZombieHealthToNextWave=-1;
    board.mSunCountDown.Arm(board.mFieldTimeNs, 1'000'000);
    for (int row=0;row<MAX_GRID_SIZE_Y;++row) {
        board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);
        board.mIceMinX[row]=0;
    }
    // The first new-level intro owns the water on Visual, even before the
    // first draw. Its Board clock stays zero throughout the initial pan/chooser.
    board.Update();
    auto* sparkle=Effects::ParticleTryToGet(board.mPoolSparklyParticleID);
    const auto sampleTime = [&] { return board.mPoolIntroVisual && Lawn::gameScene==SCENE_LEVEL_INTRO && !board.mCutScene->IsSurvivalRepick()
        ? holder.mVisualTimeNs : static_cast<std::int64_t>(board.mLevelTimeNs); };
    Require(sparkle && ParticleCacheMatchesTime(sparkle,holder.mVisualTimeNs) && board.mLevelTimeNs==0,
        "Initial intro failed to bind pool sparkles to supplied Visual time");
    auto* emitter=sparkle->EmitterRosterEmitterAt(0);
    const auto birth=emitter->mBirthTimeNs;
    board.FreezeEffectsForCutscene(true);
    Require(!sparkle->mDontUpdate,"Initial intro incorrectly froze its Visual pool sparkles");
    for (int frame=0;frame<hz/2;++frame) {
        holder.mVisualTimeNs+=step;
        board.Update();
    }
    int introLive=0;
    for (int i=0;i<sparkle->EmitterRosterCount();++i)
        introLive+=sparkle->EmitterRosterEmitterAt(i)->ParticleRosterCount();
    Require(introLive>0 && board.mLevelTimeNs==0 &&
        ParticleCacheMatchesTime(sparkle,holder.mVisualTimeNs) && emitter->mBirthTimeNs==birth &&
        pool.mSampleTimeNs-pool.mBirthTimeNs>0,
        "New-level intro water did not animate on supplied Visual time");
    const auto introAge=sampleTime()-emitter->mBirthTimeNs;
    const auto introWaterAge=pool.mSampleTimeNs-pool.mBirthTimeNs;
    board.mPaused=true;
    holder.mVisualTimeNs+=3'000'000'000;
    board.Update();
    Require(sampleTime()-emitter->mBirthTimeNs==introAge &&
        pool.mSampleTimeNs-pool.mBirthTimeNs==introWaterAge,
        "Paused new-level intro advanced water ages");
    board.mPaused=false;
    Lawn::gameScene=SCENE_PLAYING;
    holder.mVisualTimeNs+=step;
    board.Update();
    Require(!board.mPoolIntroVisual && board.mLevelTimeNs==step &&
        sampleTime()-emitter->mBirthTimeNs==introAge+step &&
        pool.mSampleTimeNs-pool.mBirthTimeNs==introWaterAge+step,
        "First battle update lost the intro phase or inherited a Visual-clock gap");
    for (int frame=0;frame<hz/2;++frame) {
        holder.mVisualTimeNs+=step;
        board.Update();
    }
    int live=0;
    for (int i=0;i<sparkle->EmitterRosterCount();++i)
        live+=sparkle->EmitterRosterEmitterAt(i)->ParticleRosterCount();
    Require(live>0 && ParticleCacheMatchesTime(sparkle,static_cast<std::int64_t>(board.mLevelTimeNs)),
        "Combat pool sparkles did not consume Board time");
    const auto age=sampleTime()-emitter->mBirthTimeNs;
    const auto waterAge=pool.mSampleTimeNs-pool.mBirthTimeNs;
    board.mPaused=true;
    holder.mVisualTimeNs+=10'000'000'000;
    board.Update();
    Require(sampleTime()-emitter->mBirthTimeNs==age &&
        pool.mSampleTimeNs-pool.mBirthTimeNs==waterAge,
        "Paused water consumed advancing Visual time");
    board.mPaused=false;
    holder.mVisualTimeNs+=step;board.Update();
    Require(sampleTime()-emitter->mBirthTimeNs==age+step &&
        pool.mSampleTimeNs-pool.mBirthTimeNs==waterAge+step,
        "Water resume caught up paused Visual time");
    // Exercise actual IceZombies, not a fixture-only write to mDontUpdate.
    StandalonePlant iceStorage;
    Plant& ice = iceStorage;
    ice.IceZombies(board.mLevelTimeNs,holder.mVisualTimeNs,board.mLevelTimeNs);
    Require(sparkle->mDontUpdate && board.mIceTrapCounter.Pending(board.mFieldTimeNs),
        "Ice-shroom did not freeze pool sparkle like GOTY 1073 0x469EFF");
    const auto frozenAge=sampleTime()-emitter->mBirthTimeNs;
    const auto frozenWater=pool.mSampleTimeNs-pool.mBirthTimeNs;
    for (int frame=0;frame<5;++frame) {
        holder.mVisualTimeNs+=step;board.Update();
    }
    Require(sampleTime()-emitter->mBirthTimeNs==frozenAge &&
        pool.mSampleTimeNs-pool.mBirthTimeNs==frozenWater,
        "Ice-shroom failed to freeze water and sparkles together");
    board.FreezeEffectsForCutscene(false);
    Require(sparkle->mDontUpdate,"Cutscene resume overrode the active ice freeze");
    board.mIceTrapCounter.mEndNs=board.mFieldTimeNs+step;
    holder.mVisualTimeNs+=step;board.Update();
    Require(!sparkle->mDontUpdate && board.mIceTrapCounter.Due(board.mFieldTimeNs),
        "Ice expiry did not release the sparkle freeze");
    holder.mVisualTimeNs+=step;board.Update();
    Require(sampleTime()-emitter->mBirthTimeNs==frozenAge+step &&
        pool.mSampleTimeNs-pool.mBirthTimeNs==frozenWater+step,
        "Ice expiry jumped water phase instead of resuming one Board interval");
    Lawn::gameScene=SCENE_LEVEL_INTRO;
    board.FreezeEffectsForCutscene(true);
    const auto repickAge=sampleTime()-emitter->mBirthTimeNs;
    holder.mVisualTimeNs+=3'000'000'000;
    board.Update();
    Require(sampleTime()-emitter->mBirthTimeNs==repickAge,
        "Repick consumed Visual time for retained water effects");
    board.FreezeEffectsForCutscene(false);
    Lawn::gameScene=SCENE_PLAYING;
    holder.mVisualTimeNs+=step;board.Update();
    Require(sampleTime()-emitter->mBirthTimeNs==repickAge+step,
        "Repick resume failed to consume exactly one Board interval");
    std::cout<<"PASS pool Board clock "<<hz<<" Hz: Visual intro, paused freeze, phase-preserving Battle handoff, IceZombies and repick resume\n";
}

void PauseDialogWallClockRuntime(Board& board)
{
    auto& clocks=*Effects::animations;
    const auto wallNow=[] {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    };
    struct RestorePause {
        Board& board;
        Board* previousBoard;
        bool paused;
        std::int64_t visual, battle;
        unsigned long long interval=Sexy::gUpdateIntervalNs;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        ~RestorePause() {
            UI::KillDialog(Dialogs::DIALOG_PAUSED);
            App::ProcessSafeDeleteList();
            board.Pause(paused);
            UI::board=previousBoard;
            auto& clocks=*Effects::animations;
            clocks.mVisualTimeNs=visual;
            clocks.mBattleTimeNs=battle;
            Sexy::gUpdateIntervalNs=interval;
            Sexy::gUpdateTicks=ticks;
            Sexy::gStepsPerLegacyTick=steps;
        }
    } restore{board,UI::board,board.mPaused,clocks.mVisualTimeNs,clocks.mBattleTimeNs};
    UI::board=&board;
    clocks.mVisualTimeNs=7'000'000'000;
    clocks.mBattleTimeNs=9'000'000'000;
    const auto before=wallNow();
    UI::DoPauseDialog();
    auto* dialog=static_cast<LawnDialog*>(App::GetDialog(Dialogs::DIALOG_PAUSED));
    Require(dialog && Effects::ReanimationTryToGet(dialog->mReanimation->mAnimationID),
        "Pause dialog did not create its newspaper animation");
    auto& animation=*Effects::ReanimationGet(dialog->mReanimation->mAnimationID);
    Require(board.mPaused && (animation.mStartTimeNs + animation.mFrameAgeNs)>=before &&
        (animation.mStartTimeNs + animation.mFrameAgeNs)<=wallNow(),
        "Pause newspaper was created on a frozen game clock instead of steady_clock");
    // Simulate time since the preceding UI update without sleeping or advancing
    // either game clock. The real widget update must sample the wall clock.
    animation.RebaseTime(wallNow()-123'456'789);
    const auto previous=(animation.mStartTimeNs + animation.mFrameAgeNs);
    const auto phase=animation.SamplePlayback().phaseNs;
    const auto boardTime=board.mLevelTimeNs;
    Sexy::ApplySimulationStep(0);
    Lawn::UpdateFrames();
    Require((animation.mStartTimeNs + animation.mFrameAgeNs)>=previous+123'456'789 &&
        (animation.mStartTimeNs + animation.mFrameAgeNs)<=wallNow() && animation.SamplePlayback().phaseNs!=phase,
        "Pause newspaper did not advance with wall time through the actual widget update");
    Require(board.mLevelTimeNs==boardTime && clocks.mVisualTimeNs==7'000'000'000 &&
        clocks.mBattleTimeNs==9'000'000'000,
        "Pause newspaper advanced a frozen Board or Visual clock");
    std::cout<<"PASS pause newspaper: steady-clock creation and actual UI update, zero simulation step, frozen Board/Visual clocks\n";
}

static bool NextTestGridItem(Board& board, unsigned& next, GridItem*& item)
{
    while (next < BoardState::gridItems.AllocationEnd())
    {
        const auto slot = next++;
        if (BoardState::gridItems.IsAllocated(slot))
        {
            item = &BoardState::gridItems[slot];
            return true;
        }
    }
    item = nullptr;
    return false;
}

void InitialGraveAppearanceRuntime(Board& board)
{
    auto& clocks=*Effects::animations;
    struct RestoreGrave {
        Board& board;
        GameMode mode;
        GameScenes scene;
        std::uint64_t battle;
        std::int64_t visual;
        bool enabled;
        std::array<GridSquareType,MAX_GRID_SIZE_Y> squares;
        unsigned long long interval=Sexy::gUpdateIntervalNs;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        ~RestoreGrave() {
            board.ClearGridItems();
            board.mLevelTimeNs=battle;
            board.mEnableGraveStones=enabled;
            Lawn::gameMode=mode;
            Lawn::gameScene=scene;
            Effects::animations->mVisualTimeNs=visual;
            for (int row=0;row<MAX_GRID_SIZE_Y;++row)
                board.mGridSquareType[3][row]=squares[row];
            Sexy::gUpdateIntervalNs=interval;
            Sexy::gUpdateTicks=ticks;
            Sexy::gStepsPerLegacyTick=steps;
        }
    } restore{board,Lawn::gameMode,Lawn::gameScene,board.mLevelTimeNs,
        clocks.mVisualTimeNs,board.mEnableGraveStones,{}};
    for (int row=0;row<MAX_GRID_SIZE_Y;++row)
    {
        restore.squares[row]=board.mGridSquareType[3][row];
        board.mGridSquareType[3][row]=GRIDSQUARE_GRASS;
    }
    Require(BoardState::gridItems.Size()==0,"Grave fixture requires an empty Board");
    Lawn::gameMode=GAMEMODE_ADVENTURE;
    Lawn::gameScene=SCENE_LEVEL_INTRO;
    board.mLevelTimeNs=0;
    board.mEnableGraveStones=false;
    MTRand levelRng(0x601982);
    board.AddGraveStones(3,1,levelRng);
    GridItem* grave=nullptr;
    unsigned graveCursor = 0;
    Require(NextTestGridItem(board, graveCursor, grave) &&
        static_cast<std::int64_t>(board.mLevelTimeNs)-grave->mStateStartTimeNs>=1'000'000'000,
        "Initial grave did not start fully risen before any Board update");
    grave->mGridItemState=GRIDITEM_STATE_NORMAL;
    auto& render=*App::ddInterface->mRenderInterface;
    std::unique_ptr<Image> target(render.CreateRenderImage(160,140));
    const auto capture=[&] {
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics g(target.get());
            g.mColor=Color::Black;
            g.FillRect(0,0,160,140);
            const int x=grave->mGridX,y=grave->mGridY;
            g.mTransX=20-(board.GridToPixelX(x,y)+board.mGridCelOffset[x][y][0]-4);
            g.mTransY=110-(board.GridToPixelY(x,y)+91+board.mGridCelOffset[x][y][1]-9);
            grave->DrawGridItem(board, &g);
        }
        render.Flush();
        return render.ReadImagePixels(*target).pixels;
    };
    const auto mature=capture();
    Require(std::any_of(mature.begin(),mature.end(),[](unsigned pixel){return (pixel&0xffffff)!=0;}),
        "Mature grave fixture did not draw its production textures");
    const auto birth=grave->mStateStartTimeNs;
    Sexy::ApplySimulationStep(37'123'457);
    for (int i=0;i<100;++i)
    {
        clocks.mVisualTimeNs+=Sexy::gUpdateIntervalNs;
        board.UpdateGridItems();
    }
    Require(grave->mStateStartTimeNs==birth && capture()==mature,
        "Intro hid a fully risen initial grave while Board time was frozen");
    // Whack-a-Zombie creates its initial graves through a separate caller.
    board.mChallenge->WhackAZombiePlaceGraves(1);
    Require(BoardState::gridItems.Size()==2,"Whack-a-Zombie did not place its initial grave");
    GridItem* initial=nullptr;
    for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, initial); )
        Require(static_cast<std::int64_t>(board.mLevelTimeNs)-initial->mStateStartTimeNs>=1'000'000'000,
            "Whack-a-Zombie initial grave was not fully risen");
    board.mEnableGraveStones=true;
    for (int i=0;i<50;++i)
    {
        clocks.mVisualTimeNs+=Sexy::gUpdateIntervalNs;
        board.UpdateGridItems();
    }
    Require(board.mLevelTimeNs==0 && capture()==mature,
        "Initial grave changed its full-height pixels during the intro");
    Lawn::gameScene=SCENE_PLAYING;
    board.mLevelTimeNs+=Sexy::gUpdateIntervalNs;
    board.UpdateGridItems();
    Require(capture()==mature,"Entering battle hid an already visible grave");
    Require(board.CanPlantAt(grave->mGridX,grave->mGridY,SEED_PEASHOOTER)==PlantingReason::PLANTING_NOT_ON_GRAVE &&
        board.CanPlantAt(grave->mGridX,grave->mGridY,SEED_GRAVEBUSTER)==PlantingReason::PLANTING_OK,
        "Grave appearance changed its planting obstruction");
    const auto savedGrave = SaveRecordMapping::WriteSaveRecord(*grave);
    SaveRecordMapping::ReadSaveRecord(*grave, savedGrave.data(), &board);
    Require(capture()==mature,"Save/reload lost the grave's visible appearance age");
    board.mLevelTimeNs=0;
    grave=board.AddAGraveStone(4,2);
    grave->mGridItemState=GRIDITEM_STATE_NORMAL;
    Require(grave->mStateStartTimeNs>=static_cast<std::int64_t>(board.mLevelTimeNs) &&
        grave->mStateStartTimeNs<static_cast<std::int64_t>(board.mLevelTimeNs)+500'000'000,
        "Runtime grave lost its original staggered rise");
    const auto pending=capture();
    Require(std::none_of(pending.begin(),pending.end(),[](unsigned pixel){return (pixel&0xffffff)!=0;}),
        "Runtime grave was displayed before its rise began");
    for (int i=0;i<50;++i)
    {
        board.mLevelTimeNs+=Sexy::gUpdateIntervalNs;
        board.UpdateGridItems();
    }
    const auto risen=capture();
    Require(std::any_of(risen.begin(),risen.end(),[](unsigned pixel){return (pixel&0xffffff)!=0;}),
        "Runtime grave failed to finish its original rise");
    std::cout<<"PASS real grave pixels: initial full height, frozen intro, battle, planting obstruction, saved age and preserved runtime rise\n";
}

void MinigameBehaviorRuntime()
{
    auto& clocks=*Effects::animations;
    struct RestoreBlover {
        Board* board;
        PlayerInfo* profile;
        ZenGarden* garden;
        PoolEffect* pool;
        GameMode mode;
        GameScenes scene;
        std::int64_t visual, battle;
        unsigned long long interval=Sexy::gUpdateIntervalNs;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        int mouseX=App::widgetManager->mLastMouseX, mouseY=App::widgetManager->mLastMouseY;
        ~RestoreBlover() {
            UI::board=board;Lawn::playerInfo=profile;Lawn::zenGarden=garden;Lawn::gameMode=mode;Lawn::gameScene=scene;
            Lawn::poolEffect=pool;
            App::widgetManager->mLastMouseX=mouseX;App::widgetManager->mLastMouseY=mouseY;
            auto& clocks=*Effects::animations;
            clocks.mVisualTimeNs=visual;clocks.mBattleTimeNs=battle;
            Sexy::gUpdateIntervalNs=interval;Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
        }
    } restore{UI::board,Lawn::playerInfo,Lawn::zenGarden,Lawn::poolEffect,Lawn::gameMode,Lawn::gameScene,
        clocks.mVisualTimeNs,clocks.mBattleTimeNs};
    PlayerInfo profile;
    ZenGarden garden;
    profile.mLevel=11;profile.mCoins=0;profile.mFinishedAdventure=0;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_PLAYING;
    ScopedBoard board;
    {
        const bool originalLayout = App::landscapeUI;
        NewOptionsDialog options(false);
        options.Resize(0,0,400,450);
        Require(options.mLandscapeCheckbox->mY < options.mFullscreenCheckbox->mY,
            "Landscape UI must be above fullscreen");
        const bool fullscreen = options.mFullscreenCheckbox->mChecked;
        options.mLandscapeCheckbox->SetChecked(!originalLayout,true);
        Require(App::landscapeUI != originalLayout && options.mFullscreenCheckbox->mChecked == fullscreen,
            "Landscape preference changed fullscreen or failed to update");
        options.mLandscapeCheckbox->SetChecked(originalLayout,true);
        std::cout << "PASS independent landscape and fullscreen options\n";
    }
    board.mLevel=11;board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
    board.mBackground=BACKGROUND_3_POOL;
    for(int row=0;row<MAX_GRID_SIZE_Y;++row)
        board.mPlantRow[row]=(row==2||row==3)?PLANTROW_POOL:PLANTROW_NORMAL;
    for(const int hz:{30,100,240})
    for(int row=0;row<MAX_GRID_SIZE_Y;++row)
    {
        board.mDroppedFirstCoin=false;
        Zombie* balloon=board.AddZombieInRow(ZOMBIE_BALLOON,row,0);
        StandalonePlant bloverStorage;
        Plant& blover = bloverStorage;
        blover.BlowAwayFliers();
        Require(balloon->mBlowingAway,"Blover did not mark the flying balloon");
        const auto step=1'000'000'000ULL/hz;
        const auto id = board.ZombieGetID(balloon);
        bool droppedLoot = false;
        Rect hitbox;
        float exitX = 0, exitY = 0;
        for(int n=0;n<hz*2;++n)
        {
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;
            // Read the terminal pose while the death callback still owns the slot.
            const BoardState::ActorAction observeExit;
            if (balloon->Update(static_cast<std::int64_t>(board.mLevelTimeNs),
                clocks.mVisualTimeNs,static_cast<std::int64_t>(board.mLevelTimeNs),step))
            {
                droppedLoot = balloon->mDroppedLoot;
                hitbox = balloon->GetZombieRect();
                exitX = balloon->Visuals().mX;
                exitY = balloon->Visuals().mY;
                break;
            }
        }
        Require(!board.ZombieTryToGet(id) && droppedLoot,"Blown balloon never reached its loot exit");
        Pickup* coin=nullptr;
        for (unsigned slot = 0; slot < BoardState::pickups.AllocationEnd(); ++slot)
        {
            if (!BoardState::pickups.IsAllocated(slot))
                continue;
            coin = &BoardState::pickups[slot];
            break;
        }
        Require(coin && BoardState::pickups.IsAllocated(BoardState::pickups.IndexOf(coin)),"Guaranteed first-coin fixture did not drop a coin");
        const int expectedY=hitbox.mY+hitbox.mHeight/4-8;
        std::cout<<"Blover loot "<<hz<<" Hz row="<<row<<" zombie=("<<exitX<<','<<exitY
            <<") coin=("<<coin->mX<<','<<coin->mY<<") ground="<<coin->mGroundY<<'\n';
        Require(coin->mY==expectedY,"Blover coin lost its source row at creation");
        Require(coin->mX==hitbox.mX+hitbox.mWidth/2-50,
            "Blover coin did not use the source zombie's right-edge position");
        board.ClearPickups();board.ClearZombiePool();board.RebuildZombieRowBucket();
    }
    std::cout<<"PASS actual Blover loot: every pool row, right-edge exit and per-row coin creation at 30/100/240 Hz\n";

    auto& challenge=*board.mChallenge;
    Lawn::gameMode=GAMEMODE_MINIGAME_ZOMBIQUARIUM;
    board.mSunMoney=25;
    HitResult empty;
    empty.mObject=nullptr;empty.mObjectType=OBJECT_TYPE_NONE;
    Require(challenge.MouseDown(300,200,-1,&empty) && BoardState::gridItems.Size()==0 && board.mSunMoney==25,
        "Aquarium right click must only tap glass, without food or payment");
    for(const int click:{1,0,2})
        Require(challenge.MouseDown(300,200,click,&empty),"Aquarium left click did not reach paid feeding");
    Require(BoardState::gridItems.Size()==3 && board.mSunMoney==10,
        "Aquarium left feeding must spend five sun per brain");
    challenge.MouseDown(300,200,1,&empty);
    Require(BoardState::gridItems.Size()==3 && board.mSunMoney==10,
        "Aquarium did not retain the retail three-brain cap without charging a rejected feed");
    board.ClearGridItems();board.mSunMoney=4;
    challenge.MouseDown(300,200,1,&empty);
    Require(BoardState::gridItems.Size()==0 && board.mSunMoney==4,"Aquarium accepted food without enough sun");
    board.mSunMoney=5;
    challenge.MouseDown(300,200,1,&empty);
    Require(BoardState::gridItems.Size()==1 && board.mSunMoney==0,"Aquarium exact-cost feed failed");
    board.ClearGridItems();
    std::cout<<"PASS actual Aquarium input: left/touch feeding, right glass tap, five-sun cost and three-brain cap\n";

    Lawn::gameMode=GAMEMODE_MINIGAME_BEGHOULED_TWIST;
    board.mBackground=BACKGROUND_1_DAY;
    challenge.mChallengeState=STATECHALLENGE_NORMAL;
    challenge.mChallengeStateCounter.Arm(challenge.mStateTimeNs, 100000);
    const std::array<SeedType,4> seeds{SEED_PEASHOOTER,SEED_SUNFLOWER,SEED_SNOWPEA,SEED_WALLNUT};
    for(int i=0;i<4;++i) board.NewPlant(2+i%2,1+i/2,seeds[i],SEED_NONE);
    const int localX=board.GridToPixelX(2,1)+60, localY=board.GridToPixelY(2,1)+60;
    int expectedX=-1,expectedY=-1;
    Require(challenge.BeghouledTwistSquareFromMouse(localX,localY,expectedX,expectedY),"Twist fixture missed its local square");
    auto& twistRender = *App::ddInterface->mRenderInterface;
    std::unique_ptr<Image> twistTarget(twistRender.CreateRenderImage(800,600));
    std::vector<unsigned> referenceArrow;
    for(const int offset:{0,-80,100})
    {
        board.Move(offset,17);
        App::widgetManager->mLastMouseX=localX+offset;
        App::widgetManager->mLastMouseY=localY+17;
        challenge.UpdateBeghouled();
        Require(challenge.mChallengeGridX==expectedX && challenge.mChallengeGridY==expectedY,
            "Twist hover used global mouse coordinates instead of Board-local coordinates");
        {
            GpuImageDrawScope destination(twistRender,twistTarget.get());
            Graphics g(twistTarget.get());
            g.mColor=Color::Black;
            g.FillRect(0,0,800,600);
            g.Translate(offset,offset/2);
            challenge.DrawBeghouled(&g);
        }
        twistRender.Flush();
        const auto pixels=twistRender.ReadImagePixels(*twistTarget);
        if (!offset) {
            referenceArrow=pixels.pixels;
            Require(std::any_of(referenceArrow.begin(),referenceArrow.end(),
                [](unsigned p){return (p&0xffffff)!=0;}),"Twist arrow was invisible");
        } else {
            // Subpixel interpolation can round an edge channel differently
            // after translation. Compare the visible arrow silhouette.
            int changed=0, visible=0;
            for (int y=80;y<500;++y) for (int x=100;x<680;++x) {
                const bool expected=(referenceArrow[y*800+x]&0xffffff)!=0;
                const bool actual=(pixels.pixels[(y+offset/2)*800+x+offset]&0xffffff)!=0;
                changed += expected != actual;
                visible += expected;
            }
            Require(visible>0 && changed<=visible/100,
                "Twist rotation overlay did not follow the graphics translation");
        }
    }
    board.ClearPlantPool();board.RebuildPlantCellBucket();board.Move(0,0);
    std::cout<<"PASS actual Beghouled Twist hover: matching click coordinates across negative/positive Board offsets\n";

    Lawn::gameMode=GAMEMODE_MINIGAME_SPEED;
    board.mBackground=BACKGROUND_3_POOL;
    board.mLevelTimeNs=0;clocks.mBattleTimeNs=0;clocks.mVisualTimeNs=0;
    board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (100000) * 10'000'000LL;board.mSunCountDown.Arm(board.mFieldTimeNs, 100000);
    PoolEffect pool;
    pool.PoolEffectInitialize();Lawn::poolEffect=&pool;
    auto* shooter=board.NewPlant(3,0,SEED_PEASHOOTER,SEED_NONE);
    shooter->NextLaunchTimeNs()=300'000'000;shooter->LaunchWindowStartNs()=0;
    auto* target=board.AddZombieInRow(ZOMBIE_NORMAL,0,0);
    target->Visuals().mX=650;target->mVelocityX={};target->mBodyHealth=target->mBodyMaxHealth=1000000;
    target->mRootBindingGeneration=0;
    Require(shooter->FindTargetZombie(0,WEAPON_PRIMARY)==target,"Speed-mode fixture could not acquire its target");
    auto* body=Effects::ReanimationGet(shooter->BodyReanimID());
    auto* independent=Effects::NewReanimationPtr(0,0,BoardDrawPlacement::BeforeBackdrop(),REANIM_SUN,0);
    independent->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(independent));
    auto* child=Effects::NewAttachedReanimation(0,0,BoardDrawPlacement::BeforeBackdrop(),REANIM_SUN,0);
    auto* reference=Effects::NewReanimationPtr(0,0,BoardDrawPlacement::BeforeBackdrop(),REANIM_SUN,0);
    for(auto* animation:{independent,child,reference})
    {
        animation->ApplyRate(6);
        animation->ChangeLoopType(REANIM_LOOP);
    }
    Require(independent->AttachReanimToTrackIndex(0, Effects::ReanimationGetID(child), 0, 0) && independent->ReadTrack(0).mAttachments,
        "Child animation did not attach to its parent track");
    auto* childParticle=Effects::ParticleTryToGet(Effects::AddTodParticle(0,0,BoardDrawPlacement::BeforeBackdrop(),PARTICLE_POOL_SPARKLY,0, 0, ParticleOwner::Object));
    Require(child->AttachParticleToTrackIndex(0, childParticle->ID(), 0, 0) && child->ReadTrack(0).mAttachments,
        "Child particle did not attach to its parent track");
    Require(!clocks.IsIndependent(*child) && childParticle->mIsAttachment &&
        !Effects::particles->mClusters.Indexed(childParticle->mSlot),
        "Attached effects stayed in the independent board draw lists");
    auto* charred = Effects::NewReanimationPtr(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_ZOMBIE_CHARRED_IMP, 0);
    charred->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(charred));
    const auto charredId = Effects::ReanimationGetID(charred);
    constexpr auto speedStep=37'123'457ULL;
    bool emitted=false;
    for(int i=0;i<20;++i)
    {
        Sexy::ApplySimulationStep(speedStep);clocks.mVisualTimeNs+=speedStep;
        board.Update();
        if (i == 0)
        {
            const auto* remains = Effects::ReanimationTryToGet(charredId);
            Require(remains && remains->mStartTimeNs + remains->mFrameAgeNs == clocks.mVisualTimeNs,
                "Speed mode advanced the charred imp twice");
        }
        emitted|=BoardState::projectiles.Size()>0;
        reference->UpdateAt((i+1)*speedStep, Sexy::gUpdateIntervalNs);
        Require(independent->SamplePlayback().phaseNs==reference->SamplePlayback().phaseNs &&
            child->SamplePlayback().phaseNs==reference->SamplePlayback().phaseNs &&
            (child->mStartTimeNs + child->mFrameAgeNs)==clocks.mVisualTimeNs &&
            ParticleCacheMatchesTime(childParticle, clocks.mVisualTimeNs),
            "Speed mode failed to preserve the independent animation/attachment clock tree");
        Require(board.mLevelTimeNs==(i+1)*2*speedStep && clocks.mBattleTimeNs==board.mLevelTimeNs,
            "Speed mode repeated logic without advancing its actor timestamps");
        Require((body->mStartTimeNs + body->mFrameAgeNs)==static_cast<std::int64_t>(board.mLevelTimeNs),
            "Speed-mode plant animation missed the second actor pass");
        Require(pool.mSampleTimeNs-pool.mBirthTimeNs==static_cast<std::int64_t>((i+1)*speedStep),
            "Speed mode doubled the independent water phase");
    }
    Require(emitted,"Speed-mode shooter failed to emit actual projectiles");
    auto* sparkle=Effects::ParticleGet(board.mPoolSparklyParticleID);
    auto* emitter=sparkle->EmitterRosterEmitterAt(0);
    Require(static_cast<std::int64_t>(board.mLevelTimeNs)-emitter->mBirthTimeNs==20*speedStep,
        "Speed mode doubled independent pool-sparkle age");
    std::cout<<"PASS actual Speed mode: double Board time, two actor passes, real shots, ordinary-speed water/sparkles and independent attachment trees\n";

    Lawn::gameMode=GAMEMODE_ADVENTURE;
    board.mBackground=BACKGROUND_1_DAY;
    board.ZombiesWon(target);
    Require(Lawn::gameScene==SCENE_ZOMBIES_WON,"Actual home invasion did not enter the loss scene");
    const auto frozen=board.mLevelTimeNs;
    const auto cutscene=board.mCutScene->mCutsceneTimeNs;
    for(int i=0;i<10;++i)
    {
        Sexy::ApplySimulationStep(speedStep);clocks.mVisualTimeNs+=speedStep;board.Update();
        Require(board.mLevelTimeNs==frozen && clocks.mBattleTimeNs==frozen,
            "Home invasion advanced the frozen battle clock");
    }
    Require(board.mCutScene->mCutsceneTimeNs>cutscene,"Freezing battle time stopped the loss cutscene");
    std::cout<<"PASS actual home invasion: Board clock frozen while the loss cutscene continues\n";
}

constexpr std::array kSpecialPlantAuditSeeds{SEED_CHERRYBOMB,SEED_POTATOMINE,SEED_CHOMPER,SEED_GRAVEBUSTER,
        SEED_HYPNOSHROOM,SEED_ICESHROOM,SEED_DOOMSHROOM,SEED_SQUASH,SEED_TANGLEKELP,
        SEED_JALAPENO,SEED_INSTANT_COFFEE,SEED_GARLIC,SEED_UMBRELLA,SEED_COBCANNON,SEED_IMITATER,
        SEED_WALLNUT,SEED_TALLNUT,SEED_PUMPKINSHELL,SEED_LILYPAD,SEED_FLOWERPOT,SEED_SPIKEWEED,
        SEED_SPIKEROCK,SEED_TORCHWOOD,SEED_PLANTERN,SEED_BLOVER,SEED_MAGNETSHROOM,SEED_GOLD_MAGNET,
        SEED_EXPLODE_O_NUT,SEED_GIANT_WALLNUT,SEED_SPROUT};

void PlantSpecialCatalogRuntime()
{
    auto& clocks=*Effects::animations;
    for(const auto seed:kSpecialPlantAuditSeeds)
    for(const int hz:{100,60,30,240,0,-30})
    {
        if(seed!=SEED_COBCANNON && (hz==60 || hz<0)) continue;
        Lawn::gameScene=SCENE_PLAYING;
        std::cout<<"Plant special begin seed="<<int(seed)<<" Hz="<<hz<<'\n';
        Sexy::SRand(0xF170A);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;
        Lawn::gameMode=seed==SEED_SPROUT?GAMEMODE_LIMBO_ZEN_GARDEN:GAMEMODE_ADVENTURE;
        ScopedBoard board;
        board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
        board.mSeedBank->mNumPackets=0;
        board.mBackground=seed==SEED_INSTANT_COFFEE?BACKGROUND_3_POOL:BACKGROUND_4_FOG;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row)
        {
            board.mPlantRow[row]=(row==2||row==3)?PLANTROW_POOL:PLANTROW_NORMAL;
            board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
        }
        const int row=(seed==SEED_TANGLEKELP||seed==SEED_LILYPAD)?2:1;
        if(seed==SEED_GRAVEBUSTER) board.AddAGraveStone(3,row);
        Plant* sleeper=nullptr;
        if(seed==SEED_INSTANT_COFFEE)
        {
            sleeper=board.NewPlant(3,row,SEED_PUFFSHROOM,SEED_NONE);
            Require(sleeper->mIsAsleep,"Coffee fixture mushroom was not sleeping in daylight");
        }
        auto* plant=board.NewPlant(3,row,seed,seed==SEED_IMITATER?SEED_PEASHOOTER:SEED_NONE);
        const int startingHealth=plant->mPlantHealth;
        if(seed==SEED_SPROUT)
        {
            Lawn::playerInfo->mNumPottedPlants=1;
            Lawn::playerInfo->mPottedPlant[0].InitializePottedPlant(SEED_SUNFLOWER);
            Lawn::playerInfo->mPottedPlant[0].mPlantAge=PLANTAGE_SPROUT;
            plant->Appearance().mPottedPlantIndex=0;
        }
        auto* target=board.AddZombieInRow(seed==SEED_MAGNETSHROOM?ZOMBIE_PAIL:
            seed==SEED_BLOVER?ZOMBIE_BALLOON:ZOMBIE_NORMAL,row,0);
        target->Visuals().mX=plant->mX+(seed==SEED_CHOMPER?50:0);
        target->mRootBindingGeneration=0;target->mVelX=0;target->mVelocityX={};
        target->mBodyHealth=target->mBodyMaxHealth=1000000;
        Effects::ReanimationGet(target->BodyReanimID())->ApplyRate(0);
        if(seed==SEED_TANGLEKELP)
        {
            target->Visuals().mInPool=true;target->Visuals().mZombieHeight=HEIGHT_ZOMBIE_NORMAL;
            target->Visuals().mZombiePhase=PHASE_ZOMBIE_NORMAL;
        }
        // These scenarios test the plant action; a huge-health target keeps
        // explosion damage observable without replacing death with a stub.
        if(seed!=SEED_HYPNOSHROOM && seed!=SEED_WALLNUT && seed!=SEED_TALLNUT && seed!=SEED_PUMPKINSHELL)
            plant->mPlantHealth=1000000;
        if(seed==SEED_GRAVEBUSTER||seed==SEED_INSTANT_COFFEE||seed==SEED_UMBRELLA||seed==SEED_IMITATER||seed==SEED_COBCANNON||
            seed==SEED_LILYPAD||seed==SEED_FLOWERPOT||seed==SEED_TORCHWOOD||seed==SEED_PLANTERN||seed==SEED_GOLD_MAGNET||seed==SEED_SPROUT)
        {
            target->Visuals().mX=700;target->mRootBindingGeneration=0;
        }
        if(seed==SEED_UMBRELLA) plant->DoSpecial(0,0,0);
        Projectile* cold=nullptr;
        Projectile* warm=nullptr;
        if(seed==SEED_TORCHWOOD)
        {
            cold=board.AddProjectile(plant->mX-50,plant->mY+20,BoardDrawPlacement::BeforeBackdrop(),row,PROJECTILE_SNOWPEA);
            warm=board.AddProjectile(plant->mX-70,plant->mY+20,BoardDrawPlacement::BeforeBackdrop(),row,PROJECTILE_PEA);
        }
        if(seed==SEED_GOLD_MAGNET)
        {
            board.AddPickup(plant->mX+150,plant->mY,PICKUP_GOLD,PICKUP_MOTION_TOSS);
            plant->mState=STATE_MAGNETSHROOM_SUCKING;
            plant->PlayBodyReanim(0,ReanimActions::GoldMagnet::anim_attract,REANIM_PLAY_ONCE_AND_HOLD,200ms,12);
        }
        const auto duration=seed==SEED_COBCANNON?90'000'000'000ULL:seed==SEED_POTATOMINE?20'000'000'000ULL:
            (seed==SEED_GRAVEBUSTER||seed==SEED_GOLD_MAGNET)?8'000'000'000ULL:4'000'000'000ULL;
        bool seenCob=false,seenCrater=false,seenFrozen=false,seenReflecting=false;
        int cobShots=0;
        const auto plantID = BoardState::plants.IDOf(plant);
        const auto targetID = board.ZombieGetID(target);
        bool seenBlowingAway = false;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        for(int stepIndex=0;board.mLevelTimeNs<duration;++stepIndex)
        {
            const auto step=std::min<unsigned long long>(hz>0?1'000'000'000ULL/hz:hz<0?4'000'000'000ULL/(-hz):jitter[stepIndex%jitter.size()],duration-board.mLevelTimeNs);
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            board.UpdateGameObjects(step);
            plant = BoardState::plants.Find(plantID);
            target = board.ZombieTryToGet(targetID);
            if (plant && (seed == SEED_CHERRYBOMB || seed == SEED_JALAPENO))
            {
                const auto* body = plant->BodyReanim();
                const float height = PlantDrawHeightOffset(board.mLevelTimeNs, &board, plant, seed, 3, row);
                const auto& draw = BoardState::plants.bodies.Render(plant->mActorSlot);
                Require(draw.ready && draw.seed == seed && draw.x == plant->mX && draw.y == plant->mY,
                    "Ordinary cell draw data did not match the updated plant");
                Require(body && body->mOverlayMatrix.m02 == plant->Appearance().mShakeOffsetX &&
                    body->mOverlayMatrix.m12 == height + plant->Appearance().mShakeOffsetY &&
                    draw.shadowY == height,
                    "Explosive plant shake must affect both body axes and leave the shadow grounded");
            }
            seenBlowingAway |= target && target->mBlowingAway;
            if(seed==SEED_COBCANNON && plant && plant->mState==STATE_COBCANNON_READY)
            {
                plant->CobCannonFire(board.mLevelTimeNs,650,board.GridToPixelY(0,row)+40);
                ++cobShots;
            }
            Projectile* projectile=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::projectiles.IsAllocated(poolSlot))
                    continue;
                projectile = &BoardState::projectiles[poolSlot];
                seenCob|=projectile->mProjectileType==PROJECTILE_COBBIG;
            }
            seenCrater|=board.GetCraterAt(3,row)!=nullptr;
            seenFrozen|=target && target->Visuals().mIceTrapEndTimeNs>static_cast<std::int64_t>(board.mLevelTimeNs);
            seenReflecting|=plant && plant->mState==STATE_UMBRELLA_REFLECTING;
        }
        std::cout<<"Plant special end seed="<<int(seed)<<" Hz="<<hz<<" state="<<(plant ? int(plant->mState) : -1)
            <<" dead="<<!plant<<" targetDead="<<!target<<" damage="<<(target ? 1000000-target->mBodyHealth : -1)
            <<" targetRow="<<(target ? target->mRow : -1)<<'\n';
        switch(seed)
        {
        case SEED_CHERRYBOMB:case SEED_POTATOMINE:case SEED_DOOMSHROOM:case SEED_SQUASH:case SEED_JALAPENO:
            Require(!plant && target && 1000000-target->mBodyHealth==1800,"Instant plant missed or repeated its damage action");
            if(seed==SEED_DOOMSHROOM) Require(seenCrater,"Doom-shroom did not create its crater");
            break;
        case SEED_CHOMPER:
            Require(!target && plant && plant->mState==STATE_CHOMPER_DIGESTING,"Chomper did not complete its swallow/digestion transition");break;
        case SEED_GRAVEBUSTER:
            Require(!plant && !board.GetGraveStoneAt(3,row) && board.mGravesCleared==1,
                "Grave Buster did not remove exactly one grave");break;
        case SEED_HYPNOSHROOM:
            Require(!plant && target && target->Visuals().mMindControlled,"Eating Hypno-shroom did not hypnotize the eater");break;
        case SEED_ICESHROOM:
            Require(!plant && seenFrozen,"Ice-shroom did not freeze its target");break;
        case SEED_TANGLEKELP:
            Require(!plant && !target,"Tangle Kelp did not drown its swimming target");break;
        case SEED_INSTANT_COFFEE:
            Require(!plant && !sleeper->mIsAsleep && sleeper->Ability().mWakeUpEndTimeNs==0,
                "Coffee did not disappear and finish waking its mushroom");break;
        case SEED_GARLIC:
            Require(target && target->mRow!=row,"Garlic eater failed to change to a permitted neighbouring row");break;
        case SEED_UMBRELLA:
            Require(seenReflecting && plant && plant->mState==STATE_NOTREADY,"Umbrella did not enter reflecting and return to idle");break;
        case SEED_COBCANNON:
        {
            Require(cobShots==3 && seenCob && target && plant && plant->mState==STATE_COBCANNON_ARMING &&
                1000000-target->mBodyHealth==1800*cobShots,
                "Cob Cannon failed repeated launch/rearm or skipped attack-animation cleanup after crossing shot and zero together");
            Require(Effects::ReanimationGet(plant->BodyReanimID())->mLoopType==REANIM_LOOP,
                "Cob Cannon remained on its held shooting animation after firing");
            // Recreate the persisted zero-countdown/held-terminal combination
            // from the reported checkpoint, independently of zombie updates.
            plant->mState=STATE_COBCANNON_FIRING;plant->ShootingEndTimeNs()=0;plant->StateCountdown().Arm(0, 0);
            plant->PlayBodyReanim(board.mLevelTimeNs,ReanimActions::Plant::anim_shooting(GetPlantDefinition(plant->mSeedType).mReanimationType),REANIM_PLAY_ONCE_AND_HOLD,0ms,12);
            auto* held=Effects::ReanimationGet(plant->BodyReanimID());
            held->Seek(1,1);held->mLoopCount=1;
            const auto projectilesBefore=BoardState::projectiles.Size();
            const auto recoveryStep=hz>0?1'000'000'000ULL/hz:hz<0?4'000'000'000ULL/(-hz):32'333'333ULL;
            Sexy::ApplySimulationStep(recoveryStep);board.mLevelTimeNs+=recoveryStep;
            clocks.mVisualTimeNs+=recoveryStep;clocks.mBattleTimeNs=board.mLevelTimeNs;
            plant->Update(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs,recoveryStep);
            Require(plant->mState==STATE_COBCANNON_FIRING&&plant->ShootingEndTimeNs()==0&&
                held->mLoopType==REANIM_PLAY_ONCE_AND_HOLD,
                "Runtime must not repair persisted invalid attack state");
            Require(BoardState::projectiles.Size()==projectilesBefore,"Invalid saved attack fired again");
            std::cout<<"PASS repeated cob launch/rearm; no runtime old-save repair Hz="<<hz<<" shots="<<cobShots<<'\n';break;
        }
        case SEED_IMITATER:
        {
            auto* replacement=board.GetTopPlantAt(3,row,TOPPLANT_ONLY_NORMAL_POSITION);
            Require(!plant && replacement && BoardState::plants.IDOf(replacement)!=plantID && replacement->mSeedType==SEED_PEASHOOTER &&
                replacement->Appearance().mImitaterType==SEED_IMITATER,"Imitater did not publish its replacement in the cell bucket");break;
        }
        case SEED_WALLNUT:case SEED_TALLNUT:case SEED_PUMPKINSHELL:
            Require(startingHealth==(seed==SEED_TALLNUT?8000:4000) && plant &&
                plant->mPlantHealth>0 && plant->mPlantHealth<startingHealth,
                "Defensive plant health or real chewing damage changed");break;
        case SEED_LILYPAD:case SEED_FLOWERPOT:
            Require(plant && plant->mState==STATE_NOTREADY && plant->StateCountdown().Due(board.mLevelTimeNs),
                "Support plant did not finish its initial invulnerability");break;
        case SEED_SPIKEWEED:case SEED_SPIKEROCK:
            Require(target && target->mBodyHealth<1000000 && (1000000-target->mBodyHealth)%20==0 && plant,
                "Spike ground damage did not reach the overlapping zombie");break;
        case SEED_TORCHWOOD:
            Require(cold->mProjectileType==PROJECTILE_PEA && warm->mProjectileType==PROJECTILE_FIREBALL,
                "Torchwood did not thaw snow peas and ignite peas exactly once");break;
        case SEED_PLANTERN:
            Require(plant && Effects::ParticleTryToGet(plant->AttachedParticleID()),
                "Plantern lost its persistent shine particle");break;
        case SEED_BLOVER:
            Require(!target && seenBlowingAway && !plant,"Blover did not blow away its balloon and disappear");break;
        case SEED_MAGNETSHROOM:
            Require(plant && target && target->mHelmType==HELMTYPE_NONE && plant->MagnetItems()[0].mItemType!=MAGNET_ITEM_NONE,
                "Magnet-shroom did not remove and retain the metal helmet");break;
        case SEED_GOLD_MAGNET:
            Require(board.mCoinsCollected==Pickup::GetCoinValue(PICKUP_GOLD),"Gold Magnet lost or duplicated its collected gold coin");break;
        case SEED_EXPLODE_O_NUT:
            Require(!plant && target && 1000000-target->mBodyHealth==1800,"Explode-o-nut collision did not apply its explosion");break;
        case SEED_GIANT_WALLNUT:
            Require(!target || target->mBodyHealth<=0,"Giant Wall-nut did not kill its collision target");break;
        case SEED_SPROUT:
            Require(plant && plant->Appearance().mPottedPlantIndex==0 && Effects::ReanimationTryToGet(plant->BodyReanimID()),
                "Garden sprout lost its owned plant animation");break;
        default:Require(false,"Unhandled plant-special audit case");
        }
    }
    Lawn::gameMode=GAMEMODE_ADVENTURE;
    std::cout<<"PASS actual Plant specials/support: 30 types, real damage/status/consumption, defenses, torchwood, magnets, bowling and garden sprout at four schedules\n";
}

// A pea fired past a zombie chewing its shooter must survive until ignition.
// Compare the small-row path and the batched path against two hit controls.
void TorchwoodClipRuntime()
{
    enum class Setup { Bare, Single, Batched, EatingTorch };
    auto& clocks = *Effects::animations;
    Lawn::gameScene = SCENE_PLAYING;
    Lawn::gameMode = GAMEMODE_ADVENTURE;
    for (int hz : {30, 100, 240})
    for (auto setup : {Setup::Bare, Setup::Single, Setup::Batched, Setup::EatingTorch})
    {
        Sexy::SRand(4811);
        Sexy::gLegacyTickPhaseNs = 0;
        clocks.mBattleTimeNs = clocks.mVisualTimeNs = 0;
        ScopedBoard board;
        UI::board = &board;
        board.mLevel = 31;
        board.mNumWaves = 20;
        board.mBackground = BACKGROUND_4_FOG;
        for (int row = 0; row < MAX_GRID_SIZE_Y; ++row)
        {
            board.mPlantRow[row] = PLANTROW_NORMAL;
            board.mIceMinX[row] = 1000;
        }

        auto* shooter = board.NewPlant(2, 1, SEED_PEASHOOTER, SEED_NONE);
        auto* torch = setup == Setup::Bare ? nullptr : board.NewPlant(3, 1, SEED_TORCHWOOD, SEED_NONE);
        if (setup == Setup::Batched || setup == Setup::EatingTorch)
        {
            board.NewPlant(5, 1, SEED_TORCHWOOD, SEED_NONE);
            board.NewPlant(7, 1, SEED_TORCHWOOD, SEED_NONE);
            for (int i = 0; i < 8; ++i)
                board.AddProjectile(0, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_STAR);
        }

        auto* victim = setup == Setup::EatingTorch ? torch : shooter;
        const int plantHealth = victim->mPlantHealth;
        auto* zombie = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        zombie->Visuals().mX = victim->mX;
        zombie->mRootBindingGeneration = 0;
        zombie->mVelX = 0;
        zombie->mVelocityX = {};
        zombie->StartEating(0);
        const int health = zombie->mBodyHealth;
        shooter->NextLaunchTimeNs() = 10'000'000;
        const auto step = 1'000'000'000ULL / hz;
        Projectile* pea = nullptr;
        unsigned peaID = BoardState::projectiles.InvalidID;
        std::int64_t peaBirth = 0;
        bool lit = false;
        for (int tick = 0; tick < hz; ++tick)
        {
            // The plant sees the previous tick's committed X. The projectile
            // does its separate 40 px lookahead before committing the next X.
            const bool ignite = lit || (torch && pea &&
                GetRectOverlap(torch->GetPlantAttackRect(), pea->GetProjectileRect()) >= 10);
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs += step;
            clocks.mVisualTimeNs += step;
            clocks.mBattleTimeNs = board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, step, step, step);
            board.UpdateGameObjects(step);
            if (peaID != BoardState::projectiles.InvalidID)
            {
                pea = BoardState::projectiles.IsAllocated(peaID) ? &BoardState::projectiles[peaID] : nullptr;
                if (!pea || pea->mCreationTimeNs != peaBirth)
                {
                    pea = nullptr;
                    lit = ignite;
                    break;
                }
            }
            else
            {
                Projectile* candidate = nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::projectiles.IsAllocated(poolSlot))
                        continue;
                    candidate = &BoardState::projectiles[poolSlot];
                    if (candidate->mProjectileType == PROJECTILE_STAR)
                        continue;
                    pea = candidate;
                    peaID = poolSlot;
                    peaBirth = pea->mCreationTimeNs;
                    break;
                }
                if (!pea)
                {
                    // An adjacent zombie can be hit on the launch step.
                    if (zombie->mBodyHealth < health)
                        break;
                    continue;
                }
            }
            Require(pea->mProjectileType == (ignite ? PROJECTILE_FIREBALL : PROJECTILE_PEA),
                "Torchwood conversion moved to the wrong tick");
            lit = ignite;
            if (lit && pea->mX > torch->mX + 80)
                break;
        }
        Require((peaID != BoardState::projectiles.InvalidID || zombie->mBodyHealth < health) && zombie->Visuals().mIsEating && victim->mPlantHealth < plantHealth,
            "Missing shooter or chewing zombie");
        if (setup == Setup::Bare || setup == Setup::EatingTorch)
            Require(!pea && zombie->mBodyHealth == health - (setup == Setup::Bare ? 20 : 40) &&
                lit == (setup == Setup::EatingTorch),
                "Torchwood clip suppressed a normal hit or ignited on the wrong tick");
        else
            Require(lit && pea && pea->mX > torch->mX + 80 && pea->mHitTorchwoodGridX == 3 &&
                zombie->mBodyHealth == health, "Torchwood clip lost its live fire pea");
        UI::board = nullptr;
    }
    std::cout << "PASS Torchwood clip: shooter, torch, single and batched rows at 30/100/240 Hz\n";
}

void CompactPoolRuntime()
{
    {
        ScopedBoard board;
        auto* plant = board.NewPlant(2, 1, SEED_PEASHOOTER, SEED_NONE);
        auto* other = board.NewPlant(3, 1, SEED_SUNFLOWER, SEED_NONE);
        auto* zombie = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        const auto slot = BoardState::plants.IndexOf(plant);
        const auto zslot = BoardState::zombies.IndexOf(zombie);
        Require(Effects::ReanimationGet(plant->BodyReanimID()) == &BoardState::plants.bodies[slot] &&
            Effects::ReanimationGet(zombie->BodyReanimID()) == &BoardState::zombies.bodies[zslot],
            "Actor bodies did not share their owner's slot");
        const auto previous = BoardState::plants.PackedID(slot);
        plant->Squish(0, 0, 0);
        Require(plant->IsSquished() && BoardState::plants.IsAllocated(slot) &&
            BoardState::plants.bodies[slot].mReanimationType == REANIM_NONE &&
            !Effects::animations->Find(ReanimationHolder::PlantBase + slot) &&
            plant->BodyReanimID() == REANIMATIONID_NULL,
            "Squish retained a body or released the plant too early");
        auto& animations = *Effects::animations;
        Require(animations.IndexOf(&BoardState::plants.bodies[slot]) == ReanimationHolder::InvalidID &&
            !animations.Release(ReanimationHolder::PlantBase + slot),
            "An empty plant body was still addressable");
        unsigned pooled = 0, bodies = 0, end = 0;
        for (const auto active : AllocatedSlots(animations))
        {
            Require(active >= end && animations.IsAllocated(active) && active != ReanimationHolder::PlantBase + slot,
                "Plant body traversal included an empty or repeated slot");
            if (ReanimationHolder::IsBody(active)) ++bodies;
            else ++pooled;
            end = active + 1;
        }
        Require(bodies >= 2 && pooled == animations.Size() && end == animations.AllocationEnd(),
            "Animation pool size must exclude same-slot bodies that still participate in traversal");
        const auto savedPose = SaveRecordMapping::WriteSaveRecord(*plant);
        plant->SetSquished(false);
        Require(!plant->IsSquished(), "An empty body slot implied a squashed plant");
        SaveRecordMapping::ReadSaveRecord(*plant, savedPose.data(), &board);
        Require(plant->IsSquished(), "Plant pose was lost on reload");
        plant->Die(0, 0, 0);
        Require(!BoardState::plants.HasPending() && !BoardState::plants.Find(previous) &&
            !board.GetTopPlantAt(2, 1, TOPPLANT_ANY), "Dead plant retained its slot or cell index");
        auto* replacement = board.NewPlant(2, 1, SEED_WALLNUT, SEED_NONE);
        Require(!BoardState::plants.Find(previous) && !replacement->IsSquished() &&
            Effects::ReanimationGet(replacement->BodyReanimID()) == &BoardState::plants.bodies[slot] &&
            Effects::ReanimationGet(other->BodyReanimID())->mReanimationType == REANIM_SUNFLOWER,
            "Reusing a body hole changed a neighboring actor");

        PlantCollisionPass pass(board);
        auto* torch = board.NewPlant(4, 1, SEED_TORCHWOOD);
        const auto torchSlot = torch->mActorSlot;
        pass.ActivateTorchwood(*torch);
        torch->Die(0, 0, 0);
        auto* nextTorch = board.NewPlant(4, 1, SEED_TORCHWOOD);
        const auto box = nextTorch->GetPlantAttackRect();
        Require(nextTorch->mActorSlot == torchSlot && !pass.NextTorchwood(1, box, 0, -1),
            "A new torch inherited the previous occupant's activation");
        pass.ActivateTorchwood(*nextTorch);
        Require(pass.NextTorchwood(1, box, 0, -1) == nextTorch, "Reused torch slot could not activate");
    }
    using SaveRecordMapping::ReadSaveRecord;
    using SaveRecordMapping::WriteSaveRecord;
    ScopedBoard board;
    UI::board = &board;

    {
        PlayerInfo profile;
        profile.mFinishedAdventure = 1;
        ZenGarden garden;
        struct RestoreGarden {
            ZenGarden* garden;
            PlayerInfo* player;
            ~RestoreGarden() { Lawn::zenGarden = garden; Lawn::playerInfo = player; }
        } restore{ Lawn::zenGarden, Lawn::playerInfo};
        Lawn::zenGarden = &garden;
        Lawn::playerInfo = &profile;
        garden.mBoard = nullptr;
        profile.mNumPottedPlants = GARDEN_GIFT_CAPACITY - 2;
        for (int i = 0; i < profile.mNumPottedPlants; ++i)
        {
            auto& plant = profile.mPottedPlant[i];
            plant.mWhichZenGarden = GARDEN_MAIN;
            plant.mX = i % ZEN_MAX_GRIDSIZE_X;
            plant.mY = i / ZEN_MAX_GRIDSIZE_X;
        }
        auto* normal = board.AddPickup(100, 100, PICKUP_PRESENT_PLANT, PICKUP_MOTION_TOSS);
        Require(normal && garden.CanDropPottedPlantLoot(), "First gift took both free spaces");
        auto* award = board.AddPickup(120, 100, PICKUP_AWARD_PRESENT, PICKUP_MOTION_TOSS);
        Require(award && !garden.CanDropPottedPlantLoot() && !garden.IsZenGardenFull(false),
            "Unvisited garden failed to count both kinds of battle gift");
        normal->Collect(&board, BoardState::pickups.IndexOf(normal));
        normal->Collect(&board, BoardState::pickups.IndexOf(normal));
        Require(profile.mNumPottedPlants == GARDEN_GIFT_CAPACITY - 1 &&
            !garden.CanDropPottedPlantLoot(), "Gift pickup duplicated or lost a plant");
        board.FreePickup(BoardState::pickups.IndexOf(award));
        Require(garden.CanDropPottedPlantLoot(), "Collected or dead gift still reserved a garden space");
        board.ClearPickups();
        Require(!BoardState::giftPlants.Size(), "Clearing the coin pool retained garden slots");
        profile.mNumPottedPlants = 0;
        for (unsigned i = 0; i < GARDEN_GIFT_CAPACITY; ++i)
            Require(board.AddPickup(100, 100, PICKUP_PRESENT_PLANT, PICKUP_MOTION_TOSS) != nullptr,
                "Gift pool filled early");
        Require(!garden.CanDropPottedPlantLoot() &&
            !board.AddPickup(100, 100, PICKUP_AWARD_PRESENT, PICKUP_MOTION_TOSS) &&
            BoardState::pickups.Size() == GARDEN_GIFT_CAPACITY, "Gift overflow changed the coin pool");
        board.ClearPickups();
    }
    std::cout << "PASS garden gift reservations, collection, death and full pool reuse\n";

    {
        Pickup trophy, restored;
        trophy.PickupInitialize(&board, 100, 100, PICKUP_AWARD_GOLD_SUNFLOWER, PICKUP_MOTION_FROM_BOSS);
        trophy.mX = 25.125f;
        trophy.mY = 47.5f;
        trophy.mHitGround = true;
        const auto battleNow = static_cast<std::int64_t>(board.mLevelTimeNs);
        Require(trophy.mBirthTimeNs == battleNow, "Pickup was born on a different clock");
        trophy.mDisappearStartTimeNs = battleNow - 123'456'789;
        trophy.mFadeEndTimeNs = battleNow + 55'000'000;
        const auto bytes = WriteSaveRecord(trophy, battleNow);
        ReadSaveRecord(restored, bytes.data());
        SaveClockProjection::Bind(restored, battleNow);
        Require(restored.mBirthTimeNs == trophy.mBirthTimeNs &&
                restored.mFadeEndTimeNs == trophy.mFadeEndTimeNs &&
                restored.mDisappearStartTimeNs == trophy.mDisappearStartTimeNs,
                "Pickup clocks changed after rebinding to the same battle time");
        Require(restored.mWidth == 157 && restored.mHeight == 269 &&
            restored.mX == trophy.mX && restored.mY == trophy.mY &&
            restored.mType == trophy.mType && restored.mPickupMotion == trophy.mPickupMotion &&
            restored.mHitGround && restored.mNeedsBouncyArrow &&
            !restored.mHasBouncyArrow && !restored.mIsBeingCollected &&
            WriteSaveRecord(restored, battleNow) == bytes, "Packed pickup fields changed after reload");
    }
    {
        auto& pickups = BoardState::pickups;
        const auto children = Effects::animations->mAnimations.Size();
        constexpr PickupType kinds[] = {PICKUP_SMALLSUN, PICKUP_SUN, PICKUP_LARGESUN,
                                        PICKUP_SILVER, PICKUP_GOLD, PICKUP_DIAMOND};
        for (unsigned slot = 0; slot < PICKUP_POOL_CAPACITY; ++slot)
        {
            auto* item = board.AddPickup(200, 200, kinds[slot % std::size(kinds)], PICKUP_MOTION_TOSS);
            Require(item && pickups.bodies.IsAllocated(slot) && !item->mAttachments,
                "Pickup did not use its own animation slot");
        }
        RequireExhausted([&] { board.AddPickup(200, 200, PICKUP_SUN, PICKUP_MOTION_TOSS); });
        Require(Effects::animations->mAnimations.Size() == children, "Pickup overflow consumed an attachment");
        board.FreePickup(1);
        Require(board.AddPickup(200, 200, PICKUP_USABLE_SEED_PACKET, PICKUP_MOTION_TOSS) == &pickups[1] &&
            !pickups.bodies.IsAllocated(1), "Field card inherited a sun animation");
        board.ClearPickups();
        Require(!pickups.bodies.Size(), "Pickup animation survived owner teardown");
    }
    static_assert(sizeof(Pickup) == 64);
    Pickup gift, restoredCoin;
    GeneralReanimation preview;
    gift.PickupInitialize(&board, 100, 100, PICKUP_GOLD, PICKUP_MOTION_TOSS, -1, UINT32_MAX, &preview);
    gift.ResetTypeState(&board, PICKUP_PRESENT_PLANT);
    gift.GiftPlant(&board)->InitializePottedPlant(SEED_PEASHOOTER);
    gift.GiftPlant(&board)->mLastWateredTime = 123456;
    const auto giftBytes = WriteSaveRecord(gift);
    const auto giftSlotId = gift.mGiftID;
    Require(V7SaveSchema::Read(giftBytes, 4, 4) == giftSlotId, "Gift record lost its pool slot");
    const auto pot = WriteSaveRecord(*gift.GiftPlant(&board));
    PottedPlant copy{};
    ReadSaveRecord(copy, pot.data());
    Require(copy.mSeedType == SEED_PEASHOOTER && copy.mLastWateredTime == 123456,
        "Gift pool payload changed");
    gift.ResetTypeState(&board, PICKUP_USABLE_SEED_PACKET);
    Require(!gift.GiftPlant(&board) && !BoardState::giftPlants.IsAllocated(giftSlotId),
        "Gift to card conversion kept its old pool entry");
    gift.mCard.seed = SEED_CHERRYBOMB;
    gift.mCard.timesDropped = 2;
    gift.mVelocity = {0.25f, -2.5f};
    gift.mIsBeingCollected = true;
    ReadSaveRecord(restoredCoin, WriteSaveRecord(gift).data());
    Require(restoredCoin.mCard.seed == SEED_CHERRYBOMB && restoredCoin.mCard.timesDropped == 2, "Gift to card reuse failed");

    restoredCoin.DroppedUsableSeed(board.mLevelTimeNs);
    Require(!restoredCoin.mIsBeingCollected && restoredCoin.mCard.timesDropped == 3 &&
        restoredCoin.mVelocity.x == 0.25f && restoredCoin.mVelocity.y == -2.5f,
        "Reloading and dropping a held seed changed its flight");
    auto& trail = Lawn::zenGarden->mSnailTrail;
    trail.count = 1;
    GridItem snail(board, GRIDITEM_STINKY, 0, 0), item;
    snail.mGridItemState = GRIDITEM_STINKY_WALKING_LEFT;
    Require(trail.count == 0, "New snail inherited a previous garden trail");
    for (int i = 0; i < 29; ++i)
        trail.Push() = {float(i), 9.25f, 987654321 + i};
    Require(trail.At(0).mPosX == 28 && trail.At(11).mPosX == 17,
        "Snail ring lost chronological order");
    Require(!board.NeedSaveGame() || Lawn::gameMode != GAMEMODE_LIMBO_ZEN_GARDEN,
        "Garden unexpectedly enabled battle saves");
    snail.ResetTypeState(GRIDITEM_SCARY_POT);
    snail.mPot.type = SCARYPOT_SUN;
    snail.mPot.sunCount = 3;
    ReadSaveRecord(item, WriteSaveRecord(snail).data());
    Require(item.mPot.type == SCARYPOT_SUN && item.mPot.sunCount == 3, "Snail to pot reuse failed");

    auto& shotPool = BoardState::projectiles;
    auto* shot = board.AddProjectile(300, 120, BoardDrawPlacement::BeforeBackdrop(), 0, PROJECTILE_COBBIG);
    const auto restoredSlot = shotPool.Alloc(300, 120, BoardDrawPlacement::BeforeBackdrop(), 0, PROJECTILE_PEA);
    auto& restoredShot = shotPool[restoredSlot];
    const auto restoreShot = [&] {
        ReadSaveRecord(restoredShot, WriteSaveRecord(*shot).data());
    };
    shot->mRotation = 0.375f;
    shot->mRotationSpeed = -0.0625f;
    shot->mCob = {556.5f, 3};
    restoreShot();
    Require(restoredShot.mRotation == 0.375f && restoredShot.mRotationSpeed == -0.0625f,
        "Projectile rotation changed on reload");
    Require(restoredShot.mCob.row == 3 && restoredShot.mCob.x == 556.5f, "Cob coordinates changed");
    shot->mProjectileType = PROJECTILE_SPIKE;
    shot->mMotionType = MOTION_HOMING;
    shot->mTargetZombieID = static_cast<ZombieID>(0x12340005);
    restoreShot();
    Require(restoredShot.mTargetZombieID == shot->mTargetZombieID, "Homing ID changed");
    shot->mProjectileType = PROJECTILE_PEA;
    shot->mMotionType = MOTION_STRAIGHT;
    shot->mHitTorchwoodGridX = 4;
    restoreShot();
    Require(restoredShot.mHitTorchwoodGridX == 4, "Pea torch history changed");
    shotPool.Free(restoredSlot);

    AttachmentRef links;
    const auto attachSun = [](AttachmentRef& owner, int index) {
        auto* child = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
        return LinkReanim(owner, Effects::ReanimationGetID(child), float(index), 0);
    };
    auto& pool = Effects::animations->mAnimations;
    const auto before = pool.Size();
    for (unsigned i = 0; i < MAX_EFFECTS_PER_ATTACHMENT; ++i)
        Require(attachSun(links, i), "Attachment capacity reduced");
    Require(IsFullOfAttachments(links) && !attachSun(links, 16), "Overflow invalidated a live effect");
    const auto childAt = [&](unsigned index) -> AttachReanim* {
        const auto* list = links.Get();
        if (!list || index >= list->top) return nullptr;
        const auto id = list->Values()[index];
        if (id & AttachmentHandle::Particle) return nullptr;
        return &pool[AttachmentHandle::AnimationSlot(id)];
    };
    ReanimationID middle = REANIMATIONID_NULL;
    for (unsigned i = 0; i < MAX_EFFECTS_PER_ATTACHMENT; ++i)
    {
        auto* current = childAt(i);
        Require(current && current->mOffset.m02 == i, "Wrong tail insertion order");
        if (i == 7) middle = Effects::animations->IDOf(&current->mAnimation);
    }
    Require(!childAt(16) && Effects::animations->Release(middle), "Middle release failed");
    auto* last = attachSun(links, 16);
    for (unsigned i = 0; i < MAX_EFFECTS_PER_ATTACHMENT; ++i)
    {
        auto* current = childAt(i);
        Require(current && current->mOffset.m02 == (i < 7 ? i : i + 1), "Middle removal changed order");
        if (i == 15) Require(current == last, "Append reused an interior position");
    }
    Require(!childAt(16) && !Effects::animations->Find(middle), "Broken tail after middle removal");
    AttachmentDie(links.Get());
    Require(!links && pool.Size() == before, "Attachment group retained a child");
    {
        auto& holder = *Effects::animations;
        const auto owners = holder.mLooseAttachmentOwners.size();
        const auto groups = holder.mAttachmentGroups.Size();
        const auto placement = BoardDrawPlacement::BeforeBackdrop();
        const auto spawn = [&] { return Effects::NewAttachedReanimation(0, 0, placement, REANIM_SUN, 0); };
        SingleAttachment single;
        Require(LinkReanim(single, Effects::ReanimationGetID(spawn()), 1, 2), "Missing direct animation");
        const auto id = holder.PackedID(single.slot);
        Require(!LinkReanim(single, Effects::ReanimationGetID(spawn()), 3, 4) && holder.Release(id) &&
            !single && pool.Size() == before, "Single capacity or unlink failed");

        const auto arrow = Effects::AddTodParticle(0, 0, placement, PARTICLE_COIN_PICKUP_ARROW,
            0, 0, ParticleOwner::Object);
        Require(LinkParticle(single, arrow, 0, 0) && single.slot == arrow, "Expected a raw particle slot");
        Effects::particles->FreeParticleCluster(arrow);
        Require(!single && holder.mLooseAttachmentOwners.size() == owners &&
            holder.mAttachmentGroups.Size() == groups && pool.Size() == before, "Leaked a direct child or owner");

        // An unfinished read must not turn the wire key into a runtime handle.
        single.SetPendingKey(0);
        Require(!single && single.PendingKey() == 0, "A saved key looked live");
    }
    {
        GeneralReanimation body;
        body.ReanimationInitializeType(0, 0, REANIM_SUN, 0);
        const auto attach = [&](unsigned number) {
            auto* child = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            return body.AttachReanimToTrackIndex(0, Effects::ReanimationGetID(child), static_cast<float>(number), 0);
        };
        const auto groupsBefore = Effects::animations->mAttachmentGroups.Size();
        for (unsigned i = 0; i < SMALL_ATTACHMENT_LIMIT; ++i)
            Require(attach(i), "Track attachment rejected early");
        const auto& track = body.ReadTrack(0);
        const auto* items = track.mAttachments.Get();
        Require(items && items->top == SMALL_ATTACHMENT_LIMIT && !attach(SMALL_ATTACHMENT_LIMIT) &&
            pool.Size() == before + SMALL_ATTACHMENT_LIMIT, "Track overflow displaced a child or leaked its slot");
        const unsigned removed = AttachmentHandle::AnimationSlot(items->Values()[1]);
        Require(Effects::animations->Release(pool.PackedID(removed)) && attach(SMALL_ATTACHMENT_LIMIT),
            "Track group did not accept a replacement");
        for (unsigned i = 0; i < SMALL_ATTACHMENT_LIMIT; ++i)
        {
            const auto slot = AttachmentHandle::AnimationSlot(items->Values()[i]);
            Require(pool[slot].mOffset.m02 == static_cast<float>(i == 0 ? 0 : i + 1), "Track child order changed after removal");
        }
        const auto particle = Effects::AddTodParticle(0, 0, BoardDrawPlacement::BeforeBackdrop(),
            PARTICLE_SNOWPEA_TRAIL, 0, 0, ParticleOwner::Object);
        Require(!body.AttachParticleToTrackIndex(0, particle, 0, 0) && !Effects::particles->FindCluster(particle),
            "Rejected child particle remained in its pool");
        AttachmentDie(body.EditTrack(0).mAttachments.Get());
        Require(!track.mAttachments && pool.Size() == before &&
            Effects::animations->mAttachmentGroups.Size() == groupsBefore, "Unreleased track group");
    }

    const auto initialGroups = Effects::animations->mAttachmentGroups.Size();
    std::vector<AttachmentRef> owners(std::max(2 * ReanimationHolder::PageSize, AttachmentPool::PageSize) + 1);
    for (unsigned i = 0; i < owners.size(); ++i)
        Require(attachSun(owners[i], i), "Single-slot allocation failed");
    Require(owners.back().slot >= (1u << AttachmentPool::SlotPageShift), "Attachment blocks did not cross pages");
    const auto lastSlot = FirstAnimationSlot(owners.back().Get());
    Require(lastSlot >= (2u << 16) && FirstReanim(owners.back().Get()) == &pool[lastSlot],
        "Attachment head lost the page number");
    for (auto& owner : owners) AttachmentDie(owner.Get());
    Require(pool.Size() == before && Effects::animations->mAttachmentGroups.Size() == initialGroups,
        "Released groups leaked attachment slots");

    // Reuse occupied slots, then discard whole pools with live external payloads.
    for (int i = 0; i < 32; ++i)
    {
        auto* reward = board.PickupAtSlot(BoardState::pickups.Alloc());
        reward->ResetTypeState(&board, PICKUP_AWARD_PRESENT);
        auto* pet = board.AddGridItem(GRIDITEM_STINKY, 0, 0);
        Require(reward->GiftPlant(&board) && pet && Lawn::zenGarden->mSnailTrail.count == 0, "Invalid reused payload");
        if (i % 2)
        {
            board.ClearPickups();
            board.ClearGridItems();
        }
        else
        {
            board.FreePickup(BoardState::pickups.IndexOf(reward));
            board.FreeGridItem(BoardState::gridItems.IndexOf(pet));
        }
    }
    UI::board = nullptr;
    std::cout << "PASS compact pools: gift, snail, pot, projectile and attachment pool capacity and reuse\n";
}

void ScaredyLaunchRuntime()
{
    const auto mode = Lawn::gameMode;
    const auto scene = Lawn::gameScene;
    Lawn::gameMode = GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS;
    Lawn::gameScene = SCENE_PLAYING;
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 11;
    board.mBackground = BACKGROUND_2_NIGHT;
    for (auto& row : board.mPlantRow)
        row = PLANTROW_NORMAL;
    auto* plant = board.NewPlant(5, 4, SEED_SCAREDYSHROOM, SEED_NONE);
    auto* enemy = board.AddZombieInRow(ZOMBIE_TRAFFIC_CONE, 4, 0);
    enemy->Visuals().mX = plant->mX + 30;
    enemy->Visuals().mY = plant->mY;
    auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
    constexpr std::int64_t step = 10'000'000;
    plant->NextLaunchTimeNs() = now + plant->Ability().mLaunchPeriodNs;
    const auto advance = [&] {
        now += step;
        plant->Update(now, now, now, step);
    };
    advance();
    Require(plant->mState == STATE_SCAREDYSHROOM_LOWERING, "Scaredy-shroom did not lower");
    for (int i = 0; i < 450; ++i)
    {
        advance();
        Require(plant->ShootingEndTimeNs() == 0 && BoardState::projectiles.Size() == 0,
            "Scaredy-shroom fired while hiding from a nearby conehead");
    }
    Require(plant->mState == STATE_SCAREDYSHROOM_SCARED, "Scaredy-shroom did not stay hidden");
    enemy->Visuals().mX = plant->mX + 200;
    for (int i = 0; i < 350 && !BoardState::projectiles.Size(); ++i)
    {
        advance();
        Require(plant->mState == STATE_READY || plant->ShootingEndTimeNs() == 0,
            "Scaredy-shroom fired before standing up");
    }
    Require(BoardState::projectiles.Size() == 1, "Scaredy-shroom failed to resume shooting");
    UI::board = nullptr;
    Lawn::gameMode = mode;
    Lawn::gameScene = scene;
}

void DamageAppearanceRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 1;
    board.mBackground = BACKGROUND_1_DAY;
    board.mPlantRow[1] = PLANTROW_NORMAL;
    const auto& clusters = Effects::particles->mClusters;
    int col = 0;
    for (auto type : {SEED_WALLNUT, SEED_TALLNUT, SEED_PUMPKINSHELL, SEED_GARLIC})
    {
        auto* plant = board.NewPlant(col++, 1, type, SEED_NONE);
        auto* body = Effects::ReanimationGet(plant->BodyReanimID());
        const auto track = type == SEED_PUMPKINSHELL ? ReanimTrackId::Pumpkin_front :
            type == SEED_TALLNUT ? ReanimTrackId::anim_idle : ReanimTrackId::anim_face;
        const auto initial = clusters.Size();
        const unsigned debris = type == SEED_WALLNUT || type == SEED_TALLNUT ? 1 : 0;
        const int maxHealth = plant->mPlantMaxHealth;
        plant->TakeDamage(maxHealth - maxHealth * 2 / 3);
        Require(body->VariantOption(track) == 0 && clusters.Size() == initial, "Damage at first threshold");
        plant->TakeDamage(1);
        Require(body->VariantOption(track) == 1 && clusters.Size() == initial + debris, "First crack");
        plant->TakeDamage(plant->mPlantHealth - maxHealth / 3);
        Require(body->VariantOption(track) == 1 && clusters.Size() == initial + debris, "Duplicate debris");
        plant->ReceiveBite(0, 0, 0, 1);
        Require(body->VariantOption(track) == 2 && clusters.Size() == initial + 2 * debris, "Second crack");
        if (type == SEED_GARLIC) {
            // Verify the actual BLANK result as well as texture selection.
            auto& render = *App::ddInterface->mRenderInterface;
            auto draw = [&](bool all) {
                std::unique_ptr<Image> target(render.CreateRenderImage(180,180));
                {
                    GpuImageDrawScope destination(render,target.get());
                    Graphics g(target.get());
                    g.mColor = Color::Black;
                    g.FillRect(0,0,180,180);
                    g.Translate(30,30);
                    if (all)
                        body->Draw(&g);
                    else {
                        constexpr ReanimRange face[] = {{ReanimTracks::Garlic::anim_face,6}};
                        body->DrawRanges(&g,face);
                    }
                }
                render.Flush();
                return render.ReadImagePixels(*target).pixels;
            };
            const auto damaged = draw(true);
            Require(body->ValidAppearance() && damaged == draw(false),
                "Severely damaged garlic retained its stem");
            const auto appearance = body->mVariant;
            body->mVariant = body->ImageVariant();
            Require(damaged != draw(true), "Garlic fixture did not exercise the stem tracks");
            body->mVariant = appearance | 0xff000000u;
            Require(!body->ValidAppearance(), "Invalid appearance selector was accepted");
            body->mVariant = appearance;
        }
        auto* fresh = board.NewPlant(col++, 1, type, SEED_NONE);
        fresh->TakeDamage(fresh->mPlantHealth - 1);
        Require(Effects::ReanimationGet(fresh->BodyReanimID())->VariantOption(track) == 2 &&
            clusters.Size() == initial + 3 * debris, "A single hit crossing both thresholds");
    }
    UI::board = nullptr;
    std::cout << "PASS immediate plant damage appearance, thresholds and debris\n";
}

void CoffeeShovelRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 31;
    board.mNumWaves = 20;
    board.mBackground = BACKGROUND_3_POOL;
    board.mPlantRow[1] = PLANTROW_NORMAL;
    board.mBoardFadeOutCounter.mEndNs = -1;
    for (int col : {2, 3})
    {
        auto* mushroom = board.NewPlant(col, 1, SEED_PUFFSHROOM, SEED_NONE);
        auto* coffee = board.NewPlant(col, 1, SEED_INSTANT_COFFEE, SEED_NONE);
        const int x = board.GridToPixelX(col, 1) + 40;
        const int y = board.GridToPixelY(col, 1);
        Require(mushroom->mIsAsleep && board.SpecialPlantHitTest(x + 14, y) == coffee &&
            !board.SpecialPlantHitTest(x + 15, y), "Coffee shovel radius changed");
        if (col == 3)
            coffee->DoSpecial(1'000'000'000, 1'000'000'000, 1'000'000'000);
        const auto wake = mushroom->Ability().mWakeUpEndTimeNs;
        Require((wake > 0) == (col == 3), "Coffee did not schedule wake-up at activation");
        board.mCursorObject->mCursorType = CURSOR_TYPE_SHOVEL;
        auto& mouse = *App::widgetManager;
        const int previousX = mouse.mLastMouseX, previousY = mouse.mLastMouseY;
        mouse.mLastMouseX = board.mX + x;
        mouse.mLastMouseY = board.mY + y;
        board.UpdateMousePosition();
        Require(coffee->mHighlighted && !mushroom->mHighlighted, "Shovel hover selected the wrong layer");
        mouse.mLastMouseX = board.mX + board.GridToPixelX(7, 1) + 40;
        board.UpdateMousePosition();
        Require(!coffee->mHighlighted, "Shovel hover survived a miss");
        mouse.mLastMouseX = previousX;
        mouse.mLastMouseY = previousY;
        const auto coffeeID = BoardState::plants.IDOf(coffee);
        board.MouseDownWithTool(x, y, 1, CURSOR_TYPE_SHOVEL);
        Require(!BoardState::plants.Find(coffeeID) && !mushroom->IsDead() && mushroom->Ability().mWakeUpEndTimeNs == wake,
            "Shoveling coffee changed its underlying mushroom");
    }
    // The upper shell extends 5 px into the next pool row. Both targets can hit.
    auto* shell = board.NewPlant(4, 0, SEED_PUMPKINSHELL, SEED_NONE);
    auto* bean = board.NewPlant(4, 1, SEED_INSTANT_COFFEE, SEED_NONE);
    const int center = board.GridToPixelX(4, 1) + 40;
    const int edge = board.GridToPixelY(4, 1) + 5;
    Require(board.SpecialPlantHitTest(center, edge) == shell &&
        board.SpecialPlantHitTest(center, edge + 1) == bean, "Cross-row special hit lost slot priority");
    auto* right = board.NewPlant(6, 1, SEED_PUMPKINSHELL, SEED_NONE);
    board.NewPlant(5, 1, SEED_PUMPKINSHELL, SEED_NONE);
    Require(board.SpecialPlantHitTest(board.GridToPixelX(6, 1), board.GridToPixelY(6, 1) + 40) == right,
        "Overlapping shells used column order instead of slot order");
    UI::board = nullptr;
    std::cout << "PASS coffee shovel before and after activation\n";
}

void FirstAidHighlightRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 1;
    board.mBackground = BACKGROUND_1_DAY;
    board.mPlantRow[2] = PLANTROW_NORMAL;
    board.mIceMinX[2] = 1000;
    auto& purchased = Lawn::playerInfo->mPurchases[STORE_ITEM_FIRSTAID];
    const auto saved = purchased;
    auto& cursor = *board.mCursorObject;
    cursor.mCursorType = CURSOR_TYPE_PLANT_FROM_BANK;
    for (const auto type : {SEED_WALLNUT, SEED_TALLNUT})
    {
        const int col = type == SEED_WALLNUT ? 2 : 3;
        board.mGridSquareType[col][2] = GRIDSQUARE_GRASS;
        auto* nut = board.NewPlant(col, 2, type, SEED_NONE);
        auto* shell = board.NewPlant(col, 2, SEED_PUMPKINSHELL, SEED_NONE);
        const int x = board.GridToPixelX(col, 2) + 40;
        const int y = board.GridToPixelY(col, 2) + 40;
        for (auto* target : {nut, shell})
        {
            cursor.mType = target->mSeedType;
            target->mPlantHealth = target->mPlantMaxHealth * 2 / 3;
            purchased = 1;
            board.UpdatePointerHighlights(x, y);
            Require(!nut->mHighlighted && !shell->mHighlighted, "First aid at health threshold");
            --target->mPlantHealth;
            purchased = 0;
            board.UpdatePointerHighlights(x, y);
            Require(!nut->mHighlighted && !shell->mHighlighted, "Unpurchased first aid");
            purchased = 1;
            board.UpdatePointerHighlights(x, y);
            Require(nut->mHighlighted == (target == nut) && shell->mHighlighted == (target == shell),
                "First aid highlighted the wrong plant layer");
        }
        cursor.mCursorType = CURSOR_TYPE_NORMAL;
        board.UpdatePointerHighlights(x, y);
        Require(!nut->mHighlighted && !shell->mHighlighted, "First aid highlight persisted");
        cursor.mCursorType = CURSOR_TYPE_PLANT_FROM_BANK;
    }
    purchased = saved;
    UI::board = nullptr;
    std::cout << "PASS first aid highlights on stacked nuts and shells\n";
}

void HeldUpgradeHighlightRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 1;
    board.mBackground = BACKGROUND_1_DAY;
    board.mPlantRow[2] = PLANTROW_NORMAL;
    board.mIceMinX[2] = 1000;
    for (int col = 1; col <= 4; ++col)
        board.mGridSquareType[col][2] = GRIDSQUARE_GRASS;
    auto* repeater = board.NewPlant(1, 2, SEED_REPEATER, SEED_NONE);
    auto* sunflower = board.NewPlant(2, 2, SEED_SUNFLOWER, SEED_NONE);
    auto* left = board.NewPlant(3, 2, SEED_KERNELPULT, SEED_NONE);
    auto* right = board.NewPlant(4, 2, SEED_KERNELPULT, SEED_NONE);
    auto& cursor = *board.mCursorObject;
    board.mSeedBank->mNumPackets = 4;
    auto& packets = board.mSeedBank->mSeedPackets;
    packets[0].SetPacketType(SEED_GATLINGPEA, SEED_NONE);
    packets[1].SetPacketType(SEED_TWINSUNFLOWER, SEED_NONE);
    packets[2].SetPacketType(SEED_COBCANNON, SEED_NONE);
    packets[3].SetPacketType(SEED_PEASHOOTER, SEED_NONE);
    const auto check = [&](SeedType expectedBase) {
        board.mLevelTimeNs = 450'000'000;
        board.UpdateGameObjects(0);
        for (Plant* plant : {repeater, sunflower, left, right})
        {
            const auto expected = plant->mSeedType == expectedBase ? GetFlashingColorNs(board.mLevelTimeNs, 900'000'000) : Color::White;
            Require(Effects::ReanimationGet(plant->BodyReanimID())->mColorOverride == expected,
                "Upgrade highlight followed an unheld card or persisted after cancel");
        }
    };
    cursor.mCursorType = CURSOR_TYPE_PLANT_FROM_BANK;
    for (int index : {0, 1, 2, 3})
    {
        cursor.mSeedBankIndex = index;
        cursor.mType = packets[index].mPacketType;
        constexpr SeedType bases[]{SEED_REPEATER, SEED_SUNFLOWER, SEED_KERNELPULT, SEED_NONE};
        check(bases[index]);
    }
    cursor.mCursorType = CURSOR_TYPE_PLANT_FROM_PICKUP;
    cursor.mType = SEED_IMITATER;
    cursor.mImitaterType = SEED_GATLINGPEA;
    check(SEED_REPEATER);
    cursor.mCursorType = CURSOR_TYPE_NORMAL;
    check(SEED_NONE); // A stale card type on an empty cursor must not select a base.
    cursor.mCursorType = CURSOR_TYPE_PLANT_FROM_BANK;
    cursor.mType = SEED_COBCANNON;
    check(SEED_KERNELPULT);
    board.ClearCursor();
    Require(PlantHighlight(board).base == SEED_NONE, "Cleared card retained its upgrade base");
    check(SEED_NONE);
    board.mSeedBank->mNumPackets = 10;
    for (int i = 0; i < 8; ++i)
        packets[i].SetPacketType(static_cast<SeedType>(SEED_GATLINGPEA + i), SEED_NONE);
    packets[8].SetPacketType(SEED_IMITATER, SEED_COBCANNON);
    packets[9].SetPacketType(SEED_GATLINGPEA, SEED_NONE);
    const auto checkBank = [&] {
        UpgradeBases bases;
        for (int i = 9; i >= 0; --i)
        {
            const SeedType seed = packets[i].EffectiveSeed();
            Require(bases.Met(board, i, seed) == board.Met(seed), "Draw-time upgrade availability differs from pickup");
        }
    };
    checkBank();
    packets[0].SetPacketType(SEED_PEASHOOTER, SEED_NONE);
    packets[7].SetPacketType(SEED_SUNFLOWER, SEED_NONE);
    checkBank(); // Only the imitater now requests the cannon pair.
    board.mGridSquareType[5][2] = GRIDSQUARE_POOL;
    board.NewPlant(5, 2, SEED_LILYPAD, SEED_NONE);
    board.NewPlant(4, 2, SEED_PUMPKINSHELL, SEED_NONE);
    checkBank();
    board.NewPlant(5, 2, SEED_PEASHOOTER, SEED_NONE);
    repeater->Die(board.mLevelTimeNs, board.mLevelTimeNs, board.mLevelTimeNs);
    checkBank();
    std::cout << "PASS seed bank bases across draws, imitater, blocked cannon, occupied lily and dead base\n";
    UI::board = nullptr;
    std::cout << "PASS only the held upgrade highlights its base, including both kernel-pults and cancel\n";
}

void LightAndSideRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 31;
    board.mNumWaves = 20;
    board.mBackground = BACKGROUND_4_FOG;
    for (auto& row : board.mPlantRow)
        row = PLANTROW_NORMAL;
    const auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
    board.mFogBlownCountDown.Arm(board.mFieldTimeNs, 0);
    board.mFogOffset = 0;
    const auto fog = [&] {
        board.mGridCelFog[8][2] = 100;
        board.UpdateFog();
        return board.mGridCelFog[8][2];
    };
    auto* torch = board.NewPlant(8, 2, SEED_TORCHWOOD, SEED_NONE);
    Require(fog() == 97 && !board.HasPlanternNearPot(8, 2), "Torch revealed a vase");
    auto* lamp = board.NewPlant(7, 2, SEED_PLANTERN, SEED_NONE);
    Require(fog() == 91 && board.HasPlanternNearPot(8, 3), "Overlapping light did not stack");
    board.mFogOffset = 200;
    Require(fog() == 97 && board.HasPlanternNearPot(8, 3), "Fog moved the vase coverage");
    board.mFogOffset = 0;
    lamp->mPlantCol = 2;
    board.MovePlantCellBucket(lamp, 2, 7);
    Require(!board.HasPlanternNearPot(8, 3) && board.HasPlanternNearPot(1, 1) && fog() == 97,
        "Light movement left stale coverage");
    torch->Die(now, now, now);
    Require(fog() == 103, "Dead torch still clears fog");
    board.RebuildPlantCellBucket();
    Require(board.HasPlanternNearPot(2, 2), "Rebuild lost light coverage");
    auto* thief = board.AddZombieInRow(ZOMBIE_BUNGEE, 2, 0);
    thief->mBungee.mTargetPlantID = static_cast<PlantID>(BoardState::plants.IDOf(lamp));
    lamp->SetBungeeState(GETTING_GRABBED_BY_BUNGEE);
    Require(!BoardState::plants.bodies.Render(lamp->mActorSlot).ready, "Grabbed plant retained a prepared cell draw");
    Require(board.HasPlanternNearPot(2, 2), "Grabbing extinguished the lamp too early");
    thief->BungeeLiftTarget(now);
    Require(!board.HasPlanternNearPot(2, 2), "Lifted lamp retained coverage");

    auto* scared = board.NewPlant(3, 0, SEED_SCAREDYSHROOM, SEED_NONE);
    scared->mState = STATE_READY;
    scared->ShootingEndTimeNs() = 0;
    auto* friendly = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
    friendly->StartMindControlled();
    friendly->Visuals().mX = scared->mX - 30;
    friendly->Visuals().mY = scared->mY;
    scared->UpdateScaredyShroom(now);
    Require(scared->mState == STATE_READY, "Scaredy-shroom feared a charmed zombie");
    auto* enemy = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
    enemy->Visuals().mX = friendly->Visuals().mX;
    enemy->Visuals().mY = friendly->Visuals().mY;
    scared->UpdateScaredyShroom(now);
    Require(scared->mState == STATE_SCAREDYSHROOM_LOWERING, "Scaredy-shroom missed a normal zombie");
    for (auto side : {ZombieSide::Normal, ZombieSide::Charmed})
    {
        auto* expected = side == ZombieSide::Normal ? enemy : friendly;
        Zombie* cursor = nullptr;
        ZombieRowCursor rowCursor;
        ZombieRowCursor damage;
        Require(board.ZombieRowRangeSize(0, 1, side) == 1 &&
            board.IterateZombiesInRowRange(0, 1, rowCursor, cursor, side) && cursor == expected &&
            !board.IterateZombiesInRowRange(0, 1, rowCursor, cursor, side) &&
            board.NextDamageTarget(0, 1, side, damage) == expected && !board.NextDamageTarget(0, 1, side, damage),
            "Mixed row leaked into side query");
    }
    UI::board = nullptr;
    std::cout << "PASS overlapping lights, bungee, fog offset, fear and side queries\n";
}

void BiteContactRuntime()
{
    const auto savedMode = Lawn::gameMode;
    Lawn::gameMode = GAMEMODE_ADVENTURE;
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 31;
    board.mNumWaves = 20;
    board.mBackground = BACKGROUND_1_DAY;
    Sexy::ApplySimulationStep(5'000'000);
    auto* eater = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
    eater->mBirthTimeNs = 0;
    constexpr long long now = 6'010'000'000;
    auto bite = [&](Plant* plant, int expected) {
        const int before = plant->mPlantHealth;
        plant->Ability().mRecentlyEatenEndTimeNs = 0;
        const BoardState::ActorAction observeBite;
        eater->EatPlant(now, now, now, plant);
        Require(eater->Visuals().mIsEating && before - plant->mPlantHealth == expected &&
            plant->Ability().mRecentlyEatenEndTimeNs == (expected ? now + 500'000'000 : 0),
            "Bite contact changed chewing, health or hit timing");
    };
    auto* cherry = board.NewPlant(0, 0, SEED_CHERRYBOMB);
    bite(cherry, 0);
    auto* ice = board.NewPlant(1, 0, SEED_ICESHROOM);
    ice->mIsAsleep = false;
    bite(ice, 0);
    ice->mIsAsleep = true;
    bite(ice, DAMAGE_PER_EAT);
    auto* mine = board.NewPlant(2, 0, SEED_POTATOMINE);
    mine->mState = STATE_NOTREADY;
    bite(mine, DAMAGE_PER_EAT);
    mine->mState = STATE_POTATO_ARMED;
    bite(mine, 0);
    auto* pot = board.NewPlant(3, 0, SEED_FLOWERPOT);
    pot->mState = STATE_FLOWERPOT_INVULNERABLE;
    bite(pot, 0);
    auto* blover = board.NewPlant(4, 0, SEED_BLOVER);
    eater->Visuals().mChilledEndTimeNs = now + 100'000'000;
    bite(blover, 0);
    Require(blover->mState == STATE_DOINGSPECIAL, "Chill delayed Blover contact");
    auto* nut = board.NewPlant(5, 0, SEED_WALLNUT);
    bite(nut, 0);
    eater->Visuals().mChilledEndTimeNs = 0;
    eater->Visuals().mShotFlashEndTimeNs = 0;
    auto* tall = board.NewPlant(7, 0, SEED_TALLNUT);
    auto* shell = board.NewPlant(8, 0, SEED_PUMPKINSHELL);
    for (auto* target : {nut, tall, shell})
        bite(target, DAMAGE_PER_EAT);
    Lawn::gameMode = GAMEMODE_PUZZLE_I_ZOMBIE_1;
    // The same plants now receive the IZ bite. A normal hit adds a 25-tick flash.
    constexpr auto hit = now - 5'250'000'000LL;
    eater->TakeBodyDamage(hit, hit, hit, 1, 0);
    for (auto* target : {nut, tall, shell})
        bite(target, DAMAGE_PER_EAT);
    --eater->Visuals().mShotFlashEndTimeNs;
    for (auto* target : {nut, tall, shell})
        bite(target, 2 * DAMAGE_PER_EAT);
    bite(ice, DAMAGE_PER_EAT);
    auto* flower = board.NewPlant(6, 0, SEED_SUNFLOWER);
    flower->mPlantHealth = DAMAGE_PER_EAT;
    const auto eaten = board.mPlantsEaten;
    const auto coins = BoardState::pickups.Size();
    const auto flowerID = BoardState::plants.IDOf(flower);
    bite(flower, DAMAGE_PER_EAT);
    Require(!BoardState::plants.Find(flowerID) && board.mPlantsEaten == eaten + 1 && BoardState::pickups.Size() == coins + 1,
        "Lethal I-Zombie bite lost its last sun or counted the kill twice");

    auto* car = board.AddZombieInRow(ZOMBIE_ZAMBONI, 1, 0);
    car->Visuals().mX = 400.0f;
    car->mVelX = 0.1f;
    board.mLevelTimeNs = car->Visuals().mShotFlashEndTimeNs + 5'000'000'000LL;
    board.mChallenge->IZombieUpdate();
    Require(car->mVelX == 0.1f, "I-Zombie rerolled speed at the exact five-second boundary");
    ++board.mLevelTimeNs;
    board.mChallenge->IZombieUpdate();
    car->UpdateZamboni(board.mLevelTimeNs);
    Require(car->mVelX >= 0.23f && car->mVelX <= 0.37f, "Zamboni lost its IZ speed at X=400");
    car->Visuals().mX = 500.0f;
    car->UpdateZamboni(board.mLevelTimeNs);
    Require(std::abs(car->mVelX - 0.15f) < 0.00001f, "Zamboni ignored its position speed curve");
    Lawn::gameMode = savedMode;
    UI::board = nullptr;
    std::cout << "PASS bite contact, immunity, chill, nut bonus and lethal sun\n";
}

void MixedActorTypesRuntime()
{
    const auto savedMode = Lawn::gameMode;
    const auto savedScene = Lawn::gameScene;
    Lawn::gameMode = GAMEMODE_MINIGAME_LAST_STAND;
    Lawn::gameScene = SCENE_PLAYING;
    ScopedBoard board;
    UI::board = &board;
    board.InitLevel();
    board.StartLevel();
    board.mChallenge->mChallengeState = STATECHALLENGE_LAST_STAND_ONSLAUGHT;
    auto* wall = board.NewPlant(1, 0, SEED_WALLNUT);
    auto* rolling = board.NewPlant(1, 0, ActorTypes::BowlingWallnut);
    auto* red = board.NewPlant(1, 1, SEED_EXPLODE_O_NUT);
    auto* giant = board.AddPlant(1, 4, SEED_GIANT_WALLNUT);
    auto* normal = board.NewPlant(2, 0, SEED_SUNFLOWER);
    auto* decoy = board.NewPlant(2, 1, ActorTypes::DisguisedSunflower);
    auto* imp = board.AddZombieInRow(ZOMBIE_IMP, 0, 0);
    auto* weak = board.AddZombieInRow(ActorTypes::IZombieImp, 0, 0);
    auto* digger = board.AddZombieInRow(ActorTypes::IZombieDigger, 0, 0);
    Require(wall && rolling && red && giant && normal && decoy && imp && weak && digger,
        "Mixed actor setup failed");
    Require(board.GetTopPlantAt(1, 0, TOPPLANT_EATING_ORDER) == wall && !imp->CanTargetPlant(rolling, ATTACKTYPE_CHEW),
        "A rolling nut blocked its stationary neighbor");
    Require(weak->mBodyHealth == 70 && weak->mBodyMaxHealth == 70 && imp->mBodyHealth == 270,
        "Ordinary and I-Zombie imps shared a health profile");
    for (auto* plant : {normal, decoy, wall})
        Require(!plant->UsesPaperStyle() && plant->BodyReanim()->mAnimRate > 0,
            "I-Zombie abilities changed an ordinary board's appearance");
    const auto coins = BoardState::pickups.Size();
    normal->ReceiveBite(0, 0, 0, 21);
    Require(BoardState::pickups.Size() == coins, "Normal sunflower used a decoy drop");
    decoy->ReceiveBite(0, 0, 0, 21);
    Require(BoardState::pickups.Size() == coins + 1, "Decoy failed to release sun outside I-Zombie");
    const auto wallX = wall->mX;
    const auto rollingX = rolling->mX;
    const auto redX = red->mX;
    const auto giantX = giant->mX;
    constexpr auto step = 100'000'000LL;
    const auto advancePlants = [&] {
        board.mLevelTimeNs += step;
        Effects::animations->mBattleTimeNs = board.mLevelTimeNs;
        Effects::animations->mVisualTimeNs += step;
        const BoardState::ActorAction actions;
        PlantCollisionPass collisions(board);
        BoardState::Plants::Update(board, collisions, actions, step);
    };
    advancePlants();
    Require(normal->LaunchClockActive() && !decoy->LaunchClockActive(),
        "The sunflower and its decoy shared a production clock");
    Require(wall->mX == wallX, "Stationary wallnut moved");
    Require(rolling->mX > rollingX, "Wallnut did not roll");
    Require(red->mX > redX, "Explode-o-nut did not roll");
    Require(giant->mX > giantX, "Giant wallnut did not roll");
    digger->Visuals().mZombiePhase = PHASE_DIGGER_WALKING;
    digger->PickRandomSpeed(step);
    Require(digger->mVelX == 0.23f, "I-Zombie digger lost its walking speed");
    const auto decoyID = BoardState::plants.IDOf(decoy);
    const auto rollingID = BoardState::plants.IDOf(rolling);
    const auto redID = BoardState::plants.IDOf(red);
    const auto giantID = BoardState::plants.IDOf(giant);
    const float savedRedX = red->mX;
    const float savedGiantX = giant->mX;
    // Simulate a stationary giant from the previous preview.
    giant->Ability().mBowling = {};
    giant->BodyReanim()->ApplyRate(0.0f);
    const auto weakID = board.ZombieGetID(weak);
    const auto path = (std::filesystem::current_path() / "mixed-actor-types.dat64").string();
    Require(LawnSaveGame(&board, path) && LawnLoadGame(&board, path), "Mixed actor save round trip failed");
    std::filesystem::remove(path);
    decoy = BoardState::plants.Find(decoyID);
    rolling = BoardState::plants.Find(rollingID);
    weak = board.ZombieTryToGet(weakID);
    Require(decoy && decoy->mForm == PlantForm::SunDecoy && !decoy->UsesPaperStyle() && rolling && rolling->IsBowlingNut() && weak,
        "Mixed actor forms were lost during load");
    red = BoardState::plants.Find(redID);
    giant = BoardState::plants.Find(giantID);
    Require(red && giant && red->IsBowlingNut() && giant->IsBowlingNut() &&
        red->mX == savedRedX && giant->mX == savedGiantX && giant->BodyReanim()->mAnimRate > 0,
        "Restoring a nut reset its position or left a stationary giant");
    advancePlants();
    Require(red->mX > savedRedX && giant->mX > savedGiantX, "A restored nut did not resume rolling");
    weak->PickRandomSpeed(board.mLevelTimeNs);
    Require(weak->mVelX == 0.9f, "Restored I-Zombie imp rolled ordinary speed");
    const auto afterLoad = BoardState::pickups.Size();
    decoy->Squish(board.mLevelTimeNs, Effects::animations->mVisualTimeNs, board.mLevelTimeNs);
    Require(BoardState::pickups.Size() == afterLoad + 7, "Squashing the decoy lost its remaining sun");

    Lawn::gameMode = GAMEMODE_PUZZLE_I_ZOMBIE_1;
    auto* producer = board.NewPlant(4, 0, PlantType{SEED_SUNFLOWER});
    auto* puzzleDecoy = board.NewPlant(4, 1, SEED_SUNFLOWER);
    auto* pea = board.NewPlant(5, 0, SEED_PEASHOOTER);
    auto* ball = board.NewPlant(5, 1, ActorTypes::BowlingWallnut);
    for (auto seed : {SEED_EXPLODE_O_NUT, SEED_GIANT_WALLNUT})
    {
        auto* nut = board.NewPlant(6, 1, seed);
        Require(nut && nut->IsBowlingNut() && nut->UsesPaperStyle() && nut->BodyReanim()->mAnimRate > 0 &&
            !board.GetCellPlant(1, 6, PLANT_CELL_NORMAL), "I-Zombie froze an inherently rolling nut");
    }
    Require(producer && puzzleDecoy && pea && ball && producer->UsesPaperStyle() &&
        puzzleDecoy->UsesPaperStyle() && pea->UsesPaperStyle() && ball->UsesPaperStyle() &&
        producer->BodyReanim()->mAnimRate == 0 && puzzleDecoy->BodyReanim()->mAnimRate == 0 &&
        pea->BodyReanim()->mAnimRate == 0 && ball->BodyReanim()->mAnimRate > 0,
        "Paper style must include ordinary plants and preserve rolling root motion");
    producer->UpdateProductionPlant(board.mLevelTimeNs, 0);
    puzzleDecoy->UpdateProductionPlant(board.mLevelTimeNs, 0);
    Require(producer->LaunchClockActive() && !puzzleDecoy->LaunchClockActive(),
        "Paper style selected the sunflower's production rules");
    UI::board = nullptr;
    Lawn::gameScene = savedScene;
    Lawn::gameMode = savedMode;
    std::cout << "PASS mixed actor types, independent health, root motion, drops and DAT64 forms\n";
}

void BowlingIndexRuntime()
{
    const auto savedMode = Lawn::gameMode;
    Lawn::gameMode = GAMEMODE_MINIGAME_WALLNUT_BOWLING_2;
    ScopedBoard board;
    board.mBackground = BACKGROUND_1_DAY;
    auto* pole = board.AddZombieInRow(ZOMBIE_POLEVAULTER, 0, 0);
    auto* wall = board.NewPlant(2, 0, PlantType{SEED_WALLNUT});
    Require(pole && wall && pole->mZombieAttackRect == Rect(-29, 0, 70, 115), "Pole vault inherited a wide bite box");

    // One pixel short of the extended reach. The standing nut is in the same cell.
    const auto rect = wall->GetPlantRect();
    pole->Visuals().mX = rect.mX + rect.mWidth - 19 + 229;
    auto target = [&] { return pole->FindPlantTarget(ATTACKTYPE_VAULT); };
    auto* ball = board.NewPlant(2, 0, ActorTypes::BowlingWallnut);
    Require(ball && !target(), "A rolling nut triggered a vault at 19 pixels");
    --pole->Visuals().mX;
    Require(target() == ball && board.GetCellPlant(0, 2, PLANT_CELL_NORMAL) == wall &&
        !board.NextCellAnchor(wall), "A moving nut occupied a grid cell or expanded reach to a stationary nut");
    pole->Visuals().mX -= 200;
    Require(target() == wall, "An earlier stationary target lost slot priority");
    pole->Visuals().mX += 200;
    ball->mRow = 1;
    Require(!target(), "A moving nut remained in its previous row");
    ball->mRow = 0;
    board.RebuildPlantCellBucket();
    Require(target() == ball, "A moving nut was lost during an index rebuild");
    const auto freed = ball->mActorSlot;
    ball->Die(0, 0, 0);
    auto* pea = board.NewPlant(2, 0, SEED_PEASHOOTER);
    Require(pea && pea->mActorSlot == freed && !target(), "A recycled slot retained bowling reach");

    // More than twelve five-row volleys, with the only reachable nut in the last slot.
    for (int i = 0; i < 64; ++i)
        Require(board.NewPlant(0, 1 + i % 4, SEED_GIANT_WALLNUT), "Rolling index filled early");
    auto* last = board.NewPlant(2, 0, SEED_EXPLODE_O_NUT);
    Require(last && target() == last && !pole->FindPlantTarget(ATTACKTYPE_CHEW),
        "A late rolling slot was invisible or edible");
    pole->UpdateZombiePolevaulter(0);
    Require(pole->Visuals().mZombiePhase == PHASE_POLEVAULTER_IN_VAULT && pole->mVelX == 0,
        "A rolling nut did not trigger a stationary pole vault");

    // Column planting can launch balls from the sloped part of a roof.
    board.mBackground = BACKGROUND_5_ROOF;
    auto* giant = board.NewPlant(2, 3, SEED_GIANT_WALLNUT);
    auto* dummy = board.AddZombieInRow(ZOMBIE_NORMAL, 3, 0);
    Require(giant && dummy, "Roof bowling setup failed");
    dummy->Visuals().mX = giant->mX + 20;
    dummy->Visuals().mY = giant->mY;
    dummy->mZombieRect = Rect(0, 0, 40, 100);
    dummy->mBodyHealth = dummy->mBodyMaxHealth = 10'000'000;
    giant->UpdateBowling(0, 0, 0, 1);
    Require(dummy->mBodyHealth == 9'000'000 && giant->mY == board.GetPosYBasedOnRow(giant->mX, 3),
        "A rolling nut missed an overlapping zombie on the roof slope");
    Lawn::gameMode = savedMode;
    std::cout << "PASS rolling nut index, slot reuse and pole vault reach\n";
}

void MixedBiteRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 31;
    board.mNumWaves = 20;
    board.mBackground = BACKGROUND_1_DAY;
    for (int row = 0; row < MAX_GRID_SIZE_Y; ++row)
        board.mPlantRow[row] = PLANTROW_NORMAL;
    auto* garlic = board.NewPlant(3, 0, SEED_GARLIC, SEED_NONE);
    auto* normal = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
    auto* charmed = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
    charmed->StartMindControlled();
    const auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
    for (auto* z : {normal, charmed})
    {
        z->mBirthTimeNs = now;
        z->Visuals().mX += garlic->GetPlantRect().mX + 10 - z->GetHorizontalAttackRect().mX;
    }
    Require(normal->FindZombieTarget() == charmed && charmed->FindZombieTarget() == normal,
        "Mixed row failed to select opposite sides");
    const int hp = garlic->mPlantHealth;
    const int normalHP = normal->mBodyHealth;
    const int charmedHP = charmed->mBodyHealth;
    normal->CheckIfPreyCaught(now, now, now);
    charmed->CheckIfPreyCaught(now, now, now);
    charmed->AnimateChewEffect(now);
    Require(garlic->mPlantHealth == hp - 2 * DAMAGE_PER_EAT &&
        normal->mBodyHealth == normalHP && charmed->mBodyHealth == charmedHP &&
        normal->Visuals().mShotFlashEndTimeNs > now && garlic->Appearance().mEatenFlashEndTimeNs <= now,
        "Mixed bite must damage the plant and flash the zombie");
    charmed->AnimateChewSound(now, now, now);
    Require(charmed->mYuckyFace, "Charmed zombie ignored garlic");
    charmed->UpdateYuckyFace(now + 1'700'000'000LL);
    Require(charmed->mRow == 1 && charmed->Visuals().mMindControlled && !board.HasCharmedTarget(0) &&
        board.HasCharmedTarget(1) && board.NormalZombieSlotsInRow(1).empty(),
        "Garlic failed to move the charmed row entry");
    UI::board = nullptr;
    std::cout << "PASS mixed bite, zombie flash and charmed garlic row change\n";
}

void IndexCapacityRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    for (unsigned i = 0; i < PLANT_POOL_CAPACITY; ++i)
        Require(BoardState::plants.Alloc() != BoardState::plants.InvalidID, "Plant capacity lost");
    Require(!board.NewPlant(0, 0, SEED_PEASHOOTER) && BoardState::plants.Size() == PLANT_POOL_CAPACITY,
        "Full plant pool did not reject the spawn cleanly");
    board.ClearPlantPool();

    for (unsigned i = 0; i < ZOMBOSS_CAPACITY; ++i)
    {
        auto* boss = BoardState::zombies.Find(BoardState::zombies.Alloc());
        boss->ResetTypeState(ZOMBIE_BOSS, BoardState::zomBossStates);
        Require(boss->mBoss == &BoardState::zomBossStates[i], "Boss did not use its board slot");
        Require(board.RegisterZombieRowBucket(board.ZombieGetID(boss)), "Boss row entry lost");
    }
    Require(!board.AddZombieInRow(ZOMBIE_BOSS, 0, 0) && BoardState::zombies.Size() == ZOMBOSS_CAPACITY &&
        board.RebuildZombieRowBucket() && board.ZombieRowRangeSize(0, 0) == ZOMBOSS_CAPACITY,
        "Boss capacity guard changed the pool");
    auto* overflow = BoardState::zombies.Find(BoardState::zombies.Alloc());
    overflow->ResetTypeState(ZOMBIE_BOSS);
    Require(!board.RebuildZombieRowBucket(), "Oversized boss restore accepted");
    BoardState::zombies.Free(BoardState::zombies.IDOf(overflow));
    board.ClearZombiePool();
    Require(board.RebuildZombieRowBucket(), "Boss index did not clear");
    Require(!BoardState::zomBossStates[0].boardSlotInUse, "Boss state survived pool disposal");

    // Visit normal and charmed segments separately and append bosses once.
    {
        for (int i = 0; i < 5; ++i)
        {
            auto* z = BoardState::zombies.Find(BoardState::zombies.Alloc());
            z->ResetTypeState(i == 1 ? ZOMBIE_BOSS : ZOMBIE_NORMAL, BoardState::zomBossStates);
            z->mRow = i == 4 ? 0 : 1;
            z->Visuals().mMindControlled = i == 2;
            Require(board.RegisterZombieRowBucket(board.ZombieGetID(z)), "Cannot build mixed cursor fixture");
        }
        ZombieRowCursor rowScan;
        ZombieRowCursor rangeScan;
        Zombie* z = nullptr;
        for (unsigned slot : {0u, 3u, 2u, 1u})
            Require(board.IterateZombiesInRow(1, rowScan, z) && z == board.ZombieAtSlot(slot),
                "Single row lost side or boss order");
        for (unsigned slot : {4u, 0u, 3u, 2u, 1u})
            Require(board.IterateZombiesInRowRange(0, 1, rangeScan, z) && z == board.ZombieAtSlot(slot),
                "Range cursor lost row or boss order");
        Require(!board.IterateZombiesInRow(1, rowScan, z) &&
            !board.IterateZombiesInRowRange(0, 1, rangeScan, z), "Cursor repeated a slot");
        rangeScan = {};
        Require(board.IterateZombiesInRowRange(1, 1, rangeScan, z, ZombieSide::Normal) &&
            z == board.ZombieAtSlot(0), "Single-side range lost first slot");
        rowScan = {};
        Require(board.IterateZombiesInRow(1, rowScan, z) && z == board.ZombieAtSlot(0), "First slot lost");
        board.RemoveZombieRowBucket(z);
        Require(board.IterateZombiesInRowRange(1, 1, rangeScan, z, ZombieSide::Normal) &&
            z == board.ZombieAtSlot(3), "Range skipped successor after removal");
        Require(board.IterateZombiesInRow(1, rowScan, z) && z == board.ZombieAtSlot(3), "Removal skipped normal successor");
        board.RegisterZombieRowBucket(board.ZombieGetID(board.ZombieAtSlot(0)));
        Require(board.IterateZombiesInRow(1, rowScan, z) && z == board.ZombieAtSlot(2), "Insertion repeated slot");
        board.ClearZombiePool();
        Require(board.RebuildZombieRowBucket(), "Mixed cursor fixture did not clear");
    }

    for (unsigned i = 0; i < GRID_ITEM_POOL_CAPACITY; ++i)
        Require(board.AddGridItem(GRIDITEM_LADDER, i % 9, i % 6) != nullptr, "Grid item capacity lost");
    RequireExhausted([&] { board.AddGridItem(GRIDITEM_LADDER, 0, 0); });
    unsigned gridScan = 0;
    GridItem* cursor = nullptr;
    Require(NextTestGridItem(board, gridScan, cursor) && BoardState::gridItems.IndexOf(cursor) == 0,
        "Grid traversal missed the first slot");
    board.FreeGridItem(BoardState::gridItems.IndexOf(cursor));
    Require(NextTestGridItem(board, gridScan, cursor) && BoardState::gridItems.IndexOf(cursor) == 1,
        "Grid traversal could not resume after freeing its cursor");
    for (unsigned i = 2; i < GRID_ITEM_POOL_CAPACITY; i += 2)
        board.FreeGridItem(i);
    board.RebuildGridItemCells();
    gridScan = {};
    for (unsigned i = 1; i < GRID_ITEM_POOL_CAPACITY; i += 2)
        Require(NextTestGridItem(board, gridScan, cursor) && BoardState::gridItems.IndexOf(cursor) == i,
            "Grid rebuild changed sparse slot order");
    Require(!NextTestGridItem(board, gridScan, cursor), "Grid traversal emitted an extra slot");
    while (BoardState::gridItems.Size() < GRID_ITEM_POOL_CAPACITY)
        Require(board.AddGridItem(GRIDITEM_LADDER, 9, 0) != nullptr, "Grid item reuse failed");
    gridScan = {};
    for (unsigned i = 0; i < GRID_ITEM_POOL_CAPACITY; ++i)
        Require(NextTestGridItem(board, gridScan, cursor) && BoardState::gridItems.IndexOf(cursor) == i,
            "Reused grid item broke slot order");

    auto* retiring = &BoardState::gridItems[0];
    board.FreeGridItem(BoardState::gridItems.IndexOf(retiring));
    Require(!BoardState::gridItems.IsAllocated(0), "Grid slot not freed immediately");
    auto* replacementItem = board.AddGridItem(GRIDITEM_LADDER, 2, 1);
    Require(replacementItem == &BoardState::gridItems[0] && board.GetLadderAt(2, 1) == replacementItem &&
        BoardState::gridItems.IsAllocated(0), "Pending grid item release affected a replacement in the same slot");

    {
        auto& pickups = BoardState::pickups;
        constexpr unsigned high = 2 * PICKUP_PAGE_SIZE;
        for (const auto slot : {0u, high})
        {
            Require(pickups.RestoreAt(slot) == slot, "Could not restore sparse pickup slots");
            auto& pickup = pickups[slot];
            pickup.mX = 400;
            pickup.mY = 300;
            pickup.mWidth = pickup.mHeight = 40;
        }
        board.RebuildPickupDrawOrder();
        const auto selected = [&](unsigned slot) {
            HitResult hit{};
            return board.MouseHitTest(420, 320, &hit) && hit.mObjectType == OBJECT_TYPE_PICKUP &&
                hit.mPickupID == static_cast<PickupID>(slot);
        };
        Require(selected(high), "Mouse did not select the higher pickup page");
        pickups[0].SetDrawPhase(&board, PickupDrawPhase::AboveUi, 0);
        Require(selected(0), "Pickup page took precedence over draw phase");
        board.FreePickup(0);
        Require(selected(high), "Freeing the lower pickup left a stale draw entry");
        board.FreePickup(high);
    }

    // Raw pool slots isolate row growth from the independent animation pool limit.
    for (int i = 0; i < ZOMBIE_POOL_CAPACITY; ++i)
    {
        auto* z = BoardState::zombies.Find(BoardState::zombies.Alloc());
        Require(z != nullptr, "Zombie capacity lost");
        z->mRow = 0;
        z->Visuals().mMindControlled = i == 0;
        board.RegisterZombieRowBucket(board.ZombieGetID(z));
    }
    RequireExhausted([&] { board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0); });
    Require(BoardState::zombies.Size() == ZOMBIE_POOL_CAPACITY,
        "Full zombie pool changed the live set");
    Require(board.NormalZombieSlotsInRow(0).size() == ZOMBIE_POOL_CAPACITY - 1 && board.HasCharmedTarget(0), "Single row overflow");
    unsigned expectedSlot = 1;
    for (const unsigned slot : board.NormalZombieSlotsInRow(0))
        Require(slot == expectedSlot++, "Page-local row order changed");
    Require(expectedSlot == ZOMBIE_POOL_CAPACITY, "Read-only row skipped a page");

    ZombieRowCursor moving;
    Zombie* current = nullptr;
    for (unsigned i = 1; i <= ZOMBIE_PAGE_SIZE + 1; ++i)
    {
        Require(board.IterateZombiesInRow(0, moving, current, ZombieSide::Normal) &&
            current == board.ZombieAtSlot(i), "Row cursor skipped a successor after moving its previous target");
        if (i >= ZOMBIE_PAGE_SIZE - 2)
        {
            current->mRow = 2;
            board.MoveZombieRowBucket(current);
        }
    }
    for (int i = ZOMBIE_POOL_CAPACITY - 1; i >= 0; --i)
    {
        auto* z = board.ZombieAtSlot(i);
        z->mRow = i % 2 + 1;
        board.MoveZombieRowBucket(z);
    }
    Require(!board.HasCharmedTarget(0) && board.HasCharmedTarget(1), "Row change lost charm count");
    for (int round = 0; round < 2; ++round)
    {
        for (int row = 1; row <= 2; ++row)
        {
            Zombie* z = nullptr;
            ZombieRowCursor rowCursor;
            for (int i = row == 1 ? 2 : 1; i < ZOMBIE_POOL_CAPACITY; i += 2)
                Require(board.IterateZombiesInRow(row, rowCursor, z) && z == board.ZombieAtSlot(i),
                    "Row growth changed iteration order");
            if (row == 1)
                Require(board.IterateZombiesInRow(row, rowCursor, z) && z == board.ZombieAtSlot(0),
                    "Row change lost the charmed segment");
            Require(!board.IterateZombiesInRow(row, rowCursor, z), "Extra zombie after row change");
        }
        board.RebuildZombieRowBucket();
    }

    ZombieRowSlots targets;
    const auto startsWith = [&](std::initializer_list<unsigned> expected) {
        auto it = targets.begin();
        for (const auto slot : expected)
        {
            if (it == targets.end() || *it != slot)
                return false;
            ++it;
        }
        return true;
    };
    Require(board.TryGetTargetRow(1, targets, true) && targets.size() == 1 && startsWith({0}),
        "Rebuilt charm segment lost its target");
    auto* converted = board.ZombieAtSlot(4);
    board.RegisterCharmedZombie(converted);
    Require(board.TryGetTargetRow(1, targets, true) && targets.size() == 2 && startsWith({0, 4}) &&
        board.TryGetTargetRow(1, targets, false) && startsWith({2, 6}),
        "Changing sides broke target order");
    board.RemoveZombieRowBucket(converted);
    Require(board.TryGetTargetRow(1, targets, true) && targets.size() == 1 && startsWith({0}),
        "Removed zombie remained in the charm segment");
    board.RegisterZombieRowBucket(board.ZombieGetID(converted));

    // The leader and one follower fit, then the same spawn runs out of pages.
    auto& pool = BoardState::zombies;
    for (unsigned i = 0; i < 2; ++i)
    {
        const auto slot = pool.AllocationEnd() - 1;
        board.RemoveZombieRowBucket(&pool[slot]);
        Require(pool.Free(pool.PackedID(slot)), "Cannot prepare partial sled spawn");
    }
    const auto bodies = pool.bodies.Size();
    RequireExhausted([&] { board.AddZombieInRow(ZOMBIE_BOBSLED, 0, 0); });
    Require(pool.Size() == ZOMBIE_POOL_CAPACITY - 2 && pool.bodies.Size() == bodies &&
        board.NormalZombieSlotsInRow(0).empty(), "Partial sled team survived pool exhaustion");
    UI::board = nullptr;
    std::cout << "PASS full and sparse grid slots, full zombie row and reverse-order moves\n";
}

void CollisionIndexRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 31;
    board.mNumWaves = 20;
    board.mBackground = BACKGROUND_4_FOG;
    for (int row = 0; row < MAX_GRID_SIZE_Y; ++row)
    {
        board.mPlantRow[row] = PLANTROW_NORMAL;
        board.mIceMinX[row] = 1000;
    }

    {
        const auto scene = Lawn::gameScene;
        const auto mode = Lawn::gameMode;
        const auto ticks = Sexy::gUpdateTicks;
        PlantCollisionPass pass(board);
        pass.FinishPlants();
        auto& pool = BoardState::projectiles;
        auto* expired = board.AddProjectile(100, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
        const auto first = pool.IndexOf(expired);
        expired->mPosX = WIDE_BOARD_WIDTH + 1.0f;
        auto* moving = board.AddProjectile(100, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
        moving->mVelX = 2;
        moving->mRotation = 0;
        moving->mRotationSpeed = 0.5f;
        Sexy::gUpdateTicks = 1;
        Lawn::gameScene = SCENE_LEVEL_INTRO;
        Lawn::gameMode = GAMEMODE_ADVENTURE;
        moving->mFirstTorchSlot = 1;
        board.UpdateGameObjects(0);
        Require(pool.IsAllocated(first) && moving->mPosX == 100 && moving->mRotation == 0 &&
            moving->mFirstTorchSlot == 1,
            "Normal level intro advanced the projectile batch");
        Lawn::gameMode = GAMEMODE_INTRO;
        board.UpdateGameObjects(Sexy::gUpdateIntervalNs);
        Require(!pool.IsAllocated(first) && moving->mPosX == 102 && moving->mRotation == 0.5f &&
            moving->mFirstTorchSlot == 0,
            "Intro demo or an earlier retirement skipped a projectile stage");
        board.ClearProjectiles();

        // Exercise both sides of a 64-slot boundary, a whole word of holes
        // and a partial final word. A recycled hole must start from its own spin.
        constexpr unsigned secondPage = PROJECTILE_PAGE_SIZE / 64;
        constexpr unsigned last = PROJECTILE_PAGE_SIZE + 2;
        for (unsigned i = 0; i <= last; ++i)
        {
            const auto slot = pool.Alloc(100, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
            Require(slot == i, "Projectile test allocation skipped a slot");
            pool[i].mRotation = float(i);
            pool[i].mRotationSpeed = 0.25f;
        }
        Require(pool.AllocatedMask(0) == UINT64_MAX && pool.AllocatedMask(1) == UINT64_MAX &&
            pool.AllocatedMask(secondPage) == 7 && pool.AllocatedMask(secondPage + 1) == 0, "Projectile occupancy crossed frontier");
        pool[1].mLastPortalX = 7;
        for (unsigned i = 1; i < last; ++i)
            if (i != 63) pool.Free(i);
        Require(pool.AllocatedMask(0) == ((std::uint64_t{1} << 63) | 1) &&
            !pool.AllocatedMask(1) && pool.AllocatedMask(secondPage) == 4, "Projectile occupancy lost a hole");
        BoardState::Projectile::Update(pass, BoardState::ActorAction{});
        for (unsigned i : {0u, 63u, last})
        {
            Require(pool[i].mRotation == float(i) + 0.25f, "Live projectile did not rotate exactly once");
            Require(pool[i].mX == 103, "Sparse projectile update skipped or repeated a live shot");
        }
        const auto reused = pool.Alloc(100, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
        Require(reused == 1 && pool[reused].mRotation == 0 && pool[reused].mRotationSpeed == 0 &&
            pool[reused].mLastPortalX == -1, "Reused projectile inherited state from a former shot");
        board.ClearProjectiles();
        Lawn::gameScene = scene;
        Lawn::gameMode = mode;
        Sexy::gUpdateTicks = ticks;
    }

    auto* torch = board.NewPlant(3, 1, SEED_TORCHWOOD, SEED_NONE);
    const auto pea = [&] {
        return board.AddProjectile(300, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
    };
    auto* early = pea();
    Projectile* late = nullptr;
    {
        PlantCollisionPass pass(board);
        torch->UpdateTorchwood();
        late = pea();
        pass.FinishPlants();
        Require(early->mProjectileType == PROJECTILE_PEA, "A torch changed a pea before its update");
        early->mVelX = late->mVelX = 0;
        early->mCreationTimeNs = late->mCreationTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs) - 1;
        BoardState::Projectile::Update(pass, BoardState::ActorAction{});
        Require(early->mProjectileType == PROJECTILE_FIREBALL && late->mProjectileType == PROJECTILE_PEA,
            "Torchwood affected a shot born after its activation");
        Require(early->mDrawPlacement.mPhase == ProjectileDrawPhase::Boundary &&
            late->mDrawPlacement.mPhase == ProjectileDrawPhase::Flight,
            "Flight layer delay must use the post-torch projectile type");
    }
    {
        PlantCollisionPass pass(board);
        torch->UpdateTorchwood();
        pass.FinishPlants();
        BoardState::Projectile::Update(pass, BoardState::ActorAction{});
        Require(late->mProjectileType == PROJECTILE_FIREBALL, "Late pea missed the next torch pass");
    }

    auto* square = board.AddGridItem(GRIDITEM_PORTAL_SQUARE, 1, 2);
    auto* outside = board.AddGridItem(GRIDITEM_PORTAL_SQUARE, 9, 4);
    auto* circle = board.AddGridItem(GRIDITEM_PORTAL_CIRCLE, 4, 2);
    board.AddGridItem(GRIDITEM_PORTAL_CIRCLE, 7, 3);
    const auto advanceShots = [&] {
        PlantCollisionPass pass(board);
        pass.FinishPlants();
        BoardState::Projectile::Update(pass, BoardState::ActorAction{});
    };
    const auto previousMode = Lawn::gameMode;
    Lawn::gameMode = GAMEMODE_ADVENTURE;
    auto* shot = board.AddProjectile(360, 251, BoardDrawPlacement::BeforeBackdrop(), 2, PROJECTILE_PEA);
    shot->ConvertToFireball(0);
    Require(shot->mProjectileType == PROJECTILE_FIREBALL && shot->mAttachments, "Missing fire pea animation");
    auto* flame = &Effects::animations->mAnimations[shot->mAttachments.slot].mAnimation;
    Require(flame != nullptr, "Missing fire pea attachment");
    const float entryY = flame->mOverlayMatrix.m12;
    flame->mOverlayMatrix.m12 = 0;
    auto* reverse = board.AddProjectile(595, 351, BoardDrawPlacement::BeforeBackdrop(), 3, PROJECTILE_PEA);
    auto* backward = board.AddProjectile(360, 251, BoardDrawPlacement::BeforeBackdrop(), 2, PROJECTILE_PEA);
    backward->mMotionType = MOTION_BACKWARDS;
    advanceShots();
    Require(shot->mRow == 3 && shot->mLastPortalX == 7 && reverse->mRow == 2 && reverse->mLastPortalX == 4 &&
        backward->mRow == 2 && backward->mLastPortalX == -1, "Portal routing depended on game mode or lost direction");
    Require(flame->mOverlayMatrix.m12 == entryY, "Fire pea attachment must sample the entrance before teleporting");
    Lawn::gameMode = previousMode;

    Require(board.mChallenge->GetPortalAt(9, 4) == outside &&
        board.mChallenge->GetOtherPortal(outside) == square, "Off-lawn portal lost its partner");
    board.MoveGridItem(BoardState::gridItems.IndexOf(square), 2, 2);
    board.MoveGridItem(BoardState::gridItems.IndexOf(circle), 1, 2);
    auto* edge = board.AddProjectile(163, 251, BoardDrawPlacement::BeforeBackdrop(), 2, PROJECTILE_PEA);
    edge->mVelX = 0;
    advanceShots();
    Require(edge->mRow == 4 && edge->mLastPortalX == 9, "Portal midpoint lost the first slot");
    board.MoveGridItem(BoardState::gridItems.IndexOf(square), 1, 2);
    board.MoveGridItem(BoardState::gridItems.IndexOf(circle), 4, 2);
    square->ClosePortal(board);
    Require(!board.mChallenge->GetPortalAt(1, 2) && board.mChallenge->GetOtherPortal(outside) == square,
        "Closed entrance changed the original partner rule");
    auto* closingExit = board.AddProjectile(763, 415, BoardDrawPlacement::BeforeBackdrop(), 4, PROJECTILE_PEA);
    closingExit->mVelX = 0;
    auto* closedEntry = board.AddProjectile(123, 251, BoardDrawPlacement::BeforeBackdrop(), 2, PROJECTILE_PEA);
    closedEntry->mVelX = 0;
    advanceShots();
    Require(closingExit->mLastPortalX == 1 && closingExit->mRow == 2 && closedEntry->mLastPortalX == -1,
        "Closed gate must remain an exit only until released");
    board.RebuildGridItemCells();
    Require(BoardState::gridItems.mPortalSlots.size() == 4, "Reload lost the closing portal");
    board.FreeGridItem(BoardState::gridItems.IndexOf(square));
    Require(!board.mChallenge->GetOtherPortal(outside), "Pending deletion left a usable portal");
    auto* spare = board.AddGridItem(GRIDITEM_CRATER, 3, 1);
    Require(!board.mChallenge->GetOtherPortal(outside), "A crater inherited the recycled portal slot");
    auto* orphan = board.AddProjectile(763, 415, BoardDrawPlacement::BeforeBackdrop(), 4, PROJECTILE_PEA);
    orphan->mVelX = 0;
    advanceShots();
    Require(orphan->mLastPortalX == -1 && BoardState::gridItems.mPortalSlots.size() == 3,
        "A recycled portal slot was still reachable by projectiles");
    auto* third = board.AddGridItem(GRIDITEM_PORTAL_SQUARE, 8, 0);
    Require(board.mChallenge->GetOtherPortal(outside) == third, "Portal missed a new partner");
    advanceShots();
    Require(orphan->mRow == 0 && orphan->mLastPortalX == 8, "Repaired pair reused a missing exit");
    board.FreeGridItem(BoardState::gridItems.IndexOf(spare));
    auto* replacement = board.AddGridItem(GRIDITEM_PORTAL_SQUARE, 5, 0);
    Require(board.mChallenge->GetOtherPortal(third) == replacement &&
        board.mChallenge->GetOtherPortal(replacement) == outside,
        "Three live gates lost first-other-slot order");
    board.FreeGridItem(BoardState::gridItems.IndexOf(third));
    Require(board.mChallenge->GetOtherPortal(outside) == replacement, "Portal slot reuse lost the partner");
    board.MoveGridItem(BoardState::gridItems.IndexOf(replacement), 6, 1);
    Require(!board.OccupiedGridItemColumns(0) && board.mChallenge->GetPortalAt(6, 1) == replacement &&
        board.mChallenge->GetPortalToRight(0, 1) == replacement && board.mChallenge->GetPortalToLeft(10, 4) == outside,
        "Relocated portal stayed in its old row");

    auto* first = board.AddALadder(5, 2);
    board.AddALadder(3, 2);
    Require(board.GridItemAtSlot(board.NearestLadderSlot(4, 2)) == first, "Sparse ladder tie changed");
    for (int i = 0; i < 25; ++i)
        board.AddGridItem(GRIDITEM_GRAVESTONE, i % 9, i / 9);
    Require(board.GridItemAtSlot(board.NearestLadderSlot(4, 2)) == first, "Dense ladder tie changed");
    board.FreeGridItem(BoardState::gridItems.IndexOf(first));
    Require(board.GridItemAtSlot(board.NearestLadderSlot(4, 2)) == board.GetLadderAt(3, 2), "Dead ladder stayed indexed");

    auto* cob = board.NewPlant(4, 3, SEED_COBCANNON, SEED_NONE);
    auto* hit = board.NewPlant(6, 3, SEED_WALLNUT, SEED_NONE);
    auto* shell = board.NewPlant(6, 3, SEED_PUMPKINSHELL, SEED_NONE);
    board.SquishPlantArea(3, 5, 8, 0, 0, 0);
    Require(!cob->IsSquished() && hit->IsSquished() && shell->IsSquished(), "Stomp used the wrong plant anchor");
    auto* victim = board.NewPlant(1, 0, SEED_WALLNUT, SEED_NONE);
    const auto victimID = BoardState::plants.IDOf(victim);
    board.KillAllPlantsInRadius(victim->mX + 40, victim->mY + 40, 20);
    Require(!BoardState::plants.Find(victimID) && !torch->IsDead(), "Plant blast missed its circle");

    auto* gold = board.NewPlant(1, 1, SEED_GOLD_MAGNET, SEED_NONE);
    auto* cat = board.NewPlant(2, 1, SEED_CATTAIL, SEED_NONE);
    auto* ground = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
    ground->Visuals().mX = 300;
    auto* air = board.AddZombieInRow(ZOMBIE_BALLOON, 1, 0);
    air->Visuals().mX = 600;
    auto* giant = board.AddZombieInRow(ZOMBIE_GARGANTUAR, 1, 0);
    giant->Visuals().mX = 700;
    board.RebuildZombieRowBucket();
    board.RebuildPlantCellBucket();
    gold->mState = STATE_MAGNETSHROOM_SUCKING;
    Effects::ReanimationGet(gold->BodyReanimID())->SeekRatio(0.1f);
    Require(gold->IsAGoldMagnetAboutToSuck(0), "Active gold magnet missed after rebuild");
    auto* otherGold = board.NewPlant(0, 1, SEED_GOLD_MAGNET, SEED_NONE);
    Require(otherGold->IsAGoldMagnetAboutToSuck(0), "Second gold magnet ignored the global gate");
    gold->PlayBodyReanim(0, ReanimActions::GoldMagnet::anim_attract, REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12);

    Effects::ReanimationGet(gold->BodyReanimID())->SeekRatio(0.51f);
    Require(!otherGold->IsAGoldMagnetAboutToSuck(0), "Second gold magnet stayed blocked after half-cycle");
    gold->mState = STATE_NOTREADY;
    Require(!gold->IsAGoldMagnetAboutToSuck(0), "Inactive gold magnet blocked attraction");

    // A failed reservation must leave all coins available for a later batch.
    auto& pool = BoardState::magnetItems;
    std::array<StandalonePlant, Plant::MagnetCapacity / Plant::MagnetRunSize> holders;
    for (auto& holder : holders)
    {
        holder.ResetTypeState(SEED_GOLD_MAGNET, &pool);
        Require(holder.EnsureMagnetItems(), "Could not fill the magnet pool");
    }
    std::array<StandalonePlant, Plant::MagnetCapacity % Plant::MagnetRunSize> singles;
    for (auto& single : singles)
        single.ResetTypeState(SEED_MAGNETSHROOM, &pool);
    StandalonePlant waitingStorage;
    Plant& waiting = waitingStorage;
    waiting.ResetTypeState(SEED_MAGNETSHROOM, &pool);
    Require(waiting.MagnetItems().empty(), "Ordinary magnet overwrote a full run");
    auto* coin = board.AddPickup(gold->mX + 50, gold->mY, PICKUP_GOLD, PICKUP_MOTION_TOSS);
    const auto now = coin->mBirthTimeNs + 500'000'000;
    gold->GoldMagnetFindTargets(now);
    const auto goldCoinSlot = BoardState::pickups.IndexOf(coin);
    Require(BoardState::pickups.IsAllocated(goldCoinSlot) && gold->MagnetItems().empty(), "Full magnet pool lost a coin");
    for (auto& single : singles) single.ClearTypeState();
    holders.back().ClearTypeState();
    gold->GoldMagnetFindTargets(now);
    Require(!BoardState::pickups.IsAllocated(goldCoinSlot) && gold->MagnetItems().front().mItemType == MAGNET_ITEM_GOLD_COIN,
        "Released gold run could not collect the pending coin");
    const auto collected = board.mCoinsCollected;
    gold->mState = STATE_MAGNETSHROOM_CHARGING;
    gold->StateCountdown().Arm(0, 200);
    gold->UpdateGoldMagnetShroom(now + 900'000'000);
    gold->UpdateGoldMagnetShroom(now + 910'000'000);
    Require(gold->MagnetItems().empty() && board.mCoinsCollected == collected + Pickup::GetCoinValue(PICKUP_GOLD),
        "Gold batch failed to release or was credited twice");
    Require(waiting.EnsureMagnetItems() && waiting.MagnetItems().size() == 1,
        "Ordinary magnet could not retry after settlement");
    waiting.ClearTypeState();
    for (auto& holder : holders)
        holder.ClearTypeState();
    Require(pool.Size() == 0, "Gold runs remained live after settlement");

    // The last free slot straddles a tie. Keep the lower pickup slot even when
    // later, nearer coins displace several candidates.
    std::array<unsigned, 7> coins;
    std::array<float, 7> origins;
    constexpr int offsets[] = {100, 60, 20, -60, 30, 10, 40};
    for (unsigned i = 0; i < coins.size(); ++i)
    {
        auto* pickup = board.AddPickup(0, 0, PICKUP_GOLD, PICKUP_MOTION_TOSS);
        pickup->mX = gold->mX + gold->mWidth / 2 - pickup->mWidth / 2 + offsets[i];
        pickup->mY = gold->mY;
        pickup->mBirthTimeNs = now - 500'000'000;
        coins[i] = BoardState::pickups.IndexOf(pickup);
        origins[i] = pickup->mX + 15.0f;
    }
    Require(!gold->HasGoldMagnetTarget(now - 1) && gold->HasGoldMagnetTarget(now),
            "Gold magnet eligibility changed at half a second");
    gold->GoldMagnetFindTargets(now);
    const auto items = gold->MagnetItems();
    constexpr unsigned expected[] = {5, 2, 4, 6, 1};
    Require(items.size() == MAX_MAGNET_ITEMS, "Gold magnet failed to reserve its batch");
    for (unsigned i = 0; i < items.size(); ++i)
        Require(!BoardState::pickups.IsAllocated(coins[expected[i]]) && items[i].mPosX == origins[expected[i]],
                "Gold magnet changed nearest-first order or tie priority");
    Require(BoardState::pickups.IsAllocated(coins[0]) && BoardState::pickups.IsAllocated(coins[3]), "Gold magnet consumed an extra pickup");
    items[2].mItemType = MAGNET_ITEM_NONE;
    gold->GoldMagnetFindTargets(now);
    Require(!BoardState::pickups.IsAllocated(coins[3]) && BoardState::pickups.IsAllocated(coins[0]) && items[2].mPosX == origins[3],
            "Gold magnet ignored a partially occupied run");
    gold->ReleaseMagnetItems();
    board.FreePickup(coins[0]);

    Require(board.GetLiveGargantuarCount() == 1, "Giant count after rebuild failed");
    Require(cat->FindTargetZombie(1) == air, "Cattail lost its airborne priority");
    air->Visuals().mZombiePhase = PHASE_BALLOON_POPPING;
    cat->BlowAwayFliers();
    Require(!air->mBlowingAway, "Blover caught a falling balloon");
    air->Visuals().mZombiePhase = PHASE_BALLOON_FLYING;
    cat->BlowAwayFliers();
    Require(air->mBlowingAway, "Blover missed a flying balloon");

    // A variant can reuse the flight phase without registering a new zombie type.
    const auto previousPhase = ground->Visuals().mZombiePhase;
    ground->Visuals().mZombiePhase = PHASE_BALLOON_FLYING;
    cat->BlowAwayFliers();
    Require(ground->mBlowingAway, "Blover filtered a flying target by type");
    ground->Visuals().mZombiePhase = previousPhase;
    ground->mBlowingAway = false;

    auto* light = board.NewPlant(7, 4, SEED_PLANTERN, SEED_NONE);
    Require(board.HasPlanternNearPot(8, 5) && !board.HasPlanternNearPot(5, 4),
        "Plantern coverage should include exactly the neighboring squares");
    light->Squish(board.mLevelTimeNs, board.mLevelTimeNs, board.mLevelTimeNs);
    Require(!board.HasPlanternNearPot(8, 5), "Squished Plantern still revealed pots");
    const auto before = BoardState::plants.Size();
    Require(!board.NewPlant(-1, 4, SEED_PLANTERN, SEED_NONE) &&
        !board.NewPlant(MAX_GRID_SIZE_X, 4, SEED_PLANTERN, SEED_NONE) &&
        !board.AddPlant(8, 4, SEED_COBCANNON, SEED_NONE) &&
        !board.NewPlant(8, 4, SEED_IMITATER, SEED_COBCANNON) &&
        BoardState::plants.Size() == before, "Invalid placement allocated a plant");
    auto* edgeCannon = board.NewPlant(7, 0, SEED_COBCANNON, SEED_NONE);
    auto* edgePlant = board.NewPlant(8, 5, SEED_WALLNUT, SEED_NONE);
    board.RebuildPlantCellBucket();
    Require(edgeCannon && edgePlant && board.GetTopPlantAt(8, 0, TOPPLANT_ANY) == edgeCannon &&
        board.GetTopPlantAt(8, 5, TOPPLANT_ANY) == edgePlant &&
        !board.GetTopPlantAt(9, 0, TOPPLANT_ANY), "Last-column coverage changed");

    // A covered square has its own stack. Only the cannon's anchor is drawn.
    auto* right = board.NewPlant(5, 3, SEED_WALLNUT, SEED_NONE);
    auto* upper = board.NewPlant(5, 3, SEED_PEASHOOTER, SEED_NONE);
    auto* armor = board.NewPlant(5, 3, SEED_PUMPKINSHELL, SEED_NONE);
    board.RebuildPlantCellBucket();
    Require(board.FirstCellAnchor(3, 4, PLANT_CELL_NORMAL) == cob && !board.NextCellAnchor(cob) &&
        board.FirstCellAnchor(3, 5, PLANT_CELL_NORMAL) == right && board.NextCellAnchor(right) == upper &&
        !board.NextCellAnchor(upper), "Cannon and right-hand stack shared a draw link");
    Require(board.GetTopPlantAt(5, 3, TOPPLANT_EATING_ORDER) == armor &&
        board.GetTopPlantAt(5, 3, TOPPLANT_ONLY_NORMAL_POSITION) == upper, "Stack priority changed");
    unsigned beforeSlot = PLANT_POOL_CAPACITY;
    const auto previous = [&] { return board.PreviousCellPlant(3, 5, PLANT_CELL_NORMAL, beforeSlot); };
    Require(previous() == upper && previous() == right && previous() == cob && !previous(),
        "Covered square lost descending damage order");
    upper->Die(0, 0, 0);
    Require(board.GetTopPlantAt(5, 3, TOPPLANT_ONLY_NORMAL_POSITION) == right,
        "Removing the upper plant hid the lower plant");
    right->Die(0, 0, 0);
    Require(!board.FirstCellAnchor(3, 5, PLANT_CELL_NORMAL) &&
        board.GetTopPlantAt(5, 3, TOPPLANT_ONLY_NORMAL_POSITION) == cob, "Cannon lost its right square");

    auto* food = board.NewPlant(6, 1, SEED_WALLNUT, SEED_NONE);
    auto* pumpkin = board.NewPlant(6, 1, SEED_PUMPKINSHELL, SEED_NONE);
    ground->Visuals().mX += food->GetPlantRect().mX + 10 - ground->GetHorizontalAttackRect().mX;
    Require(ground->FindPlantTarget(ZombieAttackType::ATTACKTYPE_CHEW) == pumpkin &&
        ground->FindPlantTarget(ZombieAttackType::ATTACKTYPE_VAULT) == food, "Chew and vault inherited draw order");

    Require(board.CanPlantAt(0, -1, SEED_PEASHOOTER) == PLANTING_NOT_HERE &&
        board.CanPlantAt(0, MAX_GRID_SIZE_Y, SEED_PEASHOOTER) == PLANTING_NOT_HERE,
        "Player planting accepted an invalid row");
    auto* topEdge = board.NewPlant(0, -1, SEED_PEASHOOTER, SEED_NONE);
    auto* bottomEdge = board.NewPlant(0, MAX_GRID_SIZE_Y, SEED_PEASHOOTER, SEED_NONE);
    Require(topEdge->mRow == 0 && bottomEdge->mRow == MAX_GRID_SIZE_Y - 1,
        "Direct creation did not clamp plant rows");
    UI::board = nullptr;
    std::cout << "PASS targeted collision indexes and projectile-owned contacts\n";
}

void ProjectileRowRuntime()
{
    ScopedBoard board;
    UI::board = &board;
    board.mLevel = 31;
    board.mNumWaves = 20;
    board.mBackground = BACKGROUND_4_FOG;
    board.mPlantRow[1] = board.mPlantRow[2] = PLANTROW_NORMAL;
    for (int i = 0; i < 24; ++i)
    {
        auto* zombie = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        zombie->Visuals().mX = 300;
        zombie->mZombieRect.mWidth = i % 2 ? 125 : 275;
    }

    auto* shot = board.AddProjectile(370, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
    shot->mDamageRangeFlags = 1;
    auto* first = board.ZombieAtSlot(0);
    auto* second = board.ZombieAtSlot(1);
    Require(shot->FindCollisionTarget() == first, "Overlapping zombies lost the first slot");
    first->SetRow(2);
    Require(shot->FindCollisionTarget() == second, "Row change left the previous target");
    first->SetRow(1);
    Require(shot->FindCollisionTarget() == first, "Returning target lost slot priority");
    shot->mX = 615;
    Require(shot->FindCollisionTarget() == first, "Wide hitbox did not reach a distant column");
    first->Visuals().mX = 50;
    Require(shot->FindCollisionTarget() == board.ZombieAtSlot(2), "Moving target retained a stale hitbox");

    auto* core = board.NewPlant(2, 1, SEED_WALLNUT, SEED_NONE);
    auto* shell = board.NewPlant(2, 1, SEED_PUMPKINSHELL, SEED_NONE);
    auto* spike = board.NewPlant(4, 1, SEED_SPIKEWEED, SEED_NONE);
    auto* cannon = board.NewPlant(6, 1, SEED_COBCANNON, SEED_NONE);
    auto* umbrella = board.NewPlant(1, 2, SEED_UMBRELLA, SEED_NONE);
    PlantCollisionPass plants(board);
    for (auto* plant : {core, shell, spike, cannon, umbrella})
        plants.TrackPlant(*plant);
    plants.FinishPlants();

    auto* pea = board.AddProjectile(220, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_ZOMBIE_PEA);
    auto* ball = board.AddProjectile(220, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_BASKETBALL);
    Require(pea->FindCollisionTargetPlant() == shell && ball->FindCollisionTargetPlant() == core,
        "Enemy projectiles lost eating or catapult layer order");
    const int shellHealth = shell->mPlantHealth;
    const int coreHealth = core->mPlantHealth;
    Require(pea->CheckForCollision() && shell->mPlantHealth == shellHealth - 20 && core->mPlantHealth == coreHealth,
        "Zombie pea missed the pumpkin");
    ball->mVelX = 0;
    ball->mPosZ = 90;
    ball->UpdateLobMotion();
    Require(core->mPlantHealth == coreHealth && umbrella->mState == STATE_UMBRELLA_TRIGGERED,
        "Adjacent umbrella failed to intercept the basketball");

    auto* low = board.AddProjectile(380, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_ZOMBIE_PEA);
    auto* lob = board.AddProjectile(380, 160, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_BASKETBALL);
    Require(!low->FindCollisionTargetPlant() && lob->FindCollisionTargetPlant() == spike,
        "Enemy projectile short-plant filtering changed");
    low->mX = lob->mX = cannon->mX + 105;
    Require(low->FindCollisionTargetPlant() == cannon && lob->FindCollisionTargetPlant() == cannon,
        "Enemy projectile missed the second cannon cell");
    low->mRow = lob->mRow = 2;
    Require(!low->FindCollisionTargetPlant() && !lob->FindCollisionTargetPlant(),
        "Enemy projectile hit a plant in another row");
    std::cout << "PASS enemy projectile plant cells, layers, umbrella and cannon\n";

    // The spike crosses the top edge this step. Only the locked zombie should take damage.
    const auto previousStep = Sexy::gUpdateIntervalNs;
    Sexy::ApplySimulationStep(10'000'000);
    const auto bounds = second->GetZombieRect();
    auto* homing = board.AddProjectile(bounds.mX, bounds.mY, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_SPIKE);
    homing->mMotionType = MOTION_HOMING;
    homing->mTargetZombieID = board.ZombieGetID(second);
    homing->mDamageRangeFlags = 1;
    homing->mVelX = 0;
    homing->mVelY = 2;
    homing->mShadowY = bounds.mY + 100;
    const auto health = second->mBodyHealth;
    const bool impacted = homing->UpdateMotion(board.StageHasRoof());
    Sexy::ApplySimulationStep(previousStep);
    Require(impacted && second->mBodyHealth == health - homing->GetProjectileDef().mDamage,
        "Homing collision missed the locked target after vertical movement");
    UI::board = nullptr;
    std::cout << "PASS projectile row overlap, slot order and row changes\n";
}

void PlantAttackCatalogRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        unsigned long long interval=Sexy::gUpdateIntervalNs, phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;
            Lawn::gameMode=mode;Lawn::gameScene=scene;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;
    ZenGarden garden;
    profile.mLevel=31;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_PLAYING;
    for (const auto step : {4'166'667ULL, 10'000'000ULL, 33'345'678ULL})
    {
        ScopedBoard board;UI::board=&board;
        constexpr long long birth=31'234'567'890LL;
        board.mLevelTimeNs=birth;clocks.mBattleTimeNs=birth;
        auto* plant=board.AddPlant(2,1,SEED_SUNFLOWER,SEED_NONE);
        plant->NextLaunchTimeNs()=birth+100'000'000'000LL;
        const auto due=birth+static_cast<long long>(step)+123;
        plant->SpecialEndTimeNs()=due;
        Sexy::ApplySimulationStep(step);
        plant->UpdateAbilities(birth+step,birth+step,birth+step,step);
        plant->UpdateAbilities(birth+step,birth+step,birth+step,0);
        Require(plant->SpecialEndTimeNs()==due,"Special deadline changed on an ordinary or duplicate update");
        plant->UpdateAbilities(due+987,birth,birth,1110);
        Require(plant->SpecialEndTimeNs()==0,"Special deadline did not consume an overshot expiry");
        plant->NextBlinkTimeNs()=due;
        plant->UpdateBlink(birth+step,birth,step);
        plant->UpdateBlink(birth+step,birth,0);
        Require(plant->NextBlinkTimeNs()==due,"Blink deadline changed before expiry");
        plant->UpdateBlink(due+987,due+987,1110);
        Require(plant->NextBlinkTimeNs()>due+987,"Blink deadline did not reschedule after an overshot expiry");
        plant->SpecialEndTimeNs()=due;plant->NextBlinkTimeNs()=due;
        plant->mIsAsleep=true;
        plant->UpdateAbilities(birth+step,birth,birth,step);
        plant->UpdateBlink(birth+step,birth,step);
        Require(plant->SpecialEndTimeNs()==due+step&&plant->NextBlinkTimeNs()==due+step,
            "Local sleep did not preserve the two Plant deadline ages");
    }
    std::cout<<"PASS Plant special/blink deadlines: duplicate timestamps, overshot expiry and local sleep at three step sizes\n";
    if(const char* saved=std::getenv("PVZ_V5_BASELINE"))
    {
        ScopedBoard board;UI::board=&board;
        Require(LawnLoadGame(&board,saved),"Cannot load the offline-converted v5 endless baseline");
        const auto time=board.mLevelTimeNs;
        const auto wave=board.mNextZombieWaveTimeNs;
        const auto plants=BoardState::plants.Size();
        Require(plants>0,"Converted v5 baseline lost its formation");
        board.mOutOfMoneyEndTimeNs=static_cast<long long>(time)+700'000'000LL;
        board.mCobCannonCursorEndTimeNs=static_cast<long long>(time)-123'456LL;
        const auto path=(std::filesystem::current_path()/"converted-v5-roundtrip.dat64").string();
        Require(LawnSaveGame(&board,path)&&LawnLoadGame(&board,path),"Converted v5 baseline failed runtime roundtrip");
        Require(board.mLevelTimeNs==time&&board.mNextZombieWaveTimeNs==wave&&BoardState::plants.Size()==plants&&
            board.mOutOfMoneyEndTimeNs==static_cast<long long>(time)+700'000'000LL&&
            board.mCobCannonCursorEndTimeNs==static_cast<long long>(time)-123'456LL,
            "V5 runtime roundtrip changed clocks, formation or optional deadlines");
        std::cout<<"PASS offline-converted v5 endless baseline runtime roundtrip plants="<<plants<<"\n";
    }
    if(const char* saved=std::getenv("PVZ_STALLED_PLANT_SAVE"))
    {
        ScopedBoard board;UI::board=&board;
        Require(LawnLoadGame(&board,saved),"Cannot load reported plant-stall checkpoint");
        board.mPaused=false;
        clocks.mBattleTimeNs=board.mLevelTimeNs;
        const bool damaged=std::getenv("PVZ_EXPECT_DAMAGED_SAVE")!=nullptr;
        std::vector<Plant*> cannons;
        Plant* found=nullptr;
        for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
        {
            if (!BoardState::plants.IsAllocated(poolSlot))
                continue;
            found = &BoardState::plants[poolSlot];
            if (found->IsDead()) continue;
            if(found->mSeedType==SEED_COBCANNON){
            const auto* r=Effects::ReanimationGet(found->BodyReanimID());
            Require(found->mState==STATE_COBCANNON_FIRING&&(damaged ? found->ShootingEndTimeNs()==0 : found->ShootingEndTimeNs()!=0)&&r->mLoopCount>0,
                "Reported fixture no longer contains the original held-zero attack");
            cannons.push_back(found);
        }
        }
        Require(!cannons.empty(),"Reported fixture has no stalled cannons");
        std::vector<int> shots(cannons.size());
        for(int i=1;i<=5400;++i){
            constexpr unsigned long long step=16'666'667;
            Sexy::ApplySimulationStep(step);board.mLevelTimeNs+=step;
            clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            // Isolate saved plant state: no zombie actions, ICE3 or combat damage.
            for(std::size_t j=0;j<cannons.size();++j){
                auto* plant=cannons[j];
                plant->Update(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs,step);
                if(damaged)Require(plant->mState==STATE_COBCANNON_FIRING&&plant->ShootingEndTimeNs()==0,
                    "Game silently repaired an old damaged checkpoint");
                else if(i==1)Require(plant->mState==STATE_COBCANNON_ARMING&&plant->ShootingEndTimeNs()==0,
                    "DevTools-repaired cannon did not complete on its first update");
                if(plant->mState==STATE_COBCANNON_READY){
                    plant->CobCannonFire(board.mLevelTimeNs,650,200);++shots[j];
                }
            }
        }
        for(std::size_t j=0;j<cannons.size();++j){
            Require(damaged ? shots[j]==0 : shots[j]>=2,"Repaired cannon failed a subsequent fire/reload cycle");
            std::cout<<"PASS reported cannon col="<<cannons[j]->mPlantCol<<" row="<<cannons[j]->mRow
                <<(damaged ? " kept invalid; subsequent shots=" : " repaired offline; subsequent shots=")<<shots[j]<<'\n';
        }
        return;
    }
    struct Attack {
        SeedType seed;
        int projectiles;
        unsigned int types;
        int damage;
        int coins;
        unsigned int coinTypes;
    };
    constexpr auto projectile=[](ProjectileType type){return 1u<<type;};
    constexpr auto coin=[](PickupType type){return 1u<<type;};
    const std::array cases{
        Attack{SEED_PEASHOOTER,1,projectile(PROJECTILE_PEA),0,0,0},
        Attack{SEED_SNOWPEA,1,projectile(PROJECTILE_SNOWPEA),0,0,0},
        Attack{SEED_REPEATER,2,projectile(PROJECTILE_PEA),0,0,0},
        Attack{SEED_PUFFSHROOM,1,projectile(PROJECTILE_PUFF),0,0,0},
        Attack{SEED_FUMESHROOM,0,0,20,0,0},
        Attack{SEED_SCAREDYSHROOM,1,projectile(PROJECTILE_PUFF),0,0,0},
        Attack{SEED_THREEPEATER,3,projectile(PROJECTILE_PEA),0,0,0},
        Attack{SEED_SEASHROOM,1,projectile(PROJECTILE_PUFF),0,0,0},
        Attack{SEED_CACTUS,1,projectile(PROJECTILE_SPIKE),0,0,0},
        Attack{SEED_SPLITPEA,3,projectile(PROJECTILE_PEA),0,0,0},
        Attack{SEED_STARFRUIT,5,projectile(PROJECTILE_STAR),0,0,0},
        Attack{SEED_CABBAGEPULT,1,projectile(PROJECTILE_CABBAGE),0,0,0},
        Attack{SEED_KERNELPULT,1,projectile(PROJECTILE_KERNEL)|projectile(PROJECTILE_BUTTER),0,0,0},
        Attack{SEED_MELONPULT,1,projectile(PROJECTILE_MELON),0,0,0},
        Attack{SEED_GATLINGPEA,4,projectile(PROJECTILE_PEA),0,0,0},
        Attack{SEED_GLOOMSHROOM,0,0,80,0,0},
        Attack{SEED_CATTAIL,2,projectile(PROJECTILE_SPIKE),0,0,0},
        Attack{SEED_WINTERMELON,1,projectile(PROJECTILE_WINTERMELON),0,0,0},
        Attack{SEED_LEFTPEATER,2,projectile(PROJECTILE_PEA),0,0,0},
        Attack{SEED_SUNFLOWER,0,0,0,1,coin(PICKUP_SUN)},
        Attack{SEED_TWINSUNFLOWER,0,0,0,2,coin(PICKUP_SUN)},
        Attack{SEED_SUNSHROOM,0,0,0,1,coin(PICKUP_SMALLSUN)},
        Attack{SEED_MARIGOLD,0,0,0,1,coin(PICKUP_SILVER)|coin(PICKUP_GOLD)},
    };
    std::array<unsigned char,NUM_SEED_TYPES> coverage{};
    for(const auto& test:cases) ++coverage[test.seed];
    for(const auto seed:kSpecialPlantAuditSeeds) ++coverage[seed];
    Require(std::all_of(coverage.begin(),coverage.end(),[](auto count){return count==1;}),
        "Plant behavior catalog must audit every actual SeedType exactly once");
    for(const auto& test:cases)
    for(const int hz:{100,60,30,240,0})
    {
        if(hz==60 && test.seed!=SEED_WINTERMELON)continue;
        Sexy::SRand(0x4A715);
        clocks.mVisualTimeNs=0;clocks.mBattleTimeNs=0;
        Sexy::gLegacyTickPhaseNs=0;
        ScopedBoard board;
        board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
        board.mSeedBank->mNumPackets=0;
        board.mBackground=BACKGROUND_4_FOG;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row)
        {
            board.mPlantRow[row]=(row==2||row==3)?PLANTROW_POOL:PLANTROW_NORMAL;
            board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);
            board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
        }
        const int row=(test.seed==SEED_SEASHROOM||test.seed==SEED_CATTAIL)?2:1;
        auto* plant=board.NewPlant(3,row,test.seed,SEED_NONE);
        plant->mPlantHealth=1000000;
        plant->NextLaunchTimeNs()=1'000'000'000;plant->LaunchWindowStartNs()=0;
        plant->Ability().mLaunchPeriodNs = 1000000 * 10'000'000LL;
        const auto targetAt=[&](int targetRow,float x) {
            auto* target=board.AddZombieInRow(ZOMBIE_NORMAL,targetRow,0);
            target->Visuals().mX=x;target->mRootBindingGeneration=0;target->mVelocityX={};target->mVelX=0;
            target->mBodyHealth=target->mBodyMaxHealth=1000000;
            Effects::ReanimationGet(target->BodyReanimID())->ApplyRate(0);
            return target;
        };
        auto* target=targetAt(row,test.seed==SEED_GLOOMSHROOM?plant->mX+60:500);
        if(test.seed==SEED_THREEPEATER) {targetAt(row-1,500);targetAt(row+1,500);}
        if(test.seed==SEED_SPLITPEA||test.seed==SEED_LEFTPEATER||test.seed==SEED_STARFRUIT)
            targetAt(row,100);
        Require(plant->MakesSun()||test.seed==SEED_MARIGOLD||
            plant->FindTargetZombie(row,WEAPON_PRIMARY)||plant->FindTargetZombie(row,WEAPON_SECONDARY),
            "Plant catalog fixture did not acquire its intended target");
        // Slot-only projectile IDs repeat across volleys. Count observed births.
        std::set<std::pair<unsigned, std::int64_t>> shots;
        std::vector<unsigned int> coins;
        unsigned int shotTypes=0,coinTypes=0;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        for(int stepIndex=0;board.mLevelTimeNs<4'000'000'000ULL;++stepIndex)
        {
            const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[stepIndex%jitter.size()],
                4'000'000'000ULL-board.mLevelTimeNs);
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            board.UpdateGameObjects(step);
            Projectile* bullet=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::projectiles.IsAllocated(poolSlot))
                    continue;
                bullet = &BoardState::projectiles[poolSlot];
                shots.emplace(poolSlot, bullet->mCreationTimeNs);
                shotTypes|=projectile(bullet->mProjectileType);
            }
            Pickup* drop=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::pickups.IsAllocated(poolSlot))
                    continue;
                drop = &BoardState::pickups[poolSlot];
                const auto id=BoardState::pickups.IndexOf(drop);
                if(std::find(coins.begin(),coins.end(),id)==coins.end()) coins.push_back(id);
                coinTypes|=coin(drop->mType);
            }
        }
        std::cout<<"Plant attack seed="<<int(test.seed)<<" Hz="<<hz<<" shots="<<shots.size()
            <<" types="<<shotTypes<<" damage="<<1000000-target->mBodyHealth<<" coins="<<coins.size()<<'\n';
        Require(shots.size()==test.projectiles,"Plant catalog lost or duplicated a projectile in one attack");
        Require((shotTypes&~test.types)==0 && (test.projectiles==0||shotTypes!=0),"Plant catalog emitted the wrong projectile type");
        if(test.damage) Require(1000000-target->mBodyHealth==test.damage,"Plant catalog area-damage pulse count changed");
        Require(coins.size()==test.coins && (coinTypes&~test.coinTypes)==0,
            "Plant catalog production count/type changed");
        if(test.seed==SEED_WINTERMELON)
        {
            // The first volley cannot detect a later held-animation lock.
            // Keep a durable real target and allow repeated normal deadlines.
            plant->Ability().mLaunchPeriodNs = 150 * 10'000'000LL;
            plant->LaunchWindowStartNs()=board.mLevelTimeNs;
            plant->NextLaunchTimeNs()=board.mLevelTimeNs+1'000'000'000LL;
            const auto end=board.mLevelTimeNs+30'000'000'000ULL;
            for(int stepIndex=0;board.mLevelTimeNs<end;++stepIndex)
            {
                const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[stepIndex%jitter.size()],end-board.mLevelTimeNs);
                if(board.mLevelTimeNs>=end-2'000'000'000ULL)plant->NextLaunchTimeNs()=end+10'000'000'000ULL;
                Sexy::ApplySimulationStep(step);
                board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
                Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
                board.UpdateGameObjects(step);
                Projectile* bullet=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::projectiles.IsAllocated(poolSlot))
                        continue;
                    bullet = &BoardState::projectiles[poolSlot];
                    shots.emplace(poolSlot, bullet->mCreationTimeNs);
                }
            }
            auto* body=Effects::ReanimationGet(plant->BodyReanimID());
            Require(shots.size()>=10,"Winter Melon stopped firing after its first volleys");
            Require(plant->ShootingEndTimeNs()==0 && body->mLoopType==REANIM_LOOP && body->mAnimRate>0,
                "Winter Melon remained in a held attack after its timer expired");
            Require((body->mStartTimeNs + body->mFrameAgeNs)==static_cast<long long>(board.mLevelTimeNs),"Winter Melon animation clock stopped following its owner");
            std::cout<<"PASS repeated Winter Melon Hz="<<hz<<" shots="<<shots.size()<<" idle restored\n";
        }
    }
    std::cout<<"PASS actual Plant attack catalog: 23 types, first-volley counts/types, area pulses and production at 100/30/240Hz and jitter\n";
    PlantSpecialCatalogRuntime();
    TorchwoodClipRuntime();
    ProjectileRowRuntime();
    CollisionIndexRuntime();
    {
        ScopedBoard board;
        UI::board = &board;
        auto* first = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
        auto* boss = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
        auto* removed = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
        auto* last = board.AddZombieInRow(ZOMBIE_NORMAL, 3, 0);
        ZombieRowCursor cursor;
        const auto next = [&] { return board.NextDamageTarget(2, 1, ZombieSide::Normal, cursor); };
        Require(next() == first, "Area damage skipped the first occupied row");
        first->SetRow(1);
        removed->DieNoLoot(0, 0, 0);
        Require(next() == last && next() == boss && !next(),
            "Area damage skipped or repeated a slot after a row change or death");
        UI::board = nullptr;
    }
    {
        ScopedBoard board;
        UI::board = &board;
        auto* star = board.NewPlant(3, 2, SEED_STARFRUIT, SEED_NONE);
        auto* target = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        target->mVelX = 0;
        const auto box = target->GetHorizontalZombieRect();
        target->Visuals().mX += star->mX + 40 - (box.mX + box.mWidth / 2);
        Require(star->FindStarFruitTarget(0), "Starfruit missed a vertical target");
        target->StartMindControlled();
        Require(!star->FindStarFruitTarget(0), "Starfruit fired at a charmed target");
        auto* dead = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        dead->Visuals().mX = target->Visuals().mX;
        dead->DieNoLoot(0, 0, 0);
        Require(!star->FindStarFruitTarget(0), "Starfruit fired at a removed zombie");
        UI::board = nullptr;
    }
    {
        ScopedBoard board;
        UI::board = &board;
        auto* shell = board.NewPlant(1, 1, SEED_PUMPKINSHELL, SEED_NONE);
        auto* tall = board.NewPlant(3, 1, SEED_TALLNUT, SEED_NONE);
        auto* cannon = board.NewPlant(5, 1, SEED_COBCANNON, SEED_NONE);
        auto* rolling = board.NewPlant(8, 1, SEED_WALLNUT, SEED_NONE);
        rolling->mX -= 40;
        auto* attacker = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        for (auto* target : {shell, tall, cannon, rolling})
        {
            const auto box = target->GetPlantRect();
            for (int left : {box.mX - 1, box.mX, box.mX + box.mWidth - 20, box.mX + box.mWidth - 19})
            {
                attacker->Visuals().mX = left - attacker->mZombieAttackRect.mX;
                const Rect shot(left, 0, 20, 1);
                auto* bite = board.FindAttackPlant(*attacker, ATTACKTYPE_CHEW, false);
                auto* hit = board.FindProjectilePlant(1, shot, true);
                PlantCollisionPass pass(board);
                for (auto* plant : {shell, tall, cannon, rolling})
                    pass.TrackPlant(*plant);
                pass.FinishPlants();
                Require(board.FindAttackPlant(*attacker, ATTACKTYPE_CHEW, false) == bite &&
                        board.FindProjectilePlant(1, shot, true) == hit, "Column filtering lost a plant at the overlap boundary");
            }
        }
        UI::board = nullptr;
    }
    {
        ScopedBoard board;
        UI::board = &board;
        auto* rake = board.AddGridItem(GRIDITEM_RAKE, 5, 1);
        rake->mPosX = board.GridToPixelX(5, 1);
        rake->mPosY = board.GridToPixelY(5, 1);
        rake->mGridItemState = GRIDITEM_STATE_RAKE_WAITING;
        rake->mGridItemReanimID = board.CreateRakeReanim(rake->mPosX, rake->mPosY);
        auto* first = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        auto* second = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
        first->Visuals().mX = rake->mPosX + GridItem::RakeWidth + 1 - first->mZombieRect.mX;
        second->Visuals().mX = rake->mPosX - 154;
        second->mZombieRect = Rect(0, 0, 153, 140);
        board.UpdateGridItems();
        Require(rake->RakeWaiting(), "Rake triggered across a one-pixel gap");
        second->Visuals().mX += 1;
        board.UpdateGridItems();
        Require(rake->mGridItemState == GRIDITEM_STATE_RAKE_TRIGGERED && rake->RakeFindZombie(board) == second,
            "Rake missed a wide hitbox touching the third column");
        first->Visuals().mX -= 1;
        Require(rake->RakeFindZombie(board) == first, "Rake retained its trigger instead of selecting the first live slot");
        UI::board = nullptr;
    }
    IndexCapacityRuntime();
    MixedBiteRuntime();
    BiteContactRuntime();
    MixedActorTypesRuntime();
    BowlingIndexRuntime();
    DamageAppearanceRuntime();
    CoffeeShovelRuntime();
    FirstAidHighlightRuntime();
    HeldUpgradeHighlightRuntime();
    LightAndSideRuntime();
    ScaredyLaunchRuntime();
    CompactPoolRuntime();
    std::cout<<"PASS complete Plant primary-behavior catalog: all "<<NUM_SEED_TYPES<<" SeedType values, four schedules each\n";
}

void CheckCobCannonGraves()
{
    for (bool whack : {false, true})
    for (int col : {7, 8})
    {
        ScopedBoard board;
        board.mLevel = 11;
        board.mBackground = BACKGROUND_2_NIGHT;
        constexpr int row = 2;
        board.mPlantRow[row] = PLANTROW_NORMAL;
        auto* cannon = board.NewPlant(7, row, SEED_COBCANNON, SEED_NONE);
        auto* shell = board.NewPlant(col, row, SEED_PUMPKINSHELL, SEED_NONE);
        for (int x = 0; x < MAX_GRID_SIZE_X; ++x)
            for (int y = 0; y < MAX_GRID_SIZE_Y; ++y)
                board.mGridSquareType[x][y] = GRIDSQUARE_DIRT;
        board.mGridSquareType[col][row] = GRIDSQUARE_GRASS;

        const auto shellID = BoardState::plants.IDOf(shell);
        const auto cannonID = BoardState::plants.IDOf(cannon);
        if (whack)
            board.mChallenge->WhackAZombiePlaceGraves(1);
        else
            board.mChallenge->GraveDangerSpawnRandomGrave();
        Require(board.GetGraveStoneAt(col, row) && !BoardState::plants.Find(shellID) &&
            (BoardState::plants.Find(cannonID) == nullptr) == (col == 7),
                "Grave must clear the shell and only a cannon anchored in the selected column");
    }
    std::cout << "PASS grave placement on both cannon halves in both placement paths\n";
}

void CheckCobCannonDriveOver()
{
    for (auto vehicle : {ZOMBIE_ZAMBONI, ZOMBIE_CATAPULT})
    {
        ScopedBoard board;
        board.mLevel = 41;
        board.mBackground = BACKGROUND_5_ROOF;
        constexpr int row = 2;
        board.mPlantRow[row] = PLANTROW_NORMAL;
        auto* rear = board.NewPlant(4, row, SEED_FLOWERPOT, SEED_NONE);
        auto* front = board.NewPlant(5, row, SEED_FLOWERPOT, SEED_NONE);
        auto* cannon = board.NewPlant(4, row, SEED_COBCANNON, SEED_NONE);
        auto* zombie = board.AddZombieInRow(vehicle, row, 0);
        PlantCollisionPass pass(board);
        for (auto* plant : {rear, front, cannon})
            pass.TrackPlant(*plant);
        pass.FinishPlants();

        const auto drive = [&](int frontOverlap) {
            const auto pot = front->GetPlantRect();
            zombie->Visuals().mX = pot.mX + pot.mWidth - frontOverlap - zombie->mZombieAttackRect.mX;
            const auto attack = zombie->GetHorizontalAttackRect();
            Require(GetRectOverlap(attack, pot) == frontOverlap &&
                    GetRectOverlap(attack, cannon->GetPlantRect()) == frontOverlap - 10,
                    "Front pot must extend ten pixels beyond the cannon");
            zombie->CheckForZombieStep(0, 0, 0);
        };
        drive(19);
        Require(!front->IsSquished() && !cannon->IsSquished() && !rear->IsSquished() && board.mPlantsEaten == 0,
                "Drive-over before the 20-pixel threshold");
        drive(20);
        Require(front->IsSquished() && !cannon->IsSquished() && !rear->IsSquished() && board.mPlantsEaten == 1,
                "Crushing the front pot also crushed the cannon");
        drive(29);
        Require(!cannon->IsSquished() && !rear->IsSquished() && board.mPlantsEaten == 1,
                "Cannon crushed before its own collision threshold");
        drive(30);
        Require(cannon->IsSquished() && rear->IsSquished() && board.mPlantsEaten == 3,
                "Cannon and rear pot must be crushed together at the anchor");
    }
    std::cout << "PASS front pot and cob cannon drive-over thresholds for Zamboni and catapult\n";
}

// The first splat is still attached when the next pea breaks the paper.
// The second hit creates the surprise animation before appending its own splat.
void CheckNewspaperAttachmentOrder()
{
    ScopedBoard board;
    board.InitLevel();
    board.StartLevel();
    constexpr int row = 2;
    auto* reader = board.AddZombieInRow(ZOMBIE_NEWSPAPER, row, 0);
    Require(reader, "Cannot stage a newspaper impact");
    reader->Visuals().mX = 500;
    reader->mShieldHealth = 40;
    for (int i = 0; i < 2; ++i)
    {
        Projectile pea(496, board.GridToPixelY(5, row) + 25, BoardDrawPlacement::BeforeBackdrop(),
                       row, PROJECTILE_PEA, board.mLevelTimeNs);
        pea.mDamageRangeFlags = 1;
        Require(pea.CheckForCollision(), "Pea missed the newspaper");
    }
    const auto* list = reader->Visuals().mAttachments.Get();
    Require(list && list->top == 3, "Expected three effects on the newspaper reader");
    const auto* values = list->Values();
    Require((values[0] & AttachmentHandle::Particle) && !(values[1] & AttachmentHandle::Particle) &&
        (values[2] & AttachmentHandle::Particle) &&
        FirstReanim(list)->mAnimation.mReanimationType == REANIM_ZOMBIE_SURPRISE,
        "Newspaper effects must remain in impact order");
}

void CheckEquipmentAppearanceSave()
{
    ScopedBoard board;
    board.InitLevel();
    board.StartLevel();
    const auto now = board.mLevelTimeNs;
    Zombie* door = board.AddZombieInRow(ZOMBIE_DOOR, 0, 0);
    Zombie* ladder = board.AddZombieInRow(ZOMBIE_LADDER, 0, 0);
    Zombie* reader = board.AddZombieInRow(ZOMBIE_NEWSPAPER, 0, 0);
    Zombie* bearer = board.AddZombieInRow(ZOMBIE_FLAG, 1, 0);
    Require(door && ladder && reader && bearer, "Cannot stage the equipment save");
    constexpr ZombieType types[] = {ZOMBIE_PEA_HEAD, ZOMBIE_WALLNUT_HEAD, ZOMBIE_JALAPENO_HEAD,
        ZOMBIE_GATLING_HEAD, ZOMBIE_SQUASH_HEAD, ZOMBIE_TALLNUT_HEAD};
    std::vector<std::pair<ZombieID, ReanimationID>> heads;
    for (auto type : types)
    {
        auto* zombie = board.AddZombieInRow(type, 1, 0);
        auto* head = zombie->ZombotanyHead();
        Require(head && !head->mReanimationHolder->IsIndependent(*head),
            "Zombotany head missing from its body track");
        heads.emplace_back(board.ZombieGetID(zombie), Effects::ReanimationGetID(head));
    }
    auto* launched = board.AddZombieInRow(ZOMBIE_SQUASH_HEAD, 1, 0);
    const auto launchedID = board.ZombieGetID(launched);
    const auto squashID = Effects::ReanimationGetID(launched->ZombotanyHead());
    launched->Visuals().mIsEating = true;
    launched->UpdateZombieSquashHead(now, now, now);
    Require(launched->LaunchedSquashID() == squashID && !launched->mHasHead &&
        Effects::animations->IsIndependent(*launched->ZombotanyHead()),
        "Launching the squash did not transfer its animation to the scene");
    const auto bearerID = board.ZombieGetID(bearer);
    auto flagHand = [&](Zombie* owner) -> const AttachEffect* {
        return Effects::ReanimationGet(owner->BodyReanimID())->ReadTrack(ReanimTracks::Zombie::Zombie_flaghand).mAttachments.Get();
    };
    auto* flag = FindReanimAttachment(flagHand(bearer));
    Require(flag && flag->mReanimationType == REANIM_FLAG && !bearer->ZombotanyHead(),
        "Only the hand track should own the flag");
    const auto flagID = Effects::ReanimationGetID(flag);
    const auto intact = flag->mVariant;
    bearer->DropArm(now, 0);
    const auto torn = flag->mVariant;
    Require(intact != torn, "Lost arm did not change the attached flag");
    auto body = [&](Zombie* zombie) { return Effects::ReanimationGet(zombie->BodyReanimID()); };
    auto drawDoor = [&] {
        // Compare the same walking pose regardless of the random walk and bite transition.
        auto* animation = body(door);
        animation->SetFramesForLayer(ReanimActions::ZombieBody::anim_walk(REANIM_ZOMBIE));
        animation->SeekRatio(0.75f);
        animation->StartBlend(0ms);
        auto& renderer = *App::ddInterface->mRenderInterface;
        std::unique_ptr<Image> target(renderer.CreateRenderImage(256, 256));
        {
            GpuImageDrawScope output(renderer, target.get());
            Graphics g(target.get());
            g.mColor = Color::Black;
            g.FillRect(0, 0, 256, 256);
            g.mColor = Color::White;
            g.mTransX = 90 - animation->mOverlayMatrix.m02;
            g.mTransY = 80 - animation->mOverlayMatrix.m12;
            door->DrawReanim(now, &g, ZombieDrawPosition{0, 0, 0, CLIP_HEIGHT_OFF});
        }
        renderer.Flush();
        return renderer.ReadImagePixels(*target).pixels;
    };
    const auto initialGrip = drawDoor();
    Require(!initialGrip.empty() && std::any_of(initialGrip.begin(), initialGrip.end(),
        [&](auto pixel) { return pixel != initialGrip.front(); }), "Empty screen door reference");
    const auto doorLook = body(door)->mVariant;
    door->StartEating(now);
    Require(body(door)->mVariant != doorLook, "Biting must release the door grip");
    door->StopEating(now);
    Require(body(door)->mVariant == doorLook && drawDoor() == initialGrip,
        "Stopping a bite must restore the hand in front of the screen door");
    ladder->DropArm(now, 0);
    ladder->DetachShield(now);
    reader->TakeShieldDamage(now, now, now, reader->mShieldHealth, 0);
    const auto doorID = board.ZombieGetID(door);
    const auto ladderID = board.ZombieGetID(ladder);
    const auto readerID = board.ZombieGetID(reader);
    const auto ladderLook = body(ladder)->mVariant;
    const auto readerLook = body(reader)->mVariant;
    Require(!ladder->mHasArm && (readerLook >> 16) && (ladderLook >> 16),
        "The actors must exercise equipment BLANK appearances");
    auto& track = body(reader)->EditTrack(0);
    track.mTrackColor = Color(171, 29, 85, 200);
    track.mIgnoreClipRect = true;
    track.mShakeX = 0.75f;
    const auto blend = track.mBlendEndTimeNs;
    const auto path = (std::filesystem::current_path() / "equipment-appearance.dat64").string();
    Require(body(door)->ValidAppearance() && body(ladder)->ValidAppearance() && body(reader)->ValidAppearance(),
        "Invalid equipment appearance before save");
    auto* cannon = board.NewPlant(2, 2, SEED_COBCANNON, SEED_NONE);
    Require(cannon && cannon->BodyReanim(), "Cannot stage a ready cannon");
    const auto cannonID = BoardState::plants.IDOf(cannon);
    constexpr auto cob = ReanimTracks::CobCannon::CobCannon_cob;
    cannon->mState = STATE_COBCANNON_LOADING;
    cannon->BodyReanim()->mLoopCount = 1;
    cannon->UpdateCobCannon(now);
    cannon->UpdateCobCannon(375'000'000);
    auto* cannonBody = cannon->BodyReanim();
    Require(cannonBody->ReadTrack(cob).mTrackColor == Color(55,55,55,255), "Ready cob did not flash");
    cannonBody->StartBlend(0ns);
    cannonBody->SetTrackColor(cob, Color::White);
    Graphics cobGraphics(nullptr);
    const auto originalColor = cannonBody->mColorOverride;
    cannonBody->mColorOverride.mAlpha = 0;
    cannonBody->Draw(&cobGraphics);
    cannonBody->mColorOverride = originalColor;
    Require(!cannonBody->FindTrack(cob), "An idle white cob still owns a track instance");
    Require(LawnSaveGame(&board, path), "Equipment DAT64 write failed");
    const int onScreen = board.CountZombiesOnScreen();
    board.RegisterCharmedZombie(door);
    reader->DropHead(now, 1U << DAMAGE_DOESNT_LEAVE_BODY);
    Require(board.CountZombiesOnScreen() == onScreen - 2, "Charm and head loss must affect music immediately");
    reader->DieNoLoot(now, now, now);
    Require(board.CountZombiesOnScreen() == onScreen - 2, "Death counted a headless zombie twice");
    Require(LawnLoadGame(&board, path), "Equipment DAT64 read failed");
    cannon = BoardState::plants.Find(cannonID);
    Require(cannon && cannon->BodyReanim() && !cannon->BodyReanim()->FindTrack(cob),
        "Reloading a white cob allocated a track");
    cannon->UpdateCobCannon(375'000'000);
    Require(cannon->BodyReanim()->ReadTrack(cob).mTrackColor == Color(55,55,55,255),
        "Reloaded cannon did not recreate its flash");
    cannon->CobCannonFire(now, 650, 200);
    Require(cannon->BodyReanim()->ReadTrack(cob).mTrackColor == Color::White, "Firing retained the flash");
    Require(board.CountZombiesOnScreen() == onScreen, "Loading did not rebuild the enemy count");
    door = board.ZombieGet(doorID);
    ladder = board.ZombieGet(ladderID);
    reader = board.ZombieGet(readerID);
    bearer = board.ZombieGet(bearerID);
    flag = FindReanimAttachment(flagHand(bearer));
    const auto sameSlot = [](ReanimationID before, ReanimationID after) {
        return ReanimationHolder::SlotOf(before) == ReanimationHolder::SlotOf(after) &&
            before != after && !Effects::ReanimationTryToGet(before);
    };
    const auto restoredFlagID = Effects::ReanimationGetID(flag);
    Require(flag && sameSlot(flagID, restoredFlagID) && flag->mVariant == torn,
        "Equipment reload lost the attached flag");
    for (auto [zombieID, headID] : heads)
    {
        auto* zombie = board.ZombieGet(zombieID);
        const auto restoredHead = Effects::ReanimationGetID(zombie->ZombotanyHead());
        Require(zombie->ZombotanyHead() && sameSlot(headID, restoredHead),
            "Restoring body attachments lost a Zombotany head");
        zombie->DropHead(now, 0);
        Require(!zombie->ZombotanyHead() && !Effects::ReanimationTryToGet(restoredHead),
            "Dropped Zombotany head remained attached");
    }
    launched = board.ZombieGet(launchedID);
    Require(sameSlot(squashID, launched->LaunchedSquashID()) && launched->ZombotanyHead() &&
        Effects::animations->IsIndependent(*launched->ZombotanyHead()),
        "Airborne squash did not survive reload");
    const auto restoredSquash = launched->LaunchedSquashID();
    launched->DieNoLoot(now, now, now);
    Require(!board.ZombieTryToGet(launchedID) && !Effects::ReanimationTryToGet(restoredSquash),
        "Dead zombie retained its airborne squash");
    Require(FirstReanim(flagHand(bearer)), "No flag before dropping it");
    bearer->DropFlag(now);
    Require(!flagHand(bearer) && !Effects::ReanimationTryToGet(restoredFlagID),
        "Flag drop did not release both slots immediately");

    // Reuse the released child slot before the next update of the old parent.
    auto& holder = *Effects::animations;
    auto& animations = holder;
    const auto spawn = [&](ReanimationType type) {
        return holder.AllocReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), type, now);
    };
    AttachmentRef mixed;
    const auto surprise = spawn(REANIM_ZOMBIE_SURPRISE);
    const auto survivor = spawn(REANIM_PEASHOOTER);
    Require(LinkReanim(mixed, surprise, 0, 0) &&
        LinkReanim(mixed, survivor, 0, 0), "Missing mixed attachment");
    AttachmentReanimTypeDie(mixed.Get(), REANIM_ZOMBIE_SURPRISE);
    auto* head = FirstReanim(mixed.Get());
    Require(head && mixed.Get()->top == 1 && &head->mAnimation == animations.Find(survivor) &&
        !animations.Find(surprise), "Removing a child left a stale attachment entry");
    const auto replacement = spawn(REANIM_FLAG);
    Require(sameSlot(surprise, replacement), "Child slot was not reused with a fresh ID");
    AttachmentDie(mixed.Get());
    Require(animations.Find(replacement) && !animations.Find(survivor),
        "Former parent destroyed a replacement animation");
    animations.Release(replacement);
    Require(door->Visuals().mShieldType == SHIELDTYPE_DOOR && body(door)->mVariant == doorLook && drawDoor() == initialGrip,
        "Loading must retain the hand in front of the screen door");
    Require(!ladder->mHasArm && ladder->Visuals().mShieldType == SHIELDTYPE_NONE && body(ladder)->mVariant == ladderLook,
        "Ladder removal restored an absent arm on load");
    const auto& restored = body(reader)->ReadTrack(0);
    Require(reader->Visuals().mShieldType == SHIELDTYPE_NONE && body(reader)->mVariant == readerLook &&
        restored.mBlendEndTimeNs == blend && restored.mIgnoreClipRect && restored.mShakeX == 0.75f &&
        restored.mTrackColor == Color(171, 29, 85, 200), "Paper break lost the pose, tint or track options on load");
    std::cout << "PASS equipment appearance save: screen door grip pixels, broken ladder and paper, missing arm, tint and shake\n";
}

void CheckImmediateActorRelease()
{
    {
        auto board = std::make_unique<ScopedBoard>();
        board->mLevel = 31;
        board->mCurrentWave = 6;
        board->mNumWaves = 20;
        board->mPlantRow[2] = PLANTROW_NORMAL;
        // Leave the last bit in one word and the first bit after a whole empty word.
        for (int i = 0; i <= 128; ++i)
        {
            auto* zombie = board->AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
            Require(zombie != nullptr, "Cannot populate sparse actor fixture");
            zombie->Visuals().mFadeEndTimeNs = i == 63 || i == 128 ? 10'000'000 : 0;
        }
        board->UpdateGameObjects(0);
        auto& zombies = BoardState::zombies;
        Require(zombies.Size() == 2 && zombies.IsAllocated(63) && zombies.IsAllocated(128),
            "Sparse actor survivors moved or expired early");
        board->mLevelTimeNs = 10'000'000;
        board->UpdateGameObjects(10'000'000);
        Require(zombies.AllocationEnd() == 0 && board->ZombieRowRangeSize(2, 2) == 0,
            "Actor update skipped a live slot across a gap");
    }

    enum class SledHit { Helm, Swallow, Burn };
    for (const auto hit : {SledHit::Helm, SledHit::Swallow, SledHit::Burn})
    {
        ScopedBoard board;
        board.mLevel = 31;
        board.mNumWaves = 20;
        board.mCurrentWave = 6;
        board.mPlantRow[2] = PLANTROW_NORMAL;
        auto* leader = board.AddZombieInRow(ZOMBIE_BOBSLED, 2, 0);
        const auto leaderID = board.ZombieGetID(leader);
        const auto followerID = leader->mFollowerZombieID[1];
        auto* follower = board.ZombieTryToGet(followerID);
        Require(follower && board.ZombieRowRangeSize(2, 2) == 4, "Missing sled team");
        if (hit == SledHit::Helm)
        {
            leader->TakeHelmDamage(0, leader->mHelmHealth, 0);
            Require(leader->Visuals().mZombiePhase == PHASE_BOBSLED_CRASHING, "Broken sled did not crash");
            board.mLevelTimeNs = leader->mPhaseCounter.mEndNs;
            board.UpdateGameObjects(10'000'000);
            Require(BoardState::zombies.Size() == 4 && board.ZombieRowRangeSize(2, 2) == 4,
                "Breaking the sled killed a team member");
            for (unsigned slot = 0; slot < BoardState::zombies.AllocationEnd(); ++slot)
                Require(BoardState::zombies[slot].GetBobsledPosition() == -1, "Sled team failed to detach");
        }
        else
        {
            if (hit == SledHit::Swallow)
            {
                auto* chomper = board.NewPlant(3, 2, SEED_CHOMPER);
                leader->Visuals().mX = chomper->mX + 60;
                chomper->mState = STATE_CHOMPER_BITING;
                chomper->StateCountdown().Arm(0, 1);
                board.mLevelTimeNs = 10'000'000;
                board.UpdateGameObjects(10'000'000);
                Require(chomper->mState == STATE_CHOMPER_BITING_GOT_ONE, "Chomper missed the sled");
            }
            else
                follower->ApplyBurn(0, 0, 0);
            Require(!BoardState::zombies.Size() && !BoardState::zombies.HasPending() &&
                !board.ZombieRowRangeSize(2, 2), "Recursive sled death left a row entry or reserved slot");
            auto* next = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
            Require(next && !board.ZombieTryToGet(leaderID) && !board.ZombieTryToGet(followerID) &&
                board.ZombieRowRangeSize(2, 2) == 1, "A recycled sled slot resolved an old ID");
        }
    }

    ScopedBoard board;
    board.mLevel = 31;
    board.mNumWaves = 20;
    board.mCurrentWave = 6;
    board.mPlantRow[2] = PLANTROW_NORMAL;
    for (auto& column : board.mGridSquareType)
        for (auto& square : column)
            square = GRIDSQUARE_DIRT;
    Require(!board.AddZombieInRow(ZOMBIE_BUNGEE, 2, 0) && !BoardState::zombies.Size() &&
        !board.ZombieRowRangeSize(2, 2), "Targetless bungee published a dead slot");

    auto* zombie = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
    const auto oldID = board.ZombieGetID(zombie);
    zombie->Visuals().mFadeEndTimeNs = 0;
    board.UpdateGameObjects(10'000'000);
    Require(!BoardState::zombies.Size() && !board.ZombieTryToGet(oldID) &&
        !board.ZombieRowRangeSize(2, 2), "Zombie update left an expired actor indexed");
    auto* replacement = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
    Require(replacement && replacement->mActorSlot == BoardState::zombies.SlotOf(oldID) &&
        !board.ZombieTryToGet(oldID), "Same-step zombie reuse retained the old generation");
    board.mPlantRow[1] = PLANTROW_NORMAL;
    const auto mowerSlot = BoardState::lawnMowers.Alloc();
    auto& mower = BoardState::lawnMowers[mowerSlot];
    mower.LawnMowerInitialize(1);
    mower.mPosX = 320;
    for (const auto type : {ZOMBIE_CATAPULT, ZOMBIE_ZAMBONI})
    {
        auto* vehicle = board.AddZombieInRow(type, 1, 0);
        vehicle->Visuals().mX += mower.mPosX - vehicle->GetHorizontalZombieRect().mX;
    }
    Require(!mower.Update(board.IsBattleClockRunning()) && !board.ZombieRowRangeSize(1, 1) && BoardState::zombies.Size() == 1,
        "Mower skipped a neighbouring vehicle or left the victims indexed");
    board.FreeLawnMower(mowerSlot);

    const auto mode = Lawn::gameMode;
    const auto scene = Lawn::gameScene;
    const auto result = Lawn::boardResult;
    Lawn::gameMode = GAMEMODE_PUZZLE_I_ZOMBIE_1;
    Lawn::boardResult = BOARDRESULT_NONE;
    board.mSunMoney = 0;
    replacement->Visuals().mFadeEndTimeNs = 0;
    board.UpdateGameObjects(10'000'000);
    board.mChallenge->IZombieUpdate();
    Require(Lawn::boardResult == BOARDRESULT_LOST, "A dead zombie delayed the I-Zombie loss check");
    // This loss opens a modal that would consume clicks in the following board fixtures.
    UI::KillDialog(DIALOG_GAME_OVER);
    App::ProcessSafeDeleteList();
    Lawn::gameMode = mode;
    Lawn::gameScene = scene;
    Lawn::boardResult = result;
    std::cout << "PASS immediate actor release: sled breakup, swallow, burn, failed spawn, slot reuse, mower and IZ\n";
}

void ZombieBehaviorCatalogRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        std::uint64_t appCounter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs, phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;
            Lawn::gameMode=mode;Lawn::gameScene=scene;
            Lawn::dancerClockNs=appCounter;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;
    ZenGarden garden;
    profile.mLevel=31;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_PLAYING;
    CheckImmediateActorRelease();
    // Keep these large boards on the heap as in the game. MSVC reserves stack
    // space for multiple scoped boards in this single catalog function.
    auto makeBoard = [] {
        auto board = std::make_unique<ScopedBoard>();
        // These cases skip level initialization. Imp throws and boss summons
        // both pick a spawn row before applying their own placement rules.
        for (int row = 0; row < MAX_GRID_SIZE_Y; ++row)
        {
            board->mRowPickingArray[row] = {};
            board->mRowPickingArray[row].mItem = row;
            board->mWaveRowGotLawnMowered[row] = -100;
            board->mIceMinX[row] = BOARD_ICE_START;
            board->mIceTimer[row].Arm(board->mFieldTimeNs, 0);
            board->mIceParticleID[row] = PARTICLECLUSTERID_NULL;
        }
        return board;
    };
    CheckCobCannonGraves();
    CheckCobCannonDriveOver();
    enum class TireHit { ButterFirst, SpikeFirst, Frozen };
    for (auto hit : {TireHit::ButterFirst, TireHit::SpikeFirst, TireHit::Frozen})
    {
        clocks.mVisualTimeNs = clocks.mBattleTimeNs = 0;
        auto board = makeBoard();
        board->mBackground = BACKGROUND_1_DAY;
        board->mPlantRow[1] = PLANTROW_NORMAL;
        auto* vehicle = board->AddZombieInRow(ZOMBIE_CATAPULT, 1, 0);
        if (hit == TireHit::ButterFirst)
            vehicle->ApplyButter(0);
        if (hit == TireHit::Frozen)
            vehicle->HitIceTrap(0, 0, 0);
        Require(vehicle->IsImmobilizied(0) == (hit != TireHit::SpikeFirst), "Catapult stun setup");
        vehicle->TakeDamage(0, 0, 0, 20, 1u << DAMAGE_SPIKE);
        if (hit == TireHit::SpikeFirst)
            vehicle->ApplyButter(0);
        Require(vehicle->Visuals().mZombiePhase == PHASE_ZOMBIE_DYING, "Catapult tire did not pop");
        constexpr auto step = 10'000'000LL;
        const auto vehicleID = board->ZombieGetID(vehicle);
        for (int tick = 1; tick <= 280; ++tick)
        {
            Sexy::ApplySimulationStep(step);
            const auto now = tick * step;
            board->mLevelTimeNs = clocks.mVisualTimeNs = clocks.mBattleTimeNs = now;
            const bool died = vehicle->Update(now, now, now, step);
            Require(died == (tick == 280) && (board->ZombieTryToGet(vehicleID) == nullptr) == died,
                "Catapult must explode and release its slot 2.8s after a flat tire");
        }
    }
    CheckNewspaperAttachmentOrder();
    CheckEquipmentAppearanceSave();
    // Capture the visible pose before DropHead hides the head tracks.
    for (const auto type : {ZOMBIE_NORMAL, ZOMBIE_NEWSPAPER, ZOMBIE_PAIL})
    {
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mBackground = BACKGROUND_1_DAY;
        board.mPlantRow[0] = PLANTROW_NORMAL;
        auto* zombie = board.AddZombieInRow(type, 0, 0);
        zombie->Visuals().mX = 433.25f;
        auto* body = Effects::ReanimationGet(zombie->BodyReanimID());
        if (type == ZOMBIE_NEWSPAPER)
        {
            zombie->Visuals().mZombiePhase = PHASE_NEWSPAPER_MADDENING;
            zombie->PlayZombieReanim(0, ReanimActions::Zombie_paper::anim_gasp, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 8.0f);
        }
        body->SeekRatio(0.4375f);
        const auto track = type == ZOMBIE_NEWSPAPER ? ReanimTrackId::anim_head_look :
                           type == ZOMBIE_PAIL ? ReanimTrackId::anim_bucket : ReanimTrackId::anim_head1;
        const auto effect = type == ZOMBIE_NEWSPAPER ? PARTICLE_ZOMBIE_NEWSPAPER_HEAD :
                            type == ZOMBIE_PAIL ? PARTICLE_ZOMBIE_PAIL : PARTICLE_ZOMBIE_HEAD;
        SexyTransform2D pose;
        Require(body->IsTrackShowing(track), "Expected a visible head or helmet before detachment");
        body->GetTrackMatrix(body->FindTrackIndex(track), pose);
        if (type == ZOMBIE_PAIL)
            zombie->DropHelm(0, 0);
        else
            zombie->DropHead(0, 0);
        bool matched = false;
        Effects::particles->ForEachCluster([&](TodParticleCluster& cluster) {
            if (cluster.mEffectType != effect) return;
            const auto* emitter = cluster.EmitterRosterEmitterAt(0);
            matched |= std::abs(emitter->mSystemCenter.x - emitter->mSystemPositionOriginX - (zombie->Visuals().mX + pose.m02)) < 0.001 &&
                       std::abs(emitter->mSystemCenter.y - emitter->mSystemPositionOriginY - (zombie->Visuals().mY + pose.m12)) < 0.001;
        });
        Require(matched, "Detached head or helmet did not start at its current track");
    }
    for(const auto type:{ZOMBIE_GARGANTUAR,ZOMBIE_REDEYE_GARGANTUAR})
    for(const int hz:{100,30,240,0})
    for(const int stun:{0,1,2})
    {
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;
        Sexy::gLegacyTickPhaseNs=0;Sexy::SRand(0x1CE3);
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;
        board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_1_DAY;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row) board.mPlantRow[row]=row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
        auto* giant=board.AddZombieInRow(type,2,0);
        giant->Visuals().mX=700;giant->mRootBindingGeneration=0;
        giant->mBodyHealth=giant->mBodyMaxHealth/2-100;
        giant->Visuals().mZombiePhase=PHASE_GARGANTUAR_THROWING;
        giant->PlayZombieReanim(0,ReanimActions::Zombie_gargantuar::anim_throw,REANIM_PLAY_ONCE_AND_HOLD,0ms,24.f);
        auto* animation=Effects::ReanimationGet(giant->BodyReanimID());
        bool armed=false,applied=false,retried=false,finishedFirst=false;
        int imps=0;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        for(int index=0;board.mLevelTimeNs<15'000'000'000ULL;++index)
        {
            const bool pending=animation->ShouldTriggerTimedEvent(.74f);
            if(!armed && pending) {
                Require(giant->Visuals().mHasObject,"ICE3 event was committed before the plant could interrupt it");
                armed=true;
                if(stun==2) {giant->ApplyButter(board.mLevelTimeNs);applied=true;} // Projectile stage after the last actor update.
            }
            const auto step=static_cast<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[index%jitter.size()]);
            Sexy::ApplySimulationStep(step);board.mLevelTimeNs+=step;
            clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            if(pending && armed && !applied && stun==1) {
                giant->HitIceTrap(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs); // Plant stage before actors.
                applied=true;
            }
            board.UpdateGameObjects(step);
            if(armed && giant->Visuals().mZombiePhase==PHASE_ZOMBIE_NORMAL) finishedFirst=true;
            if(finishedFirst && giant->Visuals().mZombiePhase==PHASE_GARGANTUAR_THROWING) retried=true;
            imps=0;Zombie* other=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                other = &BoardState::zombies[poolSlot];
                if (other->IsDead()) continue;
                imps+=other->Visuals().mZombieType==ZOMBIE_IMP;
            }
            if(imps) break;
        }
        std::cout<<"ICE3 result type="<<int(type)<<" Hz="<<hz<<" stun="<<stun<<" armed="<<armed<<" retried="<<retried<<" imps="<<imps<<'\n';
        Require(armed&&imps==1&&!giant->Visuals().mHasObject,"Gargantuar did not eventually release exactly one imp");
        Require(stun?retried:!retried,"ICE3 did not skip and retry the throw, or the unstunned control retried");
        std::cout<<"PASS ICE3 type="<<int(type)<<" Hz="<<hz<<" stun="<<stun<<" retried="<<retried<<" imps="<<imps<<'\n';
    }
    for(const auto type:{ZOMBIE_GARGANTUAR,ZOMBIE_REDEYE_GARGANTUAR})
    for(const int hz:{100,30,240,0})
    for(const int stun:{0,1,2})
    {
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;
        Sexy::gLegacyTickPhaseNs=0;Sexy::SRand(0x1CE4);
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;
        board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_1_DAY;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row) board.mPlantRow[row]=row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
        auto* target=board.NewPlant(5,2,SEED_WALLNUT,SEED_NONE);
        auto* giant=board.AddZombieInRow(type,2,0);
        giant->Visuals().mX=float(target->mX);giant->mRootBindingGeneration=0;
        Require(giant->FindPlantTarget(ATTACKTYPE_CHEW)==target,"ICE4 fixture wallnut is outside the real smash target rectangle");
        giant->Visuals().mZombiePhase=PHASE_GARGANTUAR_SMASHING;
        giant->PlayZombieReanim(0,ReanimActions::Zombie_gargantuar::anim_smash,REANIM_PLAY_ONCE_AND_HOLD,0ms,16.f);
        auto* animation=Effects::ReanimationGet(giant->BodyReanimID());
        bool armed=false,applied=false,retried=false,finishedFirst=false;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        for(int index=0;board.mLevelTimeNs<20'000'000'000ULL;++index)
        {
            const bool pending=animation->ShouldTriggerTimedEvent(.64f);
            if(!armed && pending) {
                Require(!target->IsDead() && !target->IsSquished(),"ICE4 smash was committed before the plant could interrupt it");
                armed=true;
                if(stun==2) {giant->ApplyButter(board.mLevelTimeNs);applied=true;}
            }
            const auto step=static_cast<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[index%jitter.size()]);
            Sexy::ApplySimulationStep(step);board.mLevelTimeNs+=step;
            clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            if(pending && armed && !applied && stun==1) {
                giant->HitIceTrap(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
                applied=true;
            }
            board.UpdateGameObjects(step);
            if(armed && !finishedFirst && giant->Visuals().mZombiePhase==PHASE_ZOMBIE_NORMAL) {
                Require(stun && !target->IsDead() && !target->IsSquished(),"ICE4 first smash must finish without hitting the wallnut");
                finishedFirst=true;
            }
            if(finishedFirst && giant->Visuals().mZombiePhase==PHASE_GARGANTUAR_SMASHING) retried=true;
            if(target->IsSquished() || target->IsDead()) break; // Squish retains its flattened sprite for five seconds before Die.
        }
        std::cout<<"ICE4 result type="<<int(type)<<" Hz="<<hz<<" stun="<<stun<<" armed="<<armed
            <<" finishedFirst="<<finishedFirst<<" retried="<<retried<<" squished="<<target->IsSquished()<<'\n';
        Require(armed && target->IsSquished(),"Gargantuar did not eventually squish its real ICE4 target");
        Require(stun?(applied&&finishedFirst&&retried):(!finishedFirst&&!retried),
            "ICE4 merely delayed the same smash instead of skipping its event and starting a second smash");
        std::cout<<"PASS ICE4 type="<<int(type)<<" Hz="<<hz<<" stun="<<stun<<" retried="<<retried<<'\n';
    }
    if(gIce3Only) return;
    for(const int hz:{100,30,240,0})
    {
        Sexy::SRand(0x6C715);Sexy::gLegacyTickPhaseNs=0;
        Lawn::gameScene=SCENE_PLAYING;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
        board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_1_DAY;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row)
        {
            board.mPlantRow[row]=row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
            board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
        }
        auto* plant=board.NewPlant(3,1,SEED_WALLNUT,SEED_NONE);
        plant->mPlantHealth=1000000;
        auto* zombie=board.AddZombieInRow(ZOMBIE_CATAPULT,1,0);
        zombie->Visuals().mX=660;zombie->mRootBindingGeneration=0;
        int launches=0;
        std::set<std::pair<unsigned, std::int64_t>> shots;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        for(int stepIndex=0;board.mLevelTimeNs<80'000'000'000ULL && launches<20;++stepIndex)
        {
            const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[stepIndex%jitter.size()],80'000'000'000ULL-board.mLevelTimeNs);
            const bool launching=zombie->Visuals().mZombiePhase==PHASE_CATAPULT_LAUNCHING;
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            board.UpdateGameObjects(step);
            Projectile* bullet=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::projectiles.IsAllocated(poolSlot))
                    continue;
                bullet = &BoardState::projectiles[poolSlot];
                if(bullet->mProjectileType==PROJECTILE_BASKETBALL)
                {
                    shots.emplace(poolSlot, bullet->mCreationTimeNs);
                }
            }
            if(launching && zombie->Visuals().mZombiePhase!=PHASE_CATAPULT_LAUNCHING)
            {
                ++launches;
                std::cout<<"Catapult Hz="<<hz<<" launch="<<launches<<" ammoNs="<<zombie->mSummonCounter.mEndNs
                    <<" shots="<<shots.size()<<'\n';
                Require(zombie->mSummonCounter.mEndNs==TicksToNs(20-launches),
                    "Catapult ammunition was decremented by elapsed time instead of one launch");
            }
        }
        std::cout<<"Catapult end Hz="<<hz<<" launches="<<launches<<" shots="<<shots.size()
            <<" ammoNs="<<zombie->mSummonCounter.mEndNs<<" x="<<zombie->Visuals().mX<<" scene="<<Lawn::gameScene<<'\n';
        Require(Lawn::gameScene==SCENE_PLAYING && zombie->Visuals().mX>500,
            "Catapult resumed its walking segment by catching up the stationary shooting time");
        Require(launches==20 && shots.size()==20 && zombie->mSummonCounter.mEndNs==0,
            "Catapult did not fire exactly twenty basketballs before exhausting ammunition");
    }
    std::cout<<"PASS actual Catapult ammunition: twenty shots and one unit per completed launch at four schedules\n";
    for (const auto phase : {PHASE_DOLPHIN_INTO_POOL, PHASE_DOLPHIN_IN_JUMP, PHASE_SNORKEL_INTO_POOL})
    {
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        Lawn::gameScene = SCENE_PLAYING;
        board.mLevel = 21;
        board.mBackground = BACKGROUND_3_POOL;
        board.mPlantRow[2] = PLANTROW_POOL;
        board.mNumWaves = 20;
        board.mCurrentWave = 6;
        const auto type = phase == PHASE_SNORKEL_INTO_POOL ? ZOMBIE_SNORKEL : ZOMBIE_DOLPHIN_RIDER;
        auto* victim = board.AddZombieInRow(type, 2, 0);
        victim->Visuals().mZombiePhase = phase;
        victim->Visuals().mX = 660;
        const auto body = victim->BodyReanimID();
        const auto rect = victim->GetZombieRect();
            const auto id = board.ZombieGetID(victim);
        {
            const BoardState::ActorAction observeLoot;
        Require(board.KillAllZombiesInRadius(2, rect.mX + rect.mWidth / 2, rect.mY + rect.mHeight / 2,
                115, 1, true, 127) == 1, "Explosion missed water entry");
            Require(victim->IsDead() && victim->mDroppedLoot && victim->BodyReanimID() == REANIMATIONID_NULL &&
                !Effects::ReanimationTryToGet(body), "Exploded water zombie skipped loot or retained its body");
        }
        Require(!board.ZombieTryToGet(id), "Water entry victim retained its slot after the blast");
    }
    std::cout << "PASS explosion loot and immediate body release during dolphin entry/jump and snorkel entry\n";
    for(const auto type:{ZOMBIE_CATAPULT,ZOMBIE_SNORKEL,ZOMBIE_DOLPHIN_RIDER,ZOMBIE_NORMAL,ZOMBIE_DUCKY_TUBE})
    for(const int hz:{100,30,240,0})
    {
        Sexy::SRand(0x207B);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::gameScene=SCENE_PLAYING;
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel=21;board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
        board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_3_POOL;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row)
        {
            board.mPlantRow[row]=(row==2||row==3)?PLANTROW_POOL:PLANTROW_NORMAL;
            board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
        }
        const bool poolMover=type==ZOMBIE_SNORKEL||type==ZOMBIE_DOLPHIN_RIDER||type==ZOMBIE_DUCKY_TUBE;
        const int row=poolMover?2:1;
        auto* zombie=board.AddZombieInRow(type,row,0);
        zombie->Visuals().mX=660;zombie->mRootBindingGeneration=0;
        if(type==ZOMBIE_SNORKEL) zombie->Visuals().mZombiePhase=PHASE_SNORKEL_WALKING_IN_POOL;
        if(type==ZOMBIE_DOLPHIN_RIDER) zombie->Visuals().mZombiePhase=PHASE_DOLPHIN_RIDING;
        if(poolMover) {zombie->Visuals().mInPool=true;zombie->Visuals().mAltitude=-40;}
        if(type==ZOMBIE_DUCKY_TUBE) {zombie->Visuals().mZombieHeight=HEIGHT_IN_TO_POOL;zombie->Visuals().mAltitude=-5;}
        bool applied=false,resumed=false;
        float frozenX=0,frozenAltitude=0,maxResumeJump=0,maxAltitudeJump=0;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        for(int n=0;board.mLevelTimeNs<5'000'000'000ULL;++n)
        {
            const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[n%jitter.size()],5'000'000'000ULL-board.mLevelTimeNs);
            if(!applied && board.mLevelTimeNs>=(type==ZOMBIE_DUCKY_TUBE?50'000'000ULL:500'000'000ULL))
            {
                zombie->ApplyButter(board.mLevelTimeNs);
                Require(zombie->Visuals().mButteredEndTimeNs>static_cast<std::int64_t>(board.mLevelTimeNs),"Linear mover rejected its legal butter fixture");
                applied=true;frozenX=zombie->Visuals().mX;frozenAltitude=zombie->Visuals().mAltitude;
            }
            if(type==ZOMBIE_NORMAL&&!applied) zombie->mPendingAdditionalSpeedX=-1.0f;
            const auto before=zombie->Visuals().mX;
            const auto beforeAltitude=zombie->Visuals().mAltitude;
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            board.UpdateGameObjects(step);
            if(applied)
            {
                if(zombie->IsImmobilizied(board.mLevelTimeNs))
                {
                    Require(zombie->Visuals().mX==frozenX,"Buttered linear zombie moved while immobilized");
                    Require(zombie->Visuals().mAltitude==frozenAltitude,"Buttered zombie changed altitude while immobilized");
                }
                else
                {
                    resumed=true;maxResumeJump=std::max(maxResumeJump,std::abs(zombie->Visuals().mX-before));
                    maxAltitudeJump=std::max(maxAltitudeJump,std::abs(zombie->Visuals().mAltitude-beforeAltitude));
                }
            }
        }
        std::cout<<"Zombie butter type="<<int(type)<<" Hz="<<hz<<" maxResumeJump="<<maxResumeJump
            <<" finalX="<<zombie->Visuals().mX<<'\n';
        Require(resumed && maxResumeJump<10 && zombie->Visuals().mX<frozenX,
            "Linear zombie caught up the immobilized interval when butter expired");
        Require(maxAltitudeJump<4,"Zombie altitude caught up the immobilized interval on resume");
    }
    std::cout<<"PASS actual zombie butter: three linear movers, root plus offset, and pool entry hold/resume at four schedules\n";
    enum class Action { Chew, Paper, Vault, Snorkel, Dolphin, Zamboni, Sled, Jack, Balloon,
        Digger, Pogo, Yeti, Bungee, Ladder, Giant, Dancer, Pea, Gatling, Jalapeno, Squash };
    struct Entry {ZombieType type;Action action;};
    static constexpr Entry entries[]{
        {ZOMBIE_NORMAL,Action::Chew},{ZOMBIE_FLAG,Action::Chew},{ZOMBIE_TRAFFIC_CONE,Action::Chew},
        {ZOMBIE_POLEVAULTER,Action::Vault},{ZOMBIE_PAIL,Action::Chew},{ZOMBIE_NEWSPAPER,Action::Paper},
        {ZOMBIE_DOOR,Action::Chew},{ZOMBIE_FOOTBALL,Action::Chew},{ZOMBIE_DANCER,Action::Dancer},
        {ZOMBIE_BACKUP_DANCER,Action::Chew},{ZOMBIE_DUCKY_TUBE,Action::Chew},{ZOMBIE_SNORKEL,Action::Snorkel},
        {ZOMBIE_ZAMBONI,Action::Zamboni},{ZOMBIE_BOBSLED,Action::Sled},{ZOMBIE_DOLPHIN_RIDER,Action::Dolphin},
        {ZOMBIE_JACK_IN_THE_BOX,Action::Jack},{ZOMBIE_BALLOON,Action::Balloon},{ZOMBIE_DIGGER,Action::Digger},
        {ZOMBIE_POGO,Action::Pogo},{ZOMBIE_YETI,Action::Yeti},{ZOMBIE_BUNGEE,Action::Bungee},
        {ZOMBIE_LADDER,Action::Ladder},{ZOMBIE_GARGANTUAR,Action::Giant},{ZOMBIE_IMP,Action::Chew},
        {ZOMBIE_PEA_HEAD,Action::Pea},{ZOMBIE_WALLNUT_HEAD,Action::Chew},{ZOMBIE_JALAPENO_HEAD,Action::Jalapeno},
        {ZOMBIE_GATLING_HEAD,Action::Gatling},{ZOMBIE_SQUASH_HEAD,Action::Squash},{ZOMBIE_TALLNUT_HEAD,Action::Chew},
        {ZOMBIE_REDEYE_GARGANTUAR,Action::Giant}
    };
    static_assert(std::size(entries)+2==NUM_ZOMBIE_TYPES);
    std::array<bool,NUM_ZOMBIE_TYPES> covered{};
    covered[ZOMBIE_CATAPULT]=covered[ZOMBIE_BOSS]=true;
    for(const auto& entry:entries)
    {
        Require(!covered[entry.type],"Zombie primary catalog contains duplicate types");
        covered[entry.type]=true;
    }
    Require(std::all_of(covered.begin(),covered.end(),[](bool value){return value;}),"Zombie primary catalog misses a type");
    bool allPassed=true;
    for(const auto [type,action]:entries)
    for(const int hz:{100,30,240,0})
    {
        Sexy::SRand(0x58B10+int(type));Sexy::gLegacyTickPhaseNs=0;
        Lawn::dancerClockNs=0;
        // The pre-battle intro advances the visual clock before combat starts.
        clocks.mVisualTimeNs = action == Action::Squash ? 6'000'000'000LL : 0;
        clocks.mBattleTimeNs = 0;
        Lawn::gameScene = SCENE_PLAYING;
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel=31;board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
        board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_1_DAY;
        const bool pool=action==Action::Snorkel||action==Action::Dolphin;
        if(pool) board.mBackground=BACKGROUND_3_POOL;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row)
        {
            board.mPlantRow[row]=pool&&(row==2||row==3)?PLANTROW_POOL:row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
            board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
        }
        const int row=pool?2:1;
        auto* plant=board.NewPlant(action==Action::Giant?5:3,row,action==Action::Ladder?SEED_TALLNUT:SEED_WALLNUT,SEED_NONE);
        plant->mPlantHealth=1000000;
        if(action==Action::Sled) board.mIceMinX[row]=0;
        auto* zombie=board.AddZombieInRow(type,row,0);
        Require(zombie!=nullptr&&!zombie->IsDead(),"Zombie catalog initialization failed");
        const auto plantID = BoardState::plants.IDOf(plant);
        const auto zombieID = board.ZombieGetID(zombie);
        const float plantX = plant->mX;
        const int plantCol = plant->mPlantCol;
        if(action!=Action::Bungee)
        {
            zombie->Visuals().mX=pool?725.0f:action==Action::Dancer?720.0f:action==Action::Yeti?780.0f:
                action==Action::Digger?200.0f:action==Action::Sled?660.0f:action==Action::Giant?600.0f:440.0f;
            zombie->mRootBindingGeneration=0;
        }
        if(action==Action::Dancer)
        {
            plant->Die(0,0,0);
            plant = nullptr;
            // Give the leader a full middle-row cross for its four followers.
            zombie->SetRow(2);zombie->Visuals().mY=zombie->GetPosYBasedOnRow(2);
        }
        const float initialX=zombie->Visuals().mX;
        float minimumX=initialX;
        bool ate=false,acted=false,completed=false,damaged=false;
        bool modified=false,seenAir=false,seenPool=false;
        bool mounted=false,checkedRideStep=false;
        float mountDelta=0,firstRideDelta=0;
        int maxFollowers=0;
        std::set<std::pair<unsigned, std::int64_t>> shots;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        const unsigned long long limit=action==Action::Digger?35'000'000'000ULL:25'000'000'000ULL;
        for(int n=0;board.mLevelTimeNs<limit&&!completed;++n)
        {
            const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[n%jitter.size()],limit-board.mLevelTimeNs);
            if(action==Action::Paper&&ate&&!modified)
            {
                zombie->TakeShieldDamage(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs,zombie->mShieldHealth,0);
                modified=true;
            }
            if(action==Action::Giant&&!plant&&!modified)
            {
                zombie->TakeDamage(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs,zombie->mBodyMaxHealth/2+1,0);
                modified=true;
            }
            if(action==Action::Sled&&board.mLevelTimeNs>=7'000'000'000ULL) board.mIceMinX[row]=1000;
            const auto oldPhase=zombie->Visuals().mZombiePhase;
            const auto oldX=zombie->Visuals().mX;
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            board.UpdateGameObjects(step);
            plant = BoardState::plants.Find(plantID);
            zombie = board.ZombieTryToGet(zombieID);
            if (!zombie)
            {
                completed = (action == Action::Jack && acted) ||
                    (action == Action::Bungee && acted && !plant) ||
                    (action == Action::Jalapeno && !plant);
                break;
            }
            if(action==Action::Dolphin)
            {
                if(oldPhase==PHASE_DOLPHIN_INTO_POOL&&zombie->Visuals().mZombiePhase==PHASE_DOLPHIN_RIDING)
                {
                    mounted=true;mountDelta=zombie->Visuals().mX-oldX;
                }
                else if(mounted&&!checkedRideStep&&oldPhase==PHASE_DOLPHIN_RIDING)
                {
                    checkedRideStep=true;firstRideDelta=zombie->Visuals().mX-oldX;
                }
            }
            // The production outer update advances this application clock;
            // legacy dancer phases read it independently of Board time.
            Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
            minimumX=std::min(minimumX,zombie->Visuals().mX);
            ate|=zombie->Visuals().mIsEating;damaged|=plant && plant->mPlantHealth<1000000;
            seenAir|=zombie->Visuals().mAltitude>5;seenPool|=zombie->Visuals().mInPool;
            Projectile* bullet=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::projectiles.IsAllocated(poolSlot))
                    continue;
                bullet = &BoardState::projectiles[poolSlot];
                if(bullet->mProjectileType==PROJECTILE_ZOMBIE_PEA)
                {
                    shots.emplace(poolSlot, bullet->mCreationTimeNs);
                }
            }
            int followers=0;Zombie* other=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                other = &BoardState::zombies[poolSlot];
                if (other->IsDead()) continue;
                if(other!=zombie&&(other->Visuals().mZombieType==ZOMBIE_BACKUP_DANCER||other->Visuals().mZombieType==ZOMBIE_BOBSLED||other->Visuals().mZombieType==ZOMBIE_IMP)) ++followers;
            }
            maxFollowers=std::max(maxFollowers,followers);
            switch(action)
            {
            case Action::Chew: completed=ate&&damaged;break;
            case Action::Paper: completed=ate&&damaged&&zombie->Visuals().mZombiePhase==PHASE_NEWSPAPER_MAD;break;
            case Action::Vault: acted|=zombie->Visuals().mZombiePhase==PHASE_POLEVAULTER_IN_VAULT;
                completed=acted&&zombie->Visuals().mZombiePhase==PHASE_POLEVAULTER_POST_VAULT&&!zombie->Visuals().mHasObject&&zombie->Visuals().mX>100;break;
            case Action::Snorkel: completed=seenPool&&ate&&damaged&&zombie->Visuals().mZombiePhase==PHASE_SNORKEL_EATING_IN_POOL;break;
            case Action::Dolphin: acted|=zombie->Visuals().mZombiePhase==PHASE_DOLPHIN_IN_JUMP;
                completed=seenPool&&acted&&zombie->Visuals().mZombiePhase==PHASE_DOLPHIN_WALKING_IN_POOL;break;
            case Action::Zamboni: completed=!plant&&board.mIceMinX[row]<1000;break;
            case Action::Sled: acted|=zombie->Visuals().mZombiePhase==PHASE_BOBSLED_CRASHING;
                completed=acted&&maxFollowers==3&&zombie->Visuals().mZombiePhase==PHASE_ZOMBIE_NORMAL;break;
            case Action::Jack: acted|=zombie->Visuals().mZombiePhase==PHASE_JACK_IN_THE_BOX_POPPING;break;
            case Action::Balloon: completed=zombie->Visuals().mZombiePhase==PHASE_BALLOON_FLYING&&zombie->Visuals().mX<plantX-100&&!damaged;break;
            case Action::Digger: acted|=zombie->Visuals().mZombiePhase==PHASE_DIGGER_RISING;
                completed=acted&&zombie->Visuals().mZombiePhase==PHASE_DIGGER_WALKING&&zombie->Visuals().mX>30;break;
            case Action::Pogo: completed=seenAir&&zombie->Visuals().mX<plantX-100&&zombie->Visuals().mHasObject&&!damaged;break;
            case Action::Yeti: completed=zombie->Visuals().mZombiePhase==PHASE_YETI_RUNNING&&zombie->Visuals().mX>minimumX+20;break;
            case Action::Bungee: acted|=zombie->Visuals().mZombiePhase==PHASE_BUNGEE_GRABBING;break;
            case Action::Ladder: completed=board.GetLadderAt(plantCol,row)!=nullptr&&zombie->mShieldHealth==0;break;
            case Action::Giant: acted|=zombie->Visuals().mZombiePhase==PHASE_GARGANTUAR_SMASHING;
                completed=acted&&!plant&&modified&&maxFollowers==1&&!zombie->Visuals().mHasObject;break;
            case Action::Dancer: completed=maxFollowers==4&&zombie->Visuals().mZombiePhase==PHASE_DANCER_DANCING_LEFT;break;
            case Action::Pea: completed=shots.size()==1;break;
            case Action::Gatling: completed=shots.size()==4;break;
            case Action::Jalapeno: break;
            case Action::Squash:
                if (zombie->Visuals().mZombiePhase != PHASE_SQUASH_PRE_LAUNCH)
                {
                    const auto* head = zombie->ZombotanyHead();
                    Require(head && head->mStartTimeNs + head->mFrameAgeNs == clocks.mVisualTimeNs,
                        "Detached squash was rewound to the zombie's battle clock");
                }
                completed = plant && plant->IsSquished() && zombie->Visuals().mZombiePhase == PHASE_SQUASH_DONE_FALLING;
                break;
            }
        }
        const bool mountPassed=action!=Action::Dolphin||
            (mounted&&checkedRideStep&&mountDelta<-65&&mountDelta>-80&&firstRideDelta<=0&&firstRideDelta>-10);
        if(action==Action::Dolphin)
            std::cout<<"Dolphin mount Hz="<<hz<<" delta="<<mountDelta<<" nextDelta="<<firstRideDelta<<" ok="<<mountPassed<<'\n';
        const bool passed=completed&&mountPassed&&Lawn::gameScene==SCENE_PLAYING;
        std::cout<<"Zombie primary type="<<int(type)<<" Hz="<<hz<<" ok="<<passed
            <<" phase="<<(zombie ? int(zombie->Visuals().mZombiePhase) : -1)<<" x="<<(zombie ? zombie->Visuals().mX : 0)<<" timeNs="<<board.mLevelTimeNs
            <<" dead="<<!zombie<<" plantDead="<<!plant<<" ate="<<ate<<" shots="<<shots.size()
            <<" followers="<<maxFollowers<<'\n';
        allPassed&=passed;
    }
    if(allPassed) std::cout<<"PASS actual Zombie primary catalog: 31 types plus twenty-shot Catapult, four schedules each\n";
    for(const int hz:{100,30,240,0})
    {
        Sexy::SRand(0xB055);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::gameScene=SCENE_PLAYING;
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel=50;board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
        board.mSeedBank->mNumPackets=0;board.mBackground=BACKGROUND_5_ROOF;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row)
        {
            board.mPlantRow[row]=row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
            board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
            if(row<5)
                for(int col=0;col<9;++col)
                {
                    auto* target=board.NewPlant(col,row,SEED_WALLNUT,SEED_NONE);
                    target->mPlantHealth=1000000;
                }
        }
        auto* boss=board.AddZombieInRow(ZOMBIE_BOSS,0,0);
        bool spawned=false,ball=false,rv=false,bungee=false,stomp=false;
        unsigned long long iceballFreezeStart=0;
        float iceballFreezeX=0;
        bool iceballFreezeChecked=false;
        int stage=0;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        for(int n=0;board.mLevelTimeNs<100'000'000'000ULL&&stage<5;++n)
        {
            if(stage==1 && boss->Visuals().mZombiePhase==PHASE_BOSS_HEAD_SPIT && boss->mBoss->mBossFireBallReanimID==REANIMATIONID_NULL)
                boss->mBoss->mIsFireBall=false;
            if(auto* rolling=Effects::ReanimationTryToGet(boss->mBoss->mBossFireBallReanimID);
                rolling && rolling->mLoopType==REANIM_LOOP && !iceballFreezeChecked)
            {
                if(!iceballFreezeStart){
                    Require(!boss->mBoss->mIsFireBall,"Boss freeze fixture must use the actual iceball variant");
                    iceballFreezeStart=board.mLevelTimeNs;iceballFreezeX=rolling->mOverlayMatrix.m02;
                    boss->HitIceTrap(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
                    Require(boss->IsImmobilizied(board.mLevelTimeNs),"Ice-shroom did not immobilize the boss");
                }else if(board.mLevelTimeNs>=iceballFreezeStart+500'000'000ULL){
                    Require(rolling->mOverlayMatrix.m02<iceballFreezeX-1,"Iceball stopped rolling when Ice-shroom froze its boss");
                    iceballFreezeChecked=true;
                }
            }
            if(boss->Visuals().mZombiePhase==PHASE_BOSS_IDLE)
            {
                if(stage==0&&spawned) {boss->BossHeadAttack(board.mLevelTimeNs);stage=1;}
                else if(stage==1&&ball) {boss->BossRVAttack(board.mLevelTimeNs);stage=2;}
                else if(stage==2&&rv) {boss->BossBungeeAttack(board.mLevelTimeNs);stage=3;}
                else if(stage==3&&bungee) {boss->BossStompAttack(board.mLevelTimeNs);stage=4;}
                else if(stage==4&&stomp) {stage=5;break;}
            }
            const auto step=hz?1'000'000'000ULL/hz:static_cast<unsigned long long>(jitter[n%jitter.size()]);
            Sexy::ApplySimulationStep(step);
            board.mLevelTimeNs+=step;clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
            Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
            board.UpdateGameObjects(step);
            Zombie* other=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                other = &BoardState::zombies[poolSlot];
                if (other->IsDead()) continue;
                if(other->Visuals().mZombieType==ZOMBIE_NORMAL) spawned=true;
                if(other->Visuals().mZombieType==ZOMBIE_BUNGEE) bungee=true;
            }
            ball|=boss->mBoss->mBossFireBallReanimID!=REANIMATIONID_NULL;
            if(stage==2||stage==4)
            {
                Plant* target=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    target = &BoardState::plants[poolSlot];
                    if (target->IsDead()) continue;
                    if(target->IsSquished()) {if(stage==2) rv=true;else stomp=true;}
                }
            }
        }
        std::cout<<"Zombie Boss Hz="<<hz<<" stage="<<stage<<" spawn="<<spawned<<" ball="<<ball
            <<" rv="<<rv<<" bungee="<<bungee<<" stomp="<<stomp<<" phase="<<int(boss->Visuals().mZombiePhase)<<'\n';
        Require(stage==5&&Lawn::gameScene==SCENE_PLAYING,"Boss entry/spawn/head/RV/bungee/stomp actions did not complete");
        Require(iceballFreezeChecked,"Boss iceball freeze regression was not exercised");
    }
    std::cout<<"PASS actual Boss primary actions: entry, spawn, head ball, RV, bungee and stomp at four schedules\n";
    if constexpr (ZOMBOSS_CAPACITY == 1)
    {
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel = 50;
        board.mBackground = BACKGROUND_5_ROOF;
        board.mPlantRow[0] = PLANTROW_NORMAL;
        auto* first = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
        Require(first && first->mBoss == &BoardState::zomBossStates[0] &&
            !board.AddZombieInRow(ZOMBIE_BOSS, 0, 0), "Single boss limit failed");
        StandaloneZombie previewStorage{};
        Zombie& preview = previewStorage;
        preview.ResetTypeState(ZOMBIE_BOSS);
        Require(preview.mBoss != first->mBoss, "Almanac preview aliased battle boss");
        first->mBoss->mBossMode = 7;
        first->DieNoLoot(0, 0, 0);
        auto* replacement = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
        Require(replacement && replacement->mBoss == &BoardState::zomBossStates[0] &&
            replacement->mBoss->mBossMode == 0, "Boss state was not reset on reuse");
    }
    else
    {
        auto boardStorage = makeBoard();
        auto& board = *boardStorage;
        board.mLevel = 50;
        board.mBackground = BACKGROUND_5_ROOF;
        board.mNumWaves = 20;
        board.mSeedBank->mNumPackets = 0;
        for (int row = 0; row < MAX_GRID_SIZE_Y; ++row)
        {
            board.mPlantRow[row] = row == 5 ? PLANTROW_DIRT : PLANTROW_NORMAL;
            board.mIceMinX[row] = 1000;
            board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);
            board.mIceParticleID[row] = PARTICLECLUSTERID_NULL;
        }

        auto* first = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
        auto* second = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
        first->BossPlayIdle(0);
        second->BossPlayIdle(0);
        second->Visuals().mX = -340.0f;
        second->mRootBindingGeneration = 0;

        auto& render = *App::ddInterface->mRenderInterface;
        const auto draw = [&] {
            std::unique_ptr<Image> target(render.CreateRenderImage(800, 600));
            {
                GpuImageDrawScope destination(render, target.get());
                Graphics graphics(target.get());
                board.DrawGameObjects(&graphics);
            }
            render.Flush();
            return render.ReadImagePixels(*target).pixels;
        };
        second->Visuals().mVisible = false;
        const auto firstBody = draw();
        second->Visuals().mVisible = true;
        const auto bothBodies = draw();
        Require(firstBody != bothBodies, "The second Boss did not draw its independently positioned body");

        second->mBoss->mIsFireBall = false;
        second->mBoss->mFireballRow = 3;
        second->BossHeadSpitContact(0, 0, 0);
        auto* iceball = Effects::ReanimationGet(second->mBoss->mBossFireBallReanimID);
        iceball->PlayReanim(ReanimActions::Zombie_boss_iceball::anim_role, REANIM_LOOP, 0ms, 2.0f);
        const auto secondBall = draw();
        const auto iceballId = second->mBoss->mBossFireBallReanimID;
        second->mBoss->mBossFireBallReanimID = REANIMATIONID_NULL;
        const auto neitherBall = draw();
        second->mBoss->mBossFireBallReanimID = iceballId;
        Require(neitherBall != secondBall, "The second Boss's iceball was lost while the first Boss had no ball");

        first->mBoss->mIsFireBall = true;
        first->mBoss->mFireballRow = 1;
        first->BossHeadSpitContact(0, 0, 0);
        auto* fireball = Effects::ReanimationGet(first->mBoss->mBossFireBallReanimID);
        fireball->PlayReanim(ReanimActions::Zombie_boss_fireball::anim_role, REANIM_LOOP, 0ms, 2.0f);
        const auto bothBalls = draw();
        Require(secondBall != bothBalls, "The first Boss's fireball was lost while the second Boss had a ball");
        second->mBoss->mBossFireBallReanimID = REANIMATIONID_NULL;
        const auto firstBall = draw();
        second->mBoss->mBossFireBallReanimID = iceballId;
        Require(firstBall != bothBalls && firstBall != secondBall,
            "Two Boss balls did not draw independently");

        first->Visuals().mVisible = false;
        const auto secondOnly = draw();
        Require(secondOnly != bothBalls, "Removing the first Boss did not update the draw passes");
        first->Visuals().mVisible = true;

        auto* firstBungee = board.AddZombieInRow(ZOMBIE_BUNGEE, 0, 0);
        auto* secondBungee = board.AddZombieInRow(ZOMBIE_BUNGEE, 0, 0);
        first->mBoss->mFollowerZombieID[0] = board.ZombieGetID(firstBungee);
        second->mBoss->mFollowerZombieID[0] = board.ZombieGetID(secondBungee);
        Require(board.FindBossBungeeOwner(board.ZombieGetID(firstBungee)) == first &&
            board.FindBossBungeeOwner(board.ZombieGetID(secondBungee)) == second,
            "Boss bungee rope clipping resolved the wrong owner");
    }
    std::cout << "PASS configured Boss capacity and independent states\n";
    Require(allPassed,"Zombie primary behavior catalog has failed cases; inspect per-type results");
}

void CheckForegroundDepths(Board& board)
{
    Lawn::reanimatorCache->PrebuildCacheFrames();
    auto& render = *App::ddInterface->mRenderInterface;
    const auto placement = [](int depth) { return BoardDrawPlacement::OnScreen(ScreenDrawPass::AfterFade, depth); };
    const auto draw = [&] {
        std::unique_ptr<Image> image(render.CreateRenderImage(800, 600));
        GpuImageDrawScope destination(render, image.get());
        Graphics graphics(image.get());
        board.DrawGameObjects(&graphics);
        render.Flush();
        return render.ReadImagePixels(*image).pixels;
    };
    const auto add = [&](int x) {
        const auto id = Effects::NewReanimation(float(x), 270.0f, placement(0), REANIM_WALLNUT, board.mLevelTimeNs);
        Require(Effects::animations->InsertIndependent(id), "Cannot register depth-test animation");
        return id;
    };

    const auto first = add(350);
    std::array<ReanimationID, 20> offscreen;
    for (auto& id : offscreen)
        id = add(-1000);
    const auto last = add(350);
    Effects::ReanimationGet(first)->mColorOverride = Color(255, 40, 40);
    auto* front = Effects::ReanimationGet(last);
    front->mColorOverride = Color(40, 255, 40);
    const auto tied = draw();
    front->SetBoardDrawPlacement(placement(-1));
    const auto behind = draw();
    Require(tied != behind, "The overlapping animations did not change depth");

    // Force the same two visible objects through the bulk path. The last
    // one shares a key with a bucket created before the overflow.
    for (int i = 0; i < int(offscreen.size()); ++i)
        Effects::ReanimationGet(offscreen[i])->SetBoardDrawPlacement(placement((i - 10) * 65537));
    Require(draw() == behind, "A negative depth moved in front of depth zero");
    front->SetBoardDrawPlacement(placement(0));
    Require(draw() == tied, "Equal-depth slots changed order after the layer spill");
    for (const auto id : offscreen)
        Effects::RemoveReanimation(id);
    Effects::RemoveReanimation(last);
    Effects::RemoveReanimation(first);
}

void MinigameRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        int mouseX=App::widgetManager->mLastMouseX,mouseY=App::widgetManager->mLastMouseY;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;Lawn::dancerClockNs=counter;
            App::widgetManager->mLastMouseX=mouseX;App::widgetManager->mLastMouseY=mouseY;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;
    ZenGarden garden;
    profile.mId=42;profile.mLevel=50;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    static constexpr BackgroundType backgrounds[]{
        BACKGROUND_2_NIGHT,BACKGROUND_2_NIGHT,BACKGROUND_3_POOL,BACKGROUND_5_ROOF,BACKGROUND_6_BOSS,
        BACKGROUND_4_FOG,BACKGROUND_3_POOL,BACKGROUND_3_POOL,BACKGROUND_5_ROOF,BACKGROUND_2_NIGHT,
        BACKGROUND_4_FOG,BACKGROUND_1_DAY,BACKGROUND_1_DAY,BACKGROUND_3_POOL,BACKGROUND_1_DAY,
        BACKGROUND_1_DAY,BACKGROUND_1_DAY,BACKGROUND_3_POOL,BACKGROUND_2_NIGHT,BACKGROUND_ZOMBIQUARIUM
    };
    bool allPassed=true;
    for(int mode=GAMEMODE_MINIGAME_BEGHOULED;mode<=GAMEMODE_MINIGAME_ZOMBIQUARIUM;++mode)
    for(const int hz:{100,30,240,0})
    {
        std::cout<<"Minigame begin mode="<<mode<<" Hz="<<hz<<'\n';
        Sexy::SRand(0x81F00+mode);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        Lawn::gameMode=static_cast<GameMode>(mode);Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
        PoolEffect pool;pool.PoolEffectInitialize();Lawn::poolEffect=&pool;
        ScopedBoard board;
        try
        {
        board.InitLevel();
        Require(board.mBackground==backgrounds[mode-1],"Minigame selected the wrong background");
        const int initialSun=mode==GAMEMODE_MINIGAME_BEGHOULED||mode==GAMEMODE_MINIGAME_BEGHOULED_TWIST||
            mode==GAMEMODE_MINIGAME_WHACK_A_ZOMBIE?0:mode==GAMEMODE_MINIGAME_LAST_STAND?5000:50;
        Require(board.mSunMoney==initialSun,"Minigame starting sun differs from its rule");
        board.StartLevel();
        auto& challenge=*board.mChallenge;
        int sequence=0;
        constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
        const auto update=[&](unsigned long long step) {
            Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;
            board.Update();Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
        };
        const auto advance=[&](unsigned long long duration) {
            unsigned long long elapsed=0;
            while(elapsed<duration)
            {
                const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                update(step);
                elapsed+=step;
            }
        };
        const auto plantFromBank=[&](SeedType seed,int col,int row) {
            board.mSeedBank->mSeedPackets[0].SetPacketType(seed,SEED_NONE);
            board.mCursorObject->mCursorType=CURSOR_TYPE_PLANT_FROM_BANK;
            board.mCursorObject->mType=seed;board.mCursorObject->mImitaterType=SEED_NONE;
            board.mCursorObject->mSeedBankIndex=0;
            board.MouseDownWithPlant(board.GridToPixelX(col,row)+20,board.GridToPixelY(col,row)+20,1);
        };
        switch(Lawn::gameMode)
        {
        case GAMEMODE_MINIGAME_BEGHOULED:
        case GAMEMODE_MINIGAME_BEGHOULED_TWIST:
        {
            board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (100000) * 10'000'000LL;
            advance(2'000'000'000);
            Require(BoardState::plants.Size()==40,"Beghouled initial board is not a full 8 by 5 grid");
            BeghouledBoardState state;
            challenge.LoadBeghouledBoardState(&state);
            Require(!challenge.BeghouledBoardHasMatch(&state),"Beghouled started with an unsolicited match");
            bool moved=false;
            for(int row=0;row<5&&!moved;++row)
            for(int col=0;col<8&&!moved;++col)
            {
                if(mode==GAMEMODE_MINIGAME_BEGHOULED_TWIST)
                {
                    if(col>=7||row>=4||!challenge.BeghouledTwistMoveCausesMatch(col,row,&state)) continue;
                    HitResult hit;hit.mObject=nullptr;hit.mObjectType=OBJECT_TYPE_NONE;
                    challenge.MouseDown(board.GridToPixelX(col,row)+60,board.GridToPixelY(col,row)+60,1,&hit);
                    moved=true;
                }
                else
                {
                    for(const auto offset:{Point{1,0},Point{0,1}})
                    {
                        const int toCol=col+offset.mX,toRow=row+offset.mY;
                        if(toCol>=8||toRow>=5||!challenge.BeghouledIsValidMove(col,row,toCol,toRow,&state)) continue;
                        HitResult hit;hit.mObject=board.GetTopPlantAt(col,row,TOPPLANT_ONLY_NORMAL_POSITION);hit.mObjectType=OBJECT_TYPE_PLANT;
                        challenge.MouseDown(board.GridToPixelX(col,row)+40,board.GridToPixelY(col,row)+40,1,&hit);
                        challenge.MouseMove(board.GridToPixelX(toCol,toRow)+40,board.GridToPixelY(toCol,toRow)+40);
                        challenge.MouseUp(0,0);moved=true;break;
                    }
                }
            }
            Require(moved,"Beghouled fixture has no playable move");
            advance(4'000'000'000);
            Require(challenge.mChallengeScore>0&&BoardState::plants.Size()==40,"Beghouled input failed to score/refill its grid");
            Require(Challenge::GetSeedCost(SEED_REPEATER) == 1000 &&
                Challenge::GetSeedCost(SEED_FUMESHROOM) == 500 &&
                Challenge::GetSeedCost(SEED_TALLNUT) == 250 &&
                Challenge::GetSeedCost(SEED_BEGHOULED_BUTTON_SHUFFLE) == 100 &&
                Challenge::GetSeedCost(SEED_BEGHOULED_BUTTON_CRATER) == 200 &&
                Challenge::GetSeedCost(SEED_IMITATER, SEED_TALLNUT) == 125,
                "Beghouled prices or imitater base cost changed");
            board.mSunMoney = 250;
            board.mSeedBank->mSeedPackets[2].MouseDown(0, 0, 1);
            Require(board.mSunMoney == 0 && challenge.mBeghouledPurcasedUpgrade[BEGHOULED_UPGRADE_TALLNUT],
                "Beghouled tall-nut purchase used the wrong cost");
            challenge.mChallengeScore=BEGHOULED_WINNING_SCORE-1;
            challenge.BeghouledScore(3,2,3,true);
            Require(board.HasLevelAwardDropped()&&challenge.mChallengeScore==BEGHOULED_WINNING_SCORE,"Beghouled match threshold did not award the level");
            break;
        }
        case GAMEMODE_MINIGAME_BOBSLED_BONANZA:
            for(int row=0;row<6;++row)
                Require((board.mIceMinX[row]==400)==(board.mPlantRow[row]!=PLANTROW_POOL),"Bobsled mode did not initialize its four land ice lanes");
            board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (1) * 10'000'000LL;advance(100'000'000);
            Require(BoardState::zombies.Size()>0,"Bobsled mode failed to spawn its first wave");
            break;
        case GAMEMODE_MINIGAME_COLUMN:
            Require(board.mCurrentWave==9&&board.mSeedBank->GetNumSeedsOnConveyorBelt()==6,"Column mode lost its initial wave or conveyor");
            plantFromBank(SEED_FLOWERPOT,3,2);
            Require(board.CountPlantByType(SEED_FLOWERPOT)==5,"Column planting failed to populate five roof rows");
            plantFromBank(SEED_MELONPULT,3,2);
            Require(board.CountPlantByType(SEED_MELONPULT)==5,"Column plant propagation did not use the pots in every row");
            board.ClearPickups();
            Sexy::SRand(302477); // Roll 298 of 150000.
            board.DropLootPiece(300, 300, 1);
            Require(board.CountPickupByType(PICKUP_SILVER) == 1, "Column loot missed a silver roll");
            board.ClearPickups();
            Sexy::SRand(96814); // 30001 is a miss. The old fivefold mapping would yield 5.
            board.DropLootPiece(300, 300, 1);
            Require(BoardState::pickups.Size() == 0, "Column loot reused the 30000 range");
            Sexy::SRand(177024); // Roll 149952 starts the plant range, even without chocolate.
            board.DropLootPiece(300, 300, 1);
            Require(board.CountPickupByType(PICKUP_PRESENT_PLANT) == 1, "Column gifts used the wrong upper bound");
            board.ClearPickups();
            break;
        case GAMEMODE_MINIGAME_FINAL_BOSS:
            Require(board.mSeedBank->GetNumSeedsOnConveyorBelt()==4&&board.HasConveyorBeltSeedBank(),"Boss mode lost its initial conveyor cards");
            challenge.PlayBossEnter();advance(1'000'000'000);
            Require(board.GetBossZombie()!=nullptr,"Boss mode entry did not create the boss");
            break;
        case GAMEMODE_MINIGAME_INVISIGHOUL:
        {
            auto* zombie=board.AddZombieInRow(ZOMBIE_NORMAL,1,0);
            zombie->Visuals().mX=300;zombie->mRootBindingGeneration=0;
            auto& render=*App::ddInterface->mRenderInterface;
            const auto draw=[&]() {
                auto* image=render.CreateRenderImage(800,600);
                {GpuImageDrawScope destination(render,image);Graphics graphics(image);zombie->Draw(0,&graphics);}
                render.Flush();auto pixels=render.ReadImagePixels(*image).pixels;
                delete image;return pixels;
            };
            const auto hidden=draw();
            Require(std::none_of(hidden.begin(),hidden.end(),[](unsigned pixel){return pixel!=0;}),"Invisible zombie rendered a body");
            Lawn::gameMode=GAMEMODE_ADVENTURE;
            const auto visible=draw();
            Require(std::any_of(visible.begin(),visible.end(),[](unsigned pixel){return pixel!=0;}),"Invisible-zombie reference failed to draw the same body");
            Lawn::gameMode=GAMEMODE_MINIGAME_INVISIGHOUL;
            break;
        }
        case GAMEMODE_MINIGAME_LAST_STAND:
            board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (0) * 10'000'000LL;advance(500'000'000);
            Require(BoardState::zombies.Size()==0&&challenge.mChallengeState==STATECHALLENGE_NORMAL,"Last Stand spawned zombies during preparation");
            Require(!board.mStoreButton->mBtnNoDraw,"Last Stand did not expose Start Onslaught");
            App::widgetManager->mLastMouseX=board.mStoreButton->mX+20;
            App::widgetManager->mLastMouseY=board.mStoreButton->mY+20;
            board.MouseUp(App::widgetManager->mLastMouseX,App::widgetManager->mLastMouseY,1);
            advance(500'000'000);
            Require(challenge.mChallengeState==STATECHALLENGE_LAST_STAND_ONSLAUGHT&&BoardState::zombies.Size()>0,"Last Stand button failed to start waves");
            break;
        case GAMEMODE_MINIGAME_LITTLE_TROUBLE:
        {
            auto* zombie=board.AddZombieInRow(ZOMBIE_NORMAL,1,0);
            Require(zombie->Visuals().mScaleZombie==0.5f,"Little Trouble zombie did not use half scale");
            Require(board.HasConveyorBeltSeedBank(),"Little Trouble lost its conveyor");
            break;
        }
        case GAMEMODE_MINIGAME_POGO_PARTY:
        case GAMEMODE_MINIGAME_WAR_AND_PEAS:
        case GAMEMODE_MINIGAME_WAR_AND_PEAS_2:
        {
            board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (1) * 10'000'000LL;advance(100'000'000);
            Require(BoardState::zombies.Size()>0,"Special roster mode failed to spawn a wave");
            Zombie* zombie=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                zombie = &BoardState::zombies[poolSlot];
                if (zombie->IsDead()) continue;
                const auto type=zombie->Visuals().mZombieType;
                Require(mode==GAMEMODE_MINIGAME_POGO_PARTY?type==ZOMBIE_POGO:
                    type==ZOMBIE_PEA_HEAD||type==ZOMBIE_WALLNUT_HEAD||
                    (mode==GAMEMODE_MINIGAME_WAR_AND_PEAS_2&&type>=ZOMBIE_JALAPENO_HEAD&&type<=ZOMBIE_TALLNUT_HEAD),
                    "Special roster spawned an unrelated zombie type");
            }
            break;
        }
        case GAMEMODE_MINIGAME_PORTAL_COMBAT:
        {
            advance(500'000'000);
            auto* portal=challenge.GetPortalAt(2,0);
            Require(portal&&challenge.GetOtherPortal(portal),"Portal mode lost its paired square portals");
            auto* exit=challenge.GetOtherPortal(portal);
            for(const auto type:{ZOMBIE_NORMAL,ZOMBIE_BALLOON,ZOMBIE_CATAPULT})
            {
                auto* zombie=board.AddZombieInRow(type,0,0);
                zombie->Visuals().mX=200;zombie->mRootBindingGeneration=0;
                advance(100'000'000);
                const auto rect=zombie->GetZombieRect();
                zombie->Visuals().mX+=(portal->mGridX*80+25)-(rect.mX+rect.mWidth/2);
                zombie->mRootBindingGeneration=0;
                // Bind movement at the entrance before the real teleport.
                zombie->mVelocityX.bound=false;
                update(hz?1'000'000'000ULL/hz:1'234'567ULL);
                challenge.UpdatePortalCombat();
                Require(zombie->mRow==exit->mGridY&&zombie->mLastPortalX==exit->mGridX,"Portal did not move the zombie to its paired exit");
                const auto arrivalX=zombie->Visuals().mX;
                Require(arrivalX>600&&arrivalX<760,"Zombie did not remain at the portal exit at the end of its teleport update");
                advance(100'000'000);
                std::cout<<"Portal zombie type="<<int(type)<<" Hz="<<hz<<" arrivalX="<<arrivalX
                    <<" nextX="<<zombie->Visuals().mX<<" row="<<zombie->mRow<<'\n';
                Require(std::abs(zombie->Visuals().mX-arrivalX)<15,"Zombie sampled its old movement origin after teleporting");
                zombie->DieNoLoot(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
            }
            // Interleave the two row lists. Removing one entrant must not skip the next slot.
            constexpr int offsets[] = {-45, 45, 0, 0, 46, -46, 0, 0};
            std::array<Zombie*, std::size(offsets)> entrants{};
            for (size_t i = 0; i < entrants.size(); ++i)
            {
                auto* zombie = board.AddZombieInRow(ZOMBIE_NORMAL, portal->mGridY, 0);
                entrants[i] = zombie;
                if (i % 2)
                    zombie->StartMindControlled();
                const auto rect = zombie->GetHorizontalZombieRect();
                zombie->Visuals().mX += portal->mGridX * 80 + 25 + offsets[i] - (rect.mX + rect.mWidth / 2);
                zombie->mRootBindingGeneration = 0;
            }
            entrants[6]->mLastPortalX = portal->mGridX;
            const auto removedID = board.ZombieGetID(entrants[7]);
            entrants[7]->DieNoLoot(board.mLevelTimeNs, clocks.mVisualTimeNs, board.mLevelTimeNs);
            challenge.UpdatePortalCombat();
            Require(!board.ZombieTryToGet(removedID), "A removed portal entrant survived its death callback");
            for (size_t i = 0; i < entrants.size() - 1; ++i)
            {
                Require(entrants[i]->mRow == (i < 4 ? exit->mGridY : portal->mGridY),
                    "Portal lost a consecutive entrant or moved an excluded slot");
            }
            // Put a later gate one column to the right. Both gates accept the midpoint.
            auto* circle = challenge.GetPortalAt(2, 4);
            Require(circle != nullptr, "Missing circle gate");
            board.MoveGridItem(BoardState::gridItems.IndexOf(circle), 3, 0);
            auto* overlap = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
            const auto box = overlap->GetHorizontalZombieRect();
            overlap->Visuals().mX += 225 - (box.mX + box.mWidth / 2);
            challenge.UpdatePortalCombat();
            Require(overlap->mRow == exit->mGridY, "Overlapping gates ignored grid-item slot order");
            board.MoveGridItem(BoardState::gridItems.IndexOf(circle), 2, 4);
            auto* projectile=board.AddProjectile(portal->mGridX*80+55,
                board.GridToPixelY(portal->mGridX,0)+20,BoardDrawPlacement::LawnRow(0, BoardDrawPlacement::kProjectile),0,PROJECTILE_PEA);
            const auto projectileRect=projectile->GetProjectileRect();
            projectile->mX+=(portal->mGridX*80+55)-(projectileRect.mX+projectileRect.mWidth/2);
            projectile->mPosX=projectile->mX;
            const float oldY=projectile->mY,oldShadow=projectile->mShadowY;
            challenge.UpdatePortalCombat();
            Require(projectile->mRow==portal->mGridY,"Portal visited the projectile pool");
            {
                PlantCollisionPass pass(board);
                pass.FinishPlants();
                projectile->mVelX=0;
                const auto slot = BoardState::projectiles.IndexOf(projectile);
                BoardState::Projectile::Update(pass, BoardState::ActorAction{});
                Require(BoardState::projectiles.IsAllocated(slot),"Portal fixture pea impacted before the crossing");
            }
            Require(projectile->mRow==exit->mGridY&&projectile->mLastPortalX==exit->mGridX&&
                projectile->mX==projectile->mPosX&&projectile->mY==projectile->mPosY&&
                projectile->mY==oldY+100&&projectile->mShadowY==oldShadow+100,
                "Portal failed to move projectile coordinates, shadow and row together");
            auto* mower=&BoardState::lawnMowers[BoardState::lawnMowers.Alloc()];
            mower->LawnMowerInitialize(0);mower->StartMower();
            mower->mPosX=portal->mGridX*80+25-45;
            challenge.UpdatePortalCombat();
            Require(mower->mRow==exit->mGridY&&mower->mLastPortalX==exit->mGridX&&
                mower->mPosY==board.GetPosYBasedOnRow(mower->mPosX+40,mower->mRow)+23,
                "Portal failed to settle the mower on its destination row");
            break;
        }
        case GAMEMODE_MINIGAME_RAINING_SEEDS:
        {
            board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (100000) * 10'000'000LL;advance(1'500'000'000);
            bool found=false;Pickup* coin=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::pickups.IsAllocated(poolSlot))
                    continue;
                coin = &BoardState::pickups[poolSlot];
                if(coin->mType==PICKUP_USABLE_SEED_PACKET)
            {
                found=true;
                Require(coin->mCard.seed!=SEED_SUNFLOWER&&coin->mCard.seed!=SEED_SUNSHROOM&&
                    coin->mCard.seed!=SEED_UMBRELLA&&!Plant::IsUpgrade(coin->mCard.seed),"Raining Seeds produced an excluded card");
            }
            }
            Require(found,"Raining Seeds failed to drop a usable card");
            break;
        }
        case GAMEMODE_MINIGAME_SEEING_STARS:
        {
            int stars=0;
            for(int row=0;row<6;++row) for(int col=0;col<9;++col)
                if(challenge.GetArtChallengeSeed(col,row)==SEED_STARFRUIT)
                {
                    Require(challenge.CanPlantAt(col,row,SEED_PEASHOOTER)==PLANTING_NOT_ON_ART,"Seeing Stars allowed the wrong plant on a target");
                    if(stars==0)
                    {
                        Require(board.CanPlantAt(col,row,SEED_GRAVEBUSTER)==PLANTING_ONLY_ON_GRAVES,
                            "Seeing Stars allowed Grave Buster without a gravestone");
                        auto* grave=board.AddGridItem(GRIDITEM_GRAVESTONE,col,row);
                        Require(board.CanPlantAt(col,row,SEED_GRAVEBUSTER)==PLANTING_OK,
                            "Seeing Stars blocked Grave Buster on a target gravestone");
                        board.FreeGridItem(BoardState::gridItems.IndexOf(grave));
                    }
                    board.AddPlant(col,row,SEED_STARFRUIT,SEED_NONE);++stars;
                }
            Require(stars>0&&board.HasLevelAwardDropped(),"Seeing Stars failed to award its completed pattern");
            break;
        }
        case GAMEMODE_MINIGAME_SLOT_MACHINE:
        {
            board.mSunCountDown.Arm(board.mFieldTimeNs, 100000);
            const auto firstInterval=board.mZombieWaveCountdownDurationNs;
            advance(1'000'000'000);
            Require(board.mTutorialState==TUTORIAL_SLOT_MACHINE_PULL&&board.mTotalSpawnedWaves==0,
                "Slot machine spawned before its first-pull tutorial completed");
            HitResult hit;hit.mObjectType=OBJECT_TYPE_SLOT_MACHINE_HANDLE;hit.mObject=nullptr;
            challenge.MouseDown(0,0,1,&hit);
            Require(board.mSunMoney==25&&challenge.mSlotMachineRollCount==1&&challenge.mChallengeState==STATECHALLENGE_SLOT_MACHINE_ROLLING,
                "Slot-machine handle did not charge 25 sun and start one roll");
            const auto firstDeadline=board.mNextZombieWaveTimeNs;
            Require(firstDeadline==static_cast<long long>(board.mLevelTimeNs)+firstInterval,
                "Slot machine did not start its held first-wave interval on the first pull");
            advance(8'000'000'000);
            Require(challenge.mChallengeState==STATECHALLENGE_NORMAL,"Slot machine failed to finish its roll");
            for(int packet=0;packet<3;++packet)
                Require(board.mSeedBank->mSeedPackets[packet].mSlotMachineEndTimeNs==0,"Slot reel did not stop");
            board.mSunMoney=50;
            challenge.MouseDown(0,0,1,&hit);
            Require(challenge.mSlotMachineRollCount==2&&board.mNextZombieWaveTimeNs==firstDeadline,
                "A repeat slot-machine pull postponed the first zombie wave");
            advance(8'000'000'000);
            Require(board.mTotalSpawnedWaves==0&&static_cast<long long>(board.mLevelTimeNs)<firstDeadline,
                "Slot machine spawned its first wave before its deadline");
            advance(static_cast<unsigned long long>(firstDeadline-static_cast<long long>(board.mLevelTimeNs)));
            Require(board.mTotalSpawnedWaves==1&&BoardState::zombies.Size()>0,
                "Slot machine did not spawn its first wave at its deadline after repeated pulls");
            const auto nextDeadline=board.mNextZombieWaveTimeNs;
            board.mSunMoney=50;
            challenge.MouseDown(0,0,1,&hit);
            Require(challenge.mSlotMachineRollCount==3&&board.mNextZombieWaveTimeNs==nextDeadline,
                "A later slot-machine pull reset the ordinary wave schedule");
            std::cout<<"Slot spawn Hz="<<hz<<" firstDue="<<firstDeadline<<" spawned="<<board.mTotalSpawnedWaves
                <<" rolls="<<challenge.mSlotMachineRollCount<<" nextDue="<<nextDeadline<<'\n';
            board.mSunMoney=2000;challenge.UpdateSlotMachine();
            Require(board.HasLevelAwardDropped(),"Slot-machine sun threshold did not award the level");
            break;
        }
        case GAMEMODE_MINIGAME_SPEED:
        {
            board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (100000) * 10'000'000LL;advance(500'000'000);
            Require(board.mLevelTimeNs==1'000'000'000ULL,"Speed mode did not advance twice per outer update");
            break;
        }
        case GAMEMODE_MINIGAME_WALLNUT_BOWLING:
        case GAMEMODE_MINIGAME_WALLNUT_BOWLING_2:
        {
            Require(challenge.CanPlantAt(3,1,SEED_WALLNUT)==PLANTING_NOT_PASSED_LINE&&
                challenge.CanPlantAt(2,1,SEED_WALLNUT)==PLANTING_OK,"Bowling placement line was not enforced");
            plantFromBank(SEED_WALLNUT,2,1);
            Plant* nut=nullptr;Plant* candidate=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::plants.IsAllocated(poolSlot))
                    continue;
                candidate = &BoardState::plants[poolSlot];
                if (candidate->IsDead()) continue;
                if(candidate->mSeedType==SEED_WALLNUT) nut=candidate;
            }
            Require(nut&&nut->mSeedType==SEED_WALLNUT,"Bowling placement did not create a nut");
            const float x=nut->mX;advance(500'000'000);
            Require(nut->mX>x+50,"Bowling mode nut did not roll forwards");
            break;
        }
        case GAMEMODE_MINIGAME_WHACK_A_ZOMBIE:
        {
            Require(board.mCursorObject->mCursorType==CURSOR_TYPE_HAMMER,"Whack mode did not select the hammer");
            board.mSunMoney=25;board.mSeedBank->mY=-1;board.mTutorialState=TUTORIAL_OFF;
            challenge.Update(0);
            Require(board.mSeedBank->mY==0 && board.mTutorialState==TUTORIAL_WHACK_A_ZOMBIE_BEFORE_PICK_SEED,
                "Unified Whack update lost its same-update tutorial trigger or final HUD clamp");
            board.mSeedBank->mY=-1;board.mPaused=true;
            challenge.Update(0);
            Require(board.mSeedBank->mY==-1,"Paused challenge dispatched its seed-bank slide");
            board.mPaused=false;board.mSeedBank->mY=0;
            const auto firstWhackDue = board.mNextZombieWaveTimeNs;
            advance(2'500'000'000);
            Zombie* zombie=nullptr;
            for (unsigned slot = 0; slot < BoardState::zombies.AllocationEnd(); ++slot)
            {
                if (!BoardState::zombies.IsAllocated(slot))
                    continue;
                if (BoardState::zombies[slot].IsDead()) continue;
                zombie = &BoardState::zombies[slot];
                break;
            }
            Require(zombie,"Whack mode did not spawn its first zombie");
            Require(zombie->mBirthTimeNs==firstWhackDue && board.mNextZombieWaveTimeNs==firstWhackDue+20'000'000'000LL,
                "Whack first spawn or following wave drifted with the polling step");
            const auto id=board.ZombieGetID(zombie);
            const auto rect=zombie->GetZombieRect();
            HitResult hit;hit.mObjectType=OBJECT_TYPE_NONE;hit.mObject=nullptr;
            challenge.MouseDown(rect.mX+rect.mWidth/2,rect.mY+rect.mHeight/2+20,1,&hit);
            Require(!board.ZombieTryToGet(id),"Hammer hit did not defeat an unarmored zombie");
            auto* lower = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
            auto* upper = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
            auto* later = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
            for (auto* target : {lower, upper, later})
                target->Visuals().mX = 300;
            later->StartMindControlled();
            later->Visuals().mX += upper->GetZombieRect().mX - later->GetZombieRect().mX;
            const auto top = upper->GetZombieRect();
            const int x = top.mX + top.mWidth / 2;
            Require(board.ZombieHitTest(x, top.mY + 30) == upper, "Hover lost first-slot priority");
            const auto lowerID = board.ZombieGetID(lower);
            const auto upperID = board.ZombieGetID(upper);
            const auto laterID = board.ZombieGetID(later);
            challenge.MouseDownWhackAZombie(x, top.mY + 105 + 20);
            Require(!board.ZombieTryToGet(lowerID) && board.ZombieTryToGet(laterID), "Hammer ignored the higher drawing layer");
            challenge.MouseDownWhackAZombie(x, top.mY + 111 + 20);
            Require(board.ZombieTryToGet(laterID), "Hammer hit below the trimmed 1073 rectangle");
            challenge.MouseDownWhackAZombie(x, top.mY + 110 + 20);
            Require(!board.ZombieTryToGet(laterID) && board.ZombieTryToGet(upperID), "Hammer lost the last slot at the radius boundary");
            auto* rising = board.AddZombieInRow(ZOMBIE_NORMAL, 0, 0);
            rising->RiseFromGrave(board.mLevelTimeNs, clocks.mVisualTimeNs, board.mLevelTimeNs, 1, 0);
            const auto emerging = rising->GetZombieRect();
            Require(rising->Visuals().mZombiePhase == PHASE_RISING_FROM_GRAVE && emerging.mHeight < 0,
                "Missing signed emergence hitbox");
            // At y=225 rows 2, 1 and 0 can all be hit. The emerging zombie
            // is the last candidate and its negative height must be retained.
            Require(board.FindWhackTarget(emerging.mX + 10, 224) == nullptr &&
                    board.FindWhackTarget(emerging.mX + 10, 225) == rising,
                "Three-row hammer window lost the emergence boundary");
            const auto risingID = board.ZombieGetID(rising);
            challenge.MouseDownWhackAZombie(emerging.mX + 10, emerging.mY - 1 + 20);
            Require(!board.ZombieTryToGet(risingID), "Hammer ignored a zombie rising from a grave");
            auto* giant = board.AddZombieInRow(ZOMBIE_GARGANTUAR, 4, 0);
            giant->Visuals().mX = 420;
            giant->Visuals().mAltitude = 220;
            const auto high = giant->GetZombieRect();
            Require(board.RebuildZombieRowBucket(), "Whack row rebuild failed");
            Require(board.FindWhackTarget(high.mX + 10, high.mY + 20) == giant,
                "Hammer clipped an elevated giant to the standing zombie row range");
            giant->StartMindControlled();
            auto* behindGiant = board.AddZombieInRow(ZOMBIE_GARGANTUAR, 4, 0);
            behindGiant->Visuals().mAltitude = giant->Visuals().mAltitude;
            const auto elevated = giant->GetZombieRect();
            behindGiant->Visuals().mX += elevated.mX - behindGiant->GetZombieRect().mX;
            Require(board.FindWhackTarget(elevated.mX + 10, elevated.mY + 20) == giant,
                "Elevated hammer candidates lost faction order outside the row window");
            auto* boss = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
            const auto bossRect = boss->GetZombieRect();
            Require(board.FindWhackTarget(bossRect.mX + 10, bossRect.mY + 20) == boss,
                "Hammer omitted the separate boss index");

            // The first page contains a friendly zombie. A hostile on the
            // next page occupies the same rectangle and must stay behind it.
            board.ClearZombiePool();
            auto* friendly = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
            friendly->StartMindControlled();
            friendly->Visuals().mX = 320;
            for (unsigned i = 1; i < ZOMBIE_PAGE_SIZE; ++i)
                Require(board.AddZombieInRow(ZOMBIE_NORMAL, 4, 0), "Missing first-page zombie");
            auto* hostile = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
            const auto overlap = friendly->GetZombieRect();
            hostile->Visuals().mX += overlap.mX - hostile->GetZombieRect().mX;
            Require(board.ZombieSlotOf(hostile) >= ZOMBIE_PAGE_SIZE &&
                board.FindWhackTarget(overlap.mX + 20, overlap.mY + 40) == friendly,
                "A higher page displaced a friendly zombie at the front of its row");
            board.ClearZombiePool();
            board.ClearPickups();
            if (hz == 100)
                CheckForegroundDepths(board);
            board.mSunMoney = 501;
            board.mTotalSpawnedWaves = 71;
            for (const auto seed : {53558u, 13723u, 51451u}) { // Rolls 2500, 2799 and 2800.
                Sexy::SRand(seed);
                board.DropLootPiece(300, 300, 1);
            }
            Require(BoardState::pickups.Size() == 6 && board.CountPickupByType(PICKUP_SUN) == 6,
                "Whack sun endpoints or wave limit changed");
            board.ClearPickups();
            board.mTotalSpawnedWaves = 70;

            const auto checkLoot = [&](unsigned seed, int factor, PickupType expected) {
                Sexy::SRand(seed);
                board.DropLootPiece(300, 300, factor);
                if (expected == PICKUP_NONE)
                    Require(BoardState::pickups.Size() == 0, "Disabled gift or empty roll dropped loot");
                else
                    Require(BoardState::pickups.Size() == 1 && board.CountPickupByType(expected) == 1,
                        "Currency or high-end gift boundary changed");
                board.ClearPickups();
            };

            // An unavailable chocolate roll falls back to a miss, or to silver at 12x.
            checkLoot(13156, 1, PICKUP_NONE);             // 2800, immediately after sun
            checkLoot(24035, 1, PICKUP_PRESENT_PLANT);    // 29952
            checkLoot(35843, 1, PICKUP_NONE);             // 29999
            checkLoot(35843, 12, PICKUP_SILVER);          // 29999

            const auto oldSnail = profile.mPurchases[STORE_ITEM_STINKY_THE_SNAIL];
            profile.mPurchases[STORE_ITEM_STINKY_THE_SNAIL] = 1;
            board.mSunMoney = 200;
            checkLoot(21039, 1, PICKUP_GOLD);             // 249
            checkLoot(70354, 1, PICKUP_SILVER);           // 250
            checkLoot(2074, 1, PICKUP_SILVER);            // 2499
            checkLoot(115825, 1, PICKUP_NONE);            // 5000, immediately after sun
            checkLoot(6212, 1, PICKUP_NONE);              // 29951
            checkLoot(128342, 1, PICKUP_PRESENT_PLANT);   // 29963
            checkLoot(19588, 1, PICKUP_CHOCOLATE);        // 29964
            checkLoot(35843, 1, PICKUP_CHOCOLATE);        // 29999
            checkLoot(18063, 12, PICKUP_GOLD);            // 2999
            checkLoot(5139, 12, PICKUP_SILVER);           // 3000
            checkLoot(8532, 12, PICKUP_SILVER);           // 29423
            checkLoot(7086, 12, PICKUP_PRESENT_PLANT);    // 29424
            checkLoot(23054, 12, PICKUP_CHOCOLATE);       // 29568
            profile.mPurchases[STORE_ITEM_STINKY_THE_SNAIL] = oldSnail;
            break;
        }
        case GAMEMODE_MINIGAME_ZOMBIQUARIUM:
        {
            Require(BoardState::zombies.Size()==2,"Aquarium did not start with two fish");
            HitResult hit;hit.mObjectType=OBJECT_TYPE_NONE;hit.mObject=nullptr;
            challenge.MouseDown(400,220,1,&hit);
            Require(board.mSunMoney==45,"Aquarium feed did not charge five sun");
            board.mSunMoney=150;
            challenge.ZombiquariumPacketClicked(&board.mSeedBank->mSeedPackets[0]);
            Require(BoardState::zombies.Size()==3&&board.mSunMoney==50,"Aquarium did not sell one fish for 100 sun");
            GridItem* brain=nullptr;
            for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, brain); ) if(brain->mGridItemType==GRIDITEM_BRAIN) break;
            Require(brain!=nullptr,"Aquarium feeding did not create a brain");
            const auto brainID=BoardState::gridItems.IndexOf(brain);
            Zombie* fish=nullptr;
            for (unsigned slot = 0; slot < BoardState::zombies.AllocationEnd(); ++slot)
            {
                if (!BoardState::zombies.IsAllocated(slot))
                    continue;
                if (BoardState::zombies[slot].IsDead()) continue;
                fish = &BoardState::zombies[slot];
                break;
            }
            Require(fish,"Aquarium lost its fish");
            const auto hungryID=board.ZombieGetID(fish);
            fish->mBodyHealth=150;fish->Visuals().mX=350;fish->Visuals().mY=180;fish->mRootBindingGeneration=0;
            advance(149'999'999);
            Require(board.GridItemAtSlot(brainID)&&fish->mBodyHealth<=150,
                "Aquarium brain was edible before its 150ms age threshold");
            advance(1);
            Require(!board.GridItemAtSlot(brainID)&&fish->mBodyHealth>150,
                "Aquarium brain born at time zero was not eaten at 150ms");
            advance(350'000'000);
            challenge.MouseDown(400,220,1,&hit);
            brain=nullptr;for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, brain); ) if(brain->mGridItemType==GRIDITEM_BRAIN) break;
            Require(brain!=nullptr,"Aquarium failed to drop a later brain");
            const auto laterID=BoardState::gridItems.IndexOf(brain);
            fish=board.ZombieGet(hungryID);fish->mBodyHealth=150;fish->Visuals().mX=350;fish->Visuals().mY=180;
            fish->Visuals().mZombiePhase=PHASE_ZOMBIQUARIUM_DRIFT;fish->mPhaseCounter.Arm(0, 100);
            advance(149'999'999);
            Require(board.GridItemAtSlot(laterID),"Nonzero brain birth time was mistaken for its age");
            advance(1);
            Require(!board.GridItemAtSlot(laterID)&&fish->mBodyHealth>150,
                "Later aquarium brain failed its 150ms age threshold");
            challenge.MouseDown(200,220,1,&hit);
            brain=nullptr;for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, brain); ) if(brain->mGridItemType==GRIDITEM_BRAIN) break;
            Require(brain!=nullptr,"Aquarium failed to create a pursuit target");
            const auto pursuitID=BoardState::gridItems.IndexOf(brain);
            fish->mBodyHealth=150;fish->Visuals().mX=600;fish->Visuals().mY=180;
            fish->Visuals().mZombiePhase=PHASE_ZOMBIQUARIUM_DRIFT;fish->mPhaseCounter.Arm(0, 100);
            // Keep the companions non-hungry so the distant pursuit target
            // cannot be consumed by a different fish before this one arrives.
            Zombie* companion=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                companion = &BoardState::zombies[poolSlot];
                if (companion->IsDead()) continue;
                if(companion!=fish)
                companion->mBodyHealth=companion->mBodyMaxHealth=1000;
            }
            for(int slice=0;slice<24&&board.GridItemAtSlot(pursuitID);++slice) advance(500'000'000);
            fish=board.ZombieTryToGet(hungryID);
            std::cout<<"Aquarium pursuit Hz="<<hz<<" brain="<<bool(board.GridItemAtSlot(pursuitID))
                <<" fishHealth="<<(fish?fish->mBodyHealth:0)<<" x="<<(fish?fish->Visuals().mX:0)<<'\n';
            Require(!board.GridItemAtSlot(pursuitID)&&fish&&fish->mBodyHealth>150,
                "Hungry aquarium fish failed to pursue/eat a falling brain and recover health");
            board.mSunMoney=999;
            challenge.ZombiquariumPacketClicked(&board.mSeedBank->mSeedPackets[1]);
            Require(!board.HasLevelAwardDropped()&&board.mSunMoney==999,"Aquarium sold its trophy below the 1000-sun price");
            board.mSunMoney=1000;
            challenge.ZombiquariumPacketClicked(&board.mSeedBank->mSeedPackets[1]);
            Require(board.HasLevelAwardDropped()&&board.mSunMoney==0,"Aquarium trophy purchase failed to charge 1000 sun and win");
            break;
        }
        default:Require(false,"Missing minigame rules case");
        }
        std::cout<<"Minigame primary mode="<<mode<<" Hz="<<hz<<" wave="<<board.mCurrentWave
            <<" sun="<<board.mSunMoney<<" plants="<<BoardState::plants.Size()<<" zombies="<<BoardState::zombies.Size()
            <<" score="<<challenge.mChallengeScore<<" award="<<board.HasLevelAwardDropped()<<'\n';
        Require(Lawn::gameScene==SCENE_PLAYING,"Minigame unexpectedly ended in the loss scene");
        board.mPaused=true;
        const auto battle=board.mLevelTimeNs;
        advance(100'000'000);
        Require(board.mLevelTimeNs==battle,"Paused minigame continued advancing Board time");
        }
        catch(const std::exception& error)
        {
            allPassed=false;
            std::cerr<<"Minigame failed mode="<<mode<<" Hz="<<hz<<" timeNs="<<board.mLevelTimeNs
                <<" wave="<<board.mCurrentWave<<" message="<<error.what()<<'\n';
        }
    }
    Require(allPassed,"Minigame rules catalog has failed cases; inspect per-mode results");
    std::cout<<"PASS actual twenty minigame rules: initial state, primary actions and paused Board clock at four schedules\n";
}

void PuzzleRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;Lawn::dancerClockNs=counter;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;ZenGarden garden;
    profile.mId=42;profile.mLevel=50;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    bool allPassed=true;
    for(int mode=GAMEMODE_PUZZLE_I_ZOMBIE_1;mode<=GAMEMODE_SCARY_POTTER_ENDLESS;++mode)
    for(const int hz:{100,30,240,0})
    {
        std::cout<<"Puzzle begin mode="<<mode<<" Hz="<<hz<<'\n';
        Sexy::SRand(0xB68A0+mode);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        Lawn::gameMode=static_cast<GameMode>(mode);Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
        ScopedBoard board;
        try
        {
            board.InitLevel();board.StartLevel();
            auto& challenge=*board.mChallenge;
            int sequence=0;
            constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
            const auto update=[&](unsigned long long step) {
                Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;
                board.Update();Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
            };
            const auto advance=[&](unsigned long long duration) {
                unsigned long long elapsed=0;
                while(elapsed<duration)
                {
                    const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                    update(step);elapsed+=step;
                }
            };
            if(Lawn::IsIZombieLevel())
            {
                static constexpr int packets[]{3,3,3,3,4,4,4,6,8,9};
                const int index=mode-GAMEMODE_PUZZLE_I_ZOMBIE_1;
                const int limit=index<5?4:index==8?6:5;
                Require(board.mSunMoney==150&&board.mSeedBank->mNumPackets==packets[index],"I-Zombie initial sun or card count differs from its rule");
                Require(BoardState::plants.Size()>0,"I-Zombie did not populate its defenders");
                for(int row=0;row<5;++row)
                {
                    auto* brain=board.GetGridItemAt(GRIDITEM_IZOMBIE_BRAIN,0,row);
                    Require(brain&&brain->mBrainHealth==70,"I-Zombie must initialize five 70-bite brains");
                }
                Plant* defender=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    defender = &BoardState::plants[poolSlot];
                    if (defender->IsDead()) continue;
                    Require(defender->mPlantCol<limit&&defender->mRow<5,"I-Zombie defender is outside its permitted half");
                    auto* body=Effects::ReanimationTryToGet(defender->BodyReanimID());
                    Require(!body||body->mAnimRate==0,"I-Zombie cardboard defender retained an idle animation rate");
                    if(defender->mSeedType==SEED_POTATOMINE) Require(defender->mState==STATE_POTATO_ARMED,"I-Zombie potato mine was not armed");
                }
                Require(challenge.CanPlantAt(limit-1,2,SEED_ZOMBIE_NORMAL)==PLANTING_NOT_HERE&&
                    challenge.CanPlantAt(limit,2,SEED_ZOMBIE_NORMAL)==PLANTING_OK&&
                    challenge.CanPlantAt(limit-1,2,SEED_ZOMBIE_BUNGEE)==PLANTING_OK&&
                    challenge.CanPlantAt(limit,2,SEED_ZOMBIE_BUNGEE)==PLANTING_NOT_HERE,
                    "I-Zombie normal/bungee placement sides disagree with the line");
                board.mSunMoney=0;
                board.AddPickup(400,200,PICKUP_SUN,PICKUP_MOTION_TOSS);
                board.AddPickup(430,200,PICKUP_SUN,PICKUP_MOTION_TOSS);
                challenge.IZombieUpdate();
                Require(Lawn::boardResult!=BOARDRESULT_LOST&&!App::GetDialog(DIALOG_GAME_OVER),"I-Zombie ignored uncollected sun when checking a loss");
                Pickup* coin=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::pickups.IsAllocated(poolSlot))
                        continue;
                    coin = &BoardState::pickups[poolSlot];
                    board.FreePickup(BoardState::pickups.IndexOf(coin));
                }
                board.mSunMoney=150;
                const auto seed=board.mSeedBank->mSeedPackets[0].mPacketType;
                Require(seed==SEED_ZOMBIE_NORMAL||seed==SEED_ZOMBIE_IMP,"I-Zombie initial affordable card changed unexpectedly");
                const auto select=[&]() {
                    board.mCursorObject->mCursorType=CURSOR_TYPE_PLANT_FROM_BANK;
                    board.mCursorObject->mType=seed;board.mCursorObject->mImitaterType=SEED_NONE;
                    board.mCursorObject->mSeedBankIndex=0;
                };
                select();
                board.MouseDownWithPlant(board.GridToPixelX(limit-1,2)+20,board.GridToPixelY(limit-1,2)+20,1);
                Require(BoardState::zombies.Size()==0&&board.mSunMoney==150,"I-Zombie charged/spawned on the forbidden side");
                select();
                board.MouseDownWithPlant(board.GridToPixelX(limit,2)+20,board.GridToPixelY(limit,2)+20,1);
                Require(BoardState::zombies.Size()==1&&board.mSunMoney==100,"I-Zombie did not charge 50 sun for its first affordable card");
                Zombie* eater=nullptr;
                for (unsigned slot = 0; slot < BoardState::zombies.AllocationEnd(); ++slot)
                {
                    if (!BoardState::zombies.IsAllocated(slot))
                        continue;
                    if (BoardState::zombies[slot].IsDead()) continue;
                    eater = &BoardState::zombies[slot];
                    break;
                }
                Require(eater,"I-Zombie placement produced no zombie");
                Require(eater->Visuals().mZombieType==Challenge::IZombieSeedTypeToZombieType(seed)&&eater->mRow==2,"I-Zombie card mapped to the wrong type or row");
                const int originalHealth=eater->mBodyHealth,originalMaxHealth=eater->mBodyMaxHealth;
                Plant* shooter=nullptr;Plant* mine=nullptr;defender=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    defender = &BoardState::plants[poolSlot];
                    if (defender->IsDead()) continue;
                    if(defender->mSeedType==SEED_PEASHOOTER||defender->mSeedType==SEED_SNOWPEA||
                        defender->mSeedType==SEED_FUMESHROOM||defender->mSeedType==SEED_CACTUS||
                        defender->mSeedType==SEED_PUFFSHROOM||defender->mSeedType==SEED_SPLITPEA) shooter=defender;
                    if(defender->mSeedType==SEED_POTATOMINE) mine=defender;
                }
                Require(shooter||mine,"I-Zombie fixture has no ranged or mine defender to exercise");
                auto* attack=shooter?shooter:mine;
                defender=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    defender = &BoardState::plants[poolSlot];
                    if (defender->IsDead()) continue;
                    if(defender!=attack) defender->Die(0,0,0);
                }
                eater->SetRow(attack->mRow);eater->Visuals().mX=attack->mX+(shooter?140:10);
                eater->Visuals().mY=eater->GetPosYBasedOnRow(eater->mRow);eater->mRootBindingGeneration=0;
                if(shooter)
                {
                    eater->mBodyHealth=eater->mBodyMaxHealth=1000000;
                    eater->mVelX=0;Effects::ReanimationGet(eater->BodyReanimID())->ApplyRate(0);
                    shooter->NextLaunchTimeNs()=300'000'000;shooter->LaunchWindowStartNs()=0;
                    advance(1'000'000'000);
                    Require(eater->mBodyHealth<1000000||BoardState::projectiles.Size()>0,
                        "I-Zombie cardboard shooter never attacked its actual target");
                    eater->RemoveColdEffects(board.mLevelTimeNs);
                    eater->mBodyHealth=originalHealth;eater->mBodyMaxHealth=originalMaxHealth;
                }
                else
                {
                    const auto id=board.ZombieGetID(eater);advance(1'000'000'000);
                    Require(!board.ZombieTryToGet(id)||board.ZombieGet(id)->IsDeadOrDying(),"I-Zombie armed cardboard mine failed to defeat its target");
                    select();board.MouseDownWithPlant(board.GridToPixelX(limit,2)+20,board.GridToPixelY(limit,2)+20,1);
                    eater=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                    {
                        if (!BoardState::zombies.IsAllocated(poolSlot))
                            continue;
                        eater = &BoardState::zombies[poolSlot];
                        if (eater->IsDead()) continue;
                        if(!eater->IsDeadOrDying()) break;
                    }
                    Require(eater!=nullptr,"I-Zombie could not buy a replacement after its mine encounter");
                }
                std::cout<<"Puzzle defender mode="<<mode<<" Hz="<<hz<<" kind="<<(shooter?"shoot":"mine")<<" observed=1\n";
                // Isolate the 70-bite rule after verifying the authored formation.
                defender=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    defender = &BoardState::plants[poolSlot];
                    if (defender->IsDead()) continue;
                    defender->Die(0,0,0);
                }
                Projectile* projectile=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::projectiles.IsAllocated(poolSlot))
                        continue;
                    projectile = &BoardState::projectiles[poolSlot];
                    BoardState::projectiles.Free(poolSlot);
                }
                eater->SetRow(2);eater->Visuals().mY=eater->GetPosYBasedOnRow(2);
                eater->Visuals().mX=-70;eater->mRootBindingGeneration=0;eater->mVelocityX.bound=false;
                advance(2'760'000'000);
                auto* brain=board.GetGridItemAt(GRIDITEM_IZOMBIE_BRAIN,0,2);
                std::cout<<"Puzzle bite mode="<<mode<<" Hz="<<hz<<" type="<<int(eater->Visuals().mZombieType)
                    <<" health="<<(brain?brain->mBrainHealth:0)<<" score="<<challenge.mChallengeScore<<'\n';
                Require(brain&&brain->mBrainHealth==1&&challenge.mChallengeScore==0,"I-Zombie brain was not exactly 69 bites into its consumption");
                advance(40'000'000);
                Require(!board.GetGridItemAt(GRIDITEM_IZOMBIE_BRAIN,0,2)&&challenge.mChallengeScore==1,
                    "The seventieth actual bite did not remove and score the brain");
                for(const int row:{0,1,3,4})
                {
                    eater->SetRow(row);eater->Visuals().mY=eater->GetPosYBasedOnRow(row);eater->Visuals().mX=-70;
                    eater->mRootBindingGeneration=0;eater->mVelocityX.bound=false;eater->mVelocityY.bound=false;
                    advance(2'800'000'000);
                }
                Require(challenge.mChallengeScore==5,"I-Zombie failed to score all five actual brains");
                if(Lawn::IsEndlessIZombie(Lawn::gameMode))
                {
                    Require(board.mNextSurvivalStageCounter.Pending(board.mEndSequenceTimeNs),"Endless I-Zombie did not schedule the next round");
                    const auto battle=board.mLevelTimeNs;advance(5'100'000'000);
                    Require(challenge.mSurvivalStage==1&&challenge.mChallengeScore==0&&board.mLevelTimeNs==battle+5'100'000'000ULL,
                        "Endless I-Zombie repopulation reset time or failed to start the next round");
                    Require(board.GetGridItemAt(GRIDITEM_IZOMBIE_BRAIN,0,4)!=nullptr,"Endless I-Zombie did not repopulate its brains");
                    PlayerInfo loaded;loaded.mId=42;
                    Require(loaded.LoadDetails()&&loaded.mChallengeRecords[mode]>=1,"Endless I-Zombie failed to persist its completed-round record");
                }
                else Require(board.HasLevelAwardDropped(),"Fixed I-Zombie level did not award five scored brains");
                std::cout<<"Puzzle brains mode="<<mode<<" Hz="<<hz<<" complete=5 nextStage="<<challenge.mSurvivalStage<<'\n';
                // Rebuild a legal exhausted-funds state, without an old award.
                eater=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    eater = &BoardState::zombies[poolSlot];
                    if (eater->IsDead()) continue;
                    eater->DieNoLoot(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
                }
                coin=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::pickups.IsAllocated(poolSlot))
                        continue;
                    coin = &BoardState::pickups[poolSlot];
                    board.FreePickup(BoardState::pickups.IndexOf(coin));
                }
                defender=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    defender = &BoardState::plants[poolSlot];
                    if (defender->IsDead()) continue;
                    defender->Die(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
                }
                GridItem* item=nullptr;for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, item); ) board.FreeGridItem(BoardState::gridItems.IndexOf(item));
                board.mLevelAwardSpawned=false;board.mLevelComplete=false;board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs, -1);board.mNextSurvivalStageCounter.Arm(board.mEndSequenceTimeNs, 0);
                challenge.IZombieInitLevel();board.mSunMoney=0;Lawn::boardResult=BOARDRESULT_NONE;
                challenge.IZombieUpdate();
                Require(Lawn::boardResult==BOARDRESULT_LOST&&App::GetDialog(DIALOG_GAME_OVER),"I-Zombie did not end when no zombie or spendable sun remained");
            }
            else
            {
                static constexpr int counts[]{25,25,30,35,35,35,30,35,35,35};
                static constexpr int firstColumns[]{4,3,3,2,2,2,3,2,2,2};
                const int index=mode-GAMEMODE_SCARY_POTTER_1;
                Require(board.StageIsNight()&&board.mSunMoney==0&&board.mSeedBank->mNumPackets==1&&
                    board.mSeedBank->mSeedPackets[0].mPacketType==SEED_CHERRYBOMB,"Vasebreaker background, starting sun or rescue card changed");
                Require(challenge.ScaryPotterCountPots()==counts[index]&&!challenge.ScaryPotterIsCompleted(),"Vasebreaker initial pot count or completion rule is wrong");
                std::vector<unsigned int> seeds,zombies;
                std::array<bool,54> occupied{};
                GridItem* pot=nullptr;int green=0;
                for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, pot); ) if(pot->mGridItemType==GRIDITEM_SCARY_POT)
                {
                    Require(pot->mGridX>=firstColumns[index]&&pot->mGridX<=(index==1?7:8)&&pot->mGridY<5,
                        "Vasebreaker placed a pot in an excluded cell");
                    const int cell=pot->mGridY*9+pot->mGridX;
                    Require(!occupied[cell],"Vasebreaker placed two pots on one cell");occupied[cell]=true;
                    if(pot->mGridItemState==GRIDITEM_STATE_SCARY_POT_LEAF)
                    {++green;Require(pot->mPot.type==SCARYPOT_SEED,"Green pot did not contain a plant");}
                    const auto id=BoardState::gridItems.IndexOf(pot);
                    if(pot->mPot.type==SCARYPOT_ZOMBIE) zombies.push_back(id);else seeds.push_back(id);
                }
                Require(green==2&&!zombies.empty(),"Vasebreaker lost its two green pots or its zombie payloads");
                seeds.insert(seeds.end(),zombies.begin(),zombies.end());
                auto* firstPot = board.GridItemAtSlot(seeds.front());
                auto* secondPot = board.GridItemAtSlot(seeds.back());
                auto hoverPot = [&](GridItem* target) {
                    board.UpdatePointerHighlights(board.GridToPixelX(target->mGridX, target->mGridY) + 40,
                                                  board.GridToPixelY(target->mGridX, target->mGridY) + 40);
                };
                hoverPot(firstPot);
                Require(firstPot->mHighlighted, "Vase hover did not highlight the first pot");
                board.RebuildPlantCellBucket();
                board.RebuildGridItemCells();
                hoverPot(secondPot);
                Require(!firstPot->mHighlighted && secondPot->mHighlighted, "Vase hover survived a target change after rebuild");
                board.mCursorObject->mCursorType = CURSOR_TYPE_SHOVEL;
                hoverPot(secondPot);
                Require(!secondPot->mHighlighted, "Vase hover survived a tool change");
                board.mCursorObject->mCursorType = CURSOR_TYPE_NORMAL;
                hoverPot(firstPot);
                ZombieID lastEnemy=ZOMBIEID_NULL;
                bool plantedFromCoin=false;
                for(std::size_t opened=0;opened<seeds.size();++opened)
                {
                    pot=board.GridItemAtSlot(seeds[opened]);
                    Require(pot!=nullptr,"Vasebreaker pot disappeared before its input");
                    const auto payload=pot->mPot.type;
                    const auto seed=pot->mPot.seed;const auto zombie=pot->mPot.zombie;
                    const int sunCount=pot->mPot.sunCount,row=pot->mGridY,col=pot->mGridX;
                    std::vector<unsigned int> oldCoins;
                    Pickup* coin=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                    {
                        if (!BoardState::pickups.IsAllocated(poolSlot))
                            continue;
                        coin = &BoardState::pickups[poolSlot];
                        oldCoins.push_back(BoardState::pickups.IndexOf(coin));
                    }
                    HitResult hit;hit.mObjectType=OBJECT_TYPE_SCARY_POT;hit.mObject=pot;
                    challenge.MouseDown(board.GridToPixelX(col,row)+40,board.GridToPixelY(col,row)+40,1,&hit);
                    Require(challenge.mChallengeState==STATECHALLENGE_SCARY_POTTER_MALLETING,"Vase click did not start the real hammer animation");
                    for(int frame=0;frame<2*(hz?hz:100)&&board.GridItemAtSlot(seeds[opened]);++frame)
                        update(hz?1'000'000'000ULL/hz:static_cast<unsigned long long>(jitter[sequence++%jitter.size()]));
                    Require(!board.GridItemAtSlot(seeds[opened])&&challenge.mChallengeState==STATECHALLENGE_NORMAL,
                        "Vase hammer never released its payload and returned to idle");
                    if(payload==SCARYPOT_ZOMBIE)
                    {
                        Zombie* enemy=nullptr;
                        for (unsigned slot = 0; slot < BoardState::zombies.AllocationEnd(); ++slot)
                        {
                            if (!BoardState::zombies.IsAllocated(slot))
                                continue;
                            if (BoardState::zombies[slot].IsDead()) continue;
                            enemy = &BoardState::zombies[slot];
                            break;
                        }
                        Require(enemy,"Zombie vase produced no enemy");
                        Require(enemy->Visuals().mZombieType==zombie&&enemy->mRow==row&&std::abs(enemy->Visuals().mX-board.GridToPixelX(col,row))<1,
                            "Vase zombie type, row or birth position differs from its contents");
                        if(opened+1==seeds.size()) lastEnemy=board.ZombieGetID(enemy);
                        else {enemy->DieNoLoot(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);}
                    }
                    else
                    {
                        int produced=0;Pickup* usable=nullptr;coin=nullptr;
                        for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                        {
                            if (!BoardState::pickups.IsAllocated(poolSlot))
                                continue;
                            coin = &BoardState::pickups[poolSlot];
                            if(std::find(oldCoins.begin(),oldCoins.end(),BoardState::pickups.IndexOf(coin))==oldCoins.end())
                        {
                            ++produced;
                            Require(payload==SCARYPOT_SEED?coin->mType==PICKUP_USABLE_SEED_PACKET&&coin->mCard.seed==seed:coin->mType==PICKUP_SUN,
                                "Vase released a different plant/sun payload");
                            if(payload==SCARYPOT_SEED) usable=coin;
                        }
                        }
                        Require(produced==(payload==SCARYPOT_SEED?1:sunCount),"Vase released the wrong number of payload coins");
                        if(usable&&!plantedFromCoin)
                        {
                            usable->MouseDown(&board,0,0,1,BoardState::pickups.IndexOf(usable));
                            Require(board.mCursorObject->mCursorType==CURSOR_TYPE_PLANT_FROM_PICKUP&&board.mCursorObject->mType==seed,
                                "Vase plant card could not be picked up");
                            const int sun=board.mSunMoney;
                            board.MouseDownWithPlant(board.GridToPixelX(0,0)+20,board.GridToPixelY(0,0)+20,1);
                            auto* planted=board.GetTopPlantAt(0,0,TOPPLANT_ONLY_NORMAL_POSITION);
                            Require(planted&&planted->mSeedType==seed&&board.mSunMoney==sun,"Vase plant card could not be planted without charging sun");
                            plantedFromCoin=true;
                        }
                    }
                }
                Require(plantedFromCoin&&challenge.ScaryPotterCountPots()==0&&!challenge.ScaryPotterIsCompleted()&&lastEnemy,
                    "Vasebreaker incorrectly finished with its last enemy still alive");
                board.ZombieGet(lastEnemy)->DieNoLoot(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
                advance(100'000'000);
                Require(challenge.ScaryPotterIsCompleted(),"Vasebreaker did not finish after pots and enemies were gone");
                if(Lawn::IsEndlessScaryPotter(Lawn::gameMode))
                {
                    Require(board.mNextSurvivalStageCounter.Pending(board.mEndSequenceTimeNs),"Endless Vasebreaker did not schedule its next round");
                    advance(5'100'000'000);
                    Require(challenge.mSurvivalStage==1&&challenge.ScaryPotterCountPots()==35,"Endless Vasebreaker did not repopulate the next round");
                    PlayerInfo loaded;loaded.mId=42;
                    Require(loaded.LoadDetails()&&loaded.mChallengeRecords[mode]>=1,"Endless Vasebreaker failed to persist its streak");
                }
                else Require(board.HasLevelAwardDropped(),"Fixed Vasebreaker did not award its completed board");
                std::cout<<"Puzzle pots mode="<<mode<<" Hz="<<hz<<" opened="<<seeds.size()<<" nextStage="<<challenge.mSurvivalStage<<'\n';
            }
            UI::KillDialog(DIALOG_GAME_OVER);App::ProcessSafeDeleteList();
            std::cout<<"Puzzle primary mode="<<mode<<" Hz="<<hz<<" stage="<<challenge.mSurvivalStage
                <<" award="<<board.HasLevelAwardDropped()<<" result="<<int(Lawn::boardResult)<<'\n';
        }
        catch(const std::exception& error)
        {
            allPassed=false;
            std::cerr<<"Puzzle failed mode="<<mode<<" Hz="<<hz<<" timeNs="<<board.mLevelTimeNs
                <<" message="<<error.what()<<'\n';
            UI::KillDialog(DIALOG_GAME_OVER);App::ProcessSafeDeleteList();
        }
    }
    {
        Lawn::gameMode = GAMEMODE_PUZZLE_I_ZOMBIE_1;
        Lawn::gameScene = SCENE_PLAYING;
        Lawn::boardResult = BOARDRESULT_NONE;
        ScopedBoard level;
        Board& board = level;
        board.InitLevel();
        board.StartLevel();
        auto* flower = board.NewPlant(7, 2, SEED_SUNFLOWER);
        auto* pea = board.NewPlant(7, 3, SEED_PEASHOOTER);
        const auto id = BoardState::plants.IDOf(flower);
        const auto initial = BoardState::pickups.Size();
        pea->ReceiveBite(0, 0, 0, 81);
        Require(pea->mPlantHealth == 219 && BoardState::pickups.Size() == initial, "A pea used the sunflower handler");
        auto* other = board.NewPlant(7, 4, SEED_SUNFLOWER);
        auto* ball = board.AddProjectile(static_cast<int>(other->mX) + 20, static_cast<int>(other->mY),
            BoardDrawPlacement::BeforeBackdrop(), other->mRow, PROJECTILE_BASKETBALL);
        ball->mVelX = 0;
        ball->mPosZ = 90;
        other->mPlantHealth = 41;
        Require(ball->UpdateLobMotion() &&
            other->mPlantHealth <= 0 && BoardState::pickups.Size() == initial,
            "A lethal basketball released I-Zombie sun");
        // Direct motion calls bypass the Board update that normally releases the shot.
        Require(BoardState::projectiles.Size() == 1 && BoardState::projectiles.Free(0),
            "Fixture did not release the basketball after its impact");
        other->Die(0, 0, 0);
        flower->ReceiveBite(0, 0, 0, 20);
        Require(flower->mPlantHealth == 280 && BoardState::pickups.Size() == initial, "Sun dropped at exact boundary");
        // Use real pool IDs, including an empty magnet, a sparse gold run and a gift.
        auto* magnet = board.NewPlant(8, 0, SEED_MAGNETSHROOM);
        auto* gold = board.NewPlant(8, 1, SEED_GOLD_MAGNET);
        auto* box = board.AddPickup(100, 100, PICKUP_PRESENT_PLANT, PICKUP_MOTION_TOSS);
        Require(magnet && gold && box && gold->EnsureMagnetItems(), "Missing pool save fixture");
        const auto magnetId = BoardState::plants.IDOf(magnet);
        const auto goldId = BoardState::plants.IDOf(gold);
        const auto coinId = BoardState::pickups.IndexOf(box);
        const auto giftId = box->mGiftID;
        const auto runId = BoardState::magnetItems.IndexOf(&gold->MagnetItems().front());
        box->GiftPlant(&board)->mLastWateredTime = 987654321;
        gold->MagnetItems()[4] = {31.5f, 10.f, 1.f, 2.f, MAGNET_ITEM_DIAMOND, -4.f, 1.f};
        auto* spare = board.NewPlant(8, 4, SEED_PEASHOOTER);
        const auto spareID = BoardState::plants.IDOf(spare);
        const auto spareSlot = spare->mActorSlot;
        auto* tail = board.NewPlant(6, 4, SEED_WALLNUT);
        const auto tailID = BoardState::plants.IDOf(tail);
        spare->Die(0, 0, 0);
        const auto addProbe = [&](int x) {
            int y = 150, row = 0;
            auto placement = BoardDrawPlacement::BeforeBackdrop();
            auto type = PROJECTILE_PEA;
            return BoardState::projectiles.Alloc(x, y, placement, row, type);
        };
        const auto pendingID = addProbe(170);
        const auto laterID = addProbe(180);
        const auto survivorID = addProbe(190);
        Require(BoardState::projectiles.Free(laterID) && BoardState::projectiles.Free(pendingID) &&
            !BoardState::projectiles.Free(pendingID), "Immediate projectile release failed");
        const auto path = (std::filesystem::current_path() / "iz-sun.dat64").string();
        auto* ownerZombie = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
        Require(ownerZombie, "Missing mixed attachment owner");
        const auto zombieId = board.ZombieGetID(ownerZombie);
        auto& run = ownerZombie->Visuals().mAttachments;
        BoardState::projectiles[survivorID].mProjectileType = PROJECTILE_FIREBALL;
        auto& shotList = BoardState::projectiles[survivorID].mAttachments;
        auto* flame = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_FIRE_PEA, 0);
        Require(LinkReanim(shotList, Effects::ReanimationGetID(flame), 1, 2, AttachmentHandle::ShotOwner | survivorID),
            "Missing single projectile attachment");
        const auto addAnimation = [](auto& owner, float y) {
            auto* child = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            return LinkReanim(owner, Effects::ReanimationGetID(child), 2, y);
        };
        auto* first = addAnimation(run, 3);
        Require(first, "First attachment");
        auto& nested = first->mAnimation;
        const auto placement = BoardDrawPlacement::BeforeBackdrop();
        const auto spark = Effects::AddTodParticle(0, 0, placement, PARTICLE_COIN_PICKUP_ARROW, 0, 0, ParticleOwner::Object);
        Require(nested.AttachParticleToTrackIndex(0, spark, 1, 8), "Particle-first track");
        auto* sun = Effects::NewAttachedReanimation(0, 0, placement, REANIM_SUN, 0);
        Require(nested.AttachReanimToTrackIndex(0, Effects::ReanimationGetID(sun), 2, 9), "Mixed track");
        const auto arrow = Effects::AddTodParticle(0, 0, BoardDrawPlacement::BeforeBackdrop(),
            PARTICLE_COIN_PICKUP_ARROW, 0, 0, ParticleOwner::Object);
        auto* marker = LinkParticle(run, arrow, 4, 6);
        Require(marker && addAnimation(run, 5), "Append mixed attachments before save");
        marker->mDontPropogateColor = true;
        Require(!BoardState::plants.IsAllocated(spareSlot) && LawnSaveGame(&board, path),
            "Sparse I-Zombie save failed");
        const auto shotsFreed = [&] {
            return !BoardState::projectiles.IsAllocated(pendingID) && !BoardState::projectiles.IsAllocated(laterID) &&
                BoardState::projectiles.IsAllocated(survivorID) && BoardState::projectiles[survivorID].mPosX == 190;
        };
        Require(shotsFreed(), "Writing a save skipped pending shots");
        gold->MagnetItems()[4] = {};
        box->GiftPlant(&board)->mLastWateredTime = 0;
        for (int repeat = 0; repeat < 2; ++repeat)
        {
            Require(LawnLoadGame(&board, path), "I-Zombie save round trip failed");
            magnet = BoardState::plants.Find(magnetId);
            gold = BoardState::plants.Find(goldId);
            box = board.PickupAtSlot(coinId);
            Require(shotsFreed(), "DAT64 restored a pending projectile");
            Require(magnet->MagnetItems().size() == 1 && gold->MagnetItems().size() == 5 &&
                BoardState::magnetItems.IsAllocated(runId) && &BoardState::magnetItems[runId] == &gold->MagnetItems().front() &&
                gold->MagnetItems()[0].mItemType == MAGNET_ITEM_NONE &&
                gold->MagnetItems()[4].mItemType == MAGNET_ITEM_DIAMOND &&
                gold->MagnetItems()[4].mVelocityX == -4.f && BoardState::magnetItems.Size() == 6 &&
                box->mGiftID == giftId && BoardState::giftPlants.IsAllocated(giftId) &&
                box->GiftPlant(&board)->mLastWateredTime == 987654321, "Rebound pool data or ID changed");
        }
        board.FreePickup(BoardState::pickups.IndexOf(box));
        Require(shotsFreed(), "Repeated cleanup changed the reclaimed projectile slots");
        Require(!BoardState::giftPlants.Size(), "Gift pool leaked after reload");
        const auto reused = addProbe(180);
        Require(reused == pendingID && BoardState::projectiles.IsAllocated(reused),
            "Reloaded projectile pool did not reuse the lowest available slot");
        BoardState::projectiles.Free(reused);
        const auto& restoredShot = BoardState::projectiles[survivorID];
        Require(restoredShot.mProjectileType == PROJECTILE_FIREBALL && restoredShot.mAttachments, "Lost fire pea kind");
        auto* restoredFlame = &Effects::animations->mAnimations[restoredShot.mAttachments.slot];
        Require(restoredFlame && restoredFlame->mAnimation.mReanimationType == REANIM_FIRE_PEA &&
            restoredFlame->mOffset.m12 == 2, "Missing restored single projectile attachment");
        auto& restoredLinks = board.ZombieGet(zombieId)->Visuals().mAttachments;
        auto* restored = FirstReanim(restoredLinks.Get());
        auto* restoredMarker = FirstParticle(restoredLinks.Get());
        const auto* list = restoredLinks.Get();
        const auto animationY = [&](unsigned index) {
            const auto handle = list->Values()[index];
            if (handle & AttachmentHandle::Particle) return -1.f;
            return Effects::animations->mAnimations[AttachmentHandle::AnimationSlot(handle)].mOffset.m12;
        };
        Require(list && list->top == 3 && restored && animationY(0) == 3 &&
            (list->Values()[1] & AttachmentHandle::Particle) &&
            restoredMarker && restoredMarker->mOffset.y == 6 && restoredMarker->mDontPropogateColor &&
            animationY(2) == 5 && addAnimation(restoredLinks, 7) && list->top == 4 && animationY(3) == 7,
            "DAT64 changed mixed attachment order, flags or tail insertion");
        auto* track = restored->mAnimation.FindTrack(0);
        const auto* effects = track ? track->mAttachments.Get() : nullptr;
        Require(effects && effects->top == 2 && (effects->Values()[0] & AttachmentHandle::Particle) &&
            !(effects->Values()[1] & AttachmentHandle::Particle) && FirstParticle(effects)->mOffset.y == 8 &&
            FirstReanim(effects)->mOffset.m12 == 9, "DAT64 reordered a particle-first track");
        Require(BoardState::projectiles.Free(survivorID) && !BoardState::projectiles.AllocationEnd(),
            "Projectile pool retained trailing holes");
        std::cout << "PASS DAT64 magnet and gift pools after two reloads\n";
        Require(BoardState::plants.Find(tailID) && !BoardState::plants.Find(spareID) &&
            !BoardState::plants.IsAllocated(spareSlot), "DAT64 changed actor IDs or filled a hole");
        auto* reusedPlant = board.NewPlant(8, 4, SEED_PEASHOOTER);
        Require(reusedPlant && reusedPlant->mActorSlot == spareSlot &&
            !BoardState::plants.Find(spareID), "Reloaded actor pool failed to reuse its lowest hole");
        std::filesystem::remove(path);
        flower = BoardState::plants.Find(id);
        Require(flower && flower->mPlantHealth == 280, "I-Zombie sunflower lost health on load");
        flower->ReceiveBite(0, 0, 0, 81);
        Require(BoardState::pickups.Size() == initial + 3, "Multi-stage damage lost sun");
        {
            const BoardState::ActorAction observeOverkill;
            flower->ReceiveBite(0, 0, 0, 1000);
            flower->ReleaseStoredSun(0);
        }
        Require(!BoardState::plants.Find(id), "Lethal bite kept the old sunflower ID");
        Require(BoardState::pickups.Size() == initial + 8, "Overkill or removal changed the total sun");
    }
    // Construct later rounds explicitly: these check authored endless layouts
    // and the reward boundary, not a claim that the fixture solved 80 rounds.
    for(const auto mode:{GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS,GAMEMODE_SCARY_POTTER_ENDLESS})
    for(const int stage:{0,1,2,8,9,10,19,79,80})
    {
        Sexy::SRand(0xE380+int(mode)*83+stage);
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        Lawn::gameMode=mode;Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
        ScopedBoard board;
        board.mChallenge->mSurvivalStage=stage;
        board.InitLevel();board.StartLevel();
        auto& challenge=*board.mChallenge;
        const bool expectedAward=(stage+1)%(mode==GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS?3:10)==0;
        Require(bool(challenge.PuzzleIsAwardStage())==expectedAward,"Endless puzzle reward cadence changed");
        int gargantuars=0,puffshrooms=0,sunflowers=0;
        if(mode==GAMEMODE_SCARY_POTTER_ENDLESS)
        {
            Require(challenge.ScaryPotterCountPots()==35,"Later endless Vasebreaker round lost a pot");
            GridItem* pot=nullptr;
            for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, pot); ) if(pot->mGridItemType==GRIDITEM_SCARY_POT)
            {
                Require(pot->mGridX>=2&&pot->mGridX<=8&&pot->mGridY>=0&&pot->mGridY<5,
                    "Later endless Vasebreaker round has an illegal cell");
                gargantuars+=pot->mPot.type==SCARYPOT_ZOMBIE&&pot->mPot.zombie==ZOMBIE_GARGANTUAR;
            }
            Require(gargantuars==1+std::min(stage/10,8),"Endless Vasebreaker giant count did not follow its stage cap");
        }
        else
        {
            Plant* plant=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::plants.IsAllocated(poolSlot))
                    continue;
                plant = &BoardState::plants[poolSlot];
                if (plant->IsDead()) continue;
                Require(plant->mPlantCol>=0&&plant->mPlantCol<5&&plant->mRow>=0&&plant->mRow<5,
                    "Later endless I-Zombie defender is outside its half");
                puffshrooms+=plant->mSeedType==SEED_PUFFSHROOM;
                sunflowers+=plant->mSeedType==SEED_SUNFLOWER;
            }
            Require(puffshrooms+sunflowers>=8,"Endless I-Zombie lost its eight baseline sun/puff plants");
            if(stage==0) Require(puffshrooms==0,"First endless I-Zombie round has a puffshroom");
            if(stage==1) Require(puffshrooms==1,"Second endless I-Zombie round must have one puffshroom");
        }
        const int coinsBefore=BoardState::pickups.Size();
        challenge.PuzzlePhaseComplete(2,2);
        Require(expectedAward?BoardState::pickups.Size()==coinsBefore+1&&board.mNextSurvivalStageCounter.Due(board.mEndSequenceTimeNs):
            BoardState::pickups.Size()==coinsBefore&&board.mNextSurvivalStageCounter.Pending(board.mEndSequenceTimeNs),
            "Endless puzzle completion did not follow its reward/nonreward branch");
        std::cout<<"Puzzle endless mode="<<int(mode)<<" stage="<<stage<<" reward="<<expectedAward
            <<" giants="<<gargantuars<<" puffs="<<puffshrooms<<" sunflowers="<<sunflowers<<'\n';
    }
    Require(allPassed,"Puzzle rules catalog has failed cases; inspect per-mode results");
    std::cout<<"PASS actual twenty puzzle rules: formations, inputs, payloads, brain bites, terminal rules and endless repopulation at four schedules\n";
}

void SurvivalRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;Lawn::dancerClockNs=counter;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;ZenGarden garden;
    profile.mId=42;profile.mLevel=50;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    Require(UI::seedChooserScreen==nullptr,"Survival fixture requires no preexisting chooser");
    bool allPassed=true;
    for(int mode=GAMEMODE_SURVIVAL_ENDLESS_STAGE_1;mode<=GAMEMODE_SURVIVAL_NORMAL_STAGE_5;++mode)
    for(const int hz:{100,30,60,240,0})
    {
        std::cout<<"Survival begin mode="<<mode<<" Hz="<<hz<<'\n';
        Sexy::SRand(0xC62E0+mode);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        Lawn::gameMode=static_cast<GameMode>(mode);Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
        PoolEffect pool;pool.PoolEffectInitialize();Lawn::poolEffect=&pool;
        Require(BoardState::lawnMowers.Size() == 0 && BoardState::plants.Size() == 0 &&
                BoardState::zombies.Size() == 0, "Survival pools survived the preceding level");
        ScopedBoard board;
        try
        {
            board.InitLevel();board.StartLevel();
            auto& challenge=*board.mChallenge;
            const int background=(mode-GAMEMODE_SURVIVAL_ENDLESS_STAGE_1)%5;
            const bool normal=Lawn::IsSurvivalNormal(Lawn::gameMode),endless=Lawn::IsSurvivalEndless(Lawn::gameMode);
            Require(int(board.mBackground)==background&&board.mSunMoney==50&&board.mNumWaves==(normal?10:20),
                "Survival initial background, sun or wave count differs from its rule");
            Require(board.IsSurvivalStageWithRepick()&&!board.IsFinalSurvivalStage(),"Survival first round cannot be a final stage");
            // Exercise the production roster selector across seeds and the
            // retail four-/ten-flag boundaries; never mutate player saves.
            if (hz == 100) {
                const int oldStage=challenge.mSurvivalStage,oldSeed=board.mBoardRandSeed;
                int giantAfterFour=0,iceAfterFour=0,redAfterTen=0;
                for (const int stage:{1,2,3,4,5,10})
                for (int seed=0;seed<256;++seed) {
                    if(normal&&stage>4) continue; // Normal survival ends after stage four.
                    challenge.mSurvivalStage=stage;board.mBoardRandSeed=seed;
                    std::fill(std::begin(board.mZombieAllowed),std::end(board.mZombieAllowed),false);
                    challenge.InitZombieWavesSurvival();
                    if (mode == GAMEMODE_SURVIVAL_ENDLESS_STAGE_3 && seed == 0 && stage == 10)
                    {
                        // 1051 0x425690, player 42, pool endless, after 20 flags.
                        Require(board.GetLevelRandSeed() == 1065, "Endless seed used the reordered mode ID");
                        std::uint64_t roster = 0;
                        for (int type = 0; type < NUM_ZOMBIE_TYPES; ++type)
                            if (board.mZombieAllowed[type]) roster |= 1ULL << type;
                        Require(roster == 2316405ULL, "Pool endless roster differs from 1051");
                    }
                    const int flags=board.GetSurvivalFlagsCompleted();
                    Require(flags>=4||(!board.mZombieAllowed[ZOMBIE_GARGANTUAR]&&!board.mZombieAllowed[ZOMBIE_ZAMBONI]),
                        "Survival roster admitted giant/ice machine before four completed flags");
                    Require(flags>=10||!board.mZombieAllowed[ZOMBIE_REDEYE_GARGANTUAR],
                        "Survival roster admitted red-eye before ten completed flags");
                    Require(board.StageHasPool()||(!board.mZombieAllowed[ZOMBIE_SNORKEL]&&!board.mZombieAllowed[ZOMBIE_DOLPHIN_RIDER]),
                        "Dry survival roster admitted water-only zombies");
                    Require(!board.StageHasRoof()||(!board.mZombieAllowed[ZOMBIE_DIGGER]&&!board.mZombieAllowed[ZOMBIE_DANCER]),
                        "Roof survival roster admitted digger/dancer");
                    Require(!board.StageHasGraveStones()||!board.mZombieAllowed[ZOMBIE_ZAMBONI],
                        "Grave survival roster admitted ice machine");
                    if(flags==4) {giantAfterFour+=board.mZombieAllowed[ZOMBIE_GARGANTUAR];iceAfterFour+=board.mZombieAllowed[ZOMBIE_ZAMBONI];}
                    if(flags==10) redAfterTen+=board.mZombieAllowed[ZOMBIE_REDEYE_GARGANTUAR];
                }
                if(endless&&background==2)
                    Require(giantAfterFour>0&&iceAfterFour>0&&redAfterTen>0,"Survival threshold fix permanently excluded late zombies");
                challenge.mSurvivalStage=oldStage;board.mBoardRandSeed=oldSeed;
                std::fill(std::begin(board.mZombieAllowed),std::end(board.mZombieAllowed),false);
                challenge.InitZombieWaves();board.PickZombieWaves();
                std::cout<<"PASS survival roster boundaries mode="<<mode<<" seeds=256 stages=6\n";
            }
            // InitLevel precedes normal seed selection. Supply a legal chosen
            // bank before exercising the real repick constructor, which saves
            // each chosen seed's cooldown into its authored seed slot.
            constexpr std::array<SeedType,10> chosen{SEED_SUNFLOWER,SEED_PEASHOOTER,SEED_WALLNUT,SEED_FLOWERPOT,
                SEED_POTATOMINE,SEED_SNOWPEA,SEED_CHERRYBOMB,SEED_REPEATER,SEED_PUFFSHROOM,SEED_SQUASH};
            for(int packet=0;packet<board.mSeedBank->mNumPackets;++packet)
                board.mSeedBank->mSeedPackets[packet].SetPacketType(chosen[packet],SEED_NONE);
            int sequence=0;
            constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
            const auto update=[&](unsigned long long step) {
                Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;
                board.Update();Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
            };
            const auto advance=[&](unsigned long long duration) {
                unsigned long long elapsed=0;
                while(elapsed<duration) {
                    const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                    update(step);elapsed+=step;
                }
            };
            const auto removeEnemies=[&]() {
                Zombie* enemy=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    enemy = &BoardState::zombies[poolSlot];
                    if (enemy->IsDead()) continue;
                    if(!enemy->IsDead())
                    enemy->DieNoLoot(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
                }
            };
            const auto validateWaves=[&]() {
                int scheduled=0;
                for(int wave=0;wave<board.mNumWaves;++wave)
                for(int slot=0;slot<MAX_ZOMBIES_IN_WAVE;++slot) {
                    const auto type=board.mZombiesInWave[wave][slot];
                    if(type==ZOMBIE_INVALID) break;
                    ++scheduled;
                    Require(type>=0&&type<NUM_ZOMBIE_TYPES&&(board.mZombieAllowed[type]||
                        (type==ZOMBIE_FLAG&&board.IsFlagWave(wave))),"Survival wave contains an unselected zombie type");
                    Require(board.StageHasPool()||!board.IsZombieTypePoolOnly(type),"Survival wave put a water-only zombie on dry land");
                    Require(!board.StageHasRoof()||(type!=ZOMBIE_DIGGER&&type!=ZOMBIE_DANCER),"Roof survival selected an incompatible zombie");
                    Require(board.GetSurvivalFlagsCompleted()>=10||type!=ZOMBIE_REDEYE_GARGANTUAR,"Survival scheduled red-eye before ten completed flags");
                }
                Require(scheduled>=board.mNumWaves,"Survival has an empty scheduled campaign");
            };
            validateWaves();
            if(endless&&background==2&&hz==100) {
                const auto oldTime=board.mLevelTimeNs;
                const auto oldDeadline=board.mNextZombieWaveTimeNs;
                const auto oldDuration=board.mZombieWaveCountdownDurationNs;
                board.mLevelTimeNs=12'345'678'901ULL;
                for(const long long remaining:{2'345'678'901LL,0LL,-98'765'432LL}) {
                    board.mNextZombieWaveTimeNs=static_cast<long long>(board.mLevelTimeNs)+remaining;
                    board.mZombieWaveCountdownDurationNs=28'123'456'789LL;
                    const auto save=(std::filesystem::current_path()/"wave-deadline-roundtrip.dat64").string();
                    Require(LawnSaveGame(&board,save),"Could not save the deadline boundary fixture");
                    board.mNextZombieWaveTimeNs=0;board.mZombieWaveCountdownDurationNs=0;
                    Require(LawnLoadGame(&board,save)&&board.mLevelTimeNs==12'345'678'901ULL&&
                        board.mNextZombieWaveTimeNs==static_cast<long long>(board.mLevelTimeNs)+remaining&&
                        board.mZombieWaveCountdownDurationNs==28'123'456'789LL,
                        "DAT64 changed a future, due or overdue wave deadline during absolute-deadline serialization");
                }
                board.mHugeWaveCueLimitNs=7'000'000'000LL;
                board.mNextZombieWaveTimeNs=static_cast<long long>(board.mLevelTimeNs)+7'000'000'000LL;
                const auto warningSave=(std::filesystem::current_path()/"legacy-active-warning.dat64").string();
                Require(LawnSaveGame(&board,warningSave),"Could not save the active warning fixture");
                Require(LawnLoadGame(&board,warningSave)&&
                    board.mNextZombieWaveTimeNs==static_cast<long long>(board.mLevelTimeNs)+7'000'000'000LL,
                    "V5 active warning changed its absolute spawn deadline");
                Require(LawnSaveGame(&board,warningSave)&&LawnLoadGame(&board,warningSave)&&
                    board.mNextZombieWaveTimeNs==static_cast<long long>(board.mLevelTimeNs)+7'000'000'000LL,
                    "Active warning deadline changed after another DAT64 roundtrip");
                board.mHugeWaveCueLimitNs=0;
                board.mLevelTimeNs=oldTime;board.mNextZombieWaveTimeNs=oldDeadline;
                board.mZombieWaveCountdownDurationNs=oldDuration;
            }
            profile.mPurchases[STORE_ITEM_ROOF_CLEANER]=0;
            board.mCutScene->PlaceLawnItems();
            if(board.StageHasRoof()) {
                Require(BoardState::lawnMowers.Size()==0,"Roof survival supplied unpurchased cleaners");
                profile.mPurchases[STORE_ITEM_ROOF_CLEANER]=1;
                board.InitLawnMowers();
            }
            const int mowerCount=BoardState::lawnMowers.Size();
            Require(mowerCount==(board.StageHasPool()?6:5),"Survival did not initialize one mower per row");
            if(board.StageHasRoof()&&!board.GetFlowerPotAt(1,0)) board.AddPlant(1,0,SEED_FLOWERPOT,SEED_NONE);
            auto* retained=board.AddPlant(1,0,SEED_PEASHOOTER,SEED_NONE);
            const auto retainedID=BoardState::plants.IDOf(retained);
            retained->NextLaunchTimeNs()=100'000'000'000LL;
            board.mSunMoney=375;
            auto* retainedBody=Effects::ReanimationGet(retained->BodyReanimID());
            const auto firstDue = static_cast<std::int64_t>(board.mLevelTimeNs) + 200'000'000;
            board.mNextZombieWaveTimeNs = firstDue;
            advance(240'000'000);
            Require(board.mCurrentWave==1&&BoardState::zombies.Size()>0,"Survival did not spawn its first scheduled wave");
            Zombie* enemy=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                enemy = &BoardState::zombies[poolSlot];
                if (enemy->IsDead()) continue;
                Require(enemy->mBirthTimeNs == firstDue, "Scheduled zombie inherited the polling step's lateness");
                Require(enemy->mRow>=0&&enemy->mRow<(board.StageHasPool()?6:5),"Survival spawned a zombie outside its rows");
            }
            removeEnemies();
            if(endless&&background==2) {
                // Exercise the production warning/scheduler together. A cue at
                // 250ms must not consume the held ordinary countdown: low and
                // fractional refresh rates can leave less than one step in it.
                for(const int stage:{0,3,4,64})
                for(const int wave:{9,19}) {
                    challenge.mSurvivalStage=stage;
                    board.mCurrentWave=wave;
                    board.mHugeWaveCueLimitNs=0;
                    board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (6) * 10'000'000LL;
                    board.mZombieWaveCountdownDurationNs=45'000'000'000LL;
                    board.mZombieHealthToNextWave=-1;
                    const auto waveDue = board.mNextZombieWaveTimeNs - 50'000'000LL + 7'500'000'000LL;
                    unsigned long long elapsed=0;
                    bool warned=false;
                    while(board.mCurrentWave==wave&&elapsed<8'000'000'000ULL) {
                        const auto step=hz?1'000'000'000ULL/hz:
                            static_cast<unsigned long long>(jitter[sequence++%jitter.size()]);
                        Sexy::ApplySimulationStep(step);
                        board.mLevelTimeNs+=step;board.UpdateZombieSpawning();elapsed+=step;
                        if(!warned&&board.mHugeWaveCueLimitNs>0) {
                            warned=true;
                            Require(board.mNextZombieWaveTimeNs==waveDue, "Huge-wave warning drifted with the polling step");
                        }
                        if(warned&&static_cast<long long>(board.mLevelTimeNs)<waveDue)
                            Require(board.mCurrentWave==wave,
                                "Huge-wave voice cue advanced the held wave countdown");
                    }
                    Require(warned&&board.mCurrentWave==wave+1&&
                        static_cast<long long>(board.mLevelTimeNs)>=waveDue,
                        "Huge wave did not spawn after its full warning");
                    Require(board.mHugeWaveCueLimitNs==0&&board.mNextSurvivalStageCounter.Due(board.mEndSequenceTimeNs),
                        "Huge-wave warning remained active after spawning");
                    if(wave==19) {
                        Require(board.mNextZombieWaveTimeNs-waveDue==55'000'000'000LL,
                            "Final wave did not retain its original repick timeout");
                        for(unsigned long long held=0;held<10'000'000'000ULL;) {
                            const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:
                                jitter[sequence++%jitter.size()],10'000'000'000ULL-held);
                            Sexy::ApplySimulationStep(step);board.mLevelTimeNs+=step;board.UpdateZombieSpawning();held+=step;
                        }
                        Require(board.mNextSurvivalStageCounter.Due(board.mEndSequenceTimeNs)&&
                            board.mNextZombieWaveTimeNs-waveDue==55'000'000'000LL,
                            "Final wave entered repick while its timeout and zombies remained");
                    }
                    // Do not invoke death callbacks while staging the next case.
                    board.mCurrentWave=0;removeEnemies();
                }
                challenge.mSurvivalStage=0;
                // Small waves retain one absolute deadline. Passing the health
                // threshold after four seconds shortens it exactly once.
                board.mCurrentWave=1;
                board.mLevelTimeNs=1'000'000'000ULL;
                board.mNextZombieWaveTimeNs=26'000'000'000LL;
                board.mZombieWaveCountdownDurationNs=25'000'000'000LL;
                board.mZombieHealthToNextWave=0;
                Sexy::ApplySimulationStep(33'333'333);
                board.mLevelTimeNs=5'000'000'000ULL;
                board.UpdateZombieSpawning();
                Require(board.mNextZombieWaveTimeNs==26'000'000'000LL,
                    "Wave health acceleration ignored its strict four-second guard");
                board.mLevelTimeNs=5'009'999'999ULL;
                board.UpdateZombieSpawning();
                Require(board.mNextZombieWaveTimeNs==26'000'000'000LL,
                    "Wave health acceleration ran before retail tick 401");
                board.mLevelTimeNs+=1;
                board.UpdateZombieSpawning();
                const auto shortened=board.mNextZombieWaveTimeNs;
                Require(shortened==7'010'000'000LL&&board.mZombieWaveCountdownDurationNs==25'000'000'000LL,
                    "Wave health acceleration did not schedule exactly two seconds after first eligibility");
                board.UpdateZombieSpawning();
                Require(board.mNextZombieWaveTimeNs==shortened,
                    "Repeated update at the same Board time shifted the wave deadline");
                board.mLevelTimeNs+=500'000'000ULL;board.UpdateZombieSpawning();
                Require(board.mNextZombieWaveTimeNs==shortened&&board.mCurrentWave==1,
                    "Wave health acceleration slid its deadline forward each update");
                board.mLevelTimeNs=shortened+12'345'678ULL;board.UpdateZombieSpawning();
                const auto nextInterval=board.mNextZombieWaveTimeNs-shortened;
                Require(nextInterval==board.mZombieWaveCountdownDurationNs && nextInterval%10'000'000==0,
                    "Late spawn shifted the next wave's deadline");
                Require(board.mCurrentWave==2&&nextInterval>=25'000'000'000LL&&nextInterval<31'000'000'000LL,
                    "Due small wave failed to spawn or schedule its original random interval");
                board.mCurrentWave=0;removeEnemies();
            }
            // Skip intermediate combat, but use the actual last-wave spawn and
            // death callbacks to enter the five-second repick sequence.
            board.mCurrentWave=board.mNumWaves-1;
            board.mNextZombieWaveTimeNs=static_cast<long long>(board.mLevelTimeNs);
            board.mHugeWaveCueLimitNs=1;
            board.UpdateZombieSpawning();
            Require(board.mCurrentWave==board.mNumWaves&&BoardState::zombies.Size()>0,"Survival final wave was not generated");
            Require(board.mNextZombieWaveTimeNs==static_cast<long long>(board.mLevelTimeNs)+55'000'000'000LL,
                "Final-wave scheduler did not provide its fallback deadline");
            auto& cooling=board.mSeedBank->mSeedPackets[0];
            cooling.mRefreshing=true;cooling.mActive=false;
            cooling.mRefreshStartTimeNs=static_cast<std::int64_t>(board.mLevelTimeNs);
            cooling.mCooldownDurationNs=(Plant::GetRefreshTime(cooling.mPacketType,cooling.mImitaterType)) * 10'000'000LL;
            removeEnemies();
            Require(board.mNextSurvivalStageCounter.Pending(board.mEndSequenceTimeNs)&&!board.mLevelComplete,"Survival did not enter its round-end wait");
            const auto waitStart=board.mLevelTimeNs;
            advance(500'000'000);
            Require(board.mLevelTimeNs==waitStart+500'000'000ULL&&!board.mLevelComplete,
                "Survival froze Board time during the round-end banner");
            while(!board.mLevelComplete&&board.mLevelTimeNs-waitStart<6'000'000'000ULL)
                update(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()]);
            Require(board.mLevelComplete,"Survival round-end wait never completed");
            Require(board.mLevelTimeNs-waitStart>=5'000'000'000ULL&&board.mLevelTimeNs-waitStart<5'040'000'000ULL,
                "Survival round-end banner did not retain its five-second duration");
            // The automatic checkpoint must precede the final decrement.
            // A crossed legacy == 1 threshold may coincide with zero at 60Hz
            // or with an irregular step; that zero/false snapshot cannot resume.
            {
                SurvivalCheckpoint::Finish();
                std::ifstream checkpoint(GetSavedGameName(Lawn::gameMode,profile.mId),std::ios::binary);
                const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(checkpoint)),{});
                const auto counter=52+SaveRecordMapping::RecordOffset<Board>(0x5604-0x164);
                const auto complete=52+SaveRecordMapping::RecordOffset<Board>(22184-528);
                Require(Dat64TimeSchema::Read(bytes,counter,8)==Sexy::TicksToNs(1)&&
                    Dat64TimeSchema::Read(bytes,complete,1)==0,
                    "Survival checkpoint did not store the frame-rate-independent repick marker");
            }
            const auto beforeRepick=board.mLevelTimeNs;
            const auto cooldownStart=cooling.mRefreshStartTimeNs;
            Lawn::CheckForGameEnd();
            Require(challenge.mSurvivalStage==1&&Lawn::gameScene==SCENE_LEVEL_INTRO&&UI::seedChooserScreen&&
                !board.mLevelComplete&&board.mLevelTimeNs==beforeRepick,"Actual survival completion did not create the next chooser on the same Board");
            Require(board.mAdvice->mMessageStyle==MESSAGE_STYLE_HOUSE_NAME,
                "Repick intro did not replace the preceding More Zombies banner with its Visual-driven title");
            Require(BoardState::plants.Find(retainedID)==retained&&board.mSunMoney==375&&BoardState::lawnMowers.Size()==mowerCount,
                "Survival repick lost retained plants, sun or mowers");
            const auto phase=retainedBody->SamplePlayback().phaseNs;
            const auto deadline=retained->NextLaunchTimeNs();
            board.mDrawCount=0;
            advance(200'000'000);
            Require(board.mLevelTimeNs==beforeRepick&&retainedBody->SamplePlayback().phaseNs==phase&&retained->NextLaunchTimeNs()==deadline,
                "Survival chooser advanced retained actor time");
            validateWaves();
            auto* chooser=UI::seedChooserScreen;
            Require(board.mSeedBank->mNumPackets==board.GetNumSeedsInBank(),"Repick bank did not restore its selectable capacity");
            const int capacity=board.mSeedBank->mNumPackets;
            board.mCutScene->StartSeedChooser();
            board.mSeedBank->mY = 0;
            auto& firstCard = chooser->mChosenSeeds[chosen[0]];
            chooser->ClickedSeedInChooser(firstCard);
            chooser->LandFlyingSeed(firstCard);
            for (int pass = 0; pass < 2; ++pass)
            {
                auto& view = *chooser->mViewLawnButton;
                chooser->MouseDown(view.mX + view.mWidth / 2, view.mY + 10, 1);
                Require(chooser->mChooseState == CHOOSE_VIEW_LAWN, "View Lawn did not open");
                clocks.mVisualTimeNs += 1'100'000'000;
                chooser->UpdateViewLawn();
                chooser->CancelLawnView();
                clocks.mVisualTimeNs += pass ? 1'000'000'000 : 990'000'000;
                chooser->UpdateViewLawn();
                Require(chooser->mY == 0, "View Lawn shifted the chooser at the return deadline");
                clocks.mVisualTimeNs += 1;
                chooser->UpdateViewLawn();
                Require(chooser->mChooseState == CHOOSE_NORMAL && chooser->mY == 0,
                    "View Lawn changed the resting origin");
            }
            for(int packet=1;packet<capacity;++packet) chooser->ClickedSeedInChooser(chooser->mChosenSeeds[chosen[packet]]);
            Require(firstCard.mY == chooser->mChosenSeeds[chosen[1]].mEndY,
                "Cards selected before and after View Lawn have different heights");
            // The real application updates the chooser as a separate Widget.
            // Keep Board's scene held while its Visual-driven cards land.
            unsigned long long choosing=0;
            while(choosing<300'000'000ULL) {
                const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],300'000'000ULL-choosing);
                update(step);chooser->Update();choosing+=step;
            }
            Require(chooser->mSeedsInBank==capacity&&chooser->mSeedsInFlight==0,"Survival repick cards did not finish their real flights");
            chooser->CloseSeedChooser();
            Require(cooling.mPacketType==chosen[0]&&cooling.mRefreshing&&cooling.mRefreshStartTimeNs==cooldownStart&&
                board.mLevelTimeNs==beforeRepick,"Survival repick did not preserve the existing cooldown in the held Board epoch");
            Lawn::StartPlaying();App::ProcessSafeDeleteList();
            if (mode == GAMEMODE_SURVIVAL_ENDLESS_STAGE_3 && hz == 100)
            {
                // Starting the next battle retires the level checkpoint, but keeps the new flag record.
                const auto saveName = GetSavedGameName(Lawn::gameMode, profile.mId);
                PlayerInfo persisted;
                persisted.mId = profile.mId;
                const int index = Lawn::GetCurrentChallengeIndex();
                Require(persisted.LoadDetails() && persisted.mChallengeRecords[index] > 0 &&
                    persisted.mChallengeRecords[index] == profile.mChallengeRecords[index] &&
                    !std::filesystem::exists(saveName), "Repick lost the high score or republished a retired checkpoint");
            }
            advance(200'000'000);
            Require(board.mLevelTimeNs==beforeRepick+200'000'000ULL&&retainedBody->SamplePlayback().phaseNs!=phase,
                "Survival retained actor did not resume with Board time");
            board.mPaused=true;const auto pause=board.mLevelTimeNs;advance(200'000'000);board.mPaused=false;
            Require(board.mLevelTimeNs==pause,"Survival pause advanced Board time");
            if(!endless) {
                challenge.mSurvivalStage=3;
                Require(!board.IsFinalSurvivalStage(),"Survival ended before its fifth stage");
                challenge.mSurvivalStage=4;board.InitZombieWaves();
                Require(board.IsFinalSurvivalStage()&&!board.IsSurvivalStageWithRepick(),"Survival did not end at five/ten flags");
                board.mCurrentWave=board.mNumWaves-1;board.SpawnZombieWave(board.mLevelTimeNs);removeEnemies();
                Require(board.HasLevelAwardDropped()&&board.mNextSurvivalStageCounter.Due(board.mEndSequenceTimeNs)&&Lawn::boardResult==BOARDRESULT_WON,
                    "Final survival stage attempted another chooser instead of an award");
            }
            else {
                challenge.mSurvivalStage=5;board.InitZombieWaves();validateWaves();
                Require(!board.IsFinalSurvivalStage()&&board.IsSurvivalStageWithRepick(),"Endless survival acquired a final stage");
            }
            std::cout<<"Survival primary mode="<<mode<<" Hz="<<hz<<" background="<<background
                <<" waves="<<board.mNumWaves<<" retained=1 repick=1 final="<<!endless<<'\n';
            if(mode==GAMEMODE_SURVIVAL_ENDLESS_STAGE_3&&hz==100)
            if(const char* userSave=std::getenv("PVZ_ENDLESS_STUCK_SAVE")) {
                Lawn::gameMode=GAMEMODE_SURVIVAL_ENDLESS_STAGE_3;
                const auto controlSave=(std::filesystem::current_path()/"survival-load-control.dat64").string();
                for(int control=0;control<8;++control) {
                    Lawn::gameMode=GAMEMODE_SURVIVAL_ENDLESS_STAGE_3;
                    Require(LawnLoadGame(&board,userSave),"Cannot stage the reported endless control");
                    switch(control) {
                    case 0: board.mCurrentWave=board.mNumWaves-1;break;
                    case 1: board.mLevelAwardSpawned=false;break;
                    case 2: board.mNextSurvivalStageCounter.mEndNs=17'000'000;break;
                    case 3: board.mLevelComplete=true;break;
                    case 4: board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs, 300);break;
                    case 5: board.mNextZombieWaveTimeNs=static_cast<long long>(board.mLevelTimeNs)+1;break;
                    case 6: Lawn::gameMode=GAMEMODE_ADVENTURE;break;
                    case 7: Lawn::gameMode=GAMEMODE_SURVIVAL_NORMAL_STAGE_3;board.mChallenge->mSurvivalStage=4;break;
                    }
                    const auto pending=control==5?1:board.mNextSurvivalStageCounter.Remaining(board.mEndSequenceTimeNs);
                    Require(LawnSaveGame(&board,controlSave)&&board.LoadGame(controlSave)&&
                        board.mNextSurvivalStageCounter.Remaining(board.mEndSequenceTimeNs)==pending,
                        "Cold-load interruption repair misclassified a normal state or future-deadline fast clear");
                }
                Lawn::gameMode=GAMEMODE_SURVIVAL_ENDLESS_STAGE_3;
                Require(board.LoadGame(userSave),"Cannot load the reported endless interruption save");
                const auto stage=board.mChallenge->mSurvivalStage;
                const auto plants=BoardState::plants.Size();
                Require(board.mCurrentWave==board.mNumWaves&&board.mLevelAwardSpawned&&
                    board.mNextSurvivalStageCounter.Remaining(board.mEndSequenceTimeNs)==1&&!board.mLevelComplete,
                    "Reported zero/unfinished checkpoint did not regain a pending transition");
                board.DisplayAdvice(gStr.ADVICE_MORE_ZOMBIES,MESSAGE_STYLE_BIG_MIDDLE,ADVICE_NONE);
                board.mNextSurvivalStageCounter.mEndNs=0;
                Require(LawnSaveGame(&board,controlSave)&&board.LoadGame(controlSave)&&
                    board.mNextSurvivalStageCounter.Remaining(board.mEndSequenceTimeNs)==1,
                    "Interrupted More Zombies checkpoint did not regain its pending transition");
                Lawn::CheckForGameEnd();
                Require(board.mChallenge->mSurvivalStage==stage&&!UI::seedChooserScreen,
                    "Loading a repaired checkpoint advanced past the Continue dialog");
                board.mPaused=false;
                Sexy::ApplySimulationStep(16'666'667);
                board.UpdateLevelEndSequence();
                Require(board.mLevelComplete,"Repaired interruption did not finish on its first resumed update");
                Lawn::CheckForGameEnd();
                Require(board.mChallenge->mSurvivalStage==stage+1&&UI::seedChooserScreen&&
                    Lawn::gameScene==SCENE_LEVEL_INTRO&&BoardState::plants.Size()==plants&&
                    board.mAdvice->mMessageStyle==MESSAGE_STYLE_HOUSE_NAME,
                    "Reported interruption did not reach the next chooser with its formation preserved");
                std::cout<<"PASS reported endless save: Continue held, resumed into next chooser, plants="<<plants<<'\n';
                // Imported chooser saves intentionally carry a short pending
                // transition, rather than serializing an actual UI tree.
                if(const char* generated=std::getenv("PVZ_GENERATED_REPICK_SAVE")) {
                    UI::KillSeedChooserScreen();App::ProcessSafeDeleteList();
                    Require(board.LoadGame(generated),"Cannot load independent-generator chooser save");
                    const auto generatedStage=board.mChallenge->mSurvivalStage;
                    Require(board.mNextSurvivalStageCounter.Remaining(board.mEndSequenceTimeNs)>0&&!board.mLevelComplete,
                        "Generated chooser save lost its pending transition");
                    board.mPaused=false;Sexy::ApplySimulationStep(16'666'667);
                    board.UpdateLevelEndSequence();Lawn::CheckForGameEnd();
                    Require(board.mChallenge->mSurvivalStage==generatedStage+1&&UI::seedChooserScreen&&
                        board.mAdvice->mMessageStyle==MESSAGE_STYLE_HOUSE_NAME,
                        "Generated chooser save stuck on More Zombies instead of creating the chooser");
                    std::cout<<"PASS independent-generator chooser save: stage="<<board.mChallenge->mSurvivalStage<<'\n';
                }
            }
        }
        catch(const std::exception& error) {
            allPassed=false;
            std::cerr<<"Survival failed mode="<<mode<<" Hz="<<hz<<" timeNs="<<board.mLevelTimeNs<<" message="<<error.what()<<'\n';
        }
        UI::KillSeedChooserScreen();App::ProcessSafeDeleteList();
    }
    Require(allPassed,"Survival rules have failed cases; inspect per-mode output");
    std::cout<<"PASS actual fifteen survival rules: first/final waves, repick callbacks, retained actors, pause and fixed/endless boundaries at five schedules\n";
}

void AdventureRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;Lawn::dancerClockNs=counter;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;ZenGarden garden;
    profile.mId=43;Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    static constexpr std::array<int,50> firstWaves{
        4,6,8,10,8,10,20,10,20,20,10,20,10,20,10,10,20,10,20,20,
        10,20,20,30,20,20,30,20,30,30,10,20,10,20,20,10,20,10,20,20,
        10,20,20,30,20,20,30,20,30,30};
    bool allPassed=true;
    for(const int replay:{0,1})
    for(int level=1;level<=50;++level)
    for(const int hz:{100,30,240,0})
    {
        std::cout<<"Adventure begin level="<<level<<" replay="<<replay<<" Hz="<<hz<<'\n';
        Sexy::SRand(0xA30C0+level+replay*100);Sexy::gLegacyTickPhaseNs=0;
        profile.mLevel=level;profile.mFinishedAdventure=replay;profile.mPurchases[STORE_ITEM_ROOF_CLEANER]=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_LEVEL_INTRO;Lawn::boardResult=BOARDRESULT_NONE;
        PoolEffect pool;pool.PoolEffectInitialize();Lawn::poolEffect=&pool;
        ScopedBoard board;
        try
        {
            // Exercise both HUDs through real seed pickup, cooldown and planting.
            board.mLandscapeHud=level<=2&&hz!=100;
            board.InitLevel();
            const int background=level==35?int(BACKGROUND_2_NIGHT):level==50?int(BACKGROUND_6_BOSS):(level-1)/10;
            const bool conveyor=level==5||level==10||level==20||level==25||level==30||level==40||level==45||level==50;
            const bool miniBoss=level==10||level==20||level==30;
            const int expectedWaves=level==15?8:replay&&!miniBoss?(firstWaves[level-1]<10?20:firstWaves[level-1]+10):firstWaves[level-1];
            Require(board.mLevel==level&&int(board.mBackground)==background&&board.mNumWaves==expectedWaves,
                "Adventure level, background or wave count differs from its original rule");
            Require(board.HasConveyorBeltSeedBank()==conveyor&&board.ChooseSeedsOnCurrentLevel()==(!conveyor&&level!=15&&level!=35&&(replay||level>7)),
                "Adventure chose the wrong conveyor/chooser route");
            const int expectedSun=level==15||level==35?0:!replay&&level==1?150:50;
            Require(board.mSunMoney==expectedSun,"Adventure starting sun changed");
            int rows=0;for(int row=0;row<6;++row) rows+=board.mPlantRow[row]!=PLANTROW_DIRT;
            const int expectedRows=!replay&&level==1?1:!replay&&(level==2||level==3)?3:
                background==BACKGROUND_3_POOL||background==BACKGROUND_4_FOG?6:5;
            Require(rows==expectedRows,"Adventure active rows do not match its lawn stage");
            if(level==15) Require(board.GetGraveStonesCount()==9&&board.mSeedBank->mNumPackets==3&&
                board.mSeedBank->mSeedPackets[2].mPacketType==SEED_CHERRYBOMB,"Adventure Whack lost its graves or cherry rescue card");
            if(level==35) Require(board.mChallenge->ScaryPotterCountPots()==15&&board.mSeedBank->mNumPackets==1,
                "Adventure Vasebreaker first board is not its fifteen-vase tutorial layout");
            if(level>=11&&level<=20&&level!=15) Require(board.GetGraveStonesCount()>0,"Night adventure did not initialize its graves");
            // Normal chooser input is covered independently. This catalog
            // supplies legal chosen seeds before entering each combat fixture.
            if(!conveyor&&level!=15&&level!=35)
                for(int packet=0;packet<board.mSeedBank->mNumPackets;++packet)
                    board.mSeedBank->mSeedPackets[packet].SetPacketType(static_cast<SeedType>(packet),SEED_NONE);
            int sequence=0;
            constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
            const auto update=[&](unsigned long long step) {
                Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;
                board.Update();Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
            };
            const auto advance=[&](unsigned long long duration) {
                unsigned long long elapsed=0;
                while(elapsed<duration) {
                    const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                    update(step);elapsed+=step;
                }
            };
            board.mDrawCount=0;advance(100'000'000);
            Require(board.mLevelTimeNs==0&&board.mTutorialState==TUTORIAL_OFF,
                "Adventure intro advanced battle time or launched its first tutorial early");
            Lawn::gameScene=SCENE_PLAYING;
            // The real intro creates Zomboss before the conveyor is live.
            if(level==50) board.mChallenge->PlayBossEnter();
            board.StartLevel();advance(100'000'000);
            Require(board.mLevelTimeNs==100'000'000ULL,"Adventure did not start its Board clock with combat");
            const auto plantFromBank=[&](int packet,int col,int row) {
                auto& card=board.mSeedBank->mSeedPackets[packet];
                const auto seed=card.mPacketType;
                const int sun=board.mSunMoney,cost=board.GetCurrentPlantCost(seed,SEED_NONE);
                if(board.mLandscapeHud) {
                    const auto bounds=LandscapeHud::PacketBounds(board,packet);
                    const Sexy::TouchEvent cardTap{123, bounds.mX+20, bounds.mY+20};
                    board.TouchBegan(cardTap);board.TouchEnded(cardTap);
                    const Sexy::TouchEvent lawnTap{123,board.GridToPixelX(col,row)+20,board.GridToPixelY(col,row)+20};
                    board.TouchBegan(lawnTap);board.TouchEnded(lawnTap);
                } else {
                    card.MouseDown(0,0,1);
                    Require(board.mCursorObject->mCursorType==CURSOR_TYPE_PLANT_FROM_BANK&&board.mCursorObject->mType==seed,
                        "Adventure tutorial could not pick up its real seed packet");
                    board.MouseDownWithPlant(board.GridToPixelX(col,row)+20,board.GridToPixelY(col,row)+20,1);
                }
                auto* planted=board.GetTopPlantAt(col,row,TOPPLANT_ONLY_NORMAL_POSITION);
                Require(planted&&planted->mSeedType==seed&&board.mSunMoney==sun-cost,
                    "Adventure tutorial planting or sun deduction failed");
            };
            if(!replay&&level<=2) {
                Require(board.mTutorialState==(level==1?TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER:TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER),
                    "First positive Board time did not trigger the correct tutorial once");
                board.mSunMoney=1000; // Isolate teaching/card rules from collecting enough sun.
                const int packet=level==1?0:1;
                const int count=level==1?2:3;
                for(int planted=0;planted<count;++planted) {
                    // Resume a ready card whose teaching state was stranded in
                    // REFRESH by the old landscape flash path. Successful touch
                    // planting must still consume the tutorial's plant count.
                    if(board.mLandscapeHud&&planted==count-1)
                        board.SetTutorialState(level==1?TUTORIAL_LEVEL_1_REFRESH_PEASHOOTER:TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER);
                    plantFromBank(packet,planted,2);
                    if(planted+1<count) advance(7'600'000'000);
                }
                Require(board.mTutorialState==(level==1?TUTORIAL_LEVEL_1_COMPLETED:TUTORIAL_LEVEL_2_COMPLETED),
                    "Real planting and cooldown did not complete the initial teaching chain");
                std::cout<<"Adventure tutorial level="<<level<<" Hz="<<hz<<" planted="<<count<<" completed=1\n";
            }
            if(conveyor) {
                board.mChallenge->mConveyorBeltCounter.Arm(board.mChallenge->mBeltTimeNs, 1);advance(100'000'000);
                Require(board.mSeedBank->mNumPackets>0&&board.mSeedBank->mSeedPackets[0].mPacketType!=SEED_NONE,
                    "Adventure conveyor never produced an actual usable seed");
            }
            if(level==35) {
                for(int stage=0;stage<3;++stage) {
                    Require(board.mChallenge->mSurvivalStage==stage&&board.mChallenge->ScaryPotterCountPots()==15+stage*5&&
                        board.IsFinalScaryPotterStage()==(stage==2),"Adventure Vasebreaker three-board layout/final-stage rule changed");
                    if(stage<2) {board.mChallenge->PuzzleNextStageClear();board.mChallenge->ScaryPotterPopulate();}
                }
            }
            else if(level==50) {
                advance(200'000'000);
                Zombie* boss=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    boss = &BoardState::zombies[poolSlot];
                    if (boss->IsDead()) continue;
                    if (boss->Visuals().mZombieType == ZOMBIE_BOSS) break;
                }
                Require(boss&&boss->mRow==0,"Adventure final boss did not enter in its required row");
            }
            else {
                board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (1) * 10'000'000LL;advance(100'000'000);
                Require(board.mCurrentWave>=1&&BoardState::zombies.Size()>0,"Adventure did not spawn its actual first wave");
                Zombie* enemy=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    enemy = &BoardState::zombies[poolSlot];
                    if (enemy->IsDead()) continue;
                    Require(board.RowCanHaveZombies(enemy->mRow),"Adventure first wave spawned on a dirt/absent row");
                    if(level==25) Require(enemy->Visuals().mScaleZombie==0.5f,"Adventure Little Trouble did not use half-size zombies");
                }
            }
            const auto pause=board.mLevelTimeNs;board.mPaused=true;advance(100'000'000);board.mPaused=false;
            Require(board.mLevelTimeNs==pause,"Adventure pause advanced Board time");
            // Isolate final-loot selection from solving the whole combat. An
            // actual final enemy death drives TrySpawnLevelAward in each case.
            board.mCurrentWave=0;
            Zombie* enemy=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                enemy = &BoardState::zombies[poolSlot];
                if (enemy->IsDead()) continue;
                enemy->DieNoLoot(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
            }
            GridItem* item=nullptr;for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, item); ) if(item->mGridItemType==GRIDITEM_SCARY_POT) board.FreeGridItem(BoardState::gridItems.IndexOf(item));
            Pickup* coin=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::pickups.IsAllocated(poolSlot))
                    continue;
                coin = &BoardState::pickups[poolSlot];
                board.FreePickup(BoardState::pickups.IndexOf(coin));
            }
            board.mCurrentWave=board.mNumWaves;board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (0) * 10'000'000LL;board.mLevelAwardSpawned=false;
            board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs, -1);board.mNextSurvivalStageCounter.Arm(board.mEndSequenceTimeNs, 0);board.mLevelComplete=false;
            auto* finalEnemy=board.AddZombieInRow(level==50?ZOMBIE_BOSS:ZOMBIE_NORMAL,level==50?0:2,board.mNumWaves-1);
            finalEnemy->Visuals().mX=500;
            finalEnemy->DieNoLoot(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs);
            PickupType expectedAward=level%10==9?PICKUP_NOTE:replay?PICKUP_AWARD_MONEY_BAG:
                level==4?PICKUP_SHOVEL:level==14?PICKUP_ALMANAC:level==24?PICKUP_CARKEYS:
                level==34?PICKUP_TACO:level==44?PICKUP_WATERING_CAN:level==50?PICKUP_AWARD_SILVER_SUNFLOWER:PICKUP_FINAL_SEED_PACKET;
            bool found=false;coin=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::pickups.IsAllocated(poolSlot))
                    continue;
                coin = &BoardState::pickups[poolSlot];
                if(coin->mType==expectedAward) {
                found=true;
                if(expectedAward==PICKUP_FINAL_SEED_PACKET)
                    Require(coin->GetFinalSeedPacketType(&board)==static_cast<SeedType>(level-level/5),
                        "Adventure progression reward contains the wrong newly unlocked plant");
            }
            }
            Require(found&&board.HasLevelAwardDropped()&&Lawn::boardResult==BOARDRESULT_WON,"Adventure final enemy did not drop its correct progression reward");
            if(level==9&&!replay&&hz==100) {
                // Unlike the catalogue's direct DieNoLoot check, exercise the
                // actual damage/burn/mower callbacks and subsequent actor/coin
                // updates. A missed terminal animation or an award removed on
                // its first long update must not leave 1-9 without its note.
                for(const unsigned long long step:{10'000'000ULL,16'666'667ULL,
                    33'333'333ULL,133'333'333ULL,500'000'000ULL,1'000'000'000ULL})
                for(int route=0;route<4;++route) {
                    board.mLevelAwardSpawned=true;
                    board.RemoveAllZombies();
                    Pickup* oldCoin=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                    {
                        if (!BoardState::pickups.IsAllocated(poolSlot))
                            continue;
                        oldCoin = &BoardState::pickups[poolSlot];
                        board.FreePickup(BoardState::pickups.IndexOf(oldCoin));
                    }
                    board.mLevelAwardSpawned=false;board.mLevelComplete=false;
                    board.mNextSurvivalStageCounter.Arm(board.mEndSequenceTimeNs, 0);board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs, -1);
                    Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
                    board.mCurrentWave=board.mNumWaves;
                    const auto first=BoardState::zombies.IDOf(board.AddZombieInRow(ZOMBIE_NORMAL,2,board.mNumWaves-1));
                    const auto last=BoardState::zombies.IDOf(board.AddZombieInRow(ZOMBIE_FLAG,2,board.mNumWaves-1));
                    BoardState::zombies.Find(first)->Visuals().mX=500;
                    BoardState::zombies.Find(last)->Visuals().mX=550;
                    const auto hit=[&](Zombie* victim) {
                        if(!victim||victim->IsDeadOrDying()) return;
                        const auto now=static_cast<std::int64_t>(board.mLevelTimeNs);
                        if(route==0) victim->TakeDamage(now,clocks.mVisualTimeNs,now,20,0U);
                        else if(route==1) victim->TakeDamage(now,clocks.mVisualTimeNs,now,10000,0U);
                        else if(route==2) victim->ApplyBurn(now,clocks.mVisualTimeNs,now);
                        else victim->MowDown(now,clocks.mVisualTimeNs,now);
                    };
                    for(int hits=0;hits<32&&!board.HasLevelAwardDropped();++hits) {
                        hit(BoardState::zombies.Find(first));
                        hit(BoardState::zombies.Find(last));
                        update(step);
                    }
                    for(unsigned long long elapsed=0;elapsed<8'000'000'000ULL;elapsed+=step) update(step);
                    int notes=0;
                    Pickup* note=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                    {
                        if (!BoardState::pickups.IsAllocated(poolSlot))
                            continue;
                        note = &BoardState::pickups[poolSlot];
                        if(note->mType==PICKUP_NOTE) {
                        ++notes;
                        Require(BoardState::pickups.IsAllocated(poolSlot)&&!note->mIsBeingCollected&&note->mFadeEndTimeNs==0&&
                            std::isfinite(note->mX)&&std::isfinite(note->mY)&&
                            note->mX>=0&&note->mX<800&&note->mY>=0&&note->mY<600,
                            "1-9 note disappeared or left the lawn after a long update");
                    }
                    }
                    std::cout<<"Adventure note death route="<<route<<" stepNs="<<step
                        <<" notes="<<notes<<" award="<<board.HasLevelAwardDropped()<<'\n';
                    Require(notes==1&&board.HasLevelAwardDropped()&&Lawn::boardResult==BOARDRESULT_WON,
                        "1-9 damage/burn/mower path failed to retain exactly one uncollected note");
                }
            }
            std::cout<<"Adventure primary level="<<level<<" replay="<<replay<<" Hz="<<hz<<" background="<<background
                <<" waves="<<expectedWaves<<" rows="<<rows<<" conveyor="<<conveyor<<" award="<<int(expectedAward)<<'\n';
        }
        catch(const std::exception& error) {
            allPassed=false;
            std::cerr<<"Adventure failed level="<<level<<" replay="<<replay<<" Hz="<<hz<<" timeNs="<<board.mLevelTimeNs<<" message="<<error.what()<<'\n';
        }
    }
    Require(allPassed,"Adventure rules have failed cases; inspect per-level output");
    std::cout<<"PASS actual fifty adventure levels: first/replay rules, teaching actions, waves, special routes, pause and enemy-driven rewards at four schedules\n";
}

void HiddenRulesRuntime(DecodeOnlySoundManager& sounds)
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;Lawn::dancerClockNs=counter;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;ZenGarden garden;
    profile.mId=44;profile.mLevel=50;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    static constexpr std::array<int,13> backgrounds{3,0,0,0,4,1,4,0,0,0,0,3,0};
    static constexpr std::array<int,13> waves{20,40,40,40,30,20,20,40,40,30,0,30,40};
    bool allPassed=true;
    for(int mode=GAMEMODE_LIMBO_AIR_RAID;mode<=GAMEMODE_LIMBO_SUNNY_DAY;++mode)
    for(const int hz:{100,30,240,0})
    {
        std::cout<<"Hidden begin mode="<<mode<<" Hz="<<hz<<'\n';
        Sexy::SRand(0xD7A00+mode);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        Lawn::gameMode=static_cast<GameMode>(mode);Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
        PoolEffect pool;pool.PoolEffectInitialize();Lawn::poolEffect=&pool;
        ScopedBoard board;
        try
        {
            board.InitLevel();board.StartLevel();auto& challenge=*board.mChallenge;
            Require(int(board.mBackground)==backgrounds[mode-21]&&board.mNumWaves==waves[mode-21]&&board.mSunMoney==50,
                "Hidden mode background, waves or starting sun differs from its rule");
            int sequence=0;
            constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
            const auto update=[&](unsigned long long step) {
                Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;
                board.Update();Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
            };
            const auto advance=[&](unsigned long long duration) {
                unsigned long long elapsed=0;
                while(elapsed<duration) {
                    const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                    update(step);elapsed+=step;
                }
            };
            const auto shovel=[&](Plant& plant) {
            const auto id = BoardState::plants.IDOf(&plant);
                board.MouseDownWithTool(plant.mX+40,plant.mY+40,1,CURSOR_TYPE_SHOVEL);
                Require(!BoardState::plants.Find(id),"Actual shovel input did not remove its hidden-mode wallnut");
            };
            if(mode==GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER||mode==GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT) {
                int planted=0;
                for(int row=0;row<6;++row) for(int col=0;col<9;++col) {
                    const auto seed=challenge.GetArtChallengeSeed(col,row);
                    if(seed==SEED_NONE) continue;
                    Require(challenge.CanPlantAt(col,row,seed==SEED_WALLNUT?SEED_PEASHOOTER:SEED_WALLNUT)==PLANTING_NOT_ON_ART,
                        "Art challenge accepted a wrong seed in its required pattern");
                    board.AddPlant(col,row,seed,SEED_NONE);++planted;
                }
                Require(planted>0&&board.HasLevelAwardDropped(),"Filling the actual art pattern did not produce its reward");
            }
            else if(mode==GAMEMODE_LIMBO_BIG_TIME) {
                auto* nut=board.AddPlant(1,0,SEED_WALLNUT,SEED_NONE);
                auto* sun=board.AddPlant(1,1,SEED_SUNFLOWER,SEED_NONE);
                auto* flower=board.AddPlant(1,2,SEED_MARIGOLD,SEED_NONE);
                Require(nut->mPlantHealth==8000&&sun->mPlantHealth==600&&flower->mPlantHealth==600,"Big Time did not double its selected plants' health");
                sun->NextLaunchTimeNs()=flower->NextLaunchTimeNs()=1'000'000'000;
                sun->LaunchWindowStartNs()=flower->LaunchWindowStartNs()=0;
                advance(3'000'000'000);
                int suns=0,money=0,silvers=0;Pickup* coin=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::pickups.IsAllocated(poolSlot))
                        continue;
                    coin = &BoardState::pickups[poolSlot];
                    suns+=coin->mType==PICKUP_SUN;
                    money+=coin->mType==PICKUP_SILVER||coin->mType==PICKUP_GOLD;
                    silvers+=coin->mType==PICKUP_SILVER;
                }
                Require(suns==2&&money==2&&silvers>=1,"Big Time did not produce its extra sun and silver coin");
                Require(std::abs(Effects::ReanimationGet(sun->BodyReanimID())->mOverlayMatrix.m00-1.5f)<0.001f,
                    "Big Time did not apply its larger visual size");
            }
            else if(mode==GAMEMODE_LIMBO_BUNGEE_BLITZ) {
                board.mCurrentWave=9;board.SpawnZombieWave(board.mLevelTimeNs);int count=0;Zombie* enemy=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    enemy = &BoardState::zombies[poolSlot];
                    if (enemy->IsDead()) continue;
                    Require(enemy->Visuals().mZombieType==ZOMBIE_BUNGEE,"Bungee Blitz flag wave has a wrong zombie");++count;
                }
                Require(count==5&&board.mCurrentWave==10,"Bungee Blitz did not create its five bungees");
            }
            else if(mode==GAMEMODE_LIMBO_GRAVE_DANGER) {
                const int graves=board.GetGraveStonesCount();
                Require(graves>=4&&graves<=8,"Grave Danger initial columns/count changed");
                auto* nut=board.AddPlant(4,0,SEED_WALLNUT,SEED_NONE);
                auto* shell=board.AddPlant(4,0,SEED_PUMPKINSHELL,SEED_NONE);
                const auto nutID = BoardState::plants.IDOf(nut);
                const auto shellID = BoardState::plants.IDOf(shell);
                challenge.GraveDangerSpawnGraveAt(4,0);
                Require(!BoardState::plants.Find(nutID) && !BoardState::plants.Find(shellID) &&
                    board.GetGridItemAt(GRIDITEM_GRAVESTONE,4,0)&&board.GetGraveStonesCount()==graves+1,
                    "Grave Danger did not replace every plant layer in the chosen cell");
                board.mCurrentWave=6;challenge.SpawnZombieWave(board.mLevelTimeNs);
                Require(board.GetGraveStonesCount()==graves+2,"Grave Danger did not add a grave after its sixth wave");
            }
            else if(mode==GAMEMODE_LIMBO_HIGH_GRAVITY) {
                auto* balloon=board.AddZombieInRow(ZOMBIE_BALLOON,0,0);
                balloon->Visuals().mX=700;balloon->mRootBindingGeneration=0;balloon->mVelocityX.bound=false;
                const float altitude=balloon->Visuals().mAltitude;
                advance(1'000'000'000);
                Require(balloon->Visuals().mAltitude<altitude-9.9f&&balloon->Visuals().mAltitude>altitude-10.1f,"High Gravity flyer altitude is not driven by its elapsed time");
                Projectile pea;
                pea.ProjectileInitialize(300, 200, BoardDrawPlacement::BeforeBackdrop(), 0, PROJECTILE_PEA);
                pea.mVelX=0;pea.mVelY=0;pea.mVelZ=0;
                const float y=pea.mPosY;Sexy::ApplySimulationStep(1'000'000'000ULL/(hz?hz:100));
                pea.UpdateNormalMotion();
                Require(pea.mVelZ > 0 && pea.mPosY > y, "High Gravity did not pull a straight projectile down");
                pea.FinishFlight();
                advance(9'000'000'000);
                Require(balloon->Visuals().mZombiePhase==PHASE_BALLOON_WALKING,"High Gravity balloon did not eventually land");
            }
            else if(mode==GAMEMODE_LIMBO_ICE) {
                Require(!board.NeedSaveGame()&&board.mSeedBank->mNumPackets==6,"Ice demonstration gained persistence or lost its fixed cards");
                board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (1) * 10'000'000LL;advance(100'000'000);
                Require(BoardState::zombies.Size()==0&&board.mCurrentWave==0,"Ice demonstration used the ordinary wave scheduler");
                const auto before=sounds.playbackRequests[Sexy::SOUND_LOSEMUSIC];
                board.mLevelTimeNs=29'999'999'999ULL;clocks.mBattleTimeNs=board.mLevelTimeNs;
                advance(3);Require(sounds.playbackRequests[Sexy::SOUND_LOSEMUSIC]==before+1,"Ice demonstration missed its thirty-second audio event");
                advance(200'000'000);Require(sounds.playbackRequests[Sexy::SOUND_LOSEMUSIC]==before+1,"Ice demonstration repeated its one-shot audio event");
            }
            else if(mode==GAMEMODE_LIMBO_RESODDED) {
                Require(board.mPlantRow[0]==PLANTROW_DIRT&&board.mPlantRow[4]==PLANTROW_DIRT&&
                    !board.RowCanHaveZombieType(0,ZOMBIE_NORMAL)&&!board.RowCanHaveZombieType(4,ZOMBIE_NORMAL),
                    "Resodded admitted its dirt-edge rows before the fifth wave");
                board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (1) * 10'000'000LL;advance(100'000'000);
                Zombie* enemy=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    enemy = &BoardState::zombies[poolSlot];
                    if (enemy->IsDead()) continue;
                    Require(enemy->mRow>=1&&enemy->mRow<=3,"Resodded first wave used an edge row");
                }
                board.mCurrentWave=5;
                Require(board.RowCanHaveZombieType(0,ZOMBIE_NORMAL)&&board.RowCanHaveZombieType(4,ZOMBIE_NORMAL),
                    "Resodded did not unlock its two edge rows after five waves");
            }
            else if(mode==GAMEMODE_LIMBO_SHOVEL) {
                Require(BoardState::plants.Size()==45,"Shovel mode did not initialize five full rows of wallnuts");
                auto* nut=board.GetTopPlantAt(1,2,TOPPLANT_ONLY_NORMAL_POSITION);Require(nut!=nullptr,"Shovel target missing");
                shovel(*nut);Require(BoardState::plants.Size()==44&&board.mPlantsShoveled==1,"Shovel removal count changed");
                challenge.mConveyorBeltCounter.Arm(challenge.mBeltTimeNs, 1);advance(100'000'000);
                Require(board.mSeedBank->mNumPackets>0&&board.mSeedBank->mSeedPackets[0].mPacketType==SEED_PEASHOOTER,"Shovel conveyor did not deliver peashooters");
                const int sun=board.mSunMoney;board.mSeedBank->mSeedPackets[0].MouseDown(0,0,1);
                board.MouseDownWithPlant(board.GridToPixelX(1,2)+20,board.GridToPixelY(1,2)+20,1);
                auto* pea=board.GetTopPlantAt(1,2,TOPPLANT_ONLY_NORMAL_POSITION);
                Require(pea&&pea->mSeedType==SEED_PEASHOOTER&&board.mSunMoney==sun,"Shovel conveyor could not refill the hole without charging sun");
            }
            else if(mode==GAMEMODE_LIMBO_SQUIRREL) {
                Require(BoardState::plants.Size()==45&&challenge.SquirrelCountUncaught()==7,"Squirrel initial wallnut/hidden target count changed");
                GridItem* squirrel=nullptr;GridItem* moving=nullptr;
                for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, squirrel); ) if(squirrel->mGridItemType==GRIDITEM_SQUIRREL&&squirrel->mGridItemState==GRIDITEM_STATE_SQUIRREL_WAITING) {
                    for(const auto direction:{std::pair{-1,0},std::pair{1,0},std::pair{0,-1},std::pair{0,1}})
                        if(!board.GetGridItemAt(GRIDITEM_SQUIRREL,squirrel->mGridX+direction.first,squirrel->mGridY+direction.second)&&
                            board.GetTopPlantAt(squirrel->mGridX+direction.first,squirrel->mGridY+direction.second,TOPPLANT_EATING_ORDER)) moving=squirrel;
                }
                Require(moving!=nullptr,"No squirrel has an open adjacent hiding place");
                const int x=moving->mGridX,y=moving->mGridY;
                shovel(*board.GetTopPlantAt(x,y,TOPPLANT_EATING_ORDER));advance(100'000'000);
                Require(std::abs(moving->mGridX-x)+std::abs(moving->mGridY-y)==1&&moving->mGridItemState>=GRIDITEM_STATE_SQUIRREL_RUNNING_UP&&
                    moving->mGridItemState<=GRIDITEM_STATE_SQUIRREL_RUNNING_RIGHT,"Uncovered squirrel did not run to an adjacent wallnut");
                advance(600'000'000);
                Require(moving->mGridItemState==GRIDITEM_STATE_SQUIRREL_WAITING,"Running squirrel did not return to its waiting state");
                Plant* nut=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    nut = &BoardState::plants[poolSlot];
                    if (nut->IsDead()) continue;
                    shovel(*nut);
                }
                advance(100'000'000);
                Require(challenge.SquirrelCountUncaught()==0&&challenge.mChallengeScore==7&&board.HasLevelAwardDropped(),"Catching all seven squirrels did not produce its reward");
                advance(1'100'000'000);squirrel=nullptr;
                for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, squirrel); ) Require(squirrel->mGridItemType!=GRIDITEM_SQUIRREL,"Caught squirrel did not leave after its deadline");
            }
            else if(mode==GAMEMODE_LIMBO_STORMY_NIGHT) {
                Require(challenge.mChallengeState==STATECHALLENGE_STORM_FLASH_1,"Stormy Night did not begin its first flash");
                challenge.mChallengeStateCounter.Arm(challenge.mStateTimeNs, 1);advance(100'000'000);
                Require(challenge.mChallengeState>=STATECHALLENGE_STORM_FLASH_1&&challenge.mChallengeState<=STATECHALLENGE_STORM_FLASH_3&&
                    challenge.mChallengeStateCounter.Pending(challenge.mStateTimeNs),"Stormy Night did not schedule its next flash");
                board.mPaused=true;challenge.mChallengeState=STATECHALLENGE_STORM_FLASH_1;challenge.mChallengeStateCounter.Arm(challenge.mStateTimeNs, 151);
                // Retail checks the paused stop before decrementing. A step
                // crossing the threshold therefore settles on the next call.
                advance(100'000'000);Require(challenge.mChallengeStateCounter.Remaining(challenge.mStateTimeNs) == Sexy::TicksToNs(1),"Paused storm did not finish at its safe dark frame");
                const auto held=challenge.mChallengeStateCounter.Remaining(challenge.mStateTimeNs);advance(200'000'000);
                Require(challenge.mChallengeStateCounter.Remaining(challenge.mStateTimeNs)==held,"Paused storm continued past its safe dark frame");board.mPaused=false;
            }
            else if(mode==GAMEMODE_LIMBO_SUNNY_DAY) {
                board.mSunCountDown.Arm(board.mFieldTimeNs, 1);advance(100'000'000);
                Pickup* sun=nullptr;bool large=false;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::pickups.IsAllocated(poolSlot))
                        continue;
                    sun = &BoardState::pickups[poolSlot];
                    large|=sun->mType==PICKUP_LARGESUN;
                }
                Require(large,"Sunny Day did not drop a large sun");
            }
            else { // Air Raid: use the actual first-wave scheduler, not a hand-created flyer.
                board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (1) * 10'000'000LL;advance(100'000'000);int flyers=0;Zombie* enemy=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    enemy = &BoardState::zombies[poolSlot];
                    if (enemy->IsDead()) continue;
                    Require(enemy->Visuals().mZombieType==ZOMBIE_BALLOON,"Air Raid first wave contains a non-flyer");++flyers;
                }
                Require(board.mCurrentWave==1&&flyers>0,"Air Raid did not spawn its first balloon wave");
            }
            const auto pause=board.mLevelTimeNs;board.mPaused=true;advance(100'000'000);board.mPaused=false;
            Require(board.mLevelTimeNs==pause,"Hidden-mode pause advanced Board time");
            std::cout<<"Hidden primary mode="<<mode<<" Hz="<<hz<<" background="<<backgrounds[mode-21]
                <<" waves="<<waves[mode-21]<<" checked=1\n";
        }
        catch(const std::exception& error) {
            allPassed=false;
            std::cerr<<"Hidden failed mode="<<mode<<" Hz="<<hz<<" timeNs="<<board.mLevelTimeNs<<" message="<<error.what()<<'\n';
        }
    }
    Require(allPassed,"Hidden mode rules have failed cases; inspect per-mode output");
    std::cout<<"PASS actual thirteen hidden modes: authored rules, actions, time thresholds and pause at four schedules\n";
}

void HighlightCapacityRuntime()
{
    PlayerInfo profile;
    ZenGarden garden;
    profile.mLevel = 50;
    profile.mFinishedAdventure = 1;
    profile.mPurchases[STORE_ITEM_GOLD_WATERINGCAN] = 1;
    profile.mNumPottedPlants = 5;
    for (int i = 0; i < 5; ++i)
    {
        auto& spec = profile.mPottedPlant[i];
        spec.InitializePottedPlant(SEED_PEASHOOTER);
        spec.mWhichZenGarden = GARDEN_MAIN;
        spec.mPlantAge = PLANTAGE_FULL;
        spec.mX = i < 4 ? 2 + i % 2 : 0;
        spec.mY = i < 4 ? 1 + i / 2 : 0;
    }
    Lawn::playerInfo = &profile;
    Lawn::zenGarden = &garden;
    Lawn::gameMode = GAMEMODE_LIMBO_ZEN_GARDEN;
    Lawn::gameScene = SCENE_PLAYING;
    ScopedBoard board;
    board.InitLevel();
    board.StartLevel();
    board.mCursorObject->mCursorType = CURSOR_TYPE_WATERING_CAN;
    board.UpdatePointerHighlights(310, 228);
    Plant* plant = nullptr;
    unsigned count = 0;
    for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::plants.IsAllocated(poolSlot))
            continue;
        plant = &BoardState::plants[poolSlot];
        if (plant->IsDead()) continue;
        Require(plant->mHighlighted == (plant->mPlantCol != 0), "Gold watering can target mismatch");
        count += plant->mHighlighted;
    }
    Require(count == 8 && BoardState::plants.Size() == 10, "Expected four highlighted plants and pots");
    board.mCursorObject->mCursorType = CURSOR_TYPE_NORMAL;
    board.UpdatePointerHighlights(310, 228);
    for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::plants.IsAllocated(poolSlot))
            continue;
        plant = &BoardState::plants[poolSlot];
        if (plant->IsDead()) continue;
        Require(!plant->mHighlighted, "Stale gold watering can target");
        plant->mHighlighted = true;
    }
    // Simulate a restored roster larger than the normal pointer limit.
    board.RebuildPlantCellBucket();
    board.UpdatePointerHighlights(310, 228);
    for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::plants.IsAllocated(poolSlot))
            continue;
        plant = &BoardState::plants[poolSlot];
        if (plant->IsDead()) continue;
        Require(!plant->mHighlighted, "Overflow left a stale highlight");
    }
    std::cout << "PASS eight gold watering targets and ten restored highlights\n";
}

void GardenRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;Lawn::dancerClockNs=counter;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    bool allPassed=true;
    constexpr std::array<long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    for(const int hz:{100,30,240,0})
    {
        std::cout<<"Garden begin Hz="<<hz<<'\n';
        Sexy::SRand(0x6A8E0);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        PlayerInfo profile;ZenGarden garden;
        profile.mId=45;profile.mLevel=50;profile.mFinishedAdventure=1;
        profile.mNumPottedPlants=4;
        constexpr std::array<SeedType,4> seeds{SEED_PEASHOOTER,SEED_SUNFLOWER,SEED_FUMESHROOM,SEED_TANGLEKELP};
        constexpr std::array<GardenType,4> gardens{GARDEN_MAIN,GARDEN_MAIN,GARDEN_MUSHROOM,GARDEN_AQUARIUM};
        for(int index=0;index<4;++index) {
            auto& spec=profile.mPottedPlant[index];spec.InitializePottedPlant(seeds[index]);
            spec.mWhichZenGarden=gardens[index];spec.mPlantAge=index?PLANTAGE_FULL:PLANTAGE_SPROUT;
            spec.mX=index==1?2:1;spec.mY=index<2?1:0;
            spec.mLastNeedFulfilledTime=garden.mFrameTime;
        }
        for(const auto purchase:{STORE_ITEM_MUSHROOM_GARDEN,STORE_ITEM_AQUARIUM_GARDEN,STORE_ITEM_WHEEL_BARROW,STORE_ITEM_PHONOGRAPH})
            profile.mPurchases[purchase]=1;
        for(const auto purchase:{STORE_ITEM_FERTILIZER,STORE_ITEM_BUG_SPRAY,STORE_ITEM_CHOCOLATE})
            profile.mPurchases[purchase]=PURCHASE_COUNT_OFFSET+10;
        profile.mPurchases[STORE_ITEM_STINKY_THE_SNAIL]=1;
        profile.mStinkyPosX=400;profile.mStinkyPosY=300;
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
        Lawn::gameMode=GAMEMODE_LIMBO_ZEN_GARDEN;Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
        ScopedBoard board;
        try
        {
            board.InitLevel();board.StartLevel();
            Require(board.mBackground==BACKGROUND_GREENHOUSE&&!board.NeedSaveGame()&&garden.GetStinky(),
                "Garden did not initialize its background/snail or gained level-file persistence");
            int sequence=0;
            const auto update=[&](unsigned long long step) {
                Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;
                board.Update();Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
            };
            const auto advance=[&](unsigned long long duration) {
                unsigned long long elapsed=0;
                while(elapsed<duration) {
                    const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                    update(step);elapsed+=step;
                }
            };
            const auto findPlant=[&](int index) {
                Plant* plant=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    plant = &BoardState::plants[poolSlot];
                    if (plant->IsDead()) continue;
                    if(plant->Appearance().mPottedPlantIndex==index) return plant;
                }
                return static_cast<Plant*>(nullptr);
            };
            const auto setNeed=[&](int index,PottedPlantNeed need) {
                garden.RefreshTimeCache();auto& spec=profile.mPottedPlant[index];
                spec.mLastWateredTime=garden.mFrameTime-20;spec.mLastFertilizedTime=0;spec.mLastNeedFulfilledTime=0;
                spec.mPlantNeed=need;spec.mTimesFed=need==PLANTNEED_WATER?0:spec.mFeedingsPerGrow;
                Require(garden.GetPlantsNeed(&spec)==need,"Garden fixture did not establish its intended current need");
            };
            const auto feed=[&](int index,CursorType tool,int x=-1,int y=-1) {
                auto* target=findPlant(index);Require(target!=nullptr,"Garden feeding target is not instantiated");
                Plant* plant=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    plant = &BoardState::plants[poolSlot];
                    if (plant->IsDead()) continue;
                    plant->mHighlighted=false;
                }
                target->mHighlighted=true;
                garden.MouseDownWithTool(x<0?int(target->mX+40):x,y<0?int(target->mY+40):y,tool);
                GridItem* item=nullptr;unsigned int id=0;
                for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, item); ) if(item->mGridItemType==GRIDITEM_ZEN_TOOL) id=BoardState::gridItems.IndexOf(item);
                Require(id!=0,"Garden input did not create a real animated tool");
                const auto* toolItem=board.GridItemAtSlot(id);
                const auto* toolAnimation=Effects::ReanimationGet(toolItem->mGridItemReanimID);
                const int toolState=toolItem->mGridItemState;
                const int toolFrames=toolAnimation->mFrameCount;
                const float toolRate=toolAnimation->mAnimRate;
                const auto toolPeriod=toolAnimation->mPeriodNs;
                // Hash-locked 1073: tools are advanced by both Effects::UpdateAt
                // (0044854A) and GridItem (004518F3). These effective periods
                // also match the externally sampled retail process at 100Hz.
                struct ToolTiming { GridItemState state;int frames;float rate;long long period;int loops; };
                static constexpr ToolTiming retailTools[]{
                    {GRIDITEM_STATE_ZEN_TOOL_WATERING_CAN,17,40,425'000'000,1},
                    {GRIDITEM_STATE_ZEN_TOOL_GOLD_WATERING_CAN,17,16,1'062'500'000,1},
                    {GRIDITEM_STATE_ZEN_TOOL_FERTILIZER,31,40,775'000'000,1},
                    {GRIDITEM_STATE_ZEN_TOOL_BUG_SPRAY,26,60,433'333'333,1},
                    {GRIDITEM_STATE_ZEN_TOOL_PHONOGRAPH,37,40,924'999'999,2},
                };
                const ToolTiming* timing=nullptr;
                for(const auto& candidate:retailTools)if(candidate.state==toolState)timing=&candidate;
                Require(timing&&toolFrames==timing->frames&&toolRate==timing->rate&&
                    std::abs(toolPeriod-timing->period)<=64,"Garden tool lost 1073's double-update playback speed");
                const auto start=clocks.mVisualTimeNs;
                while(board.GridItemAtSlot(id)&&clocks.mVisualTimeNs-start<30'000'000'000LL)
                    update(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()]);
                Require(!board.GridItemAtSlot(id),"Garden tool animation never completed and released its item");
                const auto duration=clocks.mVisualTimeNs-start;
                const auto expected=timing->period*timing->loops;
                const auto maxStep=hz?1'000'000'000LL/hz:*std::max_element(jitter.begin(),jitter.end());
                Require(duration>=expected-128&&duration<=expected+2*maxStep+128,
                    "Garden tool completion does not match retail duration within update ordering");
                std::cout<<"Garden tool timing Hz="<<hz<<" cursor="<<int(tool)<<" state="<<toolState
                    <<" frames="<<toolFrames<<" rate="<<toolRate<<" periodNs="<<toolPeriod
                    <<" completionNs="<<(clocks.mVisualTimeNs-start)<<'\n';
            };
            Require(findPlant(0)&&findPlant(0)->mSeedType==SEED_SPROUT&&findPlant(1)&&!findPlant(2)&&!findPlant(3),
                "Garden instantiated the wrong visit's plants");
            setNeed(0,PLANTNEED_WATER);setNeed(1,PLANTNEED_WATER);
            feed(0,CURSOR_TYPE_WATERING_CAN);
            Require(profile.mPottedPlant[0].mTimesFed==1&&profile.mPottedPlant[1].mTimesFed==0,
                "Ordinary watering affected a neighboring plant or failed to water its target");
            for(const auto age:{PLANTAGE_SMALL,PLANTAGE_MEDIUM,PLANTAGE_FULL}) {
                setNeed(0,PLANTNEED_FERTILIZER);
                const int fertilizer=profile.mPurchases[STORE_ITEM_FERTILIZER];
                feed(0,CURSOR_TYPE_FERTILIZER);
                Require(profile.mPottedPlant[0].mPlantAge==age&&profile.mPurchases[STORE_ITEM_FERTILIZER]==fertilizer-1&&
                    findPlant(0)&&findPlant(0)->mSeedType==SEED_PEASHOOTER,
                    "Fertilizer did not advance one growth stage, preserve the plant record and charge one item");
            }
            profile.mPurchases[STORE_ITEM_GOLD_WATERINGCAN]=1;
            setNeed(0,PLANTNEED_WATER);setNeed(1,PLANTNEED_WATER);
            const int waterX=int((findPlant(0)->mX+findPlant(1)->mX)/2+40),waterY=int(findPlant(0)->mY+40);
            Require(board.IsPlantInGoldWateringCanRange(waterX,waterY,findPlant(0))&&board.IsPlantInGoldWateringCanRange(waterX,waterY,findPlant(1)),
                "Garden golden-can fixture does not cover both plants");
            board.mCursorObject->mCursorType = CURSOR_TYPE_WATERING_CAN;
            board.UpdatePointerHighlights(waterX, waterY);
            Require(findPlant(0)->mHighlighted && findPlant(1)->mHighlighted,
                "Golden watering can lost its area highlight");
            board.mCursorObject->mCursorType = CURSOR_TYPE_NORMAL;
            feed(0,CURSOR_TYPE_WATERING_CAN,waterX,waterY);
            Require(profile.mPottedPlant[0].mTimesFed==1&&profile.mPottedPlant[1].mTimesFed==1,"Golden watering did not feed both eligible plants");
            for(const auto need:{PLANTNEED_BUGSPRAY,PLANTNEED_PHONOGRAPH}) {
                setNeed(0,need);
                const int spray=profile.mPurchases[STORE_ITEM_BUG_SPRAY];
                feed(0,need==PLANTNEED_BUGSPRAY?CURSOR_TYPE_BUG_SPRAY:CURSOR_TYPE_PHONOGRAPH);
                Require(profile.mPottedPlant[0].mPlantNeed==PLANTNEED_NONE&&profile.mPottedPlant[0].mLastNeedFulfilledTime>0,
                    "Garden special need was not fulfilled after its tool completed");
                Require(profile.mPurchases[STORE_ITEM_BUG_SPRAY]==spray-(need==PLANTNEED_BUGSPRAY),"Garden spray/phonograph inventory charge changed");
            }
            auto* grown=findPlant(0);Plant* plant=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::plants.IsAllocated(poolSlot))
                    continue;
                plant = &BoardState::plants[poolSlot];
                if (plant->IsDead()) continue;
                plant->mHighlighted=false;
            }grown->mHighlighted=true;
            const int chocolate=profile.mPurchases[STORE_ITEM_CHOCOLATE];
            garden.MouseDownWithTool(grown->mX+40,grown->mY+40,CURSOR_TYPE_CHOCOLATE);
            Require(profile.mPurchases[STORE_ITEM_CHOCOLATE]==chocolate-1&&profile.mPottedPlant[0].mLastChocolateTime>0,
                "Garden chocolate did not charge and bind its wall-clock effect");
            garden.MovePlant(grown,2,2);
            Require(profile.mPottedPlant[0].mX==2&&profile.mPottedPlant[0].mY==2&&
                board.GetTopPlantAt(2,2,TOPPLANT_ONLY_NORMAL_POSITION)==grown,"Garden move did not update runtime buckets and persistent coordinates");
            garden.MouseDownWithTool(grown->mX+40,grown->mY+40,CURSOR_TYPE_WHEEELBARROW);
            Require(garden.GetPottedPlantInWheelbarrow()==&profile.mPottedPlant[0]&&!findPlant(0),"Wheelbarrow failed to remove the live plant while retaining its record");
            garden.GotoNextGarden();
            Require(garden.mGardenType==GARDEN_MUSHROOM&&board.mBackground==BACKGROUND_MUSHROOM_GARDEN&&
                findPlant(2)&&!findPlant(2)->mIsAsleep&&!findPlant(1)&&!garden.GetStinky(),"Mushroom garden did not restore the correct awake plant set");
            garden.GotoNextGarden();
            Require(garden.mGardenType==GARDEN_AQUARIUM&&board.mBackground==BACKGROUND_ZOMBIQUARIUM&&findPlant(3)&&!findPlant(2),
                "Aquarium garden did not restore its aquatic plant set");
            garden.MouseDownWithFullWheelBarrow(200,200);
            Require(garden.GetPottedPlantInWheelbarrow()==&profile.mPottedPlant[0]&&!findPlant(0),"Aquarium accepted a non-aquatic wheelbarrow plant");
            const int savedSnailX=profile.mStinkyPosX,savedSnailY=profile.mStinkyPosY;
            garden.GotoNextGarden();
            Require(garden.mGardenType==GARDEN_MAIN&&findPlant(1)&&garden.GetStinky()&&
                garden.GetStinky()->mPosX==savedSnailX&&garden.GetStinky()->mPosY==savedSnailY,"Returning to the main garden lost plants or the saved snail position");
            garden.MouseDownWithFullWheelBarrow(garden.GridToPixelX(2,2)+40,garden.GridToPixelY(2,2)+40);
            Require(!garden.GetPottedPlantInWheelbarrow()&&findPlant(0)&&profile.mPottedPlant[0].mWhichZenGarden==GARDEN_MAIN,
                "Wheelbarrow could not restore its plant to a free main-garden cell");
            auto* snail=garden.GetStinky();
            auto* snailAnimation=Effects::ReanimationGet(snail->mGridItemReanimID);
            std::unique_ptr<Image> snailTarget(App::ddInterface->mRenderInterface->CreateRenderImage(800,600));
            for(const auto state:{GRIDITEM_STINKY_TURNING_LEFT,GRIDITEM_STINKY_TURNING_RIGHT,
                GRIDITEM_STINKY_WALKING_LEFT,GRIDITEM_STINKY_WALKING_RIGHT,GRIDITEM_STINKY_SLEEPING})
            {
                Plant* highlighted=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::plants.IsAllocated(poolSlot))
                        continue;
                    highlighted = &BoardState::plants[poolSlot];
                    if (highlighted->IsDead()) continue;
                    highlighted->mHighlighted=false;
                }
                snail->mPosX=400;snail->mPosY=300;snail->mGoalX=450;snail->mGoalY=300;
                garden.mSnailTrail.count=0;
                if(state==GRIDITEM_STINKY_SLEEPING) garden.StinkyFinishFallingAsleep(snail,0ms);
                else {
                    snail->mGridItemState=state;
                    snailAnimation->PlayReanim(state==GRIDITEM_STINKY_TURNING_LEFT||state==GRIDITEM_STINKY_TURNING_RIGHT?
                        ReanimActions::Stinky::turn:ReanimActions::Stinky::anim_crawl,
                        state==GRIDITEM_STINKY_TURNING_LEFT||state==GRIDITEM_STINKY_TURNING_RIGHT?
                            REANIM_PLAY_ONCE_AND_HOLD:REANIM_LOOP,0ms,6.0f);
                }
                snail->mHighlighted=true;
                const int beforeChocolate=profile.mPurchases[STORE_ITEM_CHOCOLATE];
                garden.MouseDownWithTool(440,340,CURSOR_TYPE_CHOCOLATE);
                Require(profile.mPurchases[STORE_ITEM_CHOCOLATE]==beforeChocolate-1&&garden.IsStinkyHighOnChocolate(),
                    "Feeding Stinky did not charge one chocolate and activate its real-time effect");
                update(1'000'000);
                if(state==GRIDITEM_STINKY_TURNING_LEFT||state==GRIDITEM_STINKY_TURNING_RIGHT)
                    Require(snail->mPosX==400&&snail->mPosY==300,"Chocolate moved Stinky during its stationary turn");
                advance(2'000'000'000);
                // Drawing a historical trail pose must restore both halves of
                // the frame cursor, including its new integer remainder cache.
                const auto originalStart=snailAnimation->mStartTimeNs;
                const auto originalAge=snailAnimation->mFrameAgeNs;
                const auto originalFrame=snailAnimation->mCurrentFrame;
                garden.mSnailTrail.head=0;
                garden.mSnailTrail.count=2;
                garden.mSnailTrail.frames[1].mPosX=snail->mPosX-7;
                garden.mSnailTrail.frames[1].mPosY=snail->mPosY;
                garden.mSnailTrail.frames[1].mAnimClock=ReanimClock::Frame/3;
                {
                    GpuImageDrawScope destination(*App::ddInterface->mRenderInterface,snailTarget.get());
                    Graphics graphics(snailTarget.get());snail->DrawStinky(board, &graphics);
                }
                Require(snailAnimation->mStartTimeNs==originalStart&&
                    snailAnimation->mFrameAgeNs==originalAge&&
                    snailAnimation->mCurrentFrame==originalFrame,
                    "Stinky trail drawing changed the live animation clock/cache");
                Require(std::isfinite(snail->mPosX)&&std::isfinite(snail->mPosY),"Chocolate produced a non-finite Stinky position");
            }
            profile.SaveDetails();PlayerInfo loaded;loaded.mId=45;
            Require(loaded.LoadDetails()&&loaded.mNumPottedPlants==4&&loaded.mPottedPlant[0].mPlantAge==PLANTAGE_FULL&&
                loaded.mPottedPlant[0].mX==2&&loaded.mPottedPlant[0].mY==2&&loaded.mPottedPlant[0].mWhichZenGarden==GARDEN_MAIN,
                "Garden profile roundtrip lost growth, placement or its garden");
            garden.LeaveGarden();
            std::cout<<"Garden primary Hz="<<hz<<" growth=3 tools=7 gardens=3 wheelbarrow=1 reload=1\n";
        }
        catch(const std::exception& error) {
            allPassed=false;
            std::cerr<<"Garden failed Hz="<<hz<<" timeNs="<<board.mLevelTimeNs<<" message="<<error.what()<<'\n';
        }
    }
    for(const int height:{0,1,12,50,99})
    for(const int hz:{100,30,240,0})
    {
        std::cout<<"Tree begin height="<<height<<" Hz="<<hz<<'\n';
        Sexy::SRand(0x7EE00+height);Sexy::gLegacyTickPhaseNs=0;
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        PlayerInfo profile;ZenGarden garden;
        profile.mId=46;profile.mLevel=50;profile.mFinishedAdventure=1;
        profile.mChallengeRecords[GAMEMODE_TREE_OF_WISDOM]=height;
        profile.mPurchases[STORE_ITEM_TREE_FOOD]=PURCHASE_COUNT_OFFSET+3;
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::gameMode=GAMEMODE_TREE_OF_WISDOM;
        Lawn::gameScene=SCENE_LEVEL_INTRO;Lawn::boardResult=BOARDRESULT_NONE;
        ScopedBoard board;
        try
        {
            board.InitLevel();auto& challenge=*board.mChallenge;
            auto* tree=Effects::ReanimationGet(challenge.mReanimChallenge);
            Require(board.mBackground==BACKGROUND_TREEOFWISDOM&&!board.NeedSaveGame()&&
                tree->SamplePlayback().phaseNs==ReanimClock::SignedMulDiv(990,tree->mPeriodNs,1000),"Tree entry did not show its already-grown pose");
            int sequence=0;
            const auto update=[&](unsigned long long step) {
                Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;board.Update();Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
            };
            const auto advance=[&](unsigned long long duration) {
                unsigned long long elapsed=0;
                while(elapsed<duration) {
                    const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                    update(step);elapsed+=step;
                }
            };
            board.mDrawCount=0;advance(100'000'000);
            Require(board.mLevelTimeNs==0&&challenge.TreeOfWisdomGetSize()==height,"Tree intro advanced Board time or invented growth");
            Lawn::gameScene=SCENE_PLAYING;board.StartLevel();advance(100'000'000);
            const int inventory=profile.mPurchases[STORE_ITEM_TREE_FOOD];
            board.mCursorObject->mCursorType=CURSOR_TYPE_TREE_FOOD;
            challenge.TreeOfWisdomTool(380,340);
            Require(profile.mPurchases[STORE_ITEM_TREE_FOOD]==inventory-1&&!challenge.TreeOfWisdomCanFeed()&&challenge.TreeOfWisdomGetSize()==height,
                "Tree food click did not charge once and defer growth to animation completion");
            for(int frame=0;frame<(hz?hz:100)*30&&challenge.TreeOfWisdomGetSize()==height;++frame)
                update(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()]);
            Require(challenge.TreeOfWisdomGetSize()==height+1,"Tree food animation did not cause exactly one growth");
            advance(3'000'000'000);
            Require(challenge.TreeOfWisdomGetSize()==height+1&&profile.mPurchases[STORE_ITEM_TREE_FOOD]==inventory-1,
                "Tree continued growing or charged repeatedly after a single feeding");
            if(height==99) Require(profile.mEarnedAchievements[ToweringWisdom],"Tree reaching one hundred failed to grant its achievement");
            const auto pause=board.mLevelTimeNs;board.mPaused=true;advance(100'000'000);board.mPaused=false;
            Require(board.mLevelTimeNs==pause,"Tree pause advanced Board time");
            std::cout<<"Tree primary height="<<height<<" Hz="<<hz<<" grown="<<height+1<<" charged=1\n";
        }
        catch(const std::exception& error) {
            allPassed=false;
            std::cerr<<"Tree failed height="<<height<<" Hz="<<hz<<" timeNs="<<board.mLevelTimeNs<<" message="<<error.what()<<'\n';
        }
    }
    HighlightCapacityRuntime();
    Require(allPassed,"Garden/tree rules have failed cases; inspect scenario output");
    std::cout<<"PASS actual garden/tree rules: animated tools, growth, needs, movement, three-garden cycle, wheelbarrow, profile reload and one-shot tree feeding at four schedules\n";
}

// Retail 1073 MessageWidget/Challenge::UpdateSlotMachine timing, with real
// production text reanimations. Distinct Visual/Board clocks expose pause jumps.
void MessageTimingRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        Board* board=UI::board; PlayerInfo* player=Lawn::playerInfo;
        GameMode mode=Lawn::gameMode; GameScenes scene=Lawn::gameScene;
        unsigned long long step=Sexy::gUpdateIntervalNs;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {UI::board=board;Lawn::playerInfo=player;Lawn::gameMode=mode;Lawn::gameScene=scene;
            Sexy::gUpdateIntervalNs=step;auto& c=*Effects::animations;
            c.mVisualTimeNs=visual;c.mBattleTimeNs=battle;}
    } restore{};
    PlayerInfo profile;profile.mLevel=50;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::gameMode=GAMEMODE_MINIGAME_SLOT_MACHINE;Lawn::gameScene=SCENE_PLAYING;
    ScopedBoard board;UI::board=&board;board.mPaused=false;
    std::fill(std::begin(board.mHelpDisplayed),std::end(board.mHelpDisplayed),false);
    board.mSunMoney=50;board.mLevelTimeNs=19'000'000'000LL;clocks.mBattleTimeNs=board.mLevelTimeNs;
    clocks.mVisualTimeNs=200'000'000'000LL;
    for(int style=1;style<=int(MESSAGE_STYLE_ACHIEVEMENT);++style) {
        MessageWidget advice;advice.SetLabel("TEST",static_cast<MessageStyle>(style));
        const bool stay=style==MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY||style==MESSAGE_STYLE_TUTORIAL_LATER_STAY||style==MESSAGE_STYLE_HINT_STAY;
        const auto origin=style==MESSAGE_STYLE_HOUSE_NAME?clocks.mVisualTimeNs:std::int64_t(board.mLevelTimeNs);
        const auto duration=advice.mDisplayDurationNs;
        Require(duration>=2'500'000'000LL&&duration<=100'000'000'000LL,"Advice duration converted to nanoseconds more than once");
        Require((advice.mEndTimeNs==INT64_MAX)==stay,"Finite retail advice became indefinite");
        if(!stay) {advice.Update(origin+duration-1);Require(advice.IsBeingDisplayed(),"Advice expired early");
            advice.Update(origin+duration);Require(!advice.IsBeingDisplayed(),"Advice did not expire at retail deadline");}
    }
    auto& advice=*board.mAdvice;auto& challenge=*board.mChallenge;
    challenge.mChallengeState=STATECHALLENGE_NORMAL;
    challenge.UpdateSlotMachine();
    Require(board.mHelpIndex==ADVICE_SLOT_MACHINE_COLLECT_SUN,"Slot opening advice missing");
    for(int spin=0;spin<3;++spin) {
        board.mLevelTimeNs=advice.mEndTimeNs;advice.Update(board.mLevelTimeNs);challenge.UpdateSlotMachine();
        Require(std::string_view(advice.mLabel)==gStr.ADVICE_SLOT_MACHINE_SPIN_AGAIN,"Slot did not repeat Spin Again after finite advice");
        board.DisplayAdvice("Spin result",MESSAGE_STYLE_SLOT_MACHINE,ADVICE_NONE);
        Require(advice.mEndTimeNs==std::int64_t(board.mLevelTimeNs)+7'500'000'000LL,"Slot result duration differs from 1073");
    }
    advice.ClearLabel();
    for(const int hz:{30,60,100,240}) {
        const auto initialSize = clocks.Size();
        MessageWidget wave;const auto start=std::int64_t(board.mLevelTimeNs);
        wave.SetLabel(gStr.ADVICE_HUGE_WAVE,MESSAGE_STYLE_HUGE_WAVE);
        Require(wave.mEndTimeNs==start+7'500'000'000LL,"Huge-wave display duration differs from 1073");
        Require(wave.mSlideDurationNs==1'000'000'000LL+std::int64_t(std::strlen(wave.mLabel))*10'000'000LL,"Huge-wave slide window uses incorrect units");
        const auto step=1'000'000'000LL/hz;Sexy::gUpdateIntervalNs=step;
        const auto waveId = wave.mTextReanimID;
        auto* letter = Effects::ReanimationGet(waveId);
        Require(clocks.Size() == initialSize + 1 && !clocks.IsIndependent(*letter),
            "A huge-wave message must own one animation");
        board.mLevelTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;wave.Update(board.mLevelTimeNs);
        const auto before=letter->SamplePlayback().phaseNs;
        Require(before>0&&letter->IsAnimPlaying(ReanimActions::TextFadeOn::anim_enter),"Huge-wave entry animation did not advance");
        board.mPaused=true;clocks.mVisualTimeNs+=3'000'000'000LL;wave.Update(board.mLevelTimeNs);
        Require(letter->SamplePlayback().phaseNs==before,"Paused advice letters advanced with Visual time");
        board.mPaused=false;board.mLevelTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;wave.Update(board.mLevelTimeNs);
        Require(letter->SamplePlayback().phaseNs>before&&letter->mLoopCount==0,"Resuming advice skipped to the held last frame");
        const auto leave=start+7'500'000'000LL-wave.mSlideDurationNs;
        board.mLevelTimeNs=leave-1;wave.Update(board.mLevelTimeNs);
        board.mLevelTimeNs=leave+step-1;wave.Update(board.mLevelTimeNs);
        Require(letter->IsAnimPlaying(ReanimActions::TextFadeOn::anim_leave),"Huge-wave leave transition lost across a variable step");
        const auto letterId = wave.mTextReanimID;
        board.mLevelTimeNs=start+7'500'000'000LL;wave.Update(board.mLevelTimeNs);
        Require(!wave.IsBeingDisplayed() && wave.mTextReanimID == REANIMATIONID_NULL && !Effects::ReanimationTryToGet(letterId),
            "Expired wave retained its animation");
        Require(!Effects::ReanimationTryToGet(waveId), "Expired wave survived effect cleanup");
    }
    board.mLevelTimeNs = 0;
    advice.SetLabel(gStr.ADVICE_HUGE_WAVE, MESSAGE_STYLE_HUGE_WAVE);
    const auto previous = advice.mTextReanimID;
    advice.SetLabel("Next\nwave", MESSAGE_STYLE_HUGE_WAVE);
    board.mLevelTimeNs = advice.mEndTimeNs;
    advice.Update(board.mLevelTimeNs);
    const auto next = advice.mTextReanimID;
    auto* nextWave = Effects::ReanimationTryToGet(next);
    Require(ReanimationHolder::SlotOf(next) == ReanimationHolder::SlotOf(previous) &&
            next != previous && !Effects::ReanimationTryToGet(previous) &&
            nextWave && advice.IsBeingDisplayed() &&
            std::string_view(advice.mLabel) == "Next\nwave" &&
            nextWave->mStartTimeNs == static_cast<std::int64_t>(board.mLevelTimeNs),
        "Queued wave did not restart in the released animation slot");
    board.ClearAdviceImmediately();
    Require(!Effects::ReanimationTryToGet(next) && advice.mTextReanimID == REANIMATIONID_NULL,
        "Immediate clear retained the wave animation");
    std::cout<<"PASS retail message deadlines, repeated slot advice, huge-wave entry/leave and paused owner clock at 30/60/100/240Hz\n";
}

void IntroRulesRuntime(DecodeOnlySoundManager& sounds)
{
    MessageTimingRuntime();
    auto& clocks=*Effects::animations;
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        bool mute=Lawn::muteSoundsForCutscene;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            if (UI::board) Lawn::KillBoard();
            App::ProcessSafeDeleteList();
            Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;Lawn::dancerClockNs=counter;
            Lawn::muteSoundsForCutscene=mute;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    Require(!UI::board&&!UI::seedChooserScreen,"Intro fixture requires no prior live Board/chooser");
    bool allPassed=true;
    constexpr std::array<unsigned long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    for(const int hz:{100,30,240,0})
    {
        std::cout<<"Intro begin Hz="<<hz<<'\n';
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=47;profile.mLevel=1;profile.mFinishedAdventure=0;
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;Lawn::dancerClockNs=0;
        Sexy::SRand(0x1A7E0);Sexy::gLegacyTickPhaseNs=0;
        try
        {
            Lawn::PreNewGame(GAMEMODE_INTRO,false);
            auto* introBoard=UI::board;
            Require(introBoard&&introBoard->mBackground==BACKGROUND_3_POOL&&!introBoard->NeedSaveGame(),"Intro application entry did not create its pool demonstration");
            const auto hugeBefore=sounds.playbackRequests[Sexy::SOUND_HUGE_WAVE],sirenBefore=sounds.playbackRequests[Sexy::SOUND_SIREN];
            int sequence=0;
            unsigned long long elapsed=0;
            const auto update=[&](unsigned long long step) {
                Sexy::ApplySimulationStep(step);Sexy::BeginTimedUpdate();clocks.mVisualTimeNs+=step;
                auto* active=UI::board;
                {WidgetLifetimeHold hold(*active);active->mDrawCount=1;active->Update();}
                Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
                App::ProcessSafeDeleteList();
            };
            auto step=hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()];
            do {
                update(step);elapsed+=step;
                if(elapsed>=10'000'000ULL) break;
                step=hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()];
            } while(true);
            std::cout<<"Intro warmup Hz="<<hz<<" triggerElapsedNs="<<elapsed<<" boardNs="<<introBoard->mLevelTimeNs<<'\n';
            Require(introBoard->mLevelTimeNs==elapsed+1'000'000'000ULL,
                "Intro warmup simulated a target-FPS-dependent duration instead of its authored one second");
            Require(Sexy::gUpdateIntervalNs==step&&!introBoard->mCutScene->mPreUpdatingBoard&&BoardState::plants.Size()>0&&BoardState::zombies.Size()>0,
                "Intro warmup lost the caller step, guard or demonstration actors");
            const auto heldTime=introBoard->mLevelTimeNs;
            const auto heldCutscene=introBoard->mCutScene->mCutsceneTimeNs;
            introBoard->mPaused=true;update(step);introBoard->mPaused=false;
            Require(introBoard->mLevelTimeNs==heldTime&&introBoard->mCutScene->mCutsceneTimeNs==heldCutscene,
                "Paused intro advanced its demonstration or movie timeline");
            while(Lawn::gameMode==GAMEMODE_INTRO&&elapsed<14'000'000'000ULL) {
                const auto dt=hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()];update(dt);elapsed+=dt;
            }
            Require(Lawn::gameMode==GAMEMODE_ADVENTURE&&UI::board&&UI::board!=introBoard&&Lawn::gameScene==SCENE_LEVEL_INTRO&&
                UI::board->mLevel==1&&UI::board->mLevelTimeNs==0,"Intro did not hand off to a clean first Adventure Board");
            Require(elapsed>=13'890'000'000ULL&&elapsed<13'930'000'000ULL,"Intro movie end time changed with its schedule");
            Require(sounds.playbackRequests[Sexy::SOUND_HUGE_WAVE]==hugeBefore+1&&sounds.playbackRequests[Sexy::SOUND_SIREN]==sirenBefore+1&&
                !Lawn::muteSoundsForCutscene,"Intro audio events repeated, were missed or left Adventure muted");
            std::cout<<"Intro primary Hz="<<hz<<" warmupNs=1000000000 adventure=1 audio=1 elapsedNs="<<elapsed<<'\n';
        }
        catch(const std::exception& error) {
            allPassed=false;
            std::cerr<<"Intro failed Hz="<<hz<<" message="<<error.what()<<'\n';
        }
        Lawn::KillBoard();App::ProcessSafeDeleteList();
    }
    Require(allPassed,"Intro rules have failed cases; inspect per-schedule output");
    std::cout<<"PASS actual intro: fixed-duration warmup, paused clocks, movie events and application handoff at four schedules\n";
}

void ChallengeUnlockRulesRuntime()
{
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;
        GameScenes scene=Lawn::gameScene;
        bool unlock=App::unlockAllLevels;
        ~Restore(){Lawn::playerInfo=player;Lawn::gameScene=scene;App::unlockAllLevels=unlock;}
    } restore{};
    PlayerInfo profile;
    profile.mLevel=1;
    profile.mFinishedAdventure=0;
    Lawn::playerInfo=&profile;
    Lawn::gameScene=SCENE_LEVEL_INTRO; // The fixture does not start menu music.
    for(const bool unlock:{false,true,false})
    {
        App::unlockAllLevels=unlock;
        int locked=0;
        for(int page=0;page<MAX_CHALLANGE_PAGES;++page)
        {
            ChallengeScreen screen(static_cast<ChallengePage>(page));
            if(page==CHALLENGE_PAGE_CHALLENGE)
                Require(screen.ShowPageButtons()==unlock,"Limbo entrance must follow the settings override");
            for(int i=0;i<NUM_CHALLENGE_MODES;++i)
            {
                const auto& def=GetChallengeDefinition(i);
                if(def.mChallengeMode==GAMEMODE_CUSTOM_LEVEL)
                {
                    Require(!screen.mChallengeButtons[i]->mVisible&&screen.MoreTrophiesNeeded(i)>0,
                        "Unlock override exposed the unsupported custom-level placeholder");
                    screen.ButtonDepress(200+i);
                    Require(Lawn::gameScene==SCENE_LEVEL_INTRO,"Custom-level placeholder dispatched a game");
                    continue;
                }
                if(def.mPage!=page)continue;
                if(unlock)
                    Require(screen.MoreTrophiesNeeded(i)==0&&screen.AccomplishmentsNeeded(i)==0&&
                        !screen.mChallengeButtons[i]->mDisabled,"Unlock override left a playable level locked");
                else if(screen.MoreTrophiesNeeded(i)>0)++locked;
            }
        }
        if(!unlock)Require(locked>0,"Disabling the override did not restore profile-based locks");
        Require(profile.mLevel==1&&profile.mFinishedAdventure==0&&!profile.mHasUnlockedMinigames&&
            !profile.mHasUnlockedPuzzleMode&&!profile.mHasUnlockedSurvivalMode,"Unlock override changed player progress");
    }
    std::cout<<"PASS menu unlock override: all playable modes, Limbo, false/true/false, unchanged profile and blocked custom placeholder\n";
}

void ToolTipLayoutRuntime()
{
    struct TestFont final : _Font {
        int measures = 0;
        std::vector<std::pair<SexyString, int>> lines;
        int CharWidth(SexyChar) override { return 5; }
        int StringWidth(std::string_view text) override {
            ++measures;
            return int(text.size()) * 5;
        }
        void DrawString(Graphics*, int x, int, std::string_view text, const Color&, const Rect&) override {
            lines.emplace_back(text, x);
        }
        _Font* Duplicate() override { return new TestFont(*this); }
    } font;
    struct RestoreFonts {
        _Font *title = FONT_TINYBOLD, *body = FONT_PICO129;
        ~RestoreFonts() { FONT_TINYBOLD = title; FONT_PICO129 = body; }
    } restore;
    font.mAscent = 7;
    FONT_TINYBOLD = FONT_PICO129 = &font;
    Graphics g(nullptr);
    g.mClipRect = Rect(-10, -10, 1, 1); // Clip the background. The test font records every text call.
    ToolTipWidget tip;
    tip.Show(SexyString("line\n  two "), "A", "BC");
    const int measured = font.measures;
    tip.mX = 20;
    tip.Show("line\n  two ", "A", "BC");
    tip.Draw(&g);
    Require(measured > 0 && font.measures == measured && tip.mWidth == 30 && tip.mHeight == 40,
        "Moving or redrawing a tooltip repeated layout");
    Require(font.lines == decltype(font.lines){{"A",32},{"BC",30},{"line",25},{"two ",25}},
        "Tooltip slices, spacing or centered offsets changed");
    tip.Show("line\n  two ", "AB", "C");
    Require(font.measures > measured, "Tooltip ignored a changed boundary in identical combined text");
    tip.Hide();
    Require(!tip.mVisible && !tip.mWidth && !tip.mHeight, "Hidden tooltip retained active layout");
    const int hidden = font.measures;
    tip.Show("line\n  two ", "AB", "C");
    Require(font.measures > hidden, "Showing a dismissed tooltip reused stale layout");

    font.lines.clear();
    tip.Show("1\n2\n3\n4\n5\n6\n7");
    tip.Draw(&g);
    Require(font.lines.size() == 7 && font.lines.back().first == "7", "Extra tooltip lines were truncated");
    font.lines.clear();
    tip.Show("tail", SexyString(65536, 'a'));
    tip.Draw(&g);
    Require(font.lines.size() == 2 && font.lines.back().first == "tail", "Long tooltip byte offset wrapped");
    std::cout << "PASS tooltip layout reuse, visibility, text boundaries, centering and long labels\n";
}

void SelectorTrophyTouchRuntime()
{
    auto& manager=*App::widgetManager;
    struct Restore {
        WidgetManager& manager;
        PlayerInfo* player=Lawn::playerInfo;
        bool hover=manager.mMouseHoverEnabled;
        int x=manager.mLastMouseX,y=manager.mLastMouseY;
        unsigned int count=manager.mTouchCount;
        decltype(manager.mTouches) touches=manager.mTouches;
        ~Restore(){manager.mTouches=touches;manager.mTouchCount=count;manager.mMouseHoverEnabled=hover;
            manager.mLastMouseX=x;manager.mLastMouseY=y;Lawn::playerInfo=player;}
    } restore{manager};
    PlayerInfo profile;profile.mLevel=1;profile.mFinishedAdventure=5;
    for(auto& record:profile.mChallengeRecords)record=1000;
    Lawn::playerInfo=&profile;
    GameSelector selector;selector.Resize(-800,0,2400,600);selector.mHasTrophy=true;
    Require(Lawn::EarnedGoldTrophy(),"Trophy touch fixture needs a golden sunflower");
    manager.mMouseHoverEnabled=false;manager.mLastMouseX=90;manager.mLastMouseY=350;
    manager.mTouches={};manager.mTouchCount=0;
    selector.UpdateTooltip();Require(!selector.mToolTip->mVisible,"Stale mouse position triggered touch tooltip");
    selector.TouchBegan({7,890,350});selector.TouchEnded({7,890,350});
    selector.UpdateTooltip();Require(selector.mToolTip->mVisible,"Touch tap did not show the trophy tooltip");
    manager.mTouches={};manager.mTouchCount=0;
    selector.UpdateTooltip();Require(selector.mToolTip->mVisible,"Releasing a trophy tap hid the pinned tooltip");
    selector.TouchBegan({8,1000,350});
    selector.UpdateTooltip();Require(!selector.mToolTip->mVisible,"Tapping elsewhere did not dismiss the trophy tooltip");
    selector.TouchMoved({8,890,350});
    selector.UpdateTooltip();Require(!selector.mToolTip->mVisible,"Dragging into the trophy triggered the tooltip");
    manager.mTouches={};manager.mTouchCount=0;
    selector.UpdateTooltip();Require(!selector.mToolTip->mVisible,"Dismissed trophy tooltip reappeared after release");
    manager.mMouseHoverEnabled=true;
    selector.UpdateTooltip();Require(selector.mToolTip->mVisible,"Mouse trophy hover stopped working");
    Require(manager.mLastMouseX==90&&manager.mLastMouseY==350,"Touch trophy interaction changed mouse coordinates");
    std::cout<<"PASS selector trophy tooltip: tap-to-pin, release retention, outside dismissal, no drag-in, mouse coexistence and main-page offset\n";
}





// Opt-in local proof: the public repository does not contain artwork.
void RetiredAlphaPngsRuntime()
{
    const char* list=std::getenv("PVZ_ALPHA_COMPARISON_LIST");
    if(!list)return;
    std::ifstream input(list);Require(bool(input),"Missing alpha comparison list");
    unsigned count=0;std::string line;
    while(std::getline(input,line))
    {
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.empty())continue;
        const auto first=line.find('\t'),last=line.rfind('\t');
        Require(first!=std::string::npos&&last>first,"Invalid alpha comparison row");
        std::unique_ptr<ImageLib::Image> actual(ImageLib::GetImage(line.substr(0,first),false));
        std::unique_ptr<ImageLib::Image> expected(ImageLib::GetImage(line.substr(last+1),false));
        Require(actual&&expected&&actual->mWidth==expected->mWidth&&actual->mHeight==expected->mHeight,
            ("Retired-alpha PNG dimensions changed: "+line.substr(0,first)).c_str());
        Require(std::equal(actual->mBits,actual->mBits+actual->mWidth*actual->mHeight,expected->mBits),
            ("Retired-alpha PNG differs from native RGBA baseline: "+line.substr(0,first)).c_str());
        ++count;
    }
    Require(count>0,"Empty alpha comparison list");
    std::cout<<"PASS "<<count<<" retired-alpha PNG recipes: native decoder RGBA exactly preserved\n";
}

void StoreCarBakingRuntime()
{
    const char* reference=std::getenv("PVZ_STORE_BAKING_REFERENCE");
    if(!reference)return;
    const auto original=[&](const char* name,const char* mask=nullptr) {
        std::unique_ptr<ImageLib::Image> decoded(ImageLib::GetImage((std::filesystem::path(reference)/name).string(),false));
        Require(decoded&&decoded->mBits,"Missing original Store baking image");
        if(mask){
            std::unique_ptr<ImageLib::Image> alpha(ImageLib::GetImage((std::filesystem::path(reference)/mask).string(),false));
            Require(alpha&&alpha->mWidth==decoded->mWidth&&alpha->mHeight==decoded->mHeight,"Store alpha dimensions differ");
            for(int i=0;i<decoded->mWidth*decoded->mHeight;++i)
                decoded->mBits[i]=(decoded->mBits[i]&0xffffffu)|((alpha->mBits[i]&255u)<<24);
        }
        ImageLib::FixTransparentEdges(*decoded);
        auto result=std::make_unique<Image>();result->SetBits(decoded->mBits,decoded->mWidth,decoded->mHeight);return result;
    };
    auto car=original("Store_Car.png","store_car_.png"),closed=original("Store_CarClosed.png","store_carclosed_.png"),hatch=original("Store_HatchbackOpen.png");
    auto& renderer=*App::ddInterface->mRenderInterface;
    for(bool open:{false,true})for(bool night:{false,true}){
        std::unique_ptr<Image> actual(renderer.CreateRenderImage(1100,600)),expected(renderer.CreateRenderImage(1100,600));
        for(bool old:{false,true}){
            GpuImageDrawScope scope(renderer,old?expected.get():actual.get());Graphics g(old?expected.get():actual.get());
            g.mColor=Color(35,60,45);g.FillRect(0,0,1100,600);
            if(old){g.DrawImage(open?car.get():closed.get(),196,138);if(open)g.DrawImage(hatch.get(),299,0);}
            else g.DrawImage(open?IMAGE_STORE_CAR:IMAGE_STORE_CARCLOSED,196,open?0:138);
            if(night){g.DrawImage(IMAGE_STORE_CAR_NIGHT,688,193);if(!open)g.DrawImage(IMAGE_STORE_CARCLOSED_NIGHT,337,187);}
        }
        renderer.Flush();const auto a=renderer.ReadImagePixels(*actual),b=renderer.ReadImagePixels(*expected);int maxError=0;
        for(size_t i=0;i<a.pixels.size();++i)for(int shift:{0,8,16,24})
            maxError=std::max(maxError,std::abs(int((a.pixels[i]>>shift)&255)-int((b.pixels[i]>>shift)&255)));
        Require(maxError<=3,("Baked Store car differs from original layers: "+std::to_string(maxError)).c_str());
        std::cout<<"PASS Store car baked open="<<open<<" night="<<night<<" maximum RGBA error="<<maxError<<'\n';
    }
}

// Local reference PNGs are intentionally absent from the public source tree.

void StandardDialogBakingRuntime()
{
    CommonUIAtlas::Load();
    struct FreeUI {~FreeUI(){CommonUIAtlas::Free();}} freeUI;
    Require(CommonUIAtlas::HasBakedDialogs,"Standard dialog bodies were not baked");
    auto& renderer=*App::ddInterface->mRenderInterface;
    using S=CommonUIAtlas::Sprite;
    const auto original=[&](Graphics* g,int width,int height,bool tall) {
        const TextureSource texture{CommonUIAtlas::Texture,0};
        const auto image=[](S id)->const TextureRegion& {return CommonUIAtlas::Images[size_t(id)];};
        const int columns=(width-227)/93;
        const int rows=(height-DIALOG_HEADER_OFFSET-97-(tall?148:112))/54;
        const auto row=[&](S left,S middle,S right,int y) {
            DrawAtlasImage(g,texture,image(left),0,y);
            for(int x=0;x<columns;++x) DrawAtlasImage(g,texture,image(middle),107+x*93,y);
            DrawAtlasImage(g,texture,image(right),107+columns*93,y);
        };
        row(S::DIALOG_TOPLEFT,S::DIALOG_TOPMIDDLE,S::DIALOG_TOPRIGHT,DIALOG_HEADER_OFFSET);
        for(int y=0;y<rows;++y)
            row(S::DIALOG_CENTERLEFT,S::DIALOG_CENTERMIDDLE,S::DIALOG_CENTERRIGHT,DIALOG_HEADER_OFFSET+97+y*54);
        row(tall?S::DIALOG_BIGBOTTOMLEFT:S::DIALOG_BOTTOMLEFT,
            tall?S::DIALOG_BIGBOTTOMMIDDLE:S::DIALOG_BOTTOMMIDDLE,
            tall?S::DIALOG_BIGBOTTOMRIGHT:S::DIALOG_BOTTOMRIGHT,DIALOG_HEADER_OFFSET+97+rows*54);
        const auto& header=image(S::DIALOG_HEADER);
        DrawAtlasImage(g,texture,header,(width-header.mWidth)/2-5,0);
    };
    for(const bool tall:{false,true})for(const int width:{320,506,692})
    for(const int rows:(width==320?std::vector<int>{0,1}:std::vector<int>{3})) {
        LawnDialog dialog(DIALOG_PAUSED,true,"","","",Dialog::BUTTONS_YES_NO);
        dialog.mTallBottom=tall;
        const int height=DIALOG_HEADER_OFFSET+97+rows*54+(tall?148:112);
        dialog.Resize(0,0,width,height);
        const auto yes=dialog.mYesButton->GetRect(),no=dialog.mNoButton->GetRect();
        std::unique_ptr<Image> actual(renderer.CreateRenderImage(width,height+4));
        std::unique_ptr<Image> expected(renderer.CreateRenderImage(width,height+4));
        {GpuImageDrawScope scope(renderer,actual.get());Graphics g(actual.get());g.mColor=Color(32,56,64);g.FillRect(0,0,width,height+4);dialog.Draw(&g);}
        {GpuImageDrawScope scope(renderer,expected.get());Graphics g(expected.get());g.mColor=Color(32,56,64);g.FillRect(0,0,width,height+4);original(&g,width,height,tall);}
        renderer.Flush();const auto pixels=renderer.ReadImagePixels(*actual),reference=renderer.ReadImagePixels(*expected);
        const auto compare=[&](Rect area) {
            for(int y=area.mY;y<area.mY+area.mHeight;++y)for(int x=area.mX;x<area.mX+area.mWidth;++x)
                for(int shift:{0,8,16,24})
                    Require(std::abs(int((pixels.pixels[y*width+x]>>shift)&255)-int((reference.pixels[y*width+x]>>shift)&255))<=1,
                        "Baked dialog changed original corner/header/footer pixels");
        };
        if(width==320) compare(Rect(0,0,width,height+4));
        else {
            compare(Rect(0,0,107,142));compare(Rect(width-120,45,120,97));
            compare(Rect(0,height-(tall?148:112),107,(tall?148:112)+2));
            compare(Rect(width-120,height-(tall?148:112),120,(tall?148:112)+2));
        }
        Require(dialog.mYesButton->GetRect()==yes && dialog.mNoButton->GetRect()==no,"Baking moved dialog buttons");
        Require(ImageLib::WritePNGImage(std::string("dialog-baked-")+(tall?"tall-":"normal-")+std::to_string(width)+(rows==0?"-minimum":"")+".png",width,height+4,pixels.pixels),"Cannot save baked dialog proof");
        std::cout<<"PASS baked dialog tall="<<tall<<" width="<<width<<" rows="<<rows<<" body quads "<<((width-227)/93+2)*(rows+2)<<" -> "<<(rows==0?6:9)<<"; original corners, footer and buttons retained\n";
        if(rows==0) continue;
        dialog.mDialogHeader="Choose a user";
        dialog.mDialogLines="A longer message can wrap onto several lines. The original button layout and footer must remain separate from the baked background.";
        {GpuImageDrawScope scope(renderer,actual.get());Graphics g(actual.get());g.mColor=Color(32,56,64);g.FillRect(0,0,width,height+4);dialog.Draw(&g);
            for(auto* button:{dialog.mYesButton,dialog.mNoButton}) {
                Graphics child(g);child.Translate(button->mX,button->mY);button->Draw(&child);
            }
        }
        renderer.Flush();const auto message=renderer.ReadImagePixels(*actual);
        Require(ImageLib::WritePNGImage(std::string("dialog-message-")+(tall?"tall-":"normal-")+std::to_string(width)+".png",width,height+4,message.pixels),"Cannot save wrapped dialog proof");
    }
}

void AlmanacRulesRuntime(bool clockOnly=false)
{
    LoadSceneAtlases();
    struct FreeAlmanacUI {~FreeAlmanacUI(){FreeSceneAtlases();}} freeAlmanacUI;
    auto& clocks=*Effects::animations;
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        Rect bounds=App::screenBounds;
        Rect mouseBounds=App::widgetManager->mMouseDestRect;
        std::uint64_t counter=Lawn::dancerClockNs;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::KillAlmanacDialog();
            if (UI::board) Lawn::KillBoard();
            App::ProcessSafeDeleteList();
            Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;App::screenBounds=bounds;App::widgetManager->mMouseDestRect=mouseBounds;
            Lawn::dancerClockNs=counter;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    Require(!UI::board&&!App::GetDialog(DIALOG_ALMANAC),"Almanac fixture requires an empty application route");
    Lawn::reanimatorCache->PrebuildCacheFrames();
    // The focused fixture skips the game's full atlas preload. The foot shadow
    // belongs to the credits atlas, independent of the zombie preview.
    ReanimatorEnsureDefinitionLoaded(static_cast<ReanimationType>(ReanimSprites::PlantShadow.definition), false);
    Require(ReanimSprites::PlantShadow.Texture().mTexture != nullptr, "Missing Almanac shadow atlas");
    bool allPassed=true;
    constexpr std::array<unsigned long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    for(const bool inLevel:{false,true})
    for(const int width:{800,1400})
    for(const int hz:{100,30,240,0})
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=48;profile.mLevel=31;profile.mFinishedAdventure=2;
        std::fill(std::begin(profile.mPurchases),std::end(profile.mPurchases),1);
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_MENU;
        App::screenBounds=Rect((800-width)/2,0,width,600);
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;
        Sexy::SRand(0xA1AA0);Sexy::gLegacyTickPhaseNs=0;
        auto& render=*App::ddInterface->mRenderInterface;
        struct Target {Image* image;~Target(){delete image;}} target{render.CreateRenderImage(width,600)};
        try
        {
            std::cout<<"Almanac begin level="<<inLevel<<" width="<<width<<" Hz="<<hz<<'\n';
            if(inLevel)
            {
                Lawn::PreNewGame(GAMEMODE_ADVENTURE,false);
                UI::board->RemoveCutsceneZombies();Lawn::StartPlaying();
                UI::board->NewPlant(0,0,SEED_PEASHOOTER,SEED_NONE);
            }
            const auto initialAnimations=clocks.Size();
            auto* dialog=UI::DoAlmanacDialog();
            Require(dialog&&dialog->mPlant&&dialog->mZombie,"Almanac index did not create both previews");
            Require(clocks.Size()==initialAnimations+2 &&
                    !clocks.IsIndependent(*Effects::ReanimationGet(dialog->mPlant->mBodyReanimID)) &&
                    !clocks.IsIndependent(*Effects::ReanimationGet(dialog->mZombie->mBodyReanimID)),
                    "Almanac must own both index animations");
            const auto battle=UI::board?UI::board->mLevelTimeNs:0;
            Reanimation* retained=nullptr;
            if(inLevel) {
                Plant* first=nullptr;
                for (unsigned slot = 0; slot < BoardState::plants.AllocationEnd(); ++slot)
                {
                    if (!BoardState::plants.IsAllocated(slot))
                        continue;
                    if (BoardState::plants[slot].IsDead()) continue;
                    first = &BoardState::plants[slot];
                    break;
                }
                Require(first,"Almanac fixture has no retained battle plant");
                retained=Effects::ReanimationGet(first->BodyReanimID());
            }
            const auto retainedPhase=retained?retained->SamplePlayback().phaseNs:0;
            const auto retainedIndependent=retained && clocks.IsIndependent(*retained);
            const auto start=clocks.mVisualTimeNs;
            const auto indexPhase=Effects::ReanimationGet(dialog->mPlant->mBodyReanimID)->SamplePlayback().phaseNs;
            int sequence=0;
            const auto advance=[&](unsigned long long duration) {
                unsigned long long elapsed=0;
                while(elapsed<duration) {
                    const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],duration-elapsed);
                    Sexy::ApplySimulationStep(step);Lawn::UpdateFrames();
                    elapsed+=step;
                }
            };
            const auto capture=[&]() {
                {GpuImageDrawScope scope(render,target.image);Graphics graphics(target.image);
                 graphics.mColor=Color::Black;graphics.FillRect(0,0,width,600);
                 graphics.Translate(dialog->mX-App::screenBounds.mX,dialog->mY-App::screenBounds.mY);
                 dialog->Draw(&graphics);}
                render.Flush();return render.ReadImagePixels(*target.image).pixels;
            };
            if(!inLevel&&width==800&&hz==100) {
                auto& zombie=*dialog->mZombie;
                const auto index=[&](bool reference,bool shadow) {
                    {GpuImageDrawScope scope(render,target.image);Graphics graphics(target.image);
                     graphics.mColor=Color::Black;graphics.FillRect(0,0,width,600);
                     const auto id=zombie.mBodyReanimID;
                     if(reference) zombie.mBodyReanimID=REANIMATIONID_NULL;
                     dialog->DrawIndex(&graphics);
                     zombie.mBodyReanimID=id;
                     if(reference) zombie.Draw(graphics,ALMANAC_INDEXZOMBIE_POSITION_X,ALMANAC_INDEXZOMBIE_POSITION_Y,shadow);}
                    render.Flush();return render.ReadImagePixels(*target.image).pixels;
                };
                const auto actual=index(false,true),expected=index(true,true),missing=index(true,false);
                Require(actual==expected&&actual!=missing,"Almanac index zombie did not draw its independent foot shadow");
                Require(ImageLib::WritePNGImage("almanac-index-shadow.png",width,600,actual),"Cannot write Almanac shadow proof");
                std::cout<<"PASS Almanac index: zombie body over original independent foot shadow\n";
            }
            advance(200'000'000);
            Require(clocks.mVisualTimeNs==start+200'000'000&&
                Effects::ReanimationGet(dialog->mPlant->mBodyReanimID)->SamplePlayback().phaseNs!=indexPhase,
                "Actual Almanac index did not animate while its owning battle was paused");
            if(inLevel) Require(UI::board->mPaused&&UI::board->mLevelTimeNs==battle,"Almanac advanced the paused battle");
            if(clockOnly && !inLevel && width==800 && hz==100) {
                for(const auto seed:{SEED_PEASHOOTER,SEED_LILYPAD,SEED_SEASHROOM,SEED_TANGLEKELP,SEED_CATTAIL,SEED_SUNFLOWER}) {
                    dialog->ShowPlant(seed);const auto before=Lawn::poolEffect->mSampleTimeNs;
                    advance(20'000'000);
                    const bool water=seed==SEED_LILYPAD||seed==SEED_SEASHROOM||seed==SEED_TANGLEKELP||seed==SEED_CATTAIL;
                    Require(water ? Lawn::poolEffect->mSampleTimeNs>before : Lawn::poolEffect->mSampleTimeNs==before,
                        "Almanac caustics updated without a water preview or missed a water preview");
                }
                dialog->ShowZombie(ZOMBIE_SNORKEL);const auto before=Lawn::poolEffect->mSampleTimeNs;advance(20'000'000);
                Require(Lawn::poolEffect->mSampleTimeNs==before,"Zombie Almanac page queued unused water compute");
                dialog->SetPage(ALMANAC_PAGE_INDEX);advance(20'000'000);
                Require(Lawn::poolEffect->mSampleTimeNs==before,"Almanac index queued unused water compute");
                std::cout<<"PASS Almanac caustics demand: four aquatic plants, dry plants, zombie and index pages\n";
            }
            if (!inLevel && hz==100) {
                dialog->SetPage(ALMANAC_PAGE_PLANTS);
                for (auto seed:{SEED_LILYPAD,SEED_TANGLEKELP,SEED_CATTAIL,SEED_SEASHROOM}) {
                    int x,y;dialog->GetSeedPosition(seed,x,y);dialog->MouseDown(x+5,y+5,1);
                    const auto waterPixels=capture();
                    Require(ImageLib::WritePNGImage("almanac-water-"+std::to_string(int(seed))+"-"+std::to_string(width)+".png",width,600,waterPixels),"Cannot write aquatic Almanac proof");
                    int blue=0;
                    for(int yy=155;yy<240;++yy)for(int xx=530;xx<545;++xx) {
                        const auto pixel=waterPixels[yy*width+xx+(width-800)/2];
                        const int red=(pixel>>16)&255,green=(pixel>>8)&255,channelBlue=pixel&255;
                        blue+=channelBlue>red+15 && green>red+15;
                    }
                    Require(blue>15*85/2,"Aquatic Almanac background has no blue water (white map opening)");
                    int white=0;
                    for(int yy=131;yy<139;++yy)for(int xx=535;xx<705;++xx) {
                        const auto pixel=waterPixels[yy*width+xx+(width-800)/2];
                        const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
                        white+=std::min({r,g,b})>225 && std::max({r,g,b})-std::min({r,g,b})<8;
                    }
                    Require(white<170,"Aquatic Almanac retained the white strip above its water surface");
                }
            }
            if(!clockOnly) {
            dialog->SetPage(ALMANAC_PAGE_PLANTS);
            for(int seed=0;seed<NUM_ALMANAC_SEEDS;++seed)
            {
                int x,y;dialog->GetSeedPosition(static_cast<SeedType>(seed),x,y);
                Require(dialog->SeedHitTest(x+5,y+5)==seed,"Unlocked Almanac plant icon is not selectable");
                dialog->MouseDown(x+5,y+5,1);
                Require(dialog->mSelectedSeed==seed&&dialog->mPlant&&dialog->mPlant->mSeedType==seed&&!dialog->mZombie,
                    "Almanac plant click selected a wrong or Board-owned preview");
                advance(200'000'000);
                const auto withPreview=capture();
                auto& id=dialog->mPlant->mBodyReanimID;
                const auto active=std::exchange(id,REANIMATIONID_NULL);
                const auto withoutPreview=capture();
                id=active;
                Require(withPreview!=withoutPreview,"Almanac plant preview produced no visible pixels");
                std::cout<<"Almanac plant level="<<inLevel<<" width="<<width<<" Hz="<<hz<<" seed="<<seed<<" visible=1\n";
            }
            dialog->SetPage(ALMANAC_PAGE_ZOMBIES);
            for(int type=0;type<NUM_ALMANAC_ZOMBIES;++type)
            {
                const auto zombieType=static_cast<ZombieType>(type);
                int x,y;dialog->GetZombiePosition(zombieType,x,y);
                Require(dialog->ZombieHitTest(x+5,y+5)==type,"Unlocked Almanac zombie icon is not selectable");
                dialog->MouseDown(x+5,y+5,1);
                Require(dialog->mSelectedZombie==type&&dialog->mZombie&&dialog->mZombie->mZombieType==type&&!dialog->mPlant,
                    "Almanac zombie click selected a wrong or Board-owned preview");
                advance(200'000'000);
                const auto withPreview=capture();
                auto& id=dialog->mZombie->mBodyReanimID;
                const auto active=std::exchange(id,REANIMATIONID_NULL);
                const auto withoutPreview=capture();
                id=active;
                Require(withPreview!=withoutPreview,"Almanac zombie preview produced no visible pixels");
                std::cout<<"Almanac zombie level="<<inLevel<<" width="<<width<<" Hz="<<hz<<" type="<<type<<" visible=1\n";
            }
            }
            dialog->SetPage(ALMANAC_PAGE_INDEX);advance(100'000'000);capture();
            if(inLevel) Require(retained->SamplePlayback().phaseNs==retainedPhase&&UI::board->mLevelTimeNs==battle,
                "Almanac UI time advanced the retained battle plant");
            UI::KillAlmanacDialog();App::ProcessSafeDeleteList();
            Require(!App::GetDialog(DIALOG_ALMANAC),"Almanac close retained its dialog");
            Require(clocks.Size()==initialAnimations,"Almanac leaked animations across page changes");
            Require(!Lawn::plantDemos.Size() && !Lawn::zombieDemos.Size(),
                "Almanac retained a demo slot after closing");
            if(inLevel) Require(!UI::board->mPaused&&UI::board->mLevelTimeNs==battle,"Almanac close changed the paused battle time or failed to resume it");
            if(inLevel) {
                const auto expected=retained->SamplePlaybackAt(static_cast<std::int64_t>(battle)+7'891'011).phaseNs;
                Sexy::ApplySimulationStep(7'891'011);Lawn::UpdateFrames();
                std::cout<<"Almanac resume width="<<width<<" Hz="<<hz<<" independentAtBirth="<<retainedIndependent
                    <<" independent="<<clocks.IsIndependent(*retained)
                    <<" battle="<<UI::board->mLevelTimeNs<<" expectedPhase="<<expected<<" actualPhase="<<retained->SamplePlayback().phaseNs<<'\n';
                Require(UI::board->mLevelTimeNs==battle+7'891'011&&retained->SamplePlayback().phaseNs==expected,
                    "Closing Almanac did not resume with exactly one battle animation step");
            }
            if(clockOnly) std::cout<<"Almanac clock level="<<inLevel<<" width="<<width<<" Hz="<<hz<<" closed=1\n";
            else std::cout<<"Almanac primary level="<<inLevel<<" width="<<width<<" Hz="<<hz<<" plants=49 zombies=26 closed=1\n";
        }
        catch(const std::exception& error) {
            allPassed=false;std::cerr<<"Almanac failed level="<<inLevel<<" width="<<width<<" Hz="<<hz<<" message="<<error.what()<<'\n';
        }
        UI::KillAlmanacDialog();Lawn::KillBoard();App::ProcessSafeDeleteList();
    }
    Require(allPassed,"Almanac rules have failed cases; inspect per-case output");
    if(clockOnly) std::cout<<"PASS actual Almanac clocks: index animation, paused battle and exact resume at two widths/four schedules\n";
    else std::cout<<"PASS actual Almanac: all49 plants/all26 zombies, icon input, visible previews, menu/paused-battle clocks and close at two widths/four schedules\n";
}

// Cross the same event on either side of a frame boundary. The visual clock
// deliberately has a different origin from the battle clock.
void ScheduledBirthRuntime()
{
    auto& clocks = *Effects::animations;
    constexpr std::int64_t visualOffset = 12'345'678'901;
    constexpr std::array<std::uint64_t, 6> jitter{4'123'456, 26'000'001, 9'345'678, 51'000'003, 2'100'100, 7'321'099};
    Lawn::gameScene = SCENE_PLAYING;
    const auto initialize = [&](Board& board) {
        board.mLevel = 31;
        board.mCurrentWave = 6;
        board.mNumWaves = 20;
        // ScopedBoard skips InitLevel. Supply its economy and row state so a
        // preceding fixture cannot trigger an award or suppress a loot roll.
        board.mSunMoney = 50;
        board.mNumSunsFallen = 0;
        board.mTotalSpawnedWaves = 0;
        board.mLastBungeeWave = 0;
        board.mSeedBank->mNumPackets = 0;
        board.mBackground = BACKGROUND_1_DAY;
        board.mLevelTimeNs = clocks.mBattleTimeNs = 0;
        clocks.mVisualTimeNs = visualOffset;
        for (int row = 0; row < MAX_GRID_SIZE_Y; ++row)
        {
            board.mPlantRow[row] = row == 5 ? PLANTROW_DIRT : PLANTROW_NORMAL;
            board.mRowPickingArray[row] = {};
            board.mRowPickingArray[row].mItem = row;
            board.mWaveRowGotLawnMowered[row] = -100;
            board.mIceMinX[row] = BOARD_ICE_START;
            board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);
        }
        Sexy::SRand(0x5173);
    };
    constexpr std::int64_t deadline = 123'456'789;
    for (const int hz : {100, 30, 60, 144, 240, 0})
    {
        const auto run = [&](Board& board, std::uint64_t endNs, auto&& update) {
            for (unsigned i = 0; board.mLevelTimeNs < endNs; ++i)
            {
                const auto interval = hz ? 1'000'000'000ULL / hz : jitter[i % jitter.size()];
                const auto delta = std::min<std::uint64_t>(interval, endNs - board.mLevelTimeNs);
                Sexy::ApplySimulationStep(delta);
                board.mLevelTimeNs += delta;
                clocks.mBattleTimeNs = board.mLevelTimeNs;
                clocks.mVisualTimeNs = visualOffset + clocks.mBattleTimeNs;
                update(delta);
            }
        };
        {
            ScopedBoard board;
            initialize(board);
            auto* plant = board.NewPlant(1, 2, SEED_PEASHOOTER, SEED_NONE);
            const auto drawnNs = plant->NextLaunchTimeNs();
            Require(drawnNs % Sexy::LegacyTickDurationNs != 0, "Fixture needs a fractional draw");
            auto* target = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
            target->Visuals().mX = 670;
            target->mRootBindingGeneration = 0;
            plant->Ability().mLaunchPeriodNs = 100'000'000'000;
            run(board, drawnNs + 400'000'000, [&](auto delta) { board.UpdateGameObjects(delta); });
            Require(BoardState::projectiles.Size() == 1 &&
                BoardState::projectiles[0].mCreationTimeNs == drawnNs + 340'000'000,
                "Pea lost the nanosecond remainder of the random launch time");
        }
        {
            ScopedBoard board;
            initialize(board);
            auto* shooter = board.AddZombieInRow(ZOMBIE_GATLING_HEAD, 2, 0);
            shooter->mPhaseCounter.mEndNs = deadline + 1'500'000'000;
            run(board, deadline + 2'590'000'000, [&](auto) { shooter->UpdateZombieGatlingHead(clocks.mBattleTimeNs); });
            constexpr std::array<int, 6> offsets{82, 99, 115, 132, 232, 249};
            Require(BoardState::projectiles.Size() == offsets.size() &&
                    shooter->mPhaseCounter.mEndNs == deadline + 3'000'000'000,
                "Zombie volleys drifted with step length");
            for (unsigned i = 0; i < offsets.size(); ++i)
                Require(BoardState::projectiles[i].mCreationTimeNs == deadline + Sexy::TicksToNs(offsets[i]),
                    "Zombie pea timestamp missed its deadline");
        }
        {
            ScopedBoard board;
            initialize(board);
            auto* plant = board.NewPlant(1, 2, SEED_GATLINGPEA, SEED_NONE);
            auto* target = board.AddZombieInRow(ZOMBIE_NORMAL, 2, 0);
            target->Visuals().mX = 670;
            target->mRootBindingGeneration = 0;
            plant->NextLaunchTimeNs() = deadline;
            plant->Ability().mLaunchPeriodNs = 100'000'000'000;
            run(board, deadline + 900'000'000, [&](auto delta) { board.UpdateGameObjects(delta); });
            constexpr std::array<int, 4> offsets{32, 49, 65, 82};
            Require(BoardState::projectiles.Size() == offsets.size(), "Gatling volley lost a shot");
            for (unsigned i = 0; i < offsets.size(); ++i)
                Require(BoardState::projectiles[i].mCreationTimeNs == deadline + Sexy::TicksToNs(offsets[i]),
                    "Gatling shot inherited the polling timestamp");
        }
        {
            ScopedBoard board;
            initialize(board);
            int index = 0;
            for (const auto type : {SEED_SUNFLOWER, SEED_TWINSUNFLOWER, SEED_SUNSHROOM, SEED_MARIGOLD})
            {
                auto* plant = board.NewPlant(index++, 2, type, SEED_NONE);
                plant->mIsAsleep = false;
                plant->NextLaunchTimeNs() = deadline;
            }
            run(board, 320'000'000, [&](auto delta) { board.UpdateGameObjects(delta); });
            Require(BoardState::pickups.Size() == 5, "Production lost a sun or coin");
            for (unsigned i = 0; i < BoardState::pickups.Size(); ++i)
            {
                const auto& item = BoardState::pickups[i];
                Require(item.mBirthTimeNs == deadline, "Production used the wrong clock or timestamp");
            }
        }
        for (const bool rain : {false, true})
        {
            Lawn::gameMode = rain ? GAMEMODE_MINIGAME_RAINING_SEEDS : GAMEMODE_ADVENTURE;
            ScopedBoard board;
            initialize(board);
            auto& challenge = *board.mChallenge;
            board.mFieldTimeNs = 40'000'000;
            challenge.mStateTimeNs = 50'000'000;
            board.mSunCountDown.mEndNs = board.mFieldTimeNs + deadline;
            challenge.mChallengeStateCounter.mEndNs = challenge.mStateTimeNs + deadline;
            run(board, 400'000'000, [&](auto delta) {
                board.UpdateGameObjects(delta);
                board.mFieldTimeNs += delta;
                if (rain) challenge.UpdateRainingSeeds();
                else board.UpdateSunSpawning();
            });
            Require(BoardState::pickups.Size() == 1, "Expected a single sky drop");
            const auto& item = BoardState::pickups[0];
            Require(item.mBirthTimeNs == deadline,
                "Sky drop inherited the polling step instead of the scheduled time");
            const auto next = rain ? challenge.mChallengeStateCounter.mEndNs : board.mSunCountDown.mEndNs;
            Require((next - deadline) % Sexy::LegacyTickDurationNs == 0, "Sky drop cycle accumulated polling delay");
        }
        {
            Lawn::gameMode = GAMEMODE_MINIGAME_PORTAL_COMBAT;
            ScopedBoard board;
            initialize(board);
            auto& bank = *board.mSeedBank;
            bank.mNumPackets = 10;
            board.mChallenge->mConveyorBeltCounter.mEndNs = deadline;
            run(board, 6'320'000'000, [&](auto) { board.mChallenge->UpdateConveyorBelt(); });
            Require(bank.GetNumSeedsOnConveyorBelt() == 2 &&
                bank.mSeedPackets[0].mRefreshStartTimeNs == deadline &&
                bank.mSeedPackets[1].mRefreshStartTimeNs == deadline + 6'000'000'000,
                "Conveyor deal dates drifted across periods");
            bank.RemoveSeed(0);
            Require(bank.mSeedPackets[0].mRefreshStartTimeNs == deadline + 6'000'000'000,
                "Closing a conveyor gap restarted the following card's age");
            const auto saved = SaveRecordMapping::WriteSaveRecord(bank);
            SaveRecordMapping::ReadSaveRecord(bank, saved.data());
            SaveClockProjection::Bind(bank);
            Require(bank.mSeedPackets[0].mRefreshStartTimeNs == deadline + 6'000'000'000,
                "Saving a non-recharging conveyor card reset its deal time");
        }
        {
            Lawn::gameMode = GAMEMODE_MINIGAME_PORTAL_COMBAT;
            ScopedBoard board;
            initialize(board);
            auto& challenge = *board.mChallenge;
            challenge.PortalStart();
            challenge.mStateTimeNs = 33'333'333;
            challenge.mChallengeStateCounter.mEndNs = challenge.mStateTimeNs + deadline;
            run(board, deadline + 80'000'000, [&](auto) { challenge.UpdatePortalCombat(); });
            Require(BoardState::gridItems.Size() == 5 &&
                    challenge.mChallengeStateCounter.mEndNs == 33'333'333 + deadline + 60'000'000'000,
                "Portal relocation accumulated polling delay");
            auto& portal = BoardState::gridItems[4];
            const auto pulseNs = deadline + Effects::ReanimationGet(portal.mGridItemReanimID)->mPeriodNs;
            Require(portal.mStateEndTimeNs == pulseNs, "Portal appearance lost its start");
            run(board, pulseNs + 50'000'000, [&](auto) { Require(!portal.Update(board), "New portal closed"); });
            auto* particles = Effects::ParticleTryToGet(portal.mGridItemParticleID);
            Require(particles && particles->EmitterRosterEmitterAt(0)->mBirthTimeNs == pulseNs,
                "Portal pulse started at the polling time");
        }
        for (auto mode : {GAMEMODE_MINIGAME_WHACK_A_ZOMBIE, GAMEMODE_LIMBO_GRAVE_DANGER})
        {
            Lawn::gameMode = mode;
            ScopedBoard board;
            initialize(board);
            board.mEnableGraveStones = true;
            board.mBackground = BACKGROUND_2_NIGHT;
            board.mNextZombieWaveTimeNs = deadline + 1'000'000'000;
            for (int x = 0; x < MAX_GRID_SIZE_X; ++x)
                for (int y = 0; y < 5; ++y)
                    board.mGridSquareType[x][y] = GRIDSQUARE_GRASS;
            run(board, deadline + 50'000'000, [&](auto delta) {
                if (mode == GAMEMODE_MINIGAME_WHACK_A_ZOMBIE)
                    board.mChallenge->WhackAZombieSpawning();
                else if (board.mLevelTimeNs >= deadline && board.mLevelTimeNs - delta < deadline)
                    board.mChallenge->SpawnZombieWave(deadline);
            });
            Require(board.GetGraveStonesCount() == (mode == GAMEMODE_MINIGAME_WHACK_A_ZOMBIE ? 5 : 1),
                "Timed grave fixture failed to grow graves");
            for (unsigned i = 0; i < BoardState::gridItems.Size(); ++i)
            {
                const auto delay = BoardState::gridItems[i].mStateStartTimeNs - deadline;
                Require(delay >= 0 && delay < 500'000'000 && delay % Sexy::LegacyTickDurationNs == 0,
                    "Grave appearance delay lost the wave's nanosecond remainder");
            }
        }
        {
            Lawn::gameMode = GAMEMODE_MINIGAME_SLOT_MACHINE;
            ScopedBoard board;
            initialize(board);
            auto& challenge = *board.mChallenge;
            board.mSunMoney = 25; // Balance after paying for the first spin.
            challenge.mChallengeState = STATECHALLENGE_SLOT_MACHINE_ROLLING;
            board.mSeedBank->mNumPackets = 3;
            auto* cards = board.mSeedBank->mSeedPackets;
            cards[0].mPacketType = cards[1].mPacketType = cards[2].mPacketType = SEED_SLOT_MACHINE_SUN;
            // The last 1/256 turn at two turns/s takes exactly 1,953,125 ns.
            cards[0].mSlotMachineEndTimeNs = deadline;
            cards[0].mSlotMachiningNextSeed = SEED_SLOT_MACHINE_SUN;
            cards[0].mSlotMachiningPosition = 255.0f / 256.0f;
            board.mLevelTimeNs = deadline;
            run(board, deadline + 160'000'000, [&](auto) {
                cards[0].Update();
                challenge.UpdateSlotMachine();
            });
            Require(!board.HasLevelAwardDropped() && BoardState::pickups.Size() == 20 &&
                    board.CountPickupByType(PICKUP_SUN) == 20, "Expected twenty jackpot suns and no level award");
            for (unsigned i = 0; i < BoardState::pickups.Size(); ++i)
                Require(BoardState::pickups[i].mBirthTimeNs == deadline + 1'953'125,
                    "Slot prize must follow the simulated reel wrap");
        }
        {
            Lawn::gameMode = GAMEMODE_SCARY_POTTER_1;
            ScopedBoard board;
            initialize(board);
            auto* pot = board.AddGridItem(GRIDITEM_SCARY_POT, 3, 2);
            pot->mPot.type = SCARYPOT_ZOMBIE;
            pot->mPot.zombie = ZOMBIE_NORMAL;
            auto& challenge = *board.mChallenge;
            board.mLevelTimeNs = clocks.mBattleTimeNs = deadline;
            clocks.mVisualTimeNs += deadline;
            challenge.ScaryPotterMalletPot(pot);
            auto* hammer = Effects::ReanimationGet(challenge.mReanimChallenge);
            const auto hit = deadline + hammer->mPeriodNs;
            run(board, hit + 60'000'000, [&](auto delta) {
                if (challenge.mReanimChallenge == REANIMATIONID_NULL) return;
                Require(!hammer->UpdateAt(clocks.mVisualTimeNs, delta), "Hammer unexpectedly retired");
                challenge.ScaryPotterUpdate();
            });
            Require(BoardState::zombies.Size() == 1 && BoardState::zombies[0].mBirthTimeNs == hit,
                "Hammer opened a vase at the polling time or on the wrong clock");
        }
        Lawn::gameMode = GAMEMODE_ADVENTURE;
        {
            ScopedBoard board;
            initialize(board);
            auto* doom = board.NewPlant(3, 2, SEED_DOOMSHROOM, SEED_NONE);
            auto* coffee = board.NewPlant(3, 2, SEED_INSTANT_COFFEE, SEED_NONE);
            coffee->SpecialEndTimeNs() = deadline;
            Require(doom->mIsAsleep, "Daytime doom-shroom did not fall asleep");
            run(board, deadline + 2'100'000'000, [&](auto delta) { board.UpdateGameObjects(delta); });
            auto* crater = board.GetCraterAt(3, 2);
            Require(crater && crater->mStateEndTimeNs == deadline + 182'000'000'000,
                "Coffee, wake, explosion and crater accumulated polling delay");
        }
        {
            ScopedBoard board;
            initialize(board);
            board.mEnableGraveStones = true;
            board.AddAGraveStone(3, 2);
            auto* buster = board.NewPlant(3, 2, SEED_GRAVEBUSTER, SEED_NONE);
            const auto drop = Effects::ReanimationGet(buster->BodyReanimID())->mPeriodNs + 4'000'000'000;
            run(board, drop + 70'000'000, [&](auto delta) { board.UpdateGameObjects(delta); });
            Require(BoardState::pickups.Size() == 1 && BoardState::pickups[0].mBirthTimeNs == drop,
                "Grave Buster loot lost the end of the landing or eating action");
        }
        {
            ScopedBoard board;
            initialize(board);
            auto* copy = board.NewPlant(2, 2, SEED_IMITATER, SEED_CHERRYBOMB);
            copy->StateCountdown().mEndNs = deadline;
            std::int64_t endNs = 0;
            run(board, deadline + 2'000'000'000, [&](auto delta) {
                if (!copy) return;
                if (copy->Update(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs, delta))
                {
                    copy = nullptr;
                    return;
                }
                if (copy->mState == STATE_IMITATER_MORPHING)
                    endNs = deadline + Effects::ReanimationGet(copy->BodyReanimID())->mPeriodNs;
            });
            auto* plant = board.GetTopPlantAt(2, 2, TOPPLANT_ONLY_NORMAL_POSITION);
            Require(endNs && plant && plant->mSeedType == SEED_CHERRYBOMB &&
                    plant->SpecialEndTimeNs() == endNs + 1'000'000'000,
                "Imitater lost the precise end of its morph when initializing a special");
        }
        // A replacement may land in an already visited word, an earlier hole
        // of the same word, or a later word. Every layout gets one partial step.
        for (const auto seed : {SEED_CHERRYBOMB, SEED_PLANTERN})
        for (unsigned fillerCount : {0u, 1u, 63u, 64u})
        {
            ScopedBoard board;
            initialize(board);
            Plant* hole = nullptr;
            for (unsigned slot = 0; slot < fillerCount; ++slot)
            {
                auto* filler = board.NewPlant(0, 0, SEED_WALLNUT);
                if (slot == 0 && fillerCount != 63)
                    hole = filler;
            }
            auto* copy = board.NewPlant(2, 2, SEED_IMITATER, seed);
            const auto oldID = BoardState::plants.PackedID(copy->mActorSlot);
            const auto expectedSlot = hole ? 0u : fillerCount + 1;
            if (hole)
                hole->Die(0, 0, 0);
            copy->StateCountdown().mEndNs = deadline;
            std::int64_t birth = 0;
            bool replaced = false;
            run(board, deadline + 2'000'000'000, [&](auto delta) {
                if (replaced)
                    return;
                board.UpdateGameObjects(delta);
                if (auto* original = BoardState::plants.Find(oldID))
                {
                    if (original->mState == STATE_IMITATER_MORPHING)
                        birth = deadline + original->BodyReanim()->mPeriodNs;
                    return;
                }
                auto* current = board.GetTopPlantAt(2, 2, TOPPLANT_ONLY_NORMAL_POSITION);
                Require(current && current->mSeedType == seed &&
                    current->mActorSlot == expectedSlot, "Unexpected replacement slot");
                const auto* body = current->BodyReanim();
                Require(birth && body && body->mStartTimeNs + body->mFrameAgeNs == clocks.mBattleTimeNs,
                    "A new plant missed its birth interval or advanced twice");
                if (seed == SEED_CHERRYBOMB)
                    Require(current->SpecialEndTimeNs() == birth + 1'000'000'000, "New fuse lost its birth time");
                else
                {
                    auto* shine = Effects::ParticleTryToGet(current->AttachedParticleID());
                    auto* emitter = shine ? shine->EmitterRosterEmitterAt(0) : nullptr;
                    Require(emitter && emitter->mBirthTimeNs == birth && emitter->mLifeFraction == 0.0,
                        "New Plantern shine advanced in its birth tick or lost its birth time");
                }
                replaced = true;
            });
            Require(replaced, "Missing imitater replacement");
        }
        {
            ScopedBoard board;
            initialize(board);
            auto* dancer = board.AddZombieInRow(ZOMBIE_DANCER, 2, 0);
            dancer->mPhaseCounter.mEndNs = deadline;
            dancer->Visuals().mX = 450;
            std::int64_t endNs = 0;
            run(board, deadline + 2'000'000'000, [&](auto) {
                dancer->UpdateZombieDancer(clocks.mBattleTimeNs);
                dancer->PrepareAnimationsAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                if (dancer->Visuals().mZombiePhase == PHASE_DANCER_SNAPPING_FINGERS)
                    endNs = deadline + Effects::ReanimationGet(dancer->BodyReanimID())->mPeriodNs;
            });
            Require(endNs && BoardState::zombies.Size() == 5, "Dancer did not summon a complete group");
            for (const auto id : dancer->mFollowerZombieID)
            {
                auto* follower = board.ZombieTryToGet(id);
                Require(follower && follower->mBirthTimeNs == endNs && follower->mPhaseCounter.mEndNs == endNs + 1'500'000'000,
                    "Backup dancer lost the end of the summoning action");
            }
        }
        {
            Lawn::gameMode = GAMEMODE_MINIGAME_ZOMBIQUARIUM;
            ScopedBoard board;
            initialize(board);
            auto* fish = board.AddZombieInRow(ZOMBIE_SNORKEL, 0, 0);
            fish->mSummonCounter.mEndNs = deadline;
            run(board, 400'000'000, [&](auto) {
                fish->UpdateZombiquarium(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
            });
            Require(BoardState::pickups.Size() == 1 && BoardState::pickups[0].mBirthTimeNs == deadline &&
                    (fish->mSummonCounter.mEndNs - deadline) % Sexy::LegacyTickDurationNs == 0,
                "Zombiquarium sun discarded the production deadline");
        }
        Lawn::gameMode = GAMEMODE_ADVENTURE;
        for (const auto type : {ZOMBIE_CATAPULT, ZOMBIE_GARGANTUAR, ZOMBIE_BOSS})
        for (const bool overrun : {false, true})
        {
            if (overrun && hz != 0) continue;
            ScopedBoard board;
            initialize(board);
            board.mLevelTimeNs = clocks.mBattleTimeNs = deadline;
            clocks.mVisualTimeNs += deadline;
            auto* actor = board.AddZombieInRow(type, 2, 0);
            actor->Visuals().mX = 600;
            auto* body = Effects::ReanimationGet(actor->BodyReanimID());
            int numerator = 0;
            if (type == ZOMBIE_CATAPULT)
            {
                actor->Visuals().mZombiePhase = PHASE_CATAPULT_LAUNCHING;
                actor->mPhaseCounter.Arm(deadline, 300);
                actor->PlayZombieReanim(deadline, ReanimActions::Zombie_catapult::anim_shoot, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
                numerator = 545;
            }
            else if (type == ZOMBIE_GARGANTUAR)
            {
                actor->Visuals().mZombiePhase = PHASE_GARGANTUAR_THROWING;
                actor->PlayZombieReanim(deadline, ReanimActions::Zombie_gargantuar::anim_throw, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
                numerator = 740;
            }
            else
            {
                actor->Visuals().mZombiePhase = PHASE_BOSS_SPAWNING;
                actor->mBoss->mTargetRow = 2;
                actor->PlayZombieReanim(deadline, ReanimActions::Zombie_boss::anim_spawn_3, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 12.0f);
                numerator = 600;
            }
            const auto cueNs = deadline + (numerator * body->mPeriodNs + 999) / 1000;
            if (overrun)
            {
                // One long update passes the cue and clips the pose at the
                // last frame. Giants and catapults consume that interval next.
                const auto step = body->mPeriodNs + 71'234'567;
                Sexy::ApplySimulationStep(step);
                board.mLevelTimeNs += step;
                clocks.mBattleTimeNs = board.mLevelTimeNs;
                clocks.mVisualTimeNs += step;
                actor->UpdatePlaying(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
            }
            const auto endNs = overrun ? board.mLevelTimeNs + 5'000'000 : cueNs + 150'000'000;
            run(board, endNs, [&](auto) {
                actor->UpdatePlaying(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
            });
            if (type == ZOMBIE_CATAPULT)
                Require(BoardState::projectiles.Size() == 1 && BoardState::projectiles[0].mCreationTimeNs == cueNs,
                    "Catapult lost its fractional animation cue");
            else
                Require(BoardState::zombies.Size() == 2 && BoardState::zombies[1].mBirthTimeNs == cueNs,
                    "Thrown imp or boss summon lost its fractional animation cue");
        }
        {
            ScopedBoard board;
            initialize(board);
            board.mBackground = BACKGROUND_2_NIGHT;
            auto* shroom = board.NewPlant(1, 2, SEED_SUNSHROOM, SEED_NONE);
            shroom->StateCountdown().mEndNs = deadline;
            shroom->NextLaunchTimeNs() = deadline + 7'654'321;
            std::int64_t resumeNs = 0;
            run(board, deadline + 5'000'000'000, [&](auto delta) {
                board.UpdateGameObjects(delta);
                if (shroom->mState == STATE_SUNSHROOM_GROWING)
                    resumeNs = deadline + Effects::ReanimationGet(shroom->BodyReanimID())->mPeriodNs;
            });
            Require(resumeNs && BoardState::pickups.Size() == 1 &&
                    BoardState::pickups[0].mBirthTimeNs == resumeNs + 7'654'321,
                "Sun-shroom froze more than its actual growth duration");
        }
        {
            ScopedBoard board;
            initialize(board);
            auto* boss = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
            boss->Visuals().mZombiePhase = PHASE_BOSS_IDLE;
            boss->mPhaseCounter.mEndNs = deadline;
            boss->mSummonCounter.mEndNs = deadline - 1;
            boss->mBoss->mBossStompCounter.mEndNs = -1;
            boss->mBoss->mBossBungeeCounter.mEndNs = -1;
            boss->mBoss->mBossHeadCounter.mEndNs = -1;
            std::int64_t cueNs = 0;
            run(board, deadline + 4'000'000'000, [&](auto) {
                if (BoardState::zombies.Size() > 1) return;
                boss->PrepareAnimationsAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                boss->UpdateBoss(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                if (boss->Visuals().mZombiePhase == PHASE_BOSS_SPAWNING)
                    cueNs = deadline + (3 * Effects::ReanimationGet(boss->BodyReanimID())->mPeriodNs + 4) / 5;
            });
            Require(cueNs && BoardState::zombies.Size() == 2 && BoardState::zombies[1].mBirthTimeNs == cueNs,
                "Boss spawn animation started late after its idle deadline");
        }
        {
            Lawn::gameMode = GAMEMODE_SCARY_POTTER_1;
            ScopedBoard board;
            initialize(board);
            auto* pot = board.AddGridItem(GRIDITEM_SCARY_POT, 3, 2);
            pot->mPot.type = SCARYPOT_SUN;
            pot->mPot.sunCount = 2;
            board.AddGridItem(GRIDITEM_SCARY_POT, 8, 4);
            auto* jack = board.AddZombieInRow(ZOMBIE_JACK_IN_THE_BOX, 2, 0);
            jack->Visuals().mX = board.GridToPixelX(3, 2);
            jack->Visuals().mY = board.GridToPixelY(3, 2);
            jack->mPhaseCounter.mEndNs = deadline;
            const auto jackID = board.ZombieGetID(jack);
            run(board, deadline + 1'300'000'000, [&](auto) {
                if (auto* liveJack = board.ZombieTryToGet(jackID))
                    liveJack->UpdateZombieJackInTheBox(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
            });
            Require(BoardState::pickups.Size() == 2 &&
                    BoardState::pickups[1].mBirthTimeNs == deadline + 1'100'000'000,
                "Jack-in-the-box vase contents lost the explosion time");
        }
        {
            Lawn::gameMode = GAMEMODE_PUZZLE_I_ZOMBIE_1;
            ScopedBoard board;
            initialize(board);
            board.NewPlant(3, 2, SEED_SUNFLOWER, SEED_NONE);
            auto* thief = board.AddZombieInRow(ZOMBIE_BUNGEE, 2, 0);
            thief->SetRow(2);
            thief->mBungee.mTargetCol = 3;
            thief->Visuals().mZombiePhase = PHASE_BUNGEE_AT_BOTTOM;
            thief->mPhaseCounter.mEndNs = deadline;
            std::int64_t liftNs = 0;
            run(board, deadline + 3'000'000'000, [&](auto) {
                if (thief->Visuals().mZombiePhase == PHASE_BUNGEE_RISING) return;
                thief->PrepareAnimationsAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                thief->UpdateZombieBungee(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                if (thief->Visuals().mZombiePhase == PHASE_BUNGEE_GRABBING)
                    liftNs = deadline + Effects::ReanimationGet(thief->BodyReanimID())->mPeriodNs;
            });
            Require(liftNs && BoardState::pickups.Size() > 0 && BoardState::pickups[0].mBirthTimeNs == liftNs,
                "Bungee sunflower loot lost the end of the grab");
        }
        {
            Lawn::gameMode = GAMEMODE_SCARY_POTTER_1;
            ScopedBoard board;
            initialize(board);
            auto* pot = board.AddGridItem(GRIDITEM_SCARY_POT, 3, 2);
            pot->mPot.type = SCARYPOT_SEED;
            pot->mPot.seed = SEED_PEASHOOTER;
            board.AddGridItem(GRIDITEM_SCARY_POT, 8, 4);
            board.mLevelTimeNs = clocks.mBattleTimeNs = deadline;
            clocks.mVisualTimeNs += deadline;
            auto* giant = board.AddZombieInRow(ZOMBIE_GARGANTUAR, 2, 0);
            giant->Visuals().mX = board.GridToPixelX(3, 2) + 40;
            giant->Visuals().mY = board.GridToPixelY(3, 2) + 40;
            giant->Visuals().mZombiePhase = PHASE_GARGANTUAR_SMASHING;
            giant->PlayZombieReanim(deadline, ReanimActions::Zombie_gargantuar::anim_smash,
                REANIM_PLAY_ONCE_AND_HOLD, 0ms, 16.0f);
            const auto hitNs = deadline + (64 * Effects::ReanimationGet(giant->BodyReanimID())->mPeriodNs + 99) / 100;
            run(board, hitNs + 100'000'000, [&](auto) {
                giant->UpdateZombieGargantuar(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                giant->PrepareAnimationsAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs);
            });
            Require(BoardState::pickups.Size() == 1 && BoardState::pickups[0].mBirthTimeNs == hitNs,
                "Gargantuar smash lost the vase card's impact time");
        }
        {
            Lawn::gameMode = GAMEMODE_MINIGAME_FINAL_BOSS;
            ScopedBoard board;
            initialize(board);
            auto* boss = board.AddZombieInRow(ZOMBIE_BOSS, 0, 0);
            boss->Visuals().mZombiePhase = PHASE_BOSS_IDLE;
            boss->mPhaseCounter.mEndNs = deadline;
            boss->mBoss->mBossHeadCounter.mEndNs = deadline;
            boss->mBoss->mBossStompCounter.mEndNs = -1;
            boss->mBoss->mBossBungeeCounter.mEndNs = -1;
            boss->mSummonCounter.mEndNs = -1;
            auto* body = Effects::ReanimationGet(boss->BodyReanimID());
            std::int64_t spitNs = 0;
            std::int64_t birthNs = 0;
            run(board, 20'000'000'000, [&](auto) {
                if (boss->mBoss->mBossFireBallReanimID != REANIMATIONID_NULL) return;
                boss->PrepareAnimationsAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                boss->UpdateBoss(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                if (boss->Visuals().mZombiePhase == PHASE_BOSS_HEAD_ENTER)
                    spitNs = deadline + body->mPeriodNs + 5'000'000'000;
                if (boss->Visuals().mZombiePhase == PHASE_BOSS_HEAD_SPIT)
                    birthNs = spitNs + (42 * body->mPeriodNs + 99) / 100;
            });
            auto* ball = Effects::ReanimationTryToGet(boss->mBoss->mBossFireBallReanimID);
            Require(spitNs && ball && ball->mStartTimeNs == birthNs, "Boss spit accumulated wait or animation delay");
        }
        Lawn::gameMode = GAMEMODE_ADVENTURE;
        for (auto type : {ZOMBIE_CATAPULT, ZOMBIE_ZAMBONI, ZOMBIE_BOSS})
        {
            ScopedBoard board;
            initialize(board);
            board.mCurrentWave = board.mNumWaves;
            board.mLevelTimeNs = clocks.mBattleTimeNs = deadline;
            clocks.mVisualTimeNs += deadline;
            auto* actor = board.AddZombieInRow(type, 2, 0);
            board.ExcludeFromScreenCount(*actor);
            actor->Visuals().mZombiePhase = PHASE_ZOMBIE_DYING;
            auto endNs = deadline + 2'800'000'000;
            if (type == ZOMBIE_BOSS)
            {
                actor->PlayZombieReanim(deadline, ReanimActions::Zombie_boss::anim_death,
                    REANIM_PLAY_ONCE_AND_HOLD, 0ms, 18.0f);
                endNs = deadline + Effects::ReanimationGet(actor->BodyReanimID())->mPeriodNs;
            }
            else
                actor->mPhaseCounter.mEndNs = endNs;
            const auto actorID = board.ZombieGetID(actor);
            run(board, endNs + 90'000'000, [&](auto) {
                auto* live = board.ZombieTryToGet(actorID);
                if (!live || live->mDroppedLoot) return;
                live->UpdateDeath(clocks.mBattleTimeNs, clocks.mVisualTimeNs, clocks.mBattleTimeNs);
                if (auto* survivor = board.ZombieTryToGet(actorID))
                    survivor->PrepareAnimationsAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs);
            });
            Require(BoardState::pickups.Size() == 1 && BoardState::pickups[0].mBirthTimeNs == endNs,
                "Final vehicle or boss reward lost its death time");
        }
        std::cout << "Scheduled births Hz=" << hz << " ok=1\n";
    }
}

void CheckZeroActorIDs()
{
    ScopedBoard board;
    board.InitLevel();
    board.StartLevel();
    // Previous fixtures can have advanced either slot. Force the next
    // allocation of each pool through the actual 4095 -> 0 transition.
    const auto wrap = [](auto& pool) {
        constexpr unsigned last = DATA_ARRAY_KEY_MASK;
        Require(!pool.Size() && pool.RestoreID(last) == last && pool.Free(last),
            "Could not prepare generation zero");
    };
    wrap(BoardState::plants);
    wrap(BoardState::zombies);
    auto* plant = board.NewPlant(2, 1, SEED_SQUASH);
    auto* leader = board.AddZombieInRow(ZOMBIE_BOBSLED, 1, 0);
    Require(plant && leader && BoardState::plants.IDOf(plant) == 0 && board.ZombieGetID(leader) == 0,
        "Slot zero did not receive the wrapped ID");
    const auto follower = leader->mFollowerZombieID[0];
    Require(board.ZombieGet(follower) && board.ZombieGet(follower)->mRelatedZombieID == 0,
        "A follower dropped its zero-ID leader");
    plant->Ability().mSquash.target = board.ZombieGetID(leader);
    board.mCursorObject->mGlovePlantID = static_cast<PlantID>(0);
    board.mCursorObject->mCobCannonPlantID = PLANTID_NULL;
    auto* spike = board.AddProjectile(130, 140, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_SPIKE);
    spike->mMotionType = MOTION_HOMING;
    spike->mTargetZombieID = board.ZombieGetID(leader);
    const auto slot = BoardState::projectiles.IndexOf(spike);
    const auto save = (std::filesystem::current_path() / "zero-actor-id.dat64").string();
    Require(LawnSaveGame(&board, save) && LawnLoadGame(&board, save), "Zero-ID level round trip failed");
    Require(BoardState::plants.Find(0) && BoardState::plants.Find(0)->Ability().mSquash.target == 0 &&
        BoardState::zombies.Find(0) && BoardState::zombies.Find(0)->mRelatedZombieID == ZOMBIEID_NULL &&
        board.ZombieGet(follower) && board.ZombieGet(follower)->mRelatedZombieID == 0 &&
        BoardState::projectiles[slot].mTargetZombieID == 0 &&
        board.mCursorObject->mGlovePlantID == 0 && board.mCursorObject->mCobCannonPlantID == PLANTID_NULL,
        "Loading confused the zero actor ID with an empty or stale reference");
    BoardState::zombies.Find(0)->ApplyBurn(0, 0, 0);
    auto* replacement = board.AddZombieInRow(ZOMBIE_NORMAL, 1, 0);
    Require(replacement && replacement->mActorSlot == 0 && !BoardState::zombies.Find(0),
        "A replacement zombie inherited its predecessor's homing target");
    std::cout << "PASS zero actor IDs: sled, squash, cursor, homing projectile, save/load and slot reuse\n";
}

void ActorBirthClockRuntime()
{
    auto& holder=*Effects::animations;
    struct Restore {
        Board* board=UI::board;PlayerInfo* player=Lawn::playerInfo;ZenGarden* garden=Lawn::zenGarden;
        GameMode mode=Lawn::gameMode;GameScenes scene=Lawn::gameScene;
        BoardResult result=Lawn::boardResult;
        unsigned long long interval=Sexy::gUpdateIntervalNs, phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::gameMode=mode;Lawn::gameScene=scene;
            Lawn::boardResult=result;
            Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateIntervalNs=interval;Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    PlayerInfo profile;ZenGarden garden;
    profile.mId=50;profile.mLevel=31;profile.mFinishedAdventure=2;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::gameMode=GAMEMODE_ADVENTURE;
    Lawn::gameScene=SCENE_PLAYING;
    CheckZeroActorIDs();
    bool allPassed=true;int checked=0;
    for(const auto scene:{SCENE_PLAYING,SCENE_LEVEL_INTRO})
    for(const unsigned long long born:{0ULL,31'234'567'890ULL})
    for(int group=0;group<4;++group)
    for(int type=0;type<(group==0?NUM_SEED_TYPES:NUM_ZOMBIE_TYPES);++type)
    {
        Lawn::gameScene=scene;Sexy::SRand(0xB1700+type);
        ScopedBoard board;board.mLevel=31;board.mBackground=BACKGROUND_3_POOL;
        board.mCurrentWave=5;board.mNumWaves=20;board.mTotalSpawnedWaves=0;board.mSeedBank->mNumPackets=0;
        board.mLevelTimeNs=born;holder.mBattleTimeNs=born;holder.mVisualTimeNs=123'456'789'000+born;
        for(int row=0;row<MAX_GRID_SIZE_Y;++row) {
            board.mPlantRow[row]=(row==2||row==3)?PLANTROW_POOL:PLANTROW_NORMAL;
            board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
        }
        const bool preview=group>=2;
        const auto animationNow=preview?holder.mVisualTimeNs:holder.mBattleTimeNs;
        int animations=0;
        const auto check=[&](ReanimationID id) {
            if(auto* animation=Effects::ReanimationTryToGet(id)) {
                ++animations;
                const auto expectedTime=!holder.IsIndependent(*animation)?animationNow:holder.mVisualTimeNs;
                Require((animation->mStartTimeNs + animation->mFrameAgeNs)==expectedTime,"Actor birth left its animation in a different clock until the first update");
            }
        };
        try
        {
            Reanimation* body=nullptr;
            if(group==0) {
                auto* plant=board.NewPlant(0,1,static_cast<SeedType>(type),SEED_NONE);
                for(const auto id:{plant->BodyReanimID(),plant->HeadID(0),plant->HeadID(1),plant->HeadID(2),
                    plant->mBlinkReanimID,plant->LightID(),plant->mSleepingReanimID}) check(id);
                body=Effects::ReanimationTryToGet(plant->BodyReanimID());
            }
            else {
                const int from=group==1?0:group==2?Zombie::ZOMBIE_WAVE_CUTSCENE:Zombie::ZOMBIE_WAVE_UI;
                auto* zombie=board.AddZombieInRow(static_cast<ZombieType>(type),2,from);
                body=Effects::ReanimationTryToGet(zombie->BodyReanimID());
                Zombie* member=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::zombies.IsAllocated(poolSlot))
                        continue;
                    member = &BoardState::zombies[poolSlot];
                    if (member->IsDead()) continue;
                    for(const auto id:{member->BodyReanimID(),member->mMoweredReanimID,member->BossBallID()}) check(id);
                    if (member->Visuals().mZombieType == ZOMBIE_BOSS)
                        check(member->mBoss->driver);
                    else if (auto* head = member->ZombotanyHead())
                        check(Effects::ReanimationGetID(head));
                }
            }
            // Use actual manager dispatch as well as birth timestamps for the
            // two ordinary actors; their first update must consume its age.
            if(body&&((group==0&&type==SEED_PEASHOOTER)||(group==1&&type==ZOMBIE_NORMAL))) {
                constexpr auto step=7'891'011ULL;
                // Retained actors keep their battle pose during
                // the intro. Their street-preview counterparts are group 2.
                const bool retainedIntro = scene==SCENE_LEVEL_INTRO;
                const auto expected = retainedIntro ? body->SamplePlayback().phaseNs
                    : body->SamplePlaybackAt(animationNow+step).phaseNs;
                Sexy::ApplySimulationStep(step);holder.mVisualTimeNs+=step;
                if(scene==SCENE_PLAYING) board.mLevelTimeNs+=step;
                holder.mBattleTimeNs=board.mLevelTimeNs;board.UpdateGameObjects(scene==SCENE_PLAYING?step:0);
                Require(body->SamplePlayback().phaseNs==expected,"The first managed actor update discarded its elapsed animation age");
            }
            ++checked;
            std::cout<<"Actor birth group="<<group<<" type="<<type<<" scene="<<scene<<" born="<<born<<" animations="<<animations<<" ok=1\n";
        }
        catch(const std::exception& error) {
            allPassed=false;std::cerr<<"Actor birth failed group="<<group<<" type="<<type<<" scene="<<scene<<" born="<<born<<" message="<<error.what()<<'\n';
        }
    }
    ScheduledBirthRuntime();
    // Two scenes, two birth times, one plant group and three zombie groups.
    constexpr int expectedCases = 2 * 2 * (NUM_SEED_TYPES + 3 * NUM_ZOMBIE_TYPES);
    Require(allPassed && checked == expectedCases, "Actor birth clock cases failed or the catalog is incomplete");
    std::cout<<"PASS actual actor birth clocks: "<<checked<<" plant/zombie/preview creation contexts, all animation fields and the first managed update\n";
}

void AwardRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        Rect bounds=App::screenBounds;
        BoardResult result=Lawn::boardResult;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            fixtureNestedPump={};UI::KillAlmanacDialog();UI::KillStoreScreen();
            UI::KillAwardScreen();UI::KillCreditScreen();UI::KillChallengeScreen();UI::KillGameSelector();
            if (UI::board) Lawn::KillBoard();
            App::ProcessSafeDeleteList();
            Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;App::screenBounds=bounds;Lawn::boardResult=result;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    Require(!UI::board&&!UI::awardScreen&&!UI::creditScreen&&!UI::challengeScreen,"Award fixture requires an empty application route");
    Lawn::reanimatorCache->PrebuildCacheFrames();
    const auto checkGoodMorning = [&](GameMode mode, BackgroundType background, SeedType seed, SeedType copy, bool expected) {
        Lawn::gameMode = mode;
        PlayerInfo profile;
        ZenGarden garden;
        profile.mLevel = 2;
        profile.mFinishedAdventure = 1;
        Lawn::playerInfo = &profile;
        Lawn::zenGarden = &garden;
        Lawn::gameScene = SCENE_PLAYING;
        ScopedBoard board;
        UI::board = &board;
        board.mLevel = 2;
        board.mBackground = background;
        auto* fume = board.AddPlant(1, 1, SEED_FUMESHROOM, SEED_NONE);
        fume->Die(0, 0, 0);
        board.AddPlant(1, 1, SEED_GLOOMSHROOM, SEED_NONE);
        if (copy == SEED_INSTANT_COFFEE)
            board.AddPlant(1, 1, seed, copy);
        else
        {
            board.AddPlant(1, 1, SEED_INSTANT_COFFEE, SEED_NONE);
            board.AddPlant(2, 1, seed, copy);
        }
        board.CheckForPostGameAchievements();
        UI::board = nullptr;
        Lawn::playerInfo = nullptr;
        Lawn::zenGarden = nullptr;
        Require(profile.mEarnedAchievements[GoodMorning] == expected, "Good Morning eligibility mismatch");
    };
    checkGoodMorning(GAMEMODE_ADVENTURE, BACKGROUND_1_DAY, SEED_SUNSHROOM, SEED_NONE, true);
    checkGoodMorning(GAMEMODE_ADVENTURE, BACKGROUND_2_NIGHT, SEED_SUNSHROOM, SEED_NONE, false);
    checkGoodMorning(GAMEMODE_ADVENTURE, BACKGROUND_1_DAY, SEED_SUNFLOWER, SEED_NONE, false);
    checkGoodMorning(GAMEMODE_SURVIVAL_NORMAL_STAGE_1, BACKGROUND_1_DAY, SEED_IMITATER, SEED_SUNSHROOM, true);
    checkGoodMorning(GAMEMODE_ADVENTURE, BACKGROUND_1_DAY, SEED_IMITATER, SEED_INSTANT_COFFEE, true);
    checkGoodMorning(GAMEMODE_ADVENTURE, BACKGROUND_1_DAY, SEED_IMITATER, SEED_SUNFLOWER, false);

    bool allPassed=true;
    constexpr std::array<unsigned long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    auto& render=*App::ddInterface->mRenderInterface;
    struct Target {Image* image;~Target(){delete image;}} target{render.CreateRenderImage(1400,600)};
    for(const bool replay:{false,true})
    for(int level=1;level<=50;++level)
    for(const int hz:{100,30,240,0})
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=49;profile.mLevel=level;profile.mFinishedAdventure=replay?1:0;
        profile.mCoins=99999;
        std::fill(std::begin(profile.mEarnedAchievements),std::end(profile.mEarnedAchievements),true);
        std::fill(std::begin(profile.mShownAchievements),std::end(profile.mShownAchievements),true);
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        App::screenBounds=Rect(-300,0,1400,600);clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;
        Sexy::SRand(0xA7A00+level);Sexy::gLegacyTickPhaseNs=0;
        int sequence=0,sawAlmanac=0,sawStore=-1,storeClicks=0;
        unsigned long long nestedElapsed=0;
        const auto nextStep=[&]() {return hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()];};
        const auto draw=[&](Widget& widget) {
            GpuImageDrawScope scope(render,target.image);Graphics graphics(target.image);
            graphics.Translate(widget.mX-App::screenBounds.mX,widget.mY-App::screenBounds.mY);widget.Draw(&graphics);
        };
        fixtureNestedPump=[&](bool* updated) {
            const auto step=nextStep();nestedElapsed+=step;
            Require(nestedElapsed<20'000'000'000ULL,"Award nested modal failed to finish within twenty simulated seconds");
            if(auto* almanac=static_cast<AlmanacDialog*>(App::GetDialog(DIALOG_ALMANAC))) {
                ++sawAlmanac;draw(*almanac);
                const auto position=almanac->GetAbsPos();
                const int x=almanac->mCloseButton->mX+almanac->mCloseButton->mWidth/2;
                const int y=almanac->mCloseButton->mY+almanac->mCloseButton->mHeight/2;
                App::widgetManager->mLastMouseX=position.mX+x;App::widgetManager->mLastMouseY=position.mY+y;
                almanac->MouseUp(x,y,1);
            }
            else if(auto* store=static_cast<StoreScreen*>(App::GetDialog(DIALOG_STORE))) {
                if(sawStore==-1) sawStore=store->mStartDialog;
                if(!store->mDrawnOnce) draw(*store);
                Sexy::ApplySimulationStep(step);Lawn::UpdateFrames();
                if(store->mBubbleClickToContinue) {store->KeyChar(' ');++storeClicks;}
                else if(store->CanInteractWithButtons()) store->ButtonDepress(store->mBackButton->mId);
            }
            else throw std::runtime_error("Award waited on an unexpected modal");
            if(updated) *updated=true;
            App::ProcessSafeDeleteList();return true;
        };
        try
        {
            std::cout<<"Award begin level="<<level<<" replay="<<replay<<" Hz="<<hz<<'\n';
            Lawn::PreNewGame(GAMEMODE_ADVENTURE,false);
            UI::KillSeedChooserScreen();Lawn::gameScene=SCENE_PLAYING;
            UI::board->mLevelComplete=true;
            Lawn::CheckForGameEnd();App::ProcessSafeDeleteList();
            Require(profile.mLevel==(level==50?1:level+1)&&profile.mFinishedAdventure==(replay?1:0)+(level==50),
                "Adventure completion did not advance the profile exactly once");
            const bool expectAward=!replay||level==50||level%10==9;
            Require(bool(UI::awardScreen)==expectAward,"Adventure completion chose the wrong award route");
            const auto continueAward=[&]() {
                auto* award=UI::awardScreen;Require(award!=nullptr,"Award route lost its screen");
                unsigned long long elapsed=0;
                while(elapsed<1'900'000'000ULL) {
                    const auto step=std::min<unsigned long long>(nextStep(),1'900'000'000ULL-elapsed);
                    Sexy::ApplySimulationStep(step);Lawn::UpdateFrames();elapsed+=step;
                }
                Require(award->mFadeInCounter.Due(award->mWidgetTimeNs)&&!award->mShowingAchievements,"Controlled award failed to finish its normal fade");
                draw(*award);
                {
                    WidgetLifetimeHold hold(*award);
                    if (level == 50)
                    {
                        const bool note = award->mAwardType == AWARD_CREDITS_ZOMBIENOTE;
                        Require(award->mMenuButton->mDisabled == !note && award->mMenuButton->mBtnNoDraw == !note,
                            "Adventure finale menu availability changed");
                        const int x = award->mStartButton->mX + award->mStartButton->mWidth / 2;
                        const int y = award->mStartButton->mY + award->mStartButton->mHeight / 2;
                        award->MouseDown(x, y, 1);
                        award->MouseUp(x, y, 1);
                    }
                    else
                        award->StartButtonPressed();
                }
                App::ProcessSafeDeleteList();
            };
            if(expectAward) continueAward();
            if(level==50)
            {
                if(UI::awardScreen) {
                    Require(!replay&&UI::awardScreen->mAwardType==AWARD_CREDITS_ZOMBIENOTE,"First completion did not show its Credits note");
                    continueAward();
                }
                Require(Lawn::gameScene==SCENE_CREDIT&&UI::creditScreen&&!UI::board,"Final Adventure award did not open Credits");
                draw(*UI::creditScreen);
            }
            else if(!replay&&level==44)
                Require(Lawn::gameMode==GAMEMODE_LIMBO_ZEN_GARDEN&&UI::board&&UI::board->mBackground==BACKGROUND_GREENHOUSE&&
                    CrazyDave::messageIndex==2100,"Watering-can award did not enter the Garden tutorial");
            else
                Require(Lawn::gameMode==GAMEMODE_ADVENTURE&&UI::board&&UI::board->mLevel==level+1&&
                    Lawn::gameScene==SCENE_LEVEL_INTRO,"Adventure award did not enter the next level");
            const int expectedStore=!replay?(level==24?301:level==34?601:level==41?3100:-1):-1;
            Require(sawAlmanac==int(!replay&&level==14)&&sawStore==expectedStore,
                "Adventure award omitted or invented an Almanac/Store introduction");
            if(expectedStore!=-1) Require(storeClicks>0,"Award Store intro bypassed its real click-through dialogue");
            std::cout<<"Award primary level="<<level<<" replay="<<replay<<" Hz="<<hz<<" next="<<profile.mLevel
                <<" scene="<<Lawn::gameScene<<" almanac="<<sawAlmanac<<" store="<<sawStore<<" clicks="<<storeClicks<<'\n';
        }
        catch(const std::exception& error) {
            allPassed=false;std::cerr<<"Award failed level="<<level<<" replay="<<replay<<" Hz="<<hz<<" message="<<error.what()<<'\n';
        }
        fixtureNestedPump={};UI::KillAlmanacDialog();UI::KillStoreScreen();
        UI::KillAwardScreen();UI::KillCreditScreen();UI::KillChallengeScreen();UI::KillGameSelector();
        Lawn::KillBoard();App::ProcessSafeDeleteList();
    }
    Require(allPassed,"Award routes have failed cases; inspect per-case output");
    std::cout<<"PASS actual Adventure award routes: fifty levels/first/replay/four schedules, nested Almanac/Store inputs, Garden tutorial and Credits\n";
}

void LateLifecycleRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        Rect bounds=App::screenBounds;
        BoardResult result=Lawn::boardResult;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        void Close() {
            fixtureNestedPump={};UI::KillDialog(DIALOG_ZEN_SELL);
            Lawn::KillBoard();App::ProcessSafeDeleteList();
        }
        ~Restore() {
            if (UI::board) Close();
            Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;App::screenBounds=bounds;Lawn::boardResult=result;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    Require(!UI::board && !UI::gameSelector, "Lifecycle fixture requires an empty route");
    {
        PlayerInfo player;
        ZenGarden garden;
        Lawn::playerInfo = &player;
        Lawn::zenGarden = &garden;
        Lawn::gameMode = GAMEMODE_ADVENTURE;
        // Missing debug font fails after the cursor and seed bank have been built.
        {
            struct RestoreFont
            {
                _Font* saved = std::exchange(FONT_TINYBOLD, nullptr);
                ~RestoreFont() { FONT_TINYBOLD = saved; }
            } restoreFont;
            bool failed = false;
            try { BoardState::Initialize(); }
            catch (const FontNotConfigured&) { failed = true; }
            Require(failed && !UI::board && !BoardState::plants.Size() && !BoardState::zombies.Size(),
                "Failed level initialization left a board or shared pools active");
        }
        Lawn::MakeNewBoard();
        auto* first = UI::board;
        bool rejected = false;
        try { BoardState::Initialize(); }
        catch (const std::logic_error&) { rejected = true; }
        Require(rejected && UI::board == first, "Duplicate initialization replaced an active board");
        first->mPlantsEaten = 42;
        first->AddProjectile(300, 120, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
        {
            WidgetLifetimeHold hold(*first);
            Lawn::MakeNewBoard();
            App::ProcessSafeDeleteList();
            Require(UI::board != first && first->mPlantsEaten == 42,
                "A held board was overwritten during a level switch");
        }
        Require(BoardState::projectiles.Size() == 0,
            "The new level inherited an old projectile");
        auto* next = UI::board;
        next->AddProjectile(300, 120, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
        next->mPlantsEaten = 7;
        App::ProcessSafeDeleteList();
        Require(UI::board == next && next->mPlantsEaten == 7 && BoardState::projectiles.Size() == 1,
            "Deferred board destruction invalidated its successor");
        Lawn::MakeNewBoard();
        Require(UI::board->mPlantsEaten == 0 && BoardState::projectiles.Size() == 0,
            "New board did not start with clean pools");
        Lawn::KillBoard();
        App::ProcessSafeDeleteList();
        Require(!UI::board, "A retired board remained active");

        BoardState::Initialize();
        UI::board->AddProjectile(300, 120, BoardDrawPlacement::BeforeBackdrop(), 1, PROJECTILE_PEA);
        BoardState::Release(BoardState::ReleaseMode::Shutdown);
        BoardState::Release(BoardState::ReleaseMode::Shutdown);
        Require(!UI::board && !BoardState::projectiles.Size(), "Shutdown retained level state");
        Lawn::playerInfo = restore.player;
        Lawn::zenGarden = restore.garden;
        Lawn::gameMode = restore.mode;
        std::cout << "PASS overlapping board lifetimes and storage reuse\n";
    }
    {
        const auto initialAnimations = clocks.Size();
        const auto initialAttachments = Effects::animations->mAnimations.Size() + Effects::particles->AttachedClusterCount();
        const auto initialClusters = Effects::particles->mClusters.Size();
        const auto initialTracks = ReanimationHolder::TrackInstanceCount();
        // The challenge list can return to the menu without creating a board
        // or clearing the global pools. The old widget may still await deletion.
        UI::ShowGameSelector();
        UI::gameSelector->AddTrophySparkle();
        for (const auto id : UI::gameSelector->mFlowerReanimID)
        {
            auto* flower = clocks.Find(id);
            Require(flower && !clocks.IsIndependent(*flower), "Menu flower lost its track owner");
        }
        UI::KillGameSelector();
        Require(clocks.Size() == initialAnimations && ReanimationHolder::TrackInstanceCount() == initialTracks &&
            Effects::animations->mAnimations.Size() + Effects::particles->AttachedClusterCount() == initialAttachments &&
            Effects::particles->mClusters.Size() == initialClusters,
            "Retired selector left effects in the shared pools");
        UI::ShowGameSelector();
        App::ProcessSafeDeleteList();
        for (const auto id : UI::gameSelector->mFlowerReanimID)
            Require(clocks.Find(id), "Deferred selector destruction removed a successor flower");
        UI::KillGameSelector();
        App::ProcessSafeDeleteList();
        std::cout << "PASS selector effect retirement and deferred slot reuse\n";
    }
    constexpr std::array<unsigned long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    bool allPassed=true;
    for(const auto mode:{GAMEMODE_ADVENTURE,GAMEMODE_MINIGAME_FINAL_BOSS})
    for(const int hz:{100,30,240,0})
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=51;profile.mLevel=50;profile.mFinishedAdventure=mode==GAMEMODE_ADVENTURE?0:1;
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        Lawn::gameMode=mode;Lawn::gameScene=SCENE_PLAYING;Lawn::boardResult=BOARDRESULT_NONE;
        clocks.mVisualTimeNs=clocks.mBattleTimeNs=0;Sexy::gLegacyTickPhaseNs=0;Sexy::SRand(0xB05517);
        {
            ScopedBoard board;
            try {
                board.mLevel=50;board.mBackground=BACKGROUND_5_ROOF;
                board.mCurrentWave=6;board.mNumWaves=20;board.mTotalSpawnedWaves=0;
                board.mSeedBank->mNumPackets=0;
                for(int row=0;row<MAX_GRID_SIZE_Y;++row) {
                    board.mPlantRow[row]=row==5?PLANTROW_DIRT:PLANTROW_NORMAL;
                    board.mIceMinX[row]=1000;board.mIceTimer[row].Arm(board.mFieldTimeNs, 0);board.mIceParticleID[row]=PARTICLECLUSTERID_NULL;
                    if(row<5) for(int col=0;col<9;++col) board.NewPlant(col,row,SEED_WALLNUT,SEED_NONE)->mPlantHealth=1'000'000;
                }
                auto* boss=board.AddZombieInRow(ZOMBIE_BOSS,0,0);
                int stage=0;bool firstAttack=false,secondAttack=false,dying=false;
                for(int sequence=0;board.mLevelTimeNs<90'000'000'000ULL&&!board.HasLevelAwardDropped();++sequence) {
                    if(boss->Visuals().mZombiePhase==PHASE_BOSS_IDLE) {
                        if(stage==0) {
                            const int desired=boss->mBodyMaxHealth*4/5-1;
                            boss->TakeDamage(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs,boss->mBodyHealth-desired,0U);
                            Require(boss->GetBodyDamageIndex()==1,"Boss first damage boundary failed");stage=1;
                        } else if(stage==1&&firstAttack) {
                            const int desired=boss->mBodyMaxHealth/2-1;
                            boss->TakeDamage(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs,boss->mBodyHealth-desired,0U);
                            Require(boss->GetBodyDamageIndex()==2,"Boss second damage boundary failed");stage=2;
                        } else if(stage==2&&secondAttack) {
                            boss->TakeDamage(board.mLevelTimeNs,clocks.mVisualTimeNs,board.mLevelTimeNs,boss->mBodyHealth+100,0U);
                            Require(boss->mBodyHealth==1,"Boss lethal damage bypassed its one-health death sentinel");stage=3;
                        }
                    }
                    const auto step=hz?1'000'000'000ULL/hz:jitter[sequence%jitter.size()];
                    Sexy::ApplySimulationStep(step);board.mLevelTimeNs+=step;
                    clocks.mVisualTimeNs+=step;clocks.mBattleTimeNs=board.mLevelTimeNs;
                    Effects::UpdateAt(clocks.mVisualTimeNs, clocks.mBattleTimeNs, clocks.mBattleTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);
                    board.UpdateGameObjects(step);
                    firstAttack|=stage==1&&boss->mBoss->mBossMode==1&&boss->Visuals().mZombiePhase==PHASE_BOSS_BUNGEES_ENTER;
                    secondAttack|=stage==2&&boss->mBoss->mBossMode==2&&boss->Visuals().mZombiePhase==PHASE_BOSS_DROP_RV;
                    dying|=boss->Visuals().mZombiePhase==PHASE_ZOMBIE_DYING;
                }
                int awards=0;Pickup* award=nullptr;
                for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
                {
                    if (!BoardState::pickups.IsAllocated(poolSlot))
                        continue;
                    award = &BoardState::pickups[poolSlot];
                    if(award->IsLevelAward()) ++awards;
                }
                Require(stage==3&&firstAttack&&secondAttack&&dying&&board.HasLevelAwardDropped()&&
                    Lawn::boardResult==BOARDRESULT_WON&&awards==1,
                    "Boss damage stages/death did not produce exactly one real level award");
                std::cout<<"Lifecycle boss mode="<<int(mode)<<" Hz="<<hz<<" stage="<<stage<<" bungee="<<firstAttack
                    <<" rv="<<secondAttack<<" dying="<<dying<<" awards="<<awards<<" elapsedNs="<<board.mLevelTimeNs<<" ok=1\n";
            } catch(const std::exception& error) {
                allPassed=false;std::cerr<<"Lifecycle boss failed mode="<<int(mode)<<" Hz="<<hz<<" message="<<error.what()<<'\n';
            }
        }
        UI::board=nullptr;
    }
    for(const int hz:{100,30,240,0})
    for(const bool accept:{false,true})
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=52;profile.mLevel=50;profile.mFinishedAdventure=1;profile.mCoins=1000;
        profile.mNumPottedPlants=3;
        for(int index=0;index<3;++index) {
            auto& spec=profile.mPottedPlant[index];spec.InitializePottedPlant(index==1?SEED_SUNFLOWER:SEED_PEASHOOTER);
            spec.mWhichZenGarden=GARDEN_MAIN;spec.mPlantAge=PLANTAGE_FULL;spec.mX=index+1;spec.mY=1;
            spec.mLastNeedFulfilledTime=garden.mFrameTime;
        }
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;Sexy::gLegacyTickPhaseNs=0;
        App::screenBounds=Rect(-300,0,1400,600);Sexy::SRand(0x5A1E);
        int confirmations=0;unsigned long long wait=0;
        fixtureNestedPump=[&](bool* updated) {
            auto* dialog=static_cast<LawnDialog*>(App::GetDialog(DIALOG_ZEN_SELL));
            Require(dialog!=nullptr,"Garden sale waited on an unexpected dialog");
            Require(++confirmations<10,"Garden sale confirmation did not close");
            dialog->ButtonDepress(accept?Dialog::ID_YES:Dialog::ID_NO);
            const auto step=hz?1'000'000'000ULL/hz:jitter[confirmations%jitter.size()];
            wait+=step;Sexy::ApplySimulationStep(step);Lawn::UpdateFrames();
            if(updated) *updated=true;
            App::ProcessSafeDeleteList();return true;
        };
        try {
            Lawn::PreNewGame(GAMEMODE_LIMBO_ZEN_GARDEN,false);
            UI::KillSeedChooserScreen();Lawn::StartPlaying();
            auto& board=*UI::board;
            Plant* sale=nullptr;Plant* item=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::plants.IsAllocated(poolSlot))
                    continue;
                item = &BoardState::plants[poolSlot];
                if (item->IsDead()) continue;
                if(item->Appearance().mPottedPlantIndex==1) sale=item;
            }
            Require(sale!=nullptr,"Garden sale target is not instantiated");
            const auto id=BoardState::plants.IDOf(sale);
            const int price=garden.GetPlantSellPrice(sale);
            garden.MouseDownWithMoneySign(sale);
            Require(confirmations==1&&!App::GetDialog(DIALOG_ZEN_SELL),"Garden sale did not use one real confirmation");
            Require(profile.mCoins==1000+int(accept)*price&&profile.mNumPottedPlants==3-int(accept),
                "Garden sale charged the wrong balance or removed the wrong number of records");
            if(accept) {
                Require(!BoardState::plants.Find(id),"Sold Garden plant was not released");
                Require(profile.mPottedPlant[1].mSeedType==SEED_PEASHOOTER,"Garden sale did not compact the surviving record");
            } else Require(BoardState::plants.Find(id)&&profile.mPottedPlant[1].mSeedType==SEED_SUNFLOWER,
                "Declining the sale changed its target");
            int live=0,pots=0;item=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::plants.IsAllocated(poolSlot))
                    continue;
                item = &BoardState::plants[poolSlot];
                if (item->IsDead()) continue;
                if(item->Appearance().mPottedPlantIndex==-1) {
                    Require(item->mSeedType==SEED_FLOWERPOT,"Garden has an unexpected unowned live plant");
                    ++pots;continue;
                }
                Require(item->Appearance().mPottedPlantIndex>=0&&item->Appearance().mPottedPlantIndex<profile.mNumPottedPlants,
                    "Garden sale left a surviving plant with an invalid record index");
                ++live;
            }
            Require(live==profile.mNumPottedPlants&&pots==live,"Garden record, plant and supporting pot counts disagree after sale");
            std::cout<<"Lifecycle sale Hz="<<hz<<" accept="<<accept<<" price="<<price<<" coins="<<profile.mCoins
                <<" records="<<profile.mNumPottedPlants<<" live="<<live<<" pots="<<pots<<" waitNs="<<wait<<" ok=1\n";
        } catch(const std::exception& error) {
            allPassed=false;std::cerr<<"Lifecycle sale failed Hz="<<hz<<" accept="<<accept<<" message="<<error.what()<<'\n';
        }
        restore.Close();
    }
    Require(allPassed,"Late lifecycle routes have failed cases; inspect per-case output");
    std::cout<<"PASS actual late lifecycle: eight Boss damage/death routes and eight real Garden sale confirmations\n";
}

void WhackGraveBusterTouchRuntime()
{
    PlayerInfo profile; ZenGarden garden; PoolEffect pool;
    profile.mId=54; profile.mLevel=15;
    pool.PoolEffectInitialize();
    auto* oldPlayer=Lawn::playerInfo; auto* oldGarden=Lawn::zenGarden; auto* oldPool=Lawn::poolEffect;
    struct Restore { PlayerInfo* player; ZenGarden* garden; PoolEffect* pool;
        ~Restore(){ Lawn::KillBoard(); App::ProcessSafeDeleteList(); Lawn::playerInfo=player; Lawn::zenGarden=garden; Lawn::poolEffect=pool; }
    } restore{oldPlayer,oldGarden,oldPool};
    Lawn::playerInfo=&profile; Lawn::zenGarden=&garden; Lawn::poolEffect=&pool;
    auto& clocks=*Effects::animations;
    clocks.mVisualTimeNs=123'456'789'000; clocks.mBattleTimeNs=0;
    Sexy::gLegacyTickPhaseNs=0; Sexy::ApplySimulationStep(10'000'000); Sexy::SRand(0x6A8E5);
    Lawn::PreNewGame(GAMEMODE_ADVENTURE,false); UI::KillSeedChooserScreen(); Lawn::StartPlaying();
    auto& board=*UI::board;
    auto tick=[&]() { clocks.mVisualTimeNs+=10'000'000; board.Update(); };
    Require(board.mLevel==15&&Lawn::IsWhackAZombieLevel(),"Missing 2-5 adventure setup");
    for(int frame=0;frame<4000&&BoardState::zombies.Size()==0;++frame) tick();
    Zombie* zombie=nullptr;
    for (unsigned slot = 0; slot < BoardState::zombies.AllocationEnd(); ++slot)
    {
        if (!BoardState::zombies.IsAllocated(slot))
            continue;
        if (BoardState::zombies[slot].IsDead()) continue;
        zombie = &BoardState::zombies[slot];
        break;
    }
    Require(zombie,"2-5 did not spawn a zombie");
    for(int frame=0;frame<100&&!zombie->IsDeadOrDying()&&zombie->Visuals().mZombiePhase==PHASE_RISING_FROM_GRAVE;++frame) tick();
    const auto rect=zombie->GetZombieRect();
    const auto whackID = board.ZombieGetID(zombie);
    const TouchEvent whack{101,rect.mX+rect.mWidth/2,rect.mY+rect.mHeight/2+20};
    board.TouchBegan(whack); board.TouchEnded(whack);
    Require(!board.ZombieTryToGet(whackID),"Touch did not whack the first enemy");
    std::cout<<"hit first zombie\n";
    board.mSunMoney=500; board.RefreshHudLayout();
    auto& card=board.mSeedBank->mSeedPackets[1];
    Require(card.mPacketType==SEED_GRAVEBUSTER&&card.CanPickUp(),"Grave Buster card cannot be picked up");
    const int seedBankX = static_cast<int>(board.mSeedBank->mX - board.mX);
    const int seedBankY = static_cast<int>(board.mSeedBank->mY - board.mY);
    const TouchEvent choose{102, seedBankX + static_cast<int>(card.mX) + 20, seedBankY + static_cast<int>(card.mY) + 30};
    board.TouchBegan(choose); board.TouchEnded(choose);
    auto& cursor=*board.mTouchState->selection->cursor;
    Require(cursor.mType==SEED_GRAVEBUSTER,"Touch did not retain Grave Buster selection");
    auto& unavailable=board.mSeedBank->mSeedPackets[0];
    unavailable.mActive=false; unavailable.mRefreshing=true;
    const TouchEvent switchCard{104, seedBankX + static_cast<int>(unavailable.mX) + 20, choose.y};
    board.TouchBegan(switchCard);
    std::cout<<"unavailable card press: cursor="<<int(cursor.mCursorType)<<" reanim="<<int(cursor.mReanimCursorID)<<"\n";
    Require(cursor.mCursorType==CURSOR_TYPE_HAMMER &&
        Effects::ReanimationTryToGet(cursor.mReanimCursorID),"Returning to the hammer left it without an animation");
    const auto hammerId=cursor.mReanimCursorID;
    const TouchEvent moved{104,420,440};
    board.TouchMoved(moved); tick();
    Require(cursor.mReanimCursorID==hammerId,"Moving the hammer reallocated its animation");
    auto& render=*App::ddInterface->mRenderInterface;
    auto* target=render.CreateRenderImage(800,600);
    { GpuImageDrawScope scope(render,target); Graphics g(target); board.DrawTouchCursors(&g); }
    render.Flush(); delete target;
    board.TouchEnded(switchCard);
    board.TouchBegan(choose); board.TouchEnded(choose);
    Require(cursor.mType==SEED_GRAVEBUSTER, "Could not reselect Grave Buster after switching cards");
    GridItem* grave=nullptr;
    for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, grave)&&grave->mGridItemType!=GRIDITEM_GRAVESTONE; ){}
    Require(grave&&grave->mGridItemType==GRIDITEM_GRAVESTONE,"Could not find initial grave");
    const int col=grave->mGridX, row=grave->mGridY;
    const TouchEvent plant{103,board.GridToPixelX(col,row)+40,board.GridToPixelY(col,row)+35};
    board.TouchBegan(plant); tick(); board.TouchEnded(plant);
    std::cout<<"placed plant, selected="<<int(cursor.mCursorType)<<"\n";
    for(int frame=0;frame<650&&board.GetGraveStoneAt(col,row);++frame) tick();
    Require(board.GetGraveStoneAt(col,row)==nullptr&&board.mGravesCleared==1,"Grave Buster did not eat the grave");
    std::cout<<"grave was eaten normally\n";

    std::cout<<"PASS 2-5 touch whack, select, plant, consume grave and switch to an unavailable slot\n";
}

void GraveSpawnRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        Rect bounds=App::screenBounds;
        BoardResult result=Lawn::boardResult;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        void Close(){Lawn::KillBoard();App::ProcessSafeDeleteList();}
        ~Restore(){
            if (UI::board) Close();
            Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;App::screenBounds=bounds;Lawn::boardResult=result;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;auto& clocks=*Effects::animations;
            clocks.mVisualTimeNs=visual;clocks.mBattleTimeNs=battle;}
    } restore{};
    Require(!UI::board,"Grave rules fixture requires an empty application Board route");
    constexpr std::array<unsigned long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    bool passed=true;
    for(const auto mode:{GAMEMODE_ADVENTURE,GAMEMODE_SURVIVAL_NORMAL_STAGE_2,
        GAMEMODE_SURVIVAL_HARD_STAGE_2,GAMEMODE_SURVIVAL_ENDLESS_STAGE_2})
    for(int hz:{100,30,240,0})
    for(int variant=0;variant<(mode==GAMEMODE_ADVENTURE?4:3);++variant)
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=53;profile.mLevel=mode==GAMEMODE_ADVENTURE?std::array{11,14,16,20}[variant]:11;
        profile.mFinishedAdventure=1;
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;Sexy::gLegacyTickPhaseNs=0;Sexy::SRand(0x6A8E+variant);
        try {
            Lawn::PreNewGame(mode,false);UI::KillSeedChooserScreen();Lawn::StartPlaying();
            auto& board=*UI::board;
            Require(board.mBackground==BACKGROUND_2_NIGHT&&board.mEnableGraveStones,"Grave mode did not enter a live night battle");
            const int limit=mode==GAMEMODE_SURVIVAL_NORMAL_STAGE_2?8:12;
            if(mode!=GAMEMODE_ADVENTURE) {
                board.ClearGridItems();
                const int requested=variant==0?0:limit-2+variant;
                for(int col=4;col<9&&board.GetGraveStonesCount()<requested;++col)
                    for(int row=0;row<5&&board.GetGraveStonesCount()<requested;++row) board.AddAGraveStone(col,row);
                Require(board.GetGraveStonesCount()==requested,"Grave fixture could not establish its intended limit boundary");
            }
            const int initial=board.GetGraveStonesCount();
            board.mCurrentWave=0;board.SpawnZombieWave(board.mLevelTimeNs);
            Require(board.GetGraveStonesCount()==initial,"An ordinary early wave unexpectedly grew a grave");
            board.RemoveAllZombies();
            board.mCurrentWave=board.mNumWaves-1;board.SpawnZombieWave(board.mLevelTimeNs);
            const int expected=initial+int(mode!=GAMEMODE_ADVENTURE&&initial<limit);
            Require(board.GetGraveStonesCount()==expected,"Final night wave grave count differs from the retail rule");
            if(expected>initial) {
                GridItem* grave=nullptr;std::int64_t earliest=INT64_MAX;
                for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, grave); ) if(grave->mGridItemType==GRIDITEM_GRAVESTONE)
                    earliest=std::min(earliest,grave->mStateStartTimeNs);
                Require(earliest>=static_cast<std::int64_t>(board.mLevelTimeNs),"Battle grave was initialized as already risen");
            }
            std::cout<<"Grave wave mode="<<int(mode)<<" level="<<profile.mLevel<<" Hz="<<hz<<" initial="<<initial
                <<" final="<<board.GetGraveStonesCount()<<" limit="<<(mode==GAMEMODE_ADVENTURE?0:limit)<<" ok=1\n";
        } catch(const std::exception& error){passed=false;std::cerr<<"Grave wave failed mode="<<int(mode)<<" Hz="<<hz<<" message="<<error.what()<<'\n';}
        restore.Close();
    }
    for(const auto mode:{GAMEMODE_ADVENTURE,GAMEMODE_MINIGAME_WHACK_A_ZOMBIE})
    for(int hz:{100,30,240,0})
    for(bool depleted:{false,true})
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=54;profile.mLevel=15;profile.mFinishedAdventure=1;
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;Sexy::gLegacyTickPhaseNs=0;Sexy::SRand(0x6A8E5);
        try {
            Lawn::PreNewGame(mode,false);UI::KillSeedChooserScreen();Lawn::StartPlaying();
            auto& board=*UI::board;
            Require(board.GetGraveStonesCount()==9,"Whack initial grave count differs from retail");
            if(depleted) {
                int keep=0;GridItem* grave=nullptr;
                for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, grave); )
                    if (grave->mGridItemType == GRIDITEM_GRAVESTONE && ++keep > 2)
                        board.FreeGridItem(BoardState::gridItems.IndexOf(grave));
            }
            const int initial=board.GetGraveStonesCount();
            Require(initial==(depleted?2:9),"Whack grave-removal fixture failed");
            std::vector<unsigned long long> events;std::vector<int> counts;
            int previous=initial,sequence=0;
            while(board.mLevelTimeNs<62'000'000'000ULL) {
                const auto step=std::min<unsigned long long>(hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()],62'000'000'000ULL-board.mLevelTimeNs);
                Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;board.Update();
                board.RemoveAllZombies();
                const int count=board.GetGraveStonesCount();
                if(count!=previous) {events.push_back(board.mLevelTimeNs);counts.push_back(count);previous=count;}
                Require(Lawn::gameScene==SCENE_PLAYING,"Whack timing fixture unexpectedly left battle");
            }
            Require(events.size()==3,"Whack did not grow graves three times during its first 62 seconds");
            const unsigned long long tolerance=hz?1'000'000'000ULL/hz:32'333'333;
            for(int event=0;event<3;++event) {
                const unsigned long long expected=21'000'000'000ULL+event*20'000'000'000ULL;
                Require(events[event]>=expected&&events[event]-expected<=tolerance,"Whack grave growth does not follow the retail 21/41/61-second schedule");
                Require(counts[event]==(depleted?5:10)+event,"Whack did not refill to five, then add one per growth event");
                std::cout<<"Grave whack mode="<<int(mode)<<" Hz="<<hz<<" depleted="<<depleted<<" event="<<event
                    <<" timeNs="<<events[event]<<" count="<<counts[event]<<" ok=1\n";
            }
        } catch(const std::exception& error){passed=false;std::cerr<<"Grave whack failed mode="<<int(mode)<<" Hz="<<hz<<" depleted="<<depleted<<" message="<<error.what()<<'\n';}
        restore.Close();
    }
    Require(passed,"Grave generation rules have failed scenarios; inspect per-case output");
    std::cout<<"PASS actual grave generation: 52 night wave boundaries and 16 Whack 62-second timelines at four schedules\n";
}

void AtlasTransparentEdges()
{
    auto& render=*App::ddInterface->mRenderInterface;
    auto* decoded=ImageLib::GetImage("compiled/reanim/gravebuster.atlas.png",false);
    Require(decoded && decoded->mBits && !decoded->HasComposition(),"Cannot decode Gravebuster atlas");
    Image reference,raw;
    reference.SetBits(decoded->mBits,decoded->mWidth,decoded->mHeight);
    raw.SetBits(decoded->mBits,decoded->mWidth,decoded->mHeight);
    reference.mGpuSamplingFlags|=GpuVertex::kAlphaEdgeFilter;
    const TextureRegion region{0,0,1,1,decoded->mWidth,decoded->mHeight};
    const TextureSource uploaded{render.UploadAtlasTexture(decoded),0};
    Require(!decoded,"Atlas retained decoded pixels after upload");
    struct Target{Image* image;~Target(){delete image;}} target{render.CreateRenderImage(769,677)};
    bool passed=true;unsigned changed=0;
    for(float offset:{0.f,.375f})
    {
        SexyMatrix3 transform;transform.LoadIdentity();
        transform.m00=6.125f;transform.m01=0;transform.m02=7.f+offset;
        transform.m10=0;transform.m11=5.375f;transform.m12=8.f+offset;
        const auto capture=[&](const TextureSource& source) {
            {
                GpuImageDrawScope destination(render,target.image);
                // The scene uses independent straight-RGB/alpha sampling.
                // A generated render target normally premultiplies each tap;
                // request scene semantics explicitly for this readback fixture.
                GpuImageSamplingScope sampling(GpuVertex::kIndependentColorFilter);
                Graphics graphics(target.image);
                graphics.mColor=Color(35,71,109);graphics.FillRect(0,0,769,677);
                render.BltTransformed(source,nullptr,Color::White,Graphics::DRAWMODE_NORMAL,region,transform);
            }
            return render.ReadImagePixels(*target.image).pixels;
        };
        const auto original=capture({render.CreateImageTexture(&raw),0});
        const auto expected=capture({render.CreateImageTexture(&reference),reference.mGpuSamplingFlags});
        const auto actual=capture(uploaded);
        int maximum=0;
        for(std::size_t i=0;i<actual.size();++i) {
            changed+=actual[i]!=original[i];
            for(unsigned shift:{0u,8u,16u,24u})
                maximum=std::max(maximum,std::abs(int((actual[i]>>shift)&255)-int((expected[i]>>shift)&255)));
        }
        passed&=maximum<=2;
        std::cout<<"Atlas transparent edges linear offset="<<offset<<" maxError="<<maximum<<'\n';
        if(offset!=0) {
            Require(ImageLib::WritePNGImage("gravebuster-atlas-raw.png",769,677,original) &&
                ImageLib::WritePNGImage("gravebuster-atlas-repaired.png",769,677,actual),"Cannot write atlas edge comparison");
        }
    }
    Require(passed,"Atlas upload leaked transparent RGB instead of matching the legacy edge repair");
    Require(changed>0,"Atlas edge fixture did not exercise transparent RGB interpolation");
    std::cout<<"PASS atlas edge repair: actual Gravebuster PNG, bilinear, integral/fractional, legacy shader oracle, upload-discard\n";
}

void HudAndGraveSeamsRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;ZenGarden* garden=Lawn::zenGarden;PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;GameScenes scene=Lawn::gameScene;Rect bounds=App::screenBounds;BoardResult result=Lawn::boardResult;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs,battle=Effects::animations->mBattleTimeNs;
        void Close(){Lawn::KillBoard();App::ProcessSafeDeleteList();}
        ~Restore(){
            if (UI::board) Close();
            Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;Lawn::gameMode=mode;Lawn::gameScene=scene;
            App::screenBounds=bounds;Lawn::boardResult=result;Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;
            Sexy::gWholeLegacyTicks=whole;Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            auto& c=*Effects::animations;c.mVisualTimeNs=visual;c.mBattleTimeNs=battle;}
    } restore{};
    Require(!UI::board,"HUD seam fixture requires an empty Board route");
    PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
    profile.mId=56;profile.mLevel=11;profile.mFinishedAdventure=1;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
    auto& render=*App::ddInterface->mRenderInterface;
    struct Target{Image* image;~Target(){delete image;}} slotTarget{render.CreateRenderImage(1400,600)},gallery{render.CreateRenderImage(1280,480)};
    bool passed=true;std::array<std::vector<unsigned int>,2> references;
    for(const Rect bounds:{Rect(0,0,800,600),Rect(0,0,1400,600),Rect(-300,0,1400,600)})
    for(int bankY:{0,-40})
    for(int boardX:{0,-160,120})
    {
        App::screenBounds=Rect(0,0,800,600);clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;
        Lawn::PreNewGame(GAMEMODE_MINIGAME_SLOT_MACHINE,false);UI::KillSeedChooserScreen();Lawn::StartPlaying();
        App::screenBounds=bounds;auto& board=*UI::board;board.mX=boardX;board.mY=17;
        board.mSeedBank->mY=bankY;board.mChallenge->mSlotMachineRollCount=3;
        // Playing normally has camera X=0. For synthetic camera positions,
        // isolate the handle from unrelated seed-card hit regions.
        if(boardX!=0) board.mSeedBank->mNumPackets=0;
        {
            GpuImageDrawScope scope(render,slotTarget.image);Graphics graphics(slotTarget.image);
            graphics.mColor=Color(20,45,30);graphics.FillRect(0,0,1400,600);
            graphics.Translate(board.mX-bounds.mX,board.mY-bounds.mY);
            board.mChallenge->DrawSlotMachine(&graphics);
        }
        const auto pixels=render.ReadImagePixels(*slotTarget.image);
        auto& reference=references[bankY==0?0:1];
        if(reference.empty()) reference=pixels.pixels;
        const bool same=reference==pixels.pixels;
        const int x=500+bounds.mX-board.mX,y=std::max(5,bankY+40)+bounds.mY-board.mY;
        HitResult hit;board.MouseHitTest(x,y,&hit);
        const bool hits=hit.mObjectType==OBJECT_TYPE_SLOT_MACHINE_HANDLE;
        const bool tooltip=board.mChallenge->UpdateToolTip(hit);
        const auto rect=board.mChallenge->SlotMachineGetHandleRect();
        passed&=same&&hits&&tooltip;
        std::cout<<"Slot HUD width="<<bounds.mWidth<<" left="<<bounds.mX<<" boardX="<<boardX<<" bankY="<<bankY
            <<" same="<<same<<" hit="<<hits<<" tooltip="<<tooltip<<" rectX="<<rect.mX<<'\n';
        if(hits) {
            board.mSunMoney=50;board.MouseDown(x,y,1);
            passed&=board.mSunMoney==25&&board.mChallenge->mChallengeState==STATECHALLENGE_SLOT_MACHINE_ROLLING;
        }
        restore.Close();
    }
    App::screenBounds=Rect(0,0,800,600);clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;
    Lawn::PreNewGame(GAMEMODE_ADVENTURE,false);UI::KillSeedChooserScreen();Lawn::StartPlaying();
    auto& board=*UI::board;board.ClearGridItems();board.mNextZombieWaveTimeNs = static_cast<long long>(board.mLevelTimeNs) + (100000) * 10'000'000LL;board.mSunCountDown.Arm(board.mFieldTimeNs, 100000);
    auto* grave=board.AddAGraveStone(3,1);grave->mStateStartTimeNs=-1'000'000'000;
    auto* plant=board.NewPlant(3,1,SEED_GRAVEBUSTER,SEED_NONE);
    constexpr std::array<unsigned long long,24> samples{0,100'000'000,200'000'000,300'000'000,500'000'000,660'000'000,750'000'000,1'000'000'000,
        1'250'000'000,1'500'000'000,1'750'000'000,2'000'000'000,2'250'000'000,2'500'000'000,2'750'000'000,3'000'000'000,
        3'250'000'000,3'500'000'000,3'750'000'000,4'000'000'000,4'100'000'000,4'200'000'000,4'300'000'000,4'400'000'000};
    {
        GpuImageDrawScope scope(render,gallery.image);Graphics graphics(gallery.image);
        graphics.mColor=Color(45,90,45);graphics.FillRect(0,0,1280,480);
    }
    for(std::size_t index=0;index<samples.size();++index) {
        while(board.mLevelTimeNs<samples[index]) {
            const auto step=std::min<unsigned long long>(16'666'666,samples[index]-board.mLevelTimeNs);
            Sexy::ApplySimulationStep(step);clocks.mVisualTimeNs+=step;board.Update();
        }
        std::cout<<"Gravebuster seam frame="<<index<<" timeNs="<<board.mLevelTimeNs<<" state="<<int(plant->mState)
            <<" remainingNs="<<plant->StateCountdown().Remaining(board.mLevelTimeNs)<<" frame="<<Effects::ReanimationGet(plant->BodyReanimID())->mCurrentFrame<<'\n';
        GpuImageDrawScope scope(render,gallery.image);Graphics graphics(gallery.image);
        graphics.Translate(int(index%8)*160+40-board.GridToPixelX(3,1),int(index/8)*160+50-board.GridToPixelY(3,1));
        grave->DrawGraveStone(board, &graphics);
        ActorDrawScope translation(graphics, plant->mX, plant->mY);
        plant->Draw(board.mLevelTimeNs, &graphics);
    }
    const auto pixels=render.ReadImagePixels(*gallery.image);
    Require(ImageLib::WritePNGImage("gravebuster-seam-gallery.png",1280,480,pixels.pixels),"Cannot write Gravebuster seam gallery");
    restore.Close();
    Require(passed,"Slot HUD coordinates or image follow Board movement; inspect focused output");
    std::cout<<"PASS Slot HUD: eighteen camera/viewport/bank positions, fixed draw pixels, hit, tooltip and actual pull\n";
}

void LossRulesRuntime()
{
    auto& clocks=*Effects::animations;
    struct Restore {
        PlayerInfo* player=Lawn::playerInfo;ZenGarden* garden=Lawn::zenGarden;PoolEffect* pool=Lawn::poolEffect;
        GameMode mode=Lawn::gameMode;GameScenes scene=Lawn::gameScene;BoardResult result=Lawn::boardResult;
        Rect bounds=App::screenBounds;
        unsigned long long interval=Sexy::gUpdateIntervalNs,phase=Sexy::gLegacyTickPhaseNs;
        int whole=Sexy::gWholeLegacyTicks;
        double ticks=Sexy::gUpdateTicks,steps=Sexy::gStepsPerLegacyTick;
        std::int64_t visual=Effects::animations->mVisualTimeNs;
        std::int64_t battle=Effects::animations->mBattleTimeNs;
        ~Restore() {
            UI::KillDialog(DIALOG_GAME_OVER);
            if (UI::board) Lawn::KillBoard();
            UI::KillGameSelector();UI::KillChallengeScreen();
            App::ProcessSafeDeleteList();
            Lawn::playerInfo=player;Lawn::zenGarden=garden;Lawn::poolEffect=pool;
            Lawn::gameMode=mode;Lawn::gameScene=scene;Lawn::boardResult=result;App::screenBounds=bounds;
            Sexy::gUpdateIntervalNs=interval;Sexy::gLegacyTickPhaseNs=phase;Sexy::gWholeLegacyTicks=whole;
            Sexy::gUpdateTicks=ticks;Sexy::gStepsPerLegacyTick=steps;
            Effects::animations->mVisualTimeNs=visual;
            Effects::animations->mBattleTimeNs=battle;
        }
    } restore{};
    Require(!UI::board&&!UI::gameSelector&&!UI::challengeScreen,"Loss fixture requires an empty application route");
    Lawn::reanimatorCache->PrebuildCacheFrames();
    struct Entry {GameMode mode;int level;bool cutscene;};
    constexpr Entry entries[]{
        {GAMEMODE_ADVENTURE,1,true},{GAMEMODE_ADVENTURE,11,true},{GAMEMODE_ADVENTURE,21,true},
        {GAMEMODE_ADVENTURE,31,true},{GAMEMODE_ADVENTURE,41,true},{GAMEMODE_ADVENTURE,50,true},
        {GAMEMODE_MINIGAME_POGO_PARTY,50,true},{GAMEMODE_SURVIVAL_NORMAL_STAGE_1,50,true},
        {GAMEMODE_SURVIVAL_ENDLESS_STAGE_3,50,true},
        {GAMEMODE_MINIGAME_ZOMBIQUARIUM,50,false},{GAMEMODE_MINIGAME_LAST_STAND,50,false},
        {GAMEMODE_PUZZLE_I_ZOMBIE_1,50,false},{GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS,50,false},
        {GAMEMODE_SCARY_POTTER_ENDLESS,50,false}};
    constexpr std::array<unsigned long long,7> jitter{1'234'567,18'765'433,4'000'003,32'333'333,7'891'011,5'432'109,11'111'111};
    auto& render=*App::ddInterface->mRenderInterface;
    struct Target {Image* image;~Target(){delete image;}} target{render.CreateRenderImage(1400,600)};
    bool allPassed=true;int checked=0;
    for(const auto& entry:entries)
    for(const int width:{800,1400})
    for(const int hz:{100,30,240,0})
    for(const bool retry:{false,true})
    {
        PlayerInfo profile;ZenGarden garden;PoolEffect pool;pool.PoolEffectInitialize();
        profile.mId=51;profile.mLevel=entry.level;profile.mFinishedAdventure=1;
        Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;Lawn::poolEffect=&pool;
        Lawn::boardResult=BOARDRESULT_NONE;App::screenBounds=Rect((800-width)/2,0,width,600);
        clocks.mVisualTimeNs=123'456'789'000;clocks.mBattleTimeNs=0;
        Sexy::gLegacyTickPhaseNs=0;Sexy::SRand(0x10550+entry.level);
        unsigned long long elapsed=0;int sequence=0;
        try
        {
            std::cout<<"Loss begin mode="<<int(entry.mode)<<" level="<<entry.level<<" width="<<width<<" Hz="<<hz<<" retry="<<retry<<'\n';
            Lawn::PreNewGame(entry.mode,false);UI::board->RemoveCutsceneZombies();Lawn::StartPlaying();
            auto* board=UI::board;board->mDrawCount=1;board->mLevelTimeNs=31'234'567'890ULL;clocks.mBattleTimeNs=board->mLevelTimeNs;
            Zombie* intruder=nullptr;
            Zombie* frozenZombie=nullptr;
            Plant* frozenPlant=nullptr;
            std::int64_t frozenPlantPhase=0,frozenZombiePhase=0;
            if(entry.cutscene) {
                intruder=board->AddZombieInRow(ZOMBIE_NORMAL,1,0);intruder->Visuals().mX=-120;intruder->mRootBindingGeneration=0;
                frozenZombie=board->AddZombieInRow(ZOMBIE_NORMAL,1,0);frozenZombie->Visuals().mX=600;
                frozenPlant=board->NewPlant(5,1,SEED_PEASHOOTER,SEED_NONE);
                frozenZombiePhase=Effects::ReanimationGet(frozenZombie->BodyReanimID())->SamplePlayback().phaseNs;
                frozenPlantPhase=Effects::ReanimationGet(frozenPlant->BodyReanimID())->SamplePlayback().phaseNs;
            }
            board->ZombiesWon(intruder);
            const float intruderStartX=intruder?intruder->Visuals().mX:0;
            const float intruderStartY=intruder?intruder->Visuals().mY:0;
            const float intruderStartAltitude=intruder?intruder->Visuals().mAltitude:0;
            bool intruderMoved=false;
            const auto heldBattle=board->mLevelTimeNs;
            Require(Lawn::boardResult==BOARDRESULT_LOST,"ZombiesWon did not record a loss");
            if(entry.cutscene) Require(Lawn::gameScene==SCENE_ZOMBIES_WON&&!App::GetDialog(DIALOG_GAME_OVER),"Loss cutscene was skipped or showed its dialog immediately");
            else Require(App::GetDialog(DIALOG_GAME_OVER)&&board->mPaused,"Direct loss did not show its immediate modal");
            ReanimationID lossAnimation=ReanimationID::REANIMATIONID_NULL;
            bool animated=false;std::int64_t firstPhase=0;
            while(!App::GetDialog(DIALOG_GAME_OVER)&&elapsed<12'000'000'000ULL)
            {
                const auto step=hz?1'000'000'000ULL/hz:jitter[sequence++%jitter.size()];
                Sexy::ApplySimulationStep(step);Lawn::UpdateFrames();elapsed+=step;
                Require(board->mLevelTimeNs==heldBattle&&clocks.mBattleTimeNs==static_cast<std::int64_t>(heldBattle),"Loss movie advanced Board/Battle time");
                if(intruder){
                    intruderMoved|=intruder->Visuals().mX!=intruderStartX || intruder->Visuals().mY!=intruderStartY || intruder->Visuals().mAltitude!=intruderStartAltitude;
                    Require(frozenZombie->Visuals().mX==600 && Effects::ReanimationGet(frozenZombie->BodyReanimID())->SamplePlayback().phaseNs==frozenZombiePhase,
                        "Loss cutscene moved or animated a non-winning zombie");
                    Require(Effects::ReanimationGet(frozenPlant->BodyReanimID())->SamplePlayback().phaseNs==frozenPlantPhase,
                        "Loss cutscene advanced a frozen plant animation");
                }
                if(auto* movie=Effects::ReanimationTryToGet(board->mCutScene->mZombiesWonReanimID)) {
                    if(lossAnimation==ReanimationID::REANIMATIONID_NULL) {
                        lossAnimation=board->mCutScene->mZombiesWonReanimID;firstPhase=movie->SamplePlayback().phaseNs;
                    }
                    else {Require(lossAnimation==board->mCutScene->mZombiesWonReanimID,"Loss movie was created more than once");animated|=movie->SamplePlayback().phaseNs!=firstPhase;}
                }
            }
            auto* dialog=static_cast<GameOverDialog*>(App::GetDialog(DIALOG_GAME_OVER));
            Require(dialog&&board->mPaused,"Loss movie never reached the Game Over dialog");
            if(entry.cutscene) Require(elapsed>=11'000'000'000ULL&&elapsed<11'040'000'000ULL&&animated&&board->mCutScene->IsCutSceneOver(),
                "Loss movie timing or its visible animation did not complete");
            if(entry.cutscene)Require(intruderMoved,"Winning zombie did not perform its walk while Board time was frozen");
            const auto heldVisual=clocks.mVisualTimeNs;
            for(int i=0;i<3;++i) {Sexy::ApplySimulationStep(33'345'678);Lawn::UpdateFrames();}
            Require(App::GetDialog(DIALOG_GAME_OVER)==dialog&&board->mLevelTimeNs==heldBattle&&clocks.mVisualTimeNs==heldVisual,
                "Game Over duplicated its modal or advanced the frozen scene");
            {GpuImageDrawScope scope(render,target.image);Graphics graphics(target.image);
             graphics.Translate(-App::screenBounds.mX,0);board->Draw(&graphics);
             Graphics overlay(target.image);const auto point=dialog->GetAbsPos();overlay.Translate(point.mX-App::screenBounds.mX,point.mY);dialog->Draw(&overlay);}
            {WidgetLifetimeHold hold(*dialog);dialog->ButtonDepress(retry?Dialog::ID_FOOTER:1);}
            App::ProcessSafeDeleteList();
            Require(!App::GetDialog(DIALOG_GAME_OVER)&&profile.mLevel==entry.level,"Loss action retained its dialog or advanced Adventure progress");
            if(retry) Require(UI::board&&UI::board!=board&&Lawn::gameMode==entry.mode&&Lawn::gameScene==SCENE_LEVEL_INTRO&&
                UI::board->mLevelTimeNs==0&&Lawn::boardResult==BOARDRESULT_NONE,"Retry did not create a clean replacement level");
            else if(entry.mode==GAMEMODE_ADVENTURE)
                Require(!UI::board&&UI::gameSelector&&Lawn::gameScene==SCENE_MENU,"Adventure loss did not return to the selector");
            else {
                const auto page=Lawn::IsSurvivalMode()?CHALLENGE_PAGE_SURVIVAL:Lawn::IsPuzzleMode()?CHALLENGE_PAGE_PUZZLE:CHALLENGE_PAGE_CHALLENGE;
                Require(!UI::board&&UI::challengeScreen&&UI::challengeScreen->mPageIndex==page,"Loss returned to a wrong challenge page");
            }
            ++checked;std::cout<<"Loss primary mode="<<int(entry.mode)<<" level="<<entry.level<<" width="<<width<<" Hz="<<hz
                <<" retry="<<retry<<" cutscene="<<entry.cutscene<<" movieNs="<<elapsed<<" ok=1\n";
        }
        catch(const std::exception& error) {
            allPassed=false;std::cerr<<"Loss failed mode="<<int(entry.mode)<<" level="<<entry.level<<" width="<<width<<" Hz="<<hz
                <<" retry="<<retry<<" elapsedNs="<<elapsed<<" message="<<error.what()<<'\n';
        }
        UI::KillDialog(DIALOG_GAME_OVER);Lawn::KillBoard();UI::KillGameSelector();UI::KillChallengeScreen();App::ProcessSafeDeleteList();
    }
    Require(allPassed&&checked==224,"Loss rules have failed cases or an incomplete catalog");
    std::cout<<"PASS actual loss routes: 224 cutscene/direct-modal, frozen clocks, visible movie, retry and menu contexts\n";
}


Image* gTouchFrameReference=nullptr;

bool TouchFrameMatches(const std::vector<unsigned int>& actual,const std::vector<unsigned int>& expected)
{
    if(actual.size()!=expected.size()) return false;
    int maximum=0;
    for(size_t i=0;i<actual.size();++i)
        for(int shift=0;shift<32;shift+=8)
            maximum=std::max(maximum,std::abs(int((actual[i]>>shift)&255)-int((expected[i]>>shift)&255)));
    std::cout<<"Frame atlas/reference maximum channel difference="<<maximum<<'\n';
    // Repacking changes normalized UV rounding in hardware bilinear sampling.
    // Fractional translations can differ from the independent 104x144 texture
    // by one RGBA8 unit on Vulkan as well as GL; source pixels remain lossless.
    return maximum<=1;
}

void TouchPresentationRuntime(Board& board)
{
    Lawn::reanimatorCache->PrebuildCacheFrames();
    auto& render=*App::ddInterface->mRenderInterface;
    auto& manager=*App::widgetManager;
    auto& contact=*board.mTouchState->selection;
    auto& cursor=*contact.cursor;
    const auto savedType=cursor.mCursorType;
    const auto savedSeed=cursor.mType;
    const auto savedBackground=board.mBackground;
    Require(gTouchFrameReference&&gTouchFrameReference->mWidth==104&&
        gTouchFrameReference->mHeight==144,"Standalone TV selection frame is missing from the actual PAK");
    for(const int width:{800,1400}) {
        App::screenBounds=Rect((800-width)/2,0,width,600);manager.Resize(App::screenBounds,App::screenBounds);
        for(const bool shovel:{false,true}) {
                cursor.mCursorType=shovel?CURSOR_TYPE_SHOVEL:savedType;
                const auto& packet=board.mSeedBank->mSeedPackets[cursor.mSeedBankIndex];
                const Rect bounds=shovel?board.GetShovelButtonRect():Rect(App::screenBounds.mX+board.mSeedBank->mX+
                    packet.mX+packet.mOffsetX,board.mSeedBank->mY+packet.mY,packet.mWidth,packet.mHeight);
                std::unique_ptr<Image> actual(render.CreateRenderImage(width,600)),expected(render.CreateRenderImage(width,600));
                const auto draw=[&](Image* target,bool production) {
                    GpuImageDrawScope destination(render,target);Graphics g(target);
                    g.mColor=Color::Black;g.FillRect(0,0,width,600);g.Translate(-App::screenBounds.mX,0);
                    if(production) board.DrawTouchSelection(&g);
                    else {
                        for(int i=0;i<4;++i) {
                            const Rect source(i&1?62:0,i&2?108:0,42,36);
                            const Rect destination(i&1?bounds.mX+bounds.mWidth-18:bounds.mX-3,
                                i&2?bounds.mY+bounds.mHeight-15:bounds.mY-3,21,18);
                            g.DrawImage(gTouchFrameReference,destination,source);
                        }
                    }
                };
                draw(actual.get(),true);draw(expected.get(),false);render.Flush();
                const auto pixels=render.ReadImagePixels(*actual);
                Require(TouchFrameMatches(pixels.pixels,render.ReadImagePixels(*expected).pixels),
                    "Selection UVs or card/shovel/widescreen placement differ from independent pixel-crop reference");
                Require(std::count_if(pixels.pixels.begin(),pixels.pixels.end(),[](unsigned int p){return (p&255)>80;})>80,
                    "Retained selection did not draw visible blue corners");
                const auto name="touch-frame-"+std::to_string(width)+(shovel?"-shovel.png":"-card.png");
                Require(ImageLib::WritePNGImage(name,width,600,pixels.pixels),"Cannot write selection frame proof");
                // Exercise the actual bottom/top passes, with an opaque object
                // between them. A frame accidentally left in top UI will leak
                // blue pixels through this occluder.
                {
                    GpuImageDrawScope destination(render,actual.get());Graphics g(actual.get());
                    g.mColor=Color::Black;g.FillRect(0,0,width,600);g.Translate(-App::screenBounds.mX,0);
                    board.DrawUIBottom(&g);
                    g.mColor=Color(191,31,47);
                    g.FillRect(bounds.mX-5,bounds.mY-5,bounds.mWidth+10,bounds.mHeight+10);
                    board.DrawUITop(&g);
                }
                render.Flush();
                const auto occluded=render.ReadImagePixels(*actual);
                const auto expectedColor=0xffbf1f2fu;
                for(int py=std::max(0,bounds.mY-3);py<std::min(600,bounds.mY+bounds.mHeight+3);++py)
                    for(int px=std::max(0,bounds.mX-App::screenBounds.mX-3);
                        px<std::min(width,bounds.mX-App::screenBounds.mX+bounds.mWidth+3);++px)
                        Require(occluded.pixels.at(py*width+px)==expectedColor,
                            "Top UI redrew the card/tool frame over a later occluder");
            }
        }
        cursor.mCursorType=savedType;
        App::screenBounds=Rect(0,0,800,600);manager.Resize(App::screenBounds,App::screenBounds);
        for(const auto background:{BACKGROUND_1_DAY,BACKGROUND_3_POOL,BACKGROUND_5_ROOF}) {
            board.mBackground=background;
            const int col=background==BACKGROUND_5_ROOF?2:5,row=background==BACKGROUND_3_POOL?3:1;
            const int x=board.GridToPixelX(col,row),y=board.GridToPixelY(col,row);
            const int height=board.GridToPixelY(col,1)-board.GridToPixelY(col,0);
            const TouchEvent event{751,x+40,y+height/2};
            const auto savedSquare=board.mGridSquareType[col][row];
            board.mGridSquareType[col][row]=background==BACKGROUND_3_POOL?GRIDSQUARE_POOL:GRIDSQUARE_GRASS;
            Plant* support=background==BACKGROUND_3_POOL?board.NewPlant(col,row,SEED_LILYPAD,SEED_NONE):
                background==BACKGROUND_5_ROOF?board.NewPlant(col,row,SEED_FLOWERPOT,SEED_NONE):nullptr;
            cursor.mType=SEED_PEASHOOTER;
            for(const bool shovel:{false,true}) {
            cursor.mCursorType=shovel?CURSOR_TYPE_SHOVEL:savedType;
            Plant* shovelPlant=shovel?board.NewPlant(col,row,SEED_PEASHOOTER,SEED_NONE):nullptr;
            manager.TouchBegan(event);board.UpdateTouchCursors();
            Require(contact.preview->mGridX==col&&contact.preview->mGridY==row,"Guide preview cached the wrong planting cell");
            Require(shovel||contact.preview->mVisible,"Valid planting target did not enable its cached preview");
            std::unique_ptr<Image> target(render.CreateRenderImage(800,600));
            {
                GpuImageDrawScope destination(render,target.get());Graphics g(target.get());
                g.mColor=Color::Black;g.FillRect(0,0,800,600);board.DrawTouchPreviews(&g);
            }
            render.Flush();const auto pixels=render.ReadImagePixels(*target);
            if(shovel) {
                Require(std::all_of(pixels.pixels.begin(),pixels.pixels.end(),[](unsigned int p){return p==0xff000000u;}),
                    "Shovel drew planting guide bands over its target");
                Require(board.UpdateTouchHighlights()&&shovelPlant->mHighlighted,
                    "Removing shovel bands also removed its target plant glow");
                manager.TouchCanceled(event);
                shovelPlant->Die(board.mLevelTimeNs,Effects::animations->mVisualTimeNs,board.mLevelTimeNs);
                continue;
            }
            const auto brightness=[&](int px,int py){return pixels.pixels.at(py*800+px)&255;};
            const bool roof=background==BACKGROUND_5_ROOF;
            const int inset=roof?30:5;
            const unsigned int vertical=brightness(x+5,board.GridToPixelY(col,0)+inset);
            const unsigned int horizontal=brightness(board.GridToPixelX(8,row)+5,board.GridToPixelY(8,row)+inset);
            const unsigned int overlap=brightness(x+5,y+inset);
            Require(std::abs(int(vertical)-64)<=1&&std::abs(int(horizontal)-64)<=1&&
                std::abs(int(overlap)-128)<=1&&brightness(10,590)==0,
                "Plant guides did not match additive white alpha 64 with a twice-bright target");
            if(roof) {
                const int slopeY=board.GridToPixelY(col,0)+10;
                Require(brightness(x+5,slopeY)==0&&brightness(x+75,slopeY)>60,
                    "Roof column top is a rectangle/staircase instead of following its slope");
                const int rowSlopeY=y+10;
                Require(brightness(x+85,rowSlopeY)>60,
                    "Roof row band has a gap instead of joining adjacent column heights");
            }
            const auto name="touch-guides-"+std::to_string(int(background))+(shovel?"-shovel.png":"-plant.png");
            Require(ImageLib::WritePNGImage(name,800,600,pixels.pixels),"Cannot write planting guide proof");
            // Check the real blend against a colored background; normal alpha
            // compositing cannot satisfy this reference even if black looks similar.
            {
                GpuImageDrawScope destination(render,target.get());Graphics g(target.get());
                g.mColor=Color(24,48,72,255);g.FillRect(0,0,800,600);board.DrawTouchPreviews(&g);
            }
            render.Flush();const auto colored=render.ReadImagePixels(*target);
            const unsigned int rgb=colored.pixels.at((y+inset)*800+x+5);
            Require(std::abs(int((rgb>>16)&255)-152)<=1&&std::abs(int((rgb>>8)&255)-176)<=1&&
                std::abs(int(rgb&255)-200)<=1,"Guide color did not add to the destination background");
            auto* blocker=board.NewPlant(col,row,SEED_PEASHOOTER,SEED_NONE);
            board.UpdateTouchCursors();
            Require(!contact.preview->mVisible,"Occupied cell still has a legal planting preview");
            {
                GpuImageDrawScope destination(render,target.get());Graphics g(target.get());
                g.mColor=Color::Black;g.FillRect(0,0,800,600);board.DrawTouchPreviews(&g);
            }
            render.Flush();const auto invalid=render.ReadImagePixels(*target);
            Require(std::all_of(invalid.pixels.begin(),invalid.pixels.end(),[](unsigned int p){return p==0xff000000u;}),
                "Invalid planting target did not suppress both guide bands");
            blocker->Die(board.mLevelTimeNs,Effects::animations->mVisualTimeNs,board.mLevelTimeNs);
            board.UpdateTouchCursors();
            Require(contact.preview->mVisible,"Planting guides did not recover when the target became legal");
            manager.TouchCanceled(event);
            std::unique_ptr<Image> idle(render.CreateRenderImage(800,600));
            {
                GpuImageDrawScope destination(render,idle.get());Graphics g(idle.get());
                g.mColor=Color::Black;g.FillRect(0,0,800,600);board.DrawTouchPreviews(&g);
            }
            render.Flush();const auto inactive=render.ReadImagePixels(*idle);
            Require(std::all_of(inactive.pixels.begin(),inactive.pixels.end(),[](unsigned int p){return p==0xff000000u;}),
                "Planting guides remained after the gesture ended");
        }
            if(support) {
                support->Die(board.mLevelTimeNs,Effects::animations->mVisualTimeNs,board.mLevelTimeNs);
            }
            board.mGridSquareType[col][row]=savedSquare;
            cursor.mType=savedSeed;
        cursor.mCursorType=savedType;
    }
    board.mBackground=savedBackground;
    std::cout<<"PASS touch presentation: card/shovel 800/1400 widths, independent UV oracle, legal plant additive 64 bands, colored-background 128 target, sloping roof, invalid target suppression/recovery, shovel glow without bands, inactive suppression\n";
}

void TouchFieldCardsRuntime(Board& board)
{
    auto& manager=*App::widgetManager;
    auto& render=*App::ddInterface->mRenderInterface;
    const auto savedMode=Lawn::gameMode;
    const auto savedBackground=board.mBackground;
    const auto savedPacket=board.mSeedBank->mSeedPackets[0];
    const auto point=[&](Pickup* coin,unsigned long long id=801){
        return TouchEvent{id,int(coin->mX)+25,int(coin->mY)+35};
    };
    const auto tap=[&](const TouchEvent& event){manager.TouchBegan(event);manager.TouchEnded(event);};
    const auto makeCard=[&](SeedType seed,int x,int y){
        auto* coin=board.AddPickup(x,y,PICKUP_USABLE_SEED_PACKET,PICKUP_MOTION_TOSS);
        coin->mX=float(x);coin->mY=float(y);coin->mCard.seed=seed;
        return coin;
    };
    const auto coinId=[&](Pickup* coin){return static_cast<PickupID>(BoardState::pickups.IndexOf(coin));};
    for(const auto mode:{GAMEMODE_MINIGAME_RAINING_SEEDS,GAMEMODE_SCARY_POTTER_1}) {
        Lawn::gameMode=mode;
        board.mBackground=mode==GAMEMODE_SCARY_POTTER_1?BACKGROUND_2_NIGHT:BACKGROUND_1_DAY;
        board.ClearTouchSelection();board.RefreshSeedPacketFromCursor();
        const int initialPlants=BoardState::plants.Size();
        std::vector<PlantID> placed;
        auto* first=makeCard(SEED_SUNFLOWER,300,180);
        auto* second=makeCard(SEED_PEASHOOTER,500,180);
        const auto firstId=coinId(first),secondId=coinId(second);
        const auto a=point(first),b=point(second);
        auto& selected=*board.mTouchState->selection->cursor;
        manager.TouchBegan(a);manager.TouchEnded({a.id,a.x+4,a.y});
        Require(selected.mPickupID==firstId&&first->mIsBeingCollected&&BoardState::plants.Size()==initialPlants,
            "Field-card tap/jitter planted at its source instead of retaining selection");
        tap(a);
        Require(selected.mCursorType==CURSOR_TYPE_NORMAL&&!first->mIsBeingCollected&&first->mCard.timesDropped==1&&
            BoardState::plants.Size()==initialPlants,"Tapping the same field card did not return it exactly once");
        tap(a);tap(b);
        Require(!first->mIsBeingCollected&&second->mIsBeingCollected&&selected.mPickupID==secondId&&
            BoardState::plants.Size()==initialPlants,"Tapping another field card planted the old card or lost its source");

        manager.TouchBegan(b);manager.TouchMoved({b.id,b.x+100,b.y+100});manager.TouchEnded(b);
        Require(selected.mPickupID==secondId&&second->mIsBeingCollected&&BoardState::plants.Size()==initialPlants,
            "Dragging back onto the source card canceled or planted it");
        manager.TouchBegan(b);manager.TouchEnded({b.id,b.x+7,b.y});
        Require(selected.mPickupID==secondId&&BoardState::plants.Size()==initialPlants,
            "A release inside the source card planted it after exceeding movement tolerance");

        tap(a);
        const TouchEvent target{a.id,board.GridToPixelX(7,2)+40,board.GridToPixelY(7,2)+40};
        manager.TouchBegan(a);manager.TouchMoved({a.id,b.x,b.y});
        manager.TouchBegan({802,b.x,b.y});manager.TouchEnded({802,b.x,b.y});
        Require(selected.mPickupID==firstId&&!second->mIsBeingCollected&&manager.mTouchCount==1,
            "Passing another card or a second finger replaced the shared field-card source");
        manager.TouchEnded(target);
        auto* plant=board.GetTopPlantAt(7,2,TOPPLANT_ONLY_NORMAL_POSITION);
        Require(plant&&plant->mSeedType==SEED_SUNFLOWER&&!BoardState::pickups.IsAllocated(firstId)&&!second->mIsBeingCollected&&
            BoardState::plants.Size()==initialPlants+1,"Field-card drag did not consume exactly its captured source");
        placed.push_back(static_cast<PlantID>(BoardState::plants.IDOf(plant)));

        manager.TouchBegan(b);manager.TouchEnded({b.id,-100,700});
        Require(selected.mPickupID==secondId&&second->mIsBeingCollected&&BoardState::plants.Size()==initialPlants+1,
            "Failed field-card drop lost selection or planted outside the lawn");
        const TouchEvent lawn{803,board.GridToPixelX(6,4)+40,board.GridToPixelY(6,4)+40};
        tap(lawn);plant=board.GetTopPlantAt(6,4,TOPPLANT_ONLY_NORMAL_POSITION);
        Require(plant&&plant->mSeedType==SEED_PEASHOOTER&&!BoardState::pickups.IsAllocated(secondId)&&selected.mCursorType==CURSOR_TYPE_NORMAL,
            "A retained field card could not be planted by tapping the lawn");
        placed.push_back(static_cast<PlantID>(BoardState::plants.IDOf(plant)));

        auto* third=makeCard(SEED_SUNFLOWER,420,300);
        const auto c=point(third);const auto thirdId=coinId(third);
        manager.MouseDown(c.x,c.y,1);manager.MouseUp(c.x,c.y,1);
        Require(board.mCursorObject->mPickupID==thirdId,"Mouse fixture did not hold its own field card");
        const int mouseX=manager.mLastMouseX,mouseY=manager.mLastMouseY;
        tap(c);
        Require(selected.mCursorType==CURSOR_TYPE_NORMAL&&board.mCursorObject->mCursorType==CURSOR_TYPE_NORMAL&&!third->mIsBeingCollected&&
            BoardState::plants.Size()==initialPlants+2,"Touch stole a mouse-owned field card or committed another plant");
        board.RefreshSeedPacketFromCursor();
        auto& packet=board.mSeedBank->mSeedPackets[0];
        packet.mPacketType=SEED_PEASHOOTER;packet.mRefreshing=false;packet.mCooldownDurationNs=0;packet.mActive=true;
        const TouchEvent bank{804,int(board.mSeedBank->mX+packet.mX)+packet.mOffsetX+20,int(board.mSeedBank->mY)+30};
        tap(bank);tap(c);
        Require(selected.mPickupID==thirdId&&packet.mActive,"Field-card pickup did not return the held bank card");
        tap(bank);
        Require(selected.mCursorType==CURSOR_TYPE_PLANT_FROM_BANK&&!third->mIsBeingCollected,
            "Bank-card pickup did not return the held field card");
        tap(c);
        const auto shovel=board.GetShovelButtonRect();
        tap({805,shovel.mX+shovel.mWidth/2,shovel.mY+shovel.mHeight/2});
        Require(selected.mCursorType==CURSOR_TYPE_SHOVEL&&!third->mIsBeingCollected,
            "Shovel pickup did not share selection with a field card");
        tap(c);
        Require(selected.mPickupID==thirdId&&manager.mLastMouseX==mouseX&&manager.mLastMouseY==mouseY,
            "Field-card pickup did not replace the shovel or changed physical mouse position");

        for(const int width:{800,1400}) {
            App::screenBounds=Rect((800-width)/2,0,width,600);manager.Resize(App::screenBounds,App::screenBounds);
            std::unique_ptr<Image> actual(render.CreateRenderImage(width,600)),expected(render.CreateRenderImage(width,600));
            const auto draw=[&](Image* image,bool production){
                GpuImageDrawScope destination(render,image);Graphics g(image);
                g.mColor=Color::Black;g.FillRect(0,0,width,600);g.Translate(37-App::screenBounds.mX,11);
                if(production) board.DrawFieldCardSelection(&g,*third);
                else for(int i=0;i<4;++i) {
                    const Rect src(i&1?62:0,i&2?108:0,42,36);
                    const Rect dst(int(third->mX)+(i&1?third->mWidth-18:-3),
                        int(third->mY)+(i&2?third->mHeight-15:-3),21,18);
                    g.DrawImage(gTouchFrameReference,dst,src);
                }
            };
            draw(actual.get(),true);draw(expected.get(),false);render.Flush();
            const auto pixels=render.ReadImagePixels(*actual);
            Require(TouchFrameMatches(pixels.pixels,render.ReadImagePixels(*expected).pixels)&&
                std::count_if(pixels.pixels.begin(),pixels.pixels.end(),[](unsigned int p){return (p&255)>80;})>80,
                "Field-card blue frame did not follow its source bounds under translation/widescreen");
            Require(ImageLib::WritePNGImage("touch-field-card-"+std::to_string(int(mode))+"-"+
                std::to_string(width)+".png",width,600,pixels.pixels),"Cannot write field-card frame proof");
        }
        App::screenBounds=Rect(0,0,800,600);manager.Resize(App::screenBounds,App::screenBounds);
        board.ClearTouchSelection();
        auto* bottom=makeCard(SEED_SUNFLOWER,550,400);
        auto* top=makeCard(SEED_WALLNUT,550,400);
        if (BoardState::pickups.IndexOf(top) < BoardState::pickups.IndexOf(bottom))
            std::swap(top,bottom);
        const auto mouseSelects = [&](Pickup* expected) {
            HitResult hit{};
            const auto pos = point(top);
            return board.MouseHitTest(pos.x, pos.y, &hit) &&
                hit.mObjectType == OBJECT_TYPE_PICKUP && hit.mObject == expected;
        };
        Require(mouseSelects(top), "Mouse did not select the highest slot in the same phase");
        bottom->SetDrawPhase(&board, PickupDrawPhase::AboveUi, BoardState::pickups.IndexOf(bottom));
        Require(mouseSelects(bottom), "Mouse ignored a higher pickup phase");
        bottom->mIsBeingCollected = true;
        Require(mouseSelects(top), "A collecting pickup blocked the card below it");
        bottom->mIsBeingCollected = false;
        bottom->SetDrawPhase(&board, PickupDrawPhase::FieldCard, BoardState::pickups.IndexOf(bottom));
        board.RebuildPickupDrawOrder();
        Require(mouseSelects(top), "Rebuilding pickup order changed the mouse selection");
        tap(point(top));
        Require(selected.mPickupID==coinId(top)&&top->mIsBeingCollected&&!bottom->mIsBeingCollected,
            "Overlapping field cards did not select the visible top card");
        tap(point(top));Require(selected.mCursorType==CURSOR_TYPE_NORMAL,"Top-card repeat tap did not cancel");

        if(mode==GAMEMODE_SCARY_POTTER_1) {
            tap(c);
            const auto makePot=[&](int col){
                auto* pot=board.AddGridItem(GRIDITEM_SCARY_POT,col,0);
                pot->mGridItemState=GRIDITEM_STATE_SCARY_POT_QUESTION;
                pot->mPot.type=SCARYPOT_SEED;pot->mPot.seed=SEED_SNOWPEA;
                return pot;
            };
            auto* pot=makePot(8);auto* spare=makePot(6);
            const auto potId=BoardState::gridItems.IndexOf(pot);
            const TouchEvent hit{806,board.GridToPixelX(8,0)+40,board.GridToPixelY(8,0)+40};
            manager.TouchBegan(hit);
            Require(board.mChallenge->mChallengeState==STATECHALLENGE_SCARY_POTTER_MALLETING&&
                selected.mPickupID==thirdId,"Touching a vase with a held card did not start only the vase action");
            for(int i=0;i<240&&BoardState::gridItems.IsAllocated(potId);++i) {
                board.mLevelTimeNs+=8'333'333;
                Effects::animations->mBattleTimeNs=board.mLevelTimeNs;
                if(auto* hammer=Effects::ReanimationTryToGet(board.mChallenge->mReanimChallenge)) hammer->UpdateAt(board.mLevelTimeNs, Sexy::gUpdateIntervalNs);
                board.mChallenge->ScaryPotterUpdate();
            }
            Require(!BoardState::gridItems.IsAllocated(potId)&&board.mChallenge->mChallengeState==STATECHALLENGE_NORMAL,
                "Actual vase hammer did not release its card while the touch stayed down");
            Pickup* dropped=nullptr;Pickup* coin=nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::pickups.IsAllocated(poolSlot))
                    continue;
                coin = &BoardState::pickups[poolSlot];
                if(coin->mType==PICKUP_USABLE_SEED_PACKET&&coin->mCard.seed==SEED_SNOWPEA) dropped=coin;
            }
            Require(dropped,"Actual vase did not produce its configured plant card");
            const auto end=point(dropped,hit.id);
            manager.TouchMoved(end);manager.TouchEnded(end);
            Require(selected.mPickupID==thirdId&&!dropped->mIsBeingCollected&&BoardState::plants.Size()==initialPlants+2&&
                manager.mTouchCount==0,"Vase gesture selected its new card or planted the previous selection on release");
            tap(point(dropped));
            Require(selected.mPickupID==coinId(dropped)&&!third->mIsBeingCollected&&BoardState::plants.Size()==initialPlants+2,
                "A fresh gesture could not select the card released by the vase");
            board.FreeGridItem(BoardState::gridItems.IndexOf(spare));
            Require(!board.GridItemAtSlot(potId),"Vase survived immediate removal");
        }

        board.ClearTouchSelection();
        auto* mouseCard = makeCard(SEED_PEASHOOTER,360,400);
        const auto mousePoint = point(mouseCard);
        manager.MouseDown(mousePoint.x, mousePoint.y, 1);
        manager.MouseUp(mousePoint.x, mousePoint.y, 1);
        Require(board.mCursorObject->mPickupID == coinId(mouseCard), "Mouse failed to select disposable card");
        const auto heldSlot = coinId(mouseCard);
        const auto mouseSave = (std::filesystem::current_path() / "mouse-field-card.dat64").string();
        Require(LawnSaveGame(&board, mouseSave) && LawnLoadGame(&board, mouseSave) &&
            board.mCursorObject->mPickupID == heldSlot && board.PickupAtSlot(heldSlot) &&
            board.PickupAtSlot(heldSlot)->mIsBeingCollected, "Mouse card lost its slot across DAT64");
        board.FreePickup(heldSlot);
        Require(board.mCursorObject->mCursorType == CURSOR_TYPE_NORMAL &&
            board.mCursorObject->mPickupID == PICKUPID_NULL, "Retired field card retained its mouse owner");
        auto* stale=makeCard(SEED_PEASHOOTER,360,400);const auto oldId=coinId(stale);
        const auto stalePoint=point(stale);manager.TouchBegan(stalePoint);
        Require(selected.mPickupID == oldId, "Touch did not capture the original pickup");
        board.FreePickup(oldId);
        auto* replacement=makeCard(SEED_PEASHOOTER,360,400);
        manager.TouchEnded({stalePoint.id,740,540});
        Require(coinId(replacement)==oldId&&selected.mCursorType==CURSOR_TYPE_NORMAL&&
            !replacement->mIsBeingCollected&&BoardState::plants.Size()==initialPlants+2,
            "A reused Pickup slot became the captured card or was planted by a stale gesture");
        tap(point(replacement));
        const auto save=(std::filesystem::current_path()/("touch-field-card-"+std::to_string(int(mode))+".dat64")).string();
        Require(LawnSaveGame(&board,save)&&!replacement->mIsBeingCollected&&selected.mCursorType==CURSOR_TYPE_NORMAL&&
            LawnLoadGame(&board,save),"Saving a retained field-card selection failed or serialized the transient gesture");
        for(const auto id:placed) if(auto* p=BoardState::plants.Find(id))
            p->Die(board.mLevelTimeNs,Effects::animations->mVisualTimeNs,board.mLevelTimeNs);
        Pickup* coin=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
        {
            if (!BoardState::pickups.IsAllocated(poolSlot))
                continue;
            coin = &BoardState::pickups[poolSlot];
            if(coin->mType==PICKUP_USABLE_SEED_PACKET) board.FreePickup(BoardState::pickups.IndexOf(coin));
        }
        Require(BoardState::plants.Size()==initialPlants,"Field-card fixture left a planted test object");
        std::cout<<"PASS actual field cards mode="<<int(mode)<<": tap/jitter, same-card cancel, switch, source-return guard, drag through cards, shared selection, mouse ownership, frame UVs, same-slot replacement and DAT64\n";
    }
    Lawn::gameMode=savedMode;board.mBackground=savedBackground;
    board.mSeedBank->mSeedPackets[0]=savedPacket;
    std::cout<<"PASS actual vase touch: hammer/payload during held gesture, no chained pickup/planting, fresh gesture selects the released card\n";
}

void TouchCannonPickupRuntime(Board& board)
{
    auto& manager=*App::widgetManager;
    board.ClearTouchSelection();board.RefreshSeedPacketFromCursor();
    // Hit areas must remain byte-for-byte equivalent to the old mouse formula.
    // Swept input can still see the slot between Die and the queue drain.
    auto* coinSample = board.AddPickup(300, 300, PICKUP_GOLD, PICKUP_MOTION_TOSS);
    Require(coinSample != nullptr, "Cannot allocate touch sweep pickup");
    auto& sample = *coinSample;
    sample.mX=300.25f;sample.mY=300.5f;sample.mWidth=40;sample.mHeight=40;
    sample.mIsBeingCollected=false;
    for(const bool whack:{false,true}) {
        Lawn::gameMode=whack?GAMEMODE_MINIGAME_WHACK_A_ZOMBIE:GAMEMODE_ADVENTURE;
        for(int type=0;type<=int(PICKUP_PRESENT_SURVIVAL_MODE);++type) {
            sample.mType=static_cast<PickupType>(type);
            const bool lowered=sample.mType==PICKUP_PRESENT_PLANT||sample.mType==PICKUP_AWARD_PRESENT||
                sample.mType==PICKUP_PRESENT_MINIGAMES||sample.mType==PICKUP_PRESENT_PUZZLE_MODE||sample.mType==PICKUP_PRESENT_SURVIVAL_MODE;
            const int offset=lowered?-20:0,margin=whack||sample.mType==PICKUP_SUN?15:0;
            for(const int x:{285,286,300,301,340,341,355,356})
            for(const int y:{265,266,280,281,285,286,300,301,340,341,355,356,370,371,385,386}) {
                HitResult hit;
                const bool expected=x>=sample.mX-margin&&x<sample.mX+sample.mWidth+margin&&
                    y>=sample.mY+offset-margin&&y<sample.mY+sample.mHeight+offset+margin+(whack?30:0);
                Require(sample.MouseHitTest(&board, x,y,&hit)==expected,"Shared coin hit area differs from the original mouse formula");
                Require(sample.TouchHitTest(&board, x,y,x,y)==(expected&&(sample.IsSun()||sample.IsMoney()||sample.IsLevelAward())),
                    "Point touch pickup changed hit area or award/card eligibility");
            }
        }
    }
    Lawn::gameMode=GAMEMODE_ADVENTURE;
    sample.mType=PICKUP_GOLD;sample.mX=sample.mY=300;
    Require(sample.TouchHitTest(&board, 250,320,400,320)&&sample.TouchHitTest(&board, 320,250,320,400),
        "Touch movement skipped a coin between sample endpoints");
    Require(!sample.TouchHitTest(&board, 250,310,310,250)&&!sample.TouchHitTest(&board, 340,310,340,330)&&
        !sample.TouchHitTest(&board, 300,380,380,300),"Touch sweep accepted an AABB-only hit or an excluded edge");
    sample.mIsBeingCollected=true;
    Require(!sample.TouchHitTest(&board, 250,320,400,320),"Touch sweep recollected a coin");
    sample.mIsBeingCollected=false;
    const auto sampleId = BoardState::pickups.IndexOf(&sample);
    board.FreePickup(sampleId);
    Require(!board.PickupAtSlot(sampleId),"Touch sweep kept a freed coin");
    Require(!board.PickupAtSlot(sampleId), "Touch sweep pickup survived the queue drain");

    auto* first=board.NewPlant(0,3,SEED_COBCANNON,SEED_NONE);
    auto* second=board.NewPlant(3,3,SEED_COBCANNON,SEED_NONE);
    const auto firstId=static_cast<PlantID>(BoardState::plants.IDOf(first));
    const auto secondId=static_cast<PlantID>(BoardState::plants.IDOf(second));
    const TouchEvent a{701,board.GridToPixelX(1,3)+40,board.GridToPixelY(1,3)+40}; // Right half of cannon one.
    const TouchEvent b{702,board.GridToPixelX(3,3)+40,board.GridToPixelY(3,3)+40};
    const TouchEvent targetA{a.id,700,200},targetB{b.id,680,450};
    const auto placeCoin=[&](PickupType type,int centerX,int centerY){
        auto* coin=board.AddPickup(centerX,centerY,type,PICKUP_MOTION_TOSS);
        coin->mX=float(centerX-20);coin->mY=float(centerY-20);coin->mWidth=coin->mHeight=40;
        return coin;
    };
    const auto arm=[&]{first->mState=second->mState=STATE_COBCANNON_READY;};
    arm();
    auto* startSun=placeCoin(PICKUP_SUN,a.x,a.y);
    auto* startGold=placeCoin(PICKUP_GOLD,b.x,b.y);
    auto* pathSilver=placeCoin(PICKUP_SILVER,(a.x+targetA.x)/2,(a.y+targetA.y)/2);
    auto* pathSun=placeCoin(PICKUP_SMALLSUN,(b.x+targetB.x)/2,(b.y+targetB.y)/2);
    manager.MouseMove(450,550);const int mouseX=manager.mLastMouseX,mouseY=manager.mLastMouseY;
    manager.TouchBegan(a);manager.TouchBegan(b);
    auto& ca=board.mTouchState->contacts[0];auto& cb=board.mTouchState->contacts[1];
    Require(ca.cannon && cb.cannon && ca.cursor && cb.cursor && &*ca.cursor != &*cb.cursor && ca.cursor->mCobCannonPlantID==firstId&&
        cb.cursor->mCobCannonPlantID==secondId,"Two fingers did not claim two independent cob cannons");
    Require(startSun->mIsBeingCollected&&startGold->mIsBeingCollected,
        "Coins in front of a cannon blocked selection or were not collected");
    auto* incidentalGold=placeCoin(PICKUP_GOLD,640,550);
    manager.TouchBegan({708,600,550});manager.TouchMoved({708,700,550});manager.TouchEnded({708,700,550});
    Require(incidentalGold->mIsBeingCollected&&ca.cannon&&cb.cannon&&manager.mTouchCount==2&&
        first->mState==STATE_COBCANNON_READY&&second->mState==STATE_COBCANNON_READY,
        "An unassigned third finger failed pickup or disturbed the two aiming fingers");
    const int startBX=cb.startX,startBY=cb.startY;
    manager.TouchMoved(targetA);board.UpdateTouchCursors();
    Require(pathSilver->mIsBeingCollected&&ca.cursor->mCobCannonPlantID==firstId&&cb.cursor->mCobCannonPlantID==secondId,
        "Sweep pickup stole a cannon target or missed the movement segment");
    manager.TouchEnded(targetA);
    Require(first->mState==STATE_COBCANNON_FIRING&&first->Ability().mCannon.targetX==targetA.x-47&&first->Ability().mCannon.targetY==targetA.y&&
        second->mState==STATE_COBCANNON_READY&&cb.active&&cb.cannon&&cb.startX==startBX&&cb.startY==startBY,
        "First release fired the wrong cannon or changed the remaining finger");
    manager.TouchMoved(targetB);board.UpdateTouchCursors();manager.TouchEnded(targetB);
    Require(second->mState==STATE_COBCANNON_FIRING&&second->Ability().mCannon.targetX==targetB.x-47&&second->Ability().mCannon.targetY==targetB.y&&
        pathSun->mIsBeingCollected&&manager.mTouchCount==0&&board.mTouchState->activeCount==0&&
        manager.mLastMouseX==mouseX&&manager.mLastMouseY==mouseY,"Second cannon release/pickup changed IDs, aim or the physical mouse");
    manager.TouchEnded(targetA);manager.TouchEnded(targetB);
    Require(first->Ability().mCannon.targetY==targetA.y&&second->Ability().mCannon.targetY==targetB.y,"A late release fired again");

    arm();manager.TouchBegan(a);manager.TouchBegan({703,a.x,a.y});
    Require(ca.cannon&&!cb.cannon,"Two fingers claimed the same cannon");
    manager.TouchEnded({703,targetA.x,targetA.y});
    Require(first->mState==STATE_COBCANNON_READY&&ca.active,"Duplicate claim released or fired the owning finger");
    manager.TouchCanceled(a);
    Require(first->mState==STATE_COBCANNON_READY&&ca.cursor->mCursorType==CURSOR_TYPE_NORMAL,
        "Cancel fired a cannon or retained its canceled target");
    arm();manager.TouchBegan(a);manager.TouchBegan(b);manager.TouchCanceled(a);
    manager.TouchMoved(targetB);manager.TouchEnded(targetB);
    Require(first->mState==STATE_COBCANNON_READY&&second->mState==STATE_COBCANNON_FIRING,
        "Canceling one cannon canceled another finger");

    arm();manager.TouchBegan(a);manager.TouchBegan(b);manager.TouchEnded(a);
    Require(ca.cursor->mCursorType==CURSOR_TYPE_NORMAL&&cb.active,
        "Short cannon tap retained a pending tap-to-aim target");
    manager.TouchBegan({709,b.x,b.y});manager.TouchMoved({709,targetA.x,targetA.y});manager.TouchEnded({709,targetA.x,targetA.y});
    Require(first->mState==STATE_COBCANNON_READY&&second->mState==STATE_COBCANNON_READY&&cb.active&&
        ca.cursor->mCursorType==CURSOR_TYPE_NORMAL,"Rejected claim of B fired a cannon");
    manager.TouchCanceled(b);board.ClearTouchSelection();

    for(const auto offset:std::array<std::pair<int,int>,6>{{{0,0},{80,0},{0,-80},{81,0},{60,-60},{-81,0}}}) {
        arm();manager.TouchBegan(a);manager.TouchEnded({a.id,a.x+offset.first,a.y+offset.second});
        const bool fires=offset.first*offset.first+offset.second*offset.second>80*80;
        Require((first->mState==STATE_COBCANNON_FIRING)==fires&&ca.cursor->mCursorType==CURSOR_TYPE_NORMAL,
            "Cannon drag did not enforce the one-cell radial boundary or clear its target");
        manager.TouchBegan({710,targetA.x,targetA.y});manager.TouchEnded({710,targetA.x,targetA.y});
        Require((first->mState==STATE_COBCANNON_FIRING)==fires,
            "Tap cannon then tap lawn fired a pending cannon");
    }

    arm();manager.TouchBegan(a);manager.TouchBegan(b);
    const auto aimingSave=(std::filesystem::current_path()/"touch-cannon-aiming.dat64").string();
    Require(LawnSaveGame(&board,aimingSave)&&manager.mTouchCount==0&&board.mTouchState->activeCount==0&&
        !ca.cannon&&!cb.cannon&&ca.cursor->mCursorType==CURSOR_TYPE_NORMAL&&
        cb.cursor->mCursorType==CURSOR_TYPE_NORMAL&&first->mState==STATE_COBCANNON_READY&&
        second->mState==STATE_COBCANNON_READY,"Saving two active cannon gestures fired or serialized a touch target");

    // Mouse and touch can race to fire the same cannon. The second submit must
    // never assert in Plant::CobCannonFire or overwrite the first target.
    arm();manager.MouseDown(a.x,a.y,1);manager.MouseUp(a.x,a.y,1);
    manager.TouchBegan(a);manager.TouchEnded(targetA);
    Require(!ca.cannon&&first->mState==STATE_COBCANNON_FIRING&&
        board.mCursorObject->mCursorType==CURSOR_TYPE_NORMAL,
        "Touch did not cancel the mouse cannon target before starting its own drag");
    board.RefreshSeedPacketFromCursor();
    arm();
    manager.TouchBegan(a);manager.MouseDown(a.x,a.y,1);manager.MouseUp(a.x,a.y,1);
    manager.TouchEnded(targetA);
    manager.MouseDown(targetB.x,targetB.y,1);manager.MouseUp(targetB.x,targetB.y,1);
    Require(first->mState==STATE_COBCANNON_FIRING&&first->Ability().mCannon.targetY==targetA.y,
        "A stale mouse target fired the cannon a second time");

    auto* removed=board.NewPlant(6,1,SEED_COBCANNON,SEED_NONE);removed->mState=STATE_COBCANNON_READY;
    const TouchEvent dying{704,board.GridToPixelX(6,1)+40,board.GridToPixelY(6,1)+40};
    manager.TouchBegan(dying);
    const auto visual=Effects::animations->mVisualTimeNs;
    removed->Die(static_cast<std::int64_t>(board.mLevelTimeNs),visual,static_cast<std::int64_t>(board.mLevelTimeNs));
    manager.TouchEnded({dying.id,700,250});
    Require(ca.cursor->mCursorType==CURSOR_TYPE_NORMAL&&manager.mTouchCount==0,
        "Removing a cannon while aiming left a dangling target");

    auto* pausedGold=placeCoin(PICKUP_GOLD,500,550);
    board.Pause(true);manager.TouchBegan({705,420,550});manager.TouchMoved({705,600,550});manager.TouchEnded({705,600,550});
    Require(!pausedGold->mIsBeingCollected,"Touch sweep collected money while Board was paused");
    board.Pause(false);
    manager.TouchBegan({706,420,550});manager.TouchMoved({706,600,550});manager.TouchEnded({706,600,550});
    Require(pausedGold->mIsBeingCollected,"Ordinary touch movement did not collect money");
    const float collectionOrigin=pausedGold->mOrigin.x;
    pausedGold->mX+=10;
    manager.TouchBegan({707,420,550});manager.TouchMoved({707,600,550});manager.TouchEnded({707,600,550});
    Require(pausedGold->mOrigin.x==collectionOrigin,"Passing the same coin collected it twice");
    board.ClearTouchSelection();
    std::cout<<"PASS cannon touch/pickup: independent cannons, drag-only one-cell boundary, no pending tap aim, interleaved cancel, duplicate/mouse claims, stale/deleted target, swept sun/money, pause and idempotence\n";

    // Exercise the real reward handler, not just its hit rectangle. An award
    // encountered mid-drag must cancel the cannon before it can fire on up.
    board.RefreshSeedPacketFromCursor();
    for(const auto type:{PICKUP_FINAL_SEED_PACKET,PICKUP_AWARD_MONEY_BAG,PICKUP_TROPHY}) {
        arm();board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs, -1);board.mLevelComplete=false;
        auto* award=placeCoin(type,type==PICKUP_FINAL_SEED_PACKET?450:(a.x+targetA.x)/2,
            type==PICKUP_FINAL_SEED_PACKET?260:(a.y+targetA.y)/2);
        if(type==PICKUP_FINAL_SEED_PACKET) {
            manager.TouchBegan({711,450,260});manager.TouchEnded({711,450,260});
        } else {
            manager.TouchBegan(a);
            if(type==PICKUP_AWARD_MONEY_BAG) manager.TouchMoved(targetA);
            else manager.TouchEnded(targetA);
        }
        Require(award->mIsBeingCollected&&board.mBoardFadeOutCounter.mEndNs >= 0&&manager.mTouchCount==0&&
            board.mTouchState->activeCount==0&&first->mState==STATE_COBCANNON_READY,
            ("Touch award did not enter the existing level transition or committed a canceled cannon: type="+
            std::to_string(int(type))+" collected="+std::to_string(award->mIsBeingCollected)+
            " fade="+std::to_string(board.mBoardFadeOutCounter.Remaining(board.mEndSequenceTimeNs))+" touches="+
            std::to_string(manager.mTouchCount)+" active="+std::to_string(board.mTouchState->activeCount)+
            " cannon="+std::to_string(int(first->mState))).c_str());
        manager.TouchEnded({a.id,700,200});
        Require(first->mState==STATE_COBCANNON_READY,"A late award gesture fired a cannon");
    }
    board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs, -1);board.mLevelComplete=false;
    std::cout<<"PASS award touch pickup: new plant on down, moneybag on move, trophy on up, real FadeOutLevel, canceled gesture and late release\n";
}

void TouchAquariumRuntime()
{
    auto& manager=*App::widgetManager;
    struct Restore {
        Board* board=UI::board;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        Rect bounds=App::screenBounds;
        ~Restore(){UI::board=board;Lawn::gameMode=mode;Lawn::gameScene=scene;
            App::screenBounds=bounds;App::widgetManager->Resize(bounds,bounds);}
    } restore{};
    Lawn::gameMode=GAMEMODE_MINIGAME_ZOMBIQUARIUM;Lawn::gameScene=SCENE_PLAYING;
    App::screenBounds=Rect(0,0,800,600);manager.Resize(App::screenBounds,App::screenBounds);
    ScopedBoard board;board.InitLevel();board.StartLevel();board.Resize(0,0,800,600);
    board.mSeedBank->mX=board.mSeedBank->mY=0;
    struct Remove {WidgetManager& manager;Board& board;~Remove(){
        manager.CancelTouches(&board);manager.RemoveWidget(&board);manager.CancelMouseDownState();
    }} remove{manager,board};
    manager.AddWidget(&board);
    auto& challenge=*board.mChallenge;
    const auto brains=[&]{int count=0;GridItem* item=nullptr;
        for (unsigned gridCursor = 0; NextTestGridItem(board, gridCursor, item); ) count+=item->mGridItemType==GRIDITEM_BRAIN;
        return count;};
    const auto tap=[&](int x,int y){const TouchEvent e{910,x,y};manager.TouchBegan(e);manager.TouchEnded(e);};
    const TouchEvent empty{910,600,220};
    const int initialSun=board.mSunMoney;
    manager.TouchBegan(empty);
    Require(brains()==0&&board.mSunMoney==initialSun,"Aquarium fed on touch-down before tap completion");
    manager.TouchEnded(empty);
    Require(brains()==1&&board.mSunMoney==initialSun-5,"Empty aquarium tap failed to feed exactly once");
    const auto addSun=[&]{auto* sun=board.AddPickup(400,220,PICKUP_SUN,PICKUP_MOTION_FROM_SKY);
        sun->mX=400;sun->mY=220;sun->mScale=1;return sun;};
    auto* sun=addSun();
    const int beforePickup=board.mSunMoney;
    tap(410,230);
    Require(sun->mIsBeingCollected&&brains()==1&&board.mSunMoney==beforePickup,
        "Picking up aquarium sun also placed a brain or charged feeding sun");
    board.FreePickup(BoardState::pickups.IndexOf(sun));
    sun=addSun();
    manager.TouchBegan({911,200,230});manager.TouchMoved({911,650,230});manager.TouchEnded({911,650,230});
    Require(sun->mIsBeingCollected&&brains()==1&&board.mSunMoney==beforePickup,
        "Swept aquarium sun pickup also placed a brain");
    board.FreePickup(BoardState::pickups.IndexOf(sun));
    manager.TouchBegan(empty);manager.TouchMoved({empty.id,300,220});manager.TouchMoved(empty);manager.TouchEnded(empty);
    Require(brains()==1,"Aquarium drag returned to its origin and became a feeding tap");
    manager.TouchBegan(empty);manager.TouchCanceled(empty);
    Require(brains()==1,"Canceled aquarium contact fed a brain");
    manager.CancelTouches(&board);board.ClearTouchSelection();
    board.mSunMoney=150;
    const auto& card=board.mSeedBank->mSeedPackets[0];
    tap(board.mSeedBank->mX+int(card.mX)+20,30);
    Require(BoardState::zombies.Size()==3&&board.mSunMoney==50&&brains()==1,
        "Aquarium card purchase was blocked by deferred feeding or fed an extra brain");
    board.Pause(true);tap(empty.x,empty.y);board.Pause(false);
    Require(brains()==1&&board.mSunMoney==50,"Paused aquarium touch fed a brain");
    HitResult hit{};hit.mObjectType=OBJECT_TYPE_NONE;
    Lawn::gameScene=SCENE_LEVEL_INTRO;
    Require(!challenge.MouseDown(empty.x,empty.y,1,&hit)&&brains()==1,
        "Challenge input bypassed its gameplay scene guard");
    Lawn::gameScene=SCENE_PLAYING;hit.mObjectType=OBJECT_TYPE_PICKUP;
    Require(!challenge.MouseDown(empty.x,empty.y,1,&hit)&&brains()==1,
        "Challenge consumed a coin hit instead of passing it to Board");
    Require(challenge.MouseDown(empty.x,empty.y,-1,&hit)&&brains()==1&&board.mSunMoney==50,
        "Aquarium right click did not tap glass independently of coin hit");
    hit.mObjectType=OBJECT_TYPE_NONE;
    Require(challenge.MouseDown(empty.x,empty.y,1,&hit)&&brains()==2&&board.mSunMoney==45,
        "Aquarium mouse feeding stopped being immediate");
    std::cout<<"PASS aquarium input: release tap, swept pickup without feeding, drag/cancel, card purchase, pause, scene/coin priority, mouse glass/feed\n";
}

void TouchGardenRuntime()
{
    auto& manager=*App::widgetManager;
    struct Restore {
        Board* board=UI::board;
        PlayerInfo* player=Lawn::playerInfo;
        ZenGarden* garden=Lawn::zenGarden;
        GameMode mode=Lawn::gameMode;
        GameScenes scene=Lawn::gameScene;
        Rect bounds=App::screenBounds;
        int daveMessage=CrazyDave::messageIndex;
        ~Restore() {
            UI::board=board;Lawn::playerInfo=player;Lawn::zenGarden=garden;
            Lawn::gameMode=mode;Lawn::gameScene=scene;CrazyDave::messageIndex=daveMessage;
            App::screenBounds=bounds;App::widgetManager->Resize(bounds,bounds);
        }
    } restore{};
    PlayerInfo profile;
    ZenGarden garden;
    profile.mId=46;profile.mLevel=50;profile.mFinishedAdventure=1;
    profile.mNumPottedPlants=1;
    auto& spec=profile.mPottedPlant[0];
    spec.InitializePottedPlant(SEED_PEASHOOTER);spec.mWhichZenGarden=GARDEN_MAIN;
    spec.mPlantAge=PLANTAGE_FULL;spec.mX=1;spec.mY=1;
    for(const auto item:{STORE_ITEM_GARDENING_GLOVE,STORE_ITEM_WHEEL_BARROW,
        STORE_ITEM_PHONOGRAPH,STORE_ITEM_MUSHROOM_GARDEN}) profile.mPurchases[item]=1;
    for(const auto item:{STORE_ITEM_FERTILIZER,STORE_ITEM_BUG_SPRAY,STORE_ITEM_CHOCOLATE,STORE_ITEM_TREE_FOOD})
        profile.mPurchases[item]=PURCHASE_COUNT_OFFSET+10;
    Lawn::playerInfo=&profile;Lawn::zenGarden=&garden;
    Lawn::gameMode=GAMEMODE_LIMBO_ZEN_GARDEN;Lawn::gameScene=SCENE_PLAYING;CrazyDave::messageIndex=-1;
    App::screenBounds=Rect(0,0,800,600);manager.Resize(App::screenBounds,App::screenBounds);
    ScopedBoard board;board.InitLevel();board.StartLevel();board.Resize(0,0,800,600);
    struct Remove {WidgetManager& manager;Board& board;~Remove(){
        manager.CancelTouches(&board);manager.RemoveWidget(&board);manager.CancelMouseDownState();
    }} remove{manager,board};
    manager.AddWidget(&board);manager.MouseMove(770,550);
    const int mouseX=manager.mLastMouseX,mouseY=manager.mLastMouseY;
    const auto purchases=std::to_array(profile.mPurchases);
    const auto point=[&](GameObjectType tool,unsigned long long id=901) {
        Rect bounds=board.GetShovelButtonRect();board.GetZenButtonRect(tool,bounds);
        return TouchEvent{id,board.mX+bounds.mX+bounds.mWidth/2,board.mY+bounds.mY+bounds.mHeight/2};
    };
    const auto tap=[&](GameObjectType tool) {const auto e=point(tool);manager.TouchBegan(e);manager.TouchEnded(e);};
    constexpr std::array tools{
        std::pair{OBJECT_TYPE_WATERING_CAN,CURSOR_TYPE_WATERING_CAN},
        std::pair{OBJECT_TYPE_FERTILIZER,CURSOR_TYPE_FERTILIZER},
        std::pair{OBJECT_TYPE_BUG_SPRAY,CURSOR_TYPE_BUG_SPRAY},
        std::pair{OBJECT_TYPE_PHONOGRAPH,CURSOR_TYPE_PHONOGRAPH},
        std::pair{OBJECT_TYPE_CHOCOLATE,CURSOR_TYPE_CHOCOLATE},
        std::pair{OBJECT_TYPE_GLOVE,CURSOR_TYPE_GLOVE},
        std::pair{OBJECT_TYPE_MONEY_SIGN,CURSOR_TYPE_MONEY_SIGN},
        std::pair{OBJECT_TYPE_WHEELBARROW,CURSOR_TYPE_WHEEELBARROW}
    };
    for(const auto [tool,cursor]:tools) {
        tap(tool);
        Require(board.mTouchState->selection->cursor->mCursorType==cursor,
            "Garden tool tap did not retain its unique selection");
        tap(tool);
        Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL,
            "Second tap did not cancel the garden tool");
    }
    for(const auto [tool,cursor]:tools) {
        tap(tool);
        Require(board.mTouchState->selection->cursor->mCursorType==cursor,
            "Garden tool could not replace another selected tool");
    }
    Require(std::equal(std::begin(purchases),std::end(purchases),std::begin(profile.mPurchases))&&
        BoardState::gridItems.Size()==0,"Selecting tools used inventory or spawned a feeding animation");
    board.ClearTouchSelection();
    auto water=point(OBJECT_TYPE_WATERING_CAN,902),glove=point(OBJECT_TYPE_GLOVE,903);
    manager.TouchBegan(water);manager.TouchBegan(glove);manager.TouchEnded(glove);
    Require(board.mTouchState->activeCount==1&&board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_WATERING_CAN,
        "Second garden finger replaced the active shared tool");
    manager.TouchEnded(water);
    Require(board.mCursorObject->mCursorType==CURSOR_TYPE_NORMAL&&manager.mLastMouseX==mouseX&&manager.mLastMouseY==mouseY,
        "Garden touch changed the physical mouse position or cursor");
    auto& render=*App::ddInterface->mRenderInterface;
    for(const int width:{800,1400}) {
        App::screenBounds=Rect((800-width)/2,0,width,600);manager.Resize(App::screenBounds,App::screenBounds);
        board.Resize(App::screenBounds.mX+110,0,width,600);
        for(const auto [tool,cursor]:{tools.front(),tools[5],tools.back()}) {
            board.mTouchState->selection->cursor->mCursorType=cursor;
            Rect bounds=board.GetShovelButtonRect();board.GetZenButtonRect(tool,bounds);
            std::unique_ptr<Image> actual(render.CreateRenderImage(width,600)),expected(render.CreateRenderImage(width,600));
            const auto draw=[&](Image* target,bool production) {
                GpuImageDrawScope destination(render,target);Graphics g(target);
                g.mColor=Color::Black;g.FillRect(0,0,width,600);
                g.Translate(board.mX-App::screenBounds.mX,board.mY);
                if(production) board.DrawTouchSelection(&g);
                else for(int i=0;i<4;++i) {
                    const Rect source(i&1?62:0,i&2?108:0,42,36);
                    const Rect dest(i&1?bounds.mX+bounds.mWidth-18:bounds.mX-3,
                        i&2?bounds.mY+bounds.mHeight-15:bounds.mY-3,21,18);
                    g.DrawImage(gTouchFrameReference,dest,source);
                }
            };
            draw(actual.get(),true);draw(expected.get(),false);render.Flush();
            const auto pixels=render.ReadImagePixels(*actual);
            Require(TouchFrameMatches(pixels.pixels,render.ReadImagePixels(*expected).pixels)&&
                std::count_if(pixels.pixels.begin(),pixels.pixels.end(),[](unsigned int p){return (p&255)>80;})>80,
                "Garden selection frame lost its actual tool bounds, UVs or viewport/Board offset");
            Require(ImageLib::WritePNGImage("touch-garden-frame-"+std::to_string(width)+"-"+std::to_string(tool)+".png",
                width,600,pixels.pixels),"Cannot write garden selection proof");
        }
    }
    App::screenBounds=Rect(0,0,800,600);manager.Resize(App::screenBounds,App::screenBounds);board.Resize(0,0,800,600);
    board.ClearTouchSelection();
    Plant* target=nullptr;for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::plants.IsAllocated(poolSlot))
            continue;
        target = &BoardState::plants[poolSlot];
        if (target->IsDead()) continue;
        if(target->Appearance().mPottedPlantIndex==0) break;
    }
    Require(target,"Garden touch fixture did not instantiate its real potted plant");
    const TouchEvent plantPoint{904,int(target->mX+40),int(target->mY+40)};
    tap(OBJECT_TYPE_GLOVE);manager.TouchBegan(plantPoint);manager.TouchEnded(plantPoint);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_PLANT_FROM_GLOVE,
        "Garden glove could not pick up its actual plant");
    tap(OBJECT_TYPE_GLOVE);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL&&target->Appearance().mPottedPlantIndex==0,
        "Canceling the glove's carried plant altered or lost the plant");
    tap(OBJECT_TYPE_GLOVE);manager.TouchBegan(plantPoint);manager.TouchEnded(plantPoint);
    tap(OBJECT_TYPE_WHEELBARROW);
    Require(garden.GetPottedPlantInWheelbarrow()==&spec&&board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL,
        "Touch toolbar switching bypassed the glove-to-wheelbarrow transfer");
    tap(OBJECT_TYPE_GLOVE);tap(OBJECT_TYPE_WHEELBARROW);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_PLANT_FROM_WHEEL_BARROW,
        "Glove could not retrieve a plant from the loaded wheelbarrow");
    tap(OBJECT_TYPE_WHEELBARROW);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL&&garden.GetPottedPlantInWheelbarrow()==&spec,
        "Canceling a wheelbarrow pickup lost its contents");
    Lawn::gameMode=GAMEMODE_TREE_OF_WISDOM;
    tap(OBJECT_TYPE_TREE_FOOD);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_TREE_FOOD,"Tree food did not retain touch selection");
    tap(OBJECT_TYPE_TREE_FOOD);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL,"Tree food could not cancel selection");
    std::cout<<"PASS garden touch: eight tools, same-tool cancel, direct replacement, one shared selection, independent mouse, real glove/wheelbarrow transfers, tree food, 800/1400 offset frame GPU readback\n";
}

void TouchInputRuntime()
{
    auto& manager = *App::widgetManager;
    struct Probe : Widget {
        int began=0, moved=0, ended=0, canceled=0, mouseDown=0;
        TouchEvent last;
        void TouchBegan(const TouchEvent& e) override {++began;last=e;}
        void TouchMoved(const TouchEvent& e) override {++moved;last=e;}
        void TouchEnded(const TouchEvent& e) override {++ended;last=e;}
        void TouchCanceled(const TouchEvent& e) override {++canceled;last=e;}
        void MouseDown(int,int,int) override {++mouseDown;}
    } first,second;
    first.Resize(10,20,100,100);second.Resize(150,20,100,100);
    manager.AddWidget(&first);manager.AddWidget(&second);
    manager.TouchBegan({11,30,40});manager.TouchBegan({22,180,40});
    Require(first.began==1&&second.began==1&&manager.mTouchCount==2,
        "Touch IDs did not capture independent widgets");
    Require(manager.mLastPointerInput==PointerInputSource::Touch,"Touch lost its input source");
    manager.TouchMoved({11,190,80});
    Require(first.moved==1&&first.last.x==180&&first.last.y==60&&second.moved==0,
        "Contact movement lost capture or local coordinate mapping");
    manager.MouseDown(180,40,1);
    Require(second.mouseDown==1&&manager.mLastDownWidget==&second&&manager.mTouchCount==2,
        "Touch capture stole mouse capture");
    Require(manager.mLastPointerInput==PointerInputSource::Mouse,"Physical mouse lost its input source");
    manager.TouchEnded({11,190,80});
    Require(first.ended==1&&second.ended==0&&manager.mDownButtons==1,
        "Releasing a touch released another input");
    manager.RemoveWidget(&second);
    Require(second.canceled==1&&manager.mTouchCount==0,"Removed widget retained a contact");
    manager.CancelMouseDownState();manager.RemoveWidget(&first);
    manager.TouchEnded({22,180,40});
    Require(second.ended==0,"Canceled contact activated on late release");

    struct LegacyButton : Widget {
        int clicks=0;
        bool mouseStateChanged=false;
        void MouseDown(int,int,int) override {
            mouseStateChanged|=mWidgetManager->mLastMouseX!=400||mWidgetManager->mLastMouseY!=200||mWidgetManager->mMouseIn;
        }
        void MouseDrag(int,int) override {
            mouseStateChanged|=mWidgetManager->mLastMouseX!=400||mWidgetManager->mLastMouseY!=200||mWidgetManager->mMouseIn;
        }
        void MouseUp(int,int,int) override {
            mouseStateChanged|=mWidgetManager->mLastMouseX!=400||mWidgetManager->mLastMouseY!=200||mWidgetManager->mMouseIn;
            if(mIsOver) ++clicks;
        }
    } button;
    button.Resize(10,20,100,100);manager.AddWidget(&button);
    manager.MouseMove(400,200);manager.MouseExit(400,200);
    manager.TouchBegan({33,30,40});manager.TouchMoved({33,31,41});manager.TouchEnded({33,30,40});
    Require(button.clicks==1&&manager.mLastMouseX==400&&manager.mLastMouseY==200&&!button.mouseStateChanged,
        "Legacy widget touch adapter lost click position or changed mouse position");
    manager.TouchBegan({33,30,40});manager.TouchEnded({33,400,200});
    manager.TouchBegan({33,30,40});manager.CancelTouches(&button);
    Require(button.clicks==1,"Outside release or cancellation clicked a button");
    manager.RemoveWidget(&button);
    struct ClickListener : ButtonListener {
        int clicks=0;
        void ButtonPress(int) override {}
        void ButtonDepress(int) override {++clicks;}
        void ButtonDownTick(int) override {}
        void ButtonMouseEnter(int) override {}
        void ButtonMouseLeave(int) override {}
        void ButtonMouseMove(int,int,int) override {}
    } clickListener;
    ButtonWidget clickButton(73,&clickListener);
    clickButton.Resize(10,20,100,100);manager.AddWidget(&clickButton);
    const bool hadFocus=manager.mHasFocus;manager.mHasFocus=true;
    manager.MouseDown(30,40,1);manager.MouseUp(400,200,1);
    Require(clickListener.clicks==0,"Mouse release used stale hover instead of event coordinates");
    manager.MouseDown(30,40,1);manager.MouseUp(30,40,1);
    Require(clickListener.clicks==1,"Mouse press/release at the same button did not activate");
    manager.RemoveWidget(&clickButton);manager.mHasFocus=hadFocus;
    manager.AddWidget(&first);manager.AddWidget(&second);
    manager.TouchBegan({41,30,40});manager.TouchBegan({42,180,40});
    manager.TouchCanceled({41,30,40});
    Require(manager.mTouchCount==1&&second.canceled==1,
        "Canceling one ID canceled another contact");
    manager.MouseMove(400,200); // An actual move is mouse input.
    manager.TouchMoved({42,180,41});
    manager.MouseMove(400,200); // A stationary heartbeat is not new mouse input.
    Require(manager.mLastPointerInput==PointerInputSource::Touch&&!manager.mMouseHoverEnabled,
        "Stationary mouse polling overwrote the last real touch source");
    manager.CancelTouches();manager.RemoveWidget(&first);manager.RemoveWidget(&second);

    struct ListProbe : ListListener {
        int clicks=0, index=-1, count=0;
        void ListClicked(int, int row, int clickCount) override {++clicks;index=row;count=clickCount;}
        void ListClosed(int) override {}
        void ListHiliteChanged(int,int,int) override {}
    } listListener;
    ListWidget list(17,FONT_BRIANNETOD16,&listListener);
    list.mItemHeight=24;list.Resize(20,20,200,140);
    list.AddLine("First user",false);list.AddLine("Second user",false);
    list.AddLine("Create a New User",false);
    manager.AddWidget(&list);
    manager.MouseMove(400,200);
    Require(list.mHiliteIdx==-1,"List touch fixture started with mouse hover");
    manager.TouchBegan({51,40,60});manager.TouchEnded({51,40,60});
    Require(listListener.clicks==1&&listListener.index==1&&listListener.count==1,
        "Touch could not select a user without mouse hover");
    manager.MouseMove(40,30);
    Require(list.mHiliteIdx==0,"List mouse hover did not select the first row");
    manager.TouchBegan({52,40,84});manager.TouchEnded({52,40,84});
    Require(listListener.clicks==2&&listListener.index==2&&list.mHiliteIdx==0&&
        manager.mLastMouseX==40&&manager.mLastMouseY==30&&
        manager.mLastPointerInput==PointerInputSource::Touch,
        "Touch selected the mouse-hovered user or changed the mouse state");
    manager.TouchBegan({53,40,130});manager.TouchEnded({53,40,130});
    Require(listListener.clicks==2,"Empty list space selected the mouse-hovered user");
    list.mPosition=1.0;
    manager.TouchBegan({54,40,30});manager.TouchEnded({54,40,30});
    Require(listListener.clicks==3&&listListener.index==1,"Touch ignored the list scroll offset");
    manager.RemoveWidget(&list);
    std::cout<<"PASS list press coordinates: touch without hover, mouse/touch separation, empty space and scroll offset\n";

    struct CompositeButtons : Widget {
        GameButton left{31},right{32};
        int leftClicks=0,rightClicks=0,cancels=0;
        CompositeButtons() {
            left.mParentWidget=right.mParentWidget=this;
            left.mX=0;right.mX=100;left.mY=right.mY=0;
            left.mWidth=right.mWidth=80;left.mHeight=right.mHeight=40;
            left.mBtnNoDraw=right.mBtnNoDraw=false;left.mDisabled=right.mDisabled=false;
        }
        const void* TouchHitTest(int x,int y) override {
            if(left.HitTest(x,y,this)) return &left;
            if(right.HitTest(x,y,this)) return &right;
            return this;
        }
        void MouseUp(int x,int y,int) override {
            if(left.HitTest(x,y,this)) ++leftClicks;
            if(right.HitTest(x,y,this)) ++rightClicks;
        }
        void TouchCanceled(const TouchEvent&) override {++cancels;}
    } controls;
    controls.Resize(10,20,200,50);manager.AddWidget(&controls);
    manager.MouseMove(30,30);controls.left.Update();
    Require(controls.left.mIsOver,"Physical mouse hover did not highlight the button");
    manager.TouchBegan({61,130,30});controls.left.Update();controls.right.Update();
    Require(!manager.mMouseHoverEnabled&&!controls.left.mIsOver&&controls.right.mIsOver,
        "Touch left a stale mouse hover or did not highlight its pressed button");
    manager.TouchMoved({61,30,30});controls.left.Update();controls.right.Update();
    Require(!controls.left.mIsOver&&!controls.right.mIsOver,
        "Dragging onto another button highlighted a button that was not pressed");
    manager.TouchEnded({61,30,30});
    Require(controls.leftClicks==0&&controls.rightClicks==0&&controls.cancels==1,
        "Different press/release buttons activated a control");
    manager.TouchBegan({62,130,30});manager.TouchEnded({62,130,30});
    Require(controls.rightClicks==1&&controls.leftClicks==0,"Matching press/release did not activate once");
    manager.MouseMove(30,30);
    Require(!manager.mMouseHoverEnabled,"Stationary mouse polling enabled hover after touch");
    manager.MouseMove(31,30);controls.left.Update();
    Require(manager.mMouseHoverEnabled&&controls.left.mIsOver,"Actual mouse movement did not restore hover");
    manager.RemoveWidget(&controls);
    std::cout<<"PASS button touch capture: hover source, held target, leave, cross-button cancel, matching release\n";

    Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_PLAYING;
    App::screenBounds=Rect(0,0,800,600);
    manager.Resize(Rect(0,0,800,600),Rect(0,0,800,600));
    struct TouchBoard : ScopedBoard {
        bool saveOnDown=false;
        bool touchDispatch=false;
        int mouseX=0,mouseY=0;
        bool mouseIn=false;
        std::string nestedSave;
        void TouchBegan(const TouchEvent& event) override {
            const auto& manager=*App::widgetManager;
            mouseX=manager.mLastMouseX;mouseY=manager.mLastMouseY;mouseIn=manager.mMouseIn;
            touchDispatch=true;Board::TouchBegan(event);touchDispatch=false;
        }
        void MouseDown(int x,int y,int clicks) override {
            if(touchDispatch) Require(App::widgetManager->mLastMouseX==mouseX&&
                App::widgetManager->mLastMouseY==mouseY&&App::widgetManager->mMouseIn==mouseIn,
                "Board touch temporarily rewrote the physical mouse position");
            Board::MouseDown(x,y,clicks);
            if(saveOnDown) Require(LawnSaveGame(this,nestedSave),"Nested touch save failed");
        }
    } board;
    struct Restore {Board& board;~Restore(){
        App::widgetManager->CancelTouches(&board);
        App::widgetManager->RemoveWidget(&board);App::widgetManager->CancelMouseDownState();
        UI::board=nullptr;
    }} restore{board};
    board.Resize(0,0,800,600);Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_PLAYING;
    CrazyDave::state=CRAZY_DAVE_OFF;
    Lawn::playerInfo->mLevel=12; // Adventure predicates read the profile, not Board::mLevel.
    board.mLevel=12;board.mBackground=BACKGROUND_1_DAY;board.mSunMoney=9990;
    // This fixture saves before normal level initialization builds the wave list.
    board.mNumWaves=1;
    board.mZombiesInWave[0][0]=ZOMBIE_NORMAL;
    board.mZombiesInWave[0][1]=ZOMBIE_INVALID;
    board.mCutScene->mSeedChoosing=false;
    board.mSeedBank->mX=0;board.mSeedBank->mY=0;board.mSeedBank->mNumPackets=3;
    const SeedType seeds[]{SEED_PEASHOOTER,SEED_SUNFLOWER,SEED_WALLNUT};
    for(int i=0;i<3;++i) {
        auto& packet=board.mSeedBank->mSeedPackets[i];
        packet.mX=board.GetSeedPacketPositionX(i);packet.mY=0;packet.mIndex=i;
        packet.mPacketType=seeds[i];packet.mImitaterType=SEED_NONE;
        packet.mActive=true;packet.mRefreshing=false;
    }
    manager.AddWidget(&board);manager.MouseMove(400,250);
    auto* mouseCursor=board.mCursorObject;
    const auto seedPoint=[&](int i){return TouchEvent{static_cast<unsigned long long>(101+i),
        int(board.mSeedBank->mSeedPackets[i].mX)+board.mSeedBank->mSeedPackets[i].mOffsetX+20,30};};
    manager.TouchBegan(seedPoint(0));manager.TouchBegan(seedPoint(1));
    Require(board.mTouchState&&board.mTouchState->contacts[0].active&&board.mTouchState->contacts[1].active&&
        board.mTouchState->selection==&board.mTouchState->contacts[0]&&
        !board.mTouchState->contacts[1].cursor,
        "Board allocated a second plant/tool selection");
    Require(!board.mSeedBank->mSeedPackets[0].mActive&&board.mSeedBank->mSeedPackets[1].mActive&&
        board.mCursorObject==mouseCursor&&mouseCursor->mCursorType==CURSOR_TYPE_NORMAL,
        "Touch card pickup corrupted the mouse cursor or did not reserve cards");
    auto mouseCard=seedPoint(2);
    Require(mouseCursor->mCursorType==CURSOR_TYPE_NORMAL,"Unexpected mouse selection");
    int mouseX=manager.mLastMouseX,mouseY=manager.mLastMouseY;
    const int x=board.GridToPixelX(2,2)+40,y=board.GridToPixelY(2,2)+40;
    manager.TouchMoved({101,x,y});board.UpdateTouchCursors();
    Require(board.mTouchState->contacts[0].preview->mVisible&&manager.mLastMouseX==mouseX&&
        manager.mLastMouseY==mouseY&&board.mCursorObject==mouseCursor,
        "Touch preview was invisible or leaked temporary input coordinates");
    manager.TouchEnded({101,x,y});
    auto* planted=board.GetTopPlantAt(2,2,TOPPLANT_ONLY_NORMAL_POSITION);
    Require(BoardState::plants.Size()==1&&planted&&planted->mSeedType==SEED_PEASHOOTER&&
        mouseCursor->mCursorType==CURSOR_TYPE_NORMAL&&board.mTouchState->contacts[1].active,
        "Touch release did not plant exactly once or disturbed another cursor");
    const int afterFirst=board.mSunMoney;Require(afterFirst==9890,"Touch planting charged sun incorrectly");
    manager.TouchEnded({102,x+80,y});
    Require(BoardState::plants.Size()==1&&board.mSeedBank->mSeedPackets[1].mActive,
        "An additional finger planted a second selected card");
    board.mSunMoney=9990;board.mSeedBank->mSeedPackets[1].mActive=true;
    manager.TouchBegan(seedPoint(1));board.mSunMoney=0;manager.TouchEnded({102,x+80,y});
    Require(BoardState::plants.Size()==1&&!board.mSeedBank->mSeedPackets[1].mActive&&
        board.mTouchState->selection->cursor->mType==SEED_SUNFLOWER,
        "Failed placement did not keep the shared selected card");
    board.mSunMoney=9990;board.ClearTouchSelection();
    manager.TouchBegan(seedPoint(1));manager.CancelTouches(&board);manager.TouchEnded({102,x+80,y});
    Require(BoardState::plants.Size()==1&&!board.mSeedBank->mSeedPackets[1].mActive&&manager.mTouchCount==0,
        "Cancellation planted or lost the retained selection");
    board.ClearTouchSelection();
    manager.TouchBegan(seedPoint(1));board.Pause(true);
    Require(manager.mTouchCount==0&&!board.mSeedBank->mSeedPackets[1].mActive,
        "Pause retained an active drag or lost the selected card");
    board.Pause(false);board.ClearTouchSelection();
    manager.TouchBegan(seedPoint(1));manager.TouchEnded({102,-100,700});
    Require(BoardState::plants.Size()==1&&!board.mSeedBank->mSeedPackets[1].mActive,
        "Outside release planted or lost the selected card");
    board.nestedSave=(std::filesystem::current_path()/"touch-input-nested-save.dat64").string();
    board.ClearTouchSelection();
    board.saveOnDown=true;manager.TouchBegan(seedPoint(1));board.saveOnDown=false;
    Require(manager.mTouchCount==0&&board.mSeedBank->mSeedPackets[1].mActive&&
        board.mCursorObject==mouseCursor,"Save inside touch callback retained a gesture");
    Require(LawnLoadGame(&board,board.nestedSave)&&mouseCursor->mCursorType==CURSOR_TYPE_NORMAL,
        "Nested touch save serialized the contact cursor instead of the real mouse");
    board.RefreshSeedPacketFromCursor();
    manager.TouchBegan(seedPoint(1));
    const auto savePath=(std::filesystem::current_path()/"touch-input-save.dat64").string();
    Require(LawnSaveGame(&board,savePath)&&manager.mTouchCount==0&&
        board.mSeedBank->mSeedPackets[1].mActive&&board.mCursorObject==mouseCursor,
        "Save did not cancel and return the touch card before serialization");
    auto* touchState=&*board.mTouchState;
    board.mSunMoney=0;
    Require(LawnLoadGame(&board,savePath)&&board.mSunMoney==9990&&BoardState::plants.Size()==1&&
        board.mTouchState && &*board.mTouchState==touchState&&board.mCursorObject==mouseCursor&&touchState->activeCount==0,
        "DAT64 roundtrip changed persistent state or serialized transient touch pointers");
    {
        const auto previousWindow=App::window;
        const bool previousReady=App::nativeWindowReady;
        App::window=App::ddInterface->mHWnd;App::nativeWindowReady=true;
        const auto card=seedPoint(1);
        RECT client{};Require(GetClientRect(App::window,&client),"Cannot query hidden input window");
        const auto present=App::ddInterface->mRenderInterface->mRenderer->PresentRect(client.right,client.bottom);
        const double px=present.x+(card.x+0.5)*present.width/800.0;
        const double py=present.y+(card.y+0.5)*present.height/600.0;
        const auto mouseBefore=Point(manager.mLastMouseX,manager.mLastMouseY);
        App::ProcessMessageNow(WM_XBUTTONDOWN,MAKEWPARAM(0,XBUTTON1),MAKELPARAM(int(px),int(py)),App::window);
        Require(manager.mTouchCount==0,"Side button still emulates touch");
        App::QueueNativeTouch(17,TOUCHEVENTF_DOWN,px,py);
        App::QueueNativeTouch(23,TOUCHEVENTF_DOWN,px+50,py);
        Require(manager.mTouchCount==0,"Native touch reentered widgets from the window procedure");
        App::DrainWindowMessages();
        Require(manager.mTouchCount==2,"Native contact IDs did not survive deferred dispatch");
        App::QueueNativeTouch(17,TOUCHEVENTF_MOVE,px+80,py+60);
        App::QueueNativeTouch(23,TOUCHEVENTF_UP,px+50,py);
        App::DrainWindowMessages();
        Require(manager.mTouchCount==1&&manager.mLastMouseX==mouseBefore.mX&&manager.mLastMouseY==mouseBefore.mY,
            "Native touch movement/up changed the mouse or ended another contact");
        App::QueueNativeTouch(17,0x80000000u,px+80,py+60);App::DrainWindowMessages();
        Require(manager.mTouchCount==0,"Native pointer capture cancellation retained a contact");
        App::nativeTouchOwnsCursor=false;App::nativeMouseMotionPending=false;
        App::window=previousWindow;App::nativeWindowReady=previousReady;
    }
    board.ClearTouchSelection();
    auto* looseCard=board.AddPickup(500,350,PICKUP_USABLE_SEED_PACKET,PICKUP_MOTION_TOSS);
    looseCard->mCard.seed=SEED_SUNFLOWER;
    manager.TouchBegan({301,int(looseCard->mX)+10,int(looseCard->mY)+10});
    Require(board.mTouchState->contacts[0].cursor->mCursorType==CURSOR_TYPE_PLANT_FROM_PICKUP,
        "Touch did not pick up the dropped card");
    board.FreePickup(BoardState::pickups.IndexOf(looseCard));
    manager.TouchEnded({301,x+80,y});
    Require(BoardState::plants.Size()==1&&manager.mTouchCount==0,
        "Expired dropped card was dereferenced or planted on release");
    Lawn::gameMode=GAMEMODE_MINIGAME_INVISIGHOUL;
    for(int i=0;i<3;++i) {
        auto& packet=board.mSeedBank->mSeedPackets[i];
        packet.mPacketType=seeds[i];packet.mActive=true;packet.mRefreshing=false;
    }
    manager.TouchBegan(seedPoint(1));
    mouseCard=seedPoint(2);manager.MouseDown(mouseCard.x,mouseCard.y,1);manager.MouseUp(mouseCard.x,mouseCard.y,1);
    // The first mouse command takes the shared held card and cancels it at the bank.
    manager.MouseDown(mouseCard.x,mouseCard.y,1);manager.MouseUp(mouseCard.x,mouseCard.y,1);
    board.mSeedBank->RemoveSeed(0);
    Require(board.mTouchState->contacts[0].cursor->mCursorType==CURSOR_TYPE_NORMAL&&mouseCursor->mSeedBankIndex==1&&
        board.mSeedBank->mSeedPackets[0].mActive&&!board.mSeedBank->mSeedPackets[1].mActive,
        "Conveyor removal changed held cards or made reserved cards available");
    manager.CancelTouches(&board);board.ClearTouchSelection();board.RefreshSeedPacketFromCursor();
    Lawn::gameMode=GAMEMODE_MINIGAME_WHACK_A_ZOMBIE;
    manager.TouchBegan({401,780,570});
    auto* hammer=&*board.mTouchState->contacts[0].cursor;
    Require(hammer->mCursorType==CURSOR_TYPE_HAMMER&&hammer->mReanimCursorID!=REANIMATIONID_NULL,
        "Whack touch did not initialize its own hammer");
    manager.TouchEnded({401,780,570});
    Require(hammer->mReanimCursorID==REANIMATIONID_NULL,
        "Released touch retained an unowned hammer animation");
    manager.TouchBegan({402,780,570});
    Require(hammer->mReanimCursorID!=REANIMATIONID_NULL,"Reused touch hammer did not recreate its animation");
    manager.CancelTouches(&board);
    Lawn::gameMode=GAMEMODE_ADVENTURE;
    board.ClearTouchSelection();
    board.mShowShovel=true;board.mSunMoney=9990;
    for(auto& packet:board.mSeedBank->mSeedPackets) packet.mOffsetX=0; // Return from the conveyor fixture to a settled normal bank.
    board.mSeedBank->mSeedPackets[1].mPacketType=SEED_SUNFLOWER;
    board.mSeedBank->mSeedPackets[1].mRefreshing=false;
    board.mSeedBank->mSeedPackets[1].mCooldownDurationNs=0;
    board.mSeedBank->mSeedPackets[1].mActive=true;
    manager.TouchBegan(seedPoint(1));manager.TouchEnded(seedPoint(1));
    Require(board.mTouchState->selection->cursor->mType==SEED_SUNFLOWER&&
        !board.mTouchState->selection->active&&!board.mSeedBank->mSeedPackets[1].mActive,
        "Tapping a card did not retain its selected slot");
    manager.TouchBegan(seedPoint(1));manager.TouchEnded(seedPoint(1));
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL&&
        board.mSeedBank->mSeedPackets[1].mActive,"Tapping the selected card did not cancel selection");
    manager.TouchBegan(seedPoint(1));manager.TouchEnded(seedPoint(1));
    const auto shovel=board.GetShovelButtonRect();
    mouseX=manager.mLastMouseX;mouseY=manager.mLastMouseY;
    TouchPresentationRuntime(board);
    const TouchEvent shovelPoint{501,shovel.mX+shovel.mWidth/2,shovel.mY+shovel.mHeight/2};
    manager.TouchBegan(shovelPoint);manager.TouchEnded(shovelPoint);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_SHOVEL&&
        board.mSeedBank->mSeedPackets[1].mActive,"Shovel and plant did not share one selection");
    manager.TouchBegan(shovelPoint);manager.TouchEnded(shovelPoint);
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL,
        "Tapping the selected shovel did not cancel selection");
    manager.TouchBegan(shovelPoint);manager.TouchMoved({shovelPoint.id,x,y});board.UpdateMousePosition();
    Require(planted->mHighlighted&&manager.mLastMouseX==mouseX&&manager.mLastMouseY==mouseY,
        "Shovel touch did not highlight its actual plant or changed mouse coordinates");
    manager.TouchMoved({shovelPoint.id,790,590});board.UpdateMousePosition();
    Require(!planted->mHighlighted,"Shovel plant highlight persisted after the finger moved away");
    manager.TouchCanceled(shovelPoint);board.ClearTouchSelection();
    auto* savedGarden=Lawn::zenGarden;
    ZenGarden touchGarden;touchGarden.mBoard=&board;
    Lawn::zenGarden=&touchGarden;Lawn::gameMode=GAMEMODE_LIMBO_ZEN_GARDEN;
    for(const auto tool:{CURSOR_TYPE_WATERING_CAN,CURSOR_TYPE_GLOVE,CURSOR_TYPE_MONEY_SIGN}) {
        board.mTouchState->selection->cursor->mCursorType=tool;
        manager.TouchBegan({752,x,y});
        Require(board.UpdateTouchHighlights()&&planted->mHighlighted,
            "Garden tool drag did not highlight its touch target");
        planted->UpdateReanimColor(static_cast<std::int64_t>(board.mLevelTimeNs));
        const auto* animation=Effects::ReanimationTryToGet(planted->BodyReanimID());
        Require(animation&&animation->mEnableExtraAdditiveDraw,"Highlighted garden plant did not enable its existing glow draw");
        manager.TouchMoved({752,790,590});
        Require(board.UpdateTouchHighlights()&&!planted->mHighlighted,
            "Garden target kept glowing after the finger moved away");
        manager.TouchCanceled({752,790,590});board.ClearTouchSelection();
    }
    Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::zenGarden=savedGarden;
    std::cout<<"PASS touch tool glow: shovel target and garden watering/glove/sell targets, actual additive draw, moving away, independent mouse position\n";
    manager.TouchBegan(shovelPoint);manager.TouchEnded(shovelPoint);
    manager.TouchBegan(seedPoint(1));manager.TouchEnded(seedPoint(1));
    Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_PLANT_FROM_BANK,
        "Selecting a plant did not replace the shovel");
    const int plantsBeforeTap=BoardState::plants.Size();
    manager.TouchBegan({502,x+160,y});
    Require(BoardState::plants.Size()==plantsBeforeTap,"Tap-to-plant committed on down instead of up");
    manager.TouchEnded({502,x+160,y});
    Require(BoardState::plants.Size()==plantsBeforeTap+1&&board.GetTopPlantAt(4,2,TOPPLANT_ONLY_NORMAL_POSITION),
        "Retained card could not be planted by tapping the lawn");
    std::cout<<"PASS touch input: shared plant/tool selection, one drag, retained tap/failed drop, tap-to-plant, independent mouse, DAT64, conveyor and hammer\n";
    auto* sunflower = board.GetTopPlantAt(4, 2, TOPPLANT_ONLY_NORMAL_POSITION);
    Require(sunflower->mSeedType == SEED_SUNFLOWER, "Missing sunflower for touch upgrade test");
    auto& upgrade = board.mSeedBank->mSeedPackets[0];
    const auto savedUpgradePacket = upgrade;
    upgrade.SetPacketType(SEED_TWINSUNFLOWER, SEED_NONE);
    upgrade.mActive = true;
    upgrade.mRefreshing = false;
    for (bool held : {true, false}) {
        manager.TouchBegan(seedPoint(0));
        manager.TouchEnded(seedPoint(0));
        Require(mouseCursor->mCursorType == CURSOR_TYPE_NORMAL, "Touch leaked into the mouse cursor");
        constexpr std::int64_t now = 450'000'000;
        const PlantHighlight highlight(board);
        Require(highlight.base == (held ? SEED_SUNFLOWER : SEED_NONE), "Stale touch upgrade base");
        sunflower->UpdateReanimColor(now, &highlight);
        const auto expected = held ? GetFlashingColorNs(now, 900'000'000) : Color::White;
        Require(Effects::ReanimationGet(sunflower->BodyReanimID())->mColorOverride == expected,
            "Upgrade highlight did not follow the retained touch selection");
    }
    upgrade = savedUpgradePacket;
    std::cout << "PASS touch upgrade highlight on tap, release and cancellation\n";
    TouchFieldCardsRuntime(board);
    TouchCannonPickupRuntime(board);
    board.ClearTouchSelection();board.RefreshSeedPacketFromCursor();
    for(int i=0;i<2;++i) {
        auto& packet=board.mSeedBank->mSeedPackets[i];
        packet.mPacketType=seeds[i];packet.mRefreshing=false;packet.mCooldownDurationNs=0;packet.mActive=true;
    }
    auto sharedMouse=seedPoint(0);
    manager.MouseDown(sharedMouse.x,sharedMouse.y,1);manager.MouseUp(sharedMouse.x,sharedMouse.y,1);
    Require(board.mCursorObject->mCursorType==CURSOR_TYPE_PLANT_FROM_BANK,"Mouse did not establish shared selection");
    manager.TouchBegan(seedPoint(1));manager.TouchEnded(seedPoint(1));
    Require(board.mCursorObject->mCursorType==CURSOR_TYPE_NORMAL&&
        board.mTouchState->selection->cursor->mSeedBankIndex==1&&board.mSeedBank->mSeedPackets[0].mActive,
        "Touch did not replace and return the mouse's selected card");
    manager.MouseDown(790,590,-1);manager.MouseUp(790,590,-1);
    Require(board.mCursorObject->mCursorType==CURSOR_TYPE_NORMAL&&
        board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL&&board.mSeedBank->mSeedPackets[1].mActive,
        "Mouse cancellation left a second touch selection or reserved card");
    std::cout<<"PASS shared mouse/touch selection: cross-input replacement, source return, mouse cancel, one live selection\n";
    for(const int width:{800,1400}) {
        const Rect bounds((800-width)/2,0,width,600);
        App::screenBounds=bounds;manager.Resize(bounds,bounds);
        Lawn::gameScene=SCENE_LEVEL_INTRO;board.mCutScene->mSeedChoosing=true;
        SeedChooserScreen chooser;
        UI::seedChooserScreen=&chooser;
        chooser.Resize(bounds.mX,0,width,600);chooser.mMouseVisible=true;
        chooser.MouseUp(-2000,-2000,1); // Settle its real responsive layout, without activating a button.
        manager.AddWidget(&chooser);manager.SetFocus(&chooser);
        const int menuX=chooser.mMenuButton->mX+50,menuY=10;
        manager.MouseMove(bounds.mX+10,500);
        const int savedMouseX=manager.mLastMouseX,savedMouseY=manager.mLastMouseY;
        const int viewX=chooser.mX+chooser.mViewLawnButton->mX+chooser.mViewLawnButton->mWidth/2;
        const int viewY=chooser.mY+chooser.mViewLawnButton->mY+10;
        manager.TouchBegan({600,viewX,viewY});
        Require(chooser.mChooseState==CHOOSE_NORMAL,"View Lawn activated before release");
        manager.TouchMoved({600,menuX,menuY});manager.TouchEnded({600,menuX,menuY});
        Require(chooser.mChooseState==CHOOSE_NORMAL&&!App::GetDialog(DIALOG_NEWOPTIONS),
            "Cross-button chooser drag activated View Lawn or Menu");
        manager.TouchBegan({601,menuX,menuY});chooser.mMenuButton->Update();
        Require(chooser.mMenuButton->mIsOver,"Chooser Menu did not highlight at the touch event position");
        manager.TouchEnded({601,menuX,menuY});
        Require(App::GetDialog(DIALOG_NEWOPTIONS)&&manager.mLastMouseX==savedMouseX&&manager.mLastMouseY==savedMouseY,
            "Chooser Menu touch used the global mouse position or wrong coordinate frame");
        UI::KillDialog(DIALOG_NEWOPTIONS);App::ProcessSafeDeleteList();
        manager.MouseDown(menuX,menuY,1);manager.MouseUp(menuX,menuY,1);
        Require(App::GetDialog(DIALOG_NEWOPTIONS),"Chooser Menu mouse event did not open actual options");
        UI::KillDialog(DIALOG_NEWOPTIONS);App::ProcessSafeDeleteList();
        manager.RemoveWidget(&chooser);UI::seedChooserScreen=nullptr;
    }
    App::screenBounds=Rect(0,0,800,600);manager.Resize(App::screenBounds,App::screenBounds);
    Lawn::gameScene=SCENE_PLAYING;board.mCutScene->mSeedChoosing=false;board.Pause(false);
    std::cout<<"PASS actual chooser Menu: 800/1400 widths, touch with mouse elsewhere, physical click, real options callback\n";
    if(gTouchPerf)
    {
        DWORD_PTR processMask=0,systemMask=0;
        Require(GetProcessAffinityMask(GetCurrentProcess(),&processMask,&systemMask),"Cannot query affinity");
        DWORD_PTR affinity=(processMask&(DWORD_PTR(1)<<14)) ? (DWORD_PTR(1)<<14) :
            (processMask&(~processMask+1));
        if(const char* requested=std::getenv("PVZ_TOUCH_BENCH_AFFINITY"))
            affinity=static_cast<DWORD_PTR>(std::strtoull(requested,nullptr,0));
        Require(affinity&&(affinity&(affinity-1))==0&&(affinity&processMask)==affinity,
            "Touch benchmark requires one available logical processor");
        Require(SetProcessAffinityMask(GetCurrentProcess(),affinity),"Cannot pin touch benchmark");
        std::cout<<"TOUCH_PERF_AFFINITY "<<affinity<<'\n';
        struct Context {Board* board;WidgetManager* manager;unsigned int touches;};
        Context context{&board,&manager,0};
        using Work=void(*)(Context&,unsigned int);
        const auto measure=[&](const char* name,unsigned int iterations,Work work)
        {
            Work volatile entry=work;
            for(unsigned int i=0;i<2000;++i) entry(context,i);
            std::array<double,7> samples{};
            for(auto& ns:samples)
            {
                const auto start=std::chrono::steady_clock::now();
                for(unsigned int i=0;i<iterations;++i) entry(context,i);
                ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/iterations;
            }
            std::sort(samples.begin(),samples.end());
            std::cout<<"TOUCH_PERF {\"case\":\""<<name<<"\",\"iterations\":"<<iterations
                <<",\"rounds\":7,\"median_ns\":"<<samples[3]<<"}\n";
        };
        measure("no_touch_update_draw",2000000,[](Context& c,unsigned int){
            c.board->UpdateTouchCursors();c.board->DrawTouchPreviews(nullptr);c.board->DrawTouchCursors(nullptr);
        });
        first.Resize(0,570,100,30);second.Resize(200,570,100,30);
        manager.AddWidget(&first);manager.AddWidget(&second);
        measure("mouse_hover_no_touch",300000,[](Context& c,unsigned int i){
            c.manager->MouseMove((i&1)?20:220,585);
        });
        manager.RemoveWidget(&first);manager.RemoveWidget(&second);
        for(const bool mousePresent:{false,true})
        for(const unsigned int fingers:{1U,10U})
        {
            if(mousePresent) manager.MouseMove(400,250);
            else manager.MouseExit(-100,-100);
            board.mSeedBank->mNumPackets=10;
            for(int i=0;i<10;++i)
            {
                auto& packet=board.mSeedBank->mSeedPackets[i];
                packet.mPacketType=SEED_PEASHOOTER;packet.mActive=true;packet.mRefreshing=false;
                packet.mCooldownDurationNs=0;packet.mOffsetX=0;packet.mIndex=i;
                packet.mX=board.GetSeedPacketPositionX(i);packet.mY=0;
            }
            for(unsigned int i=0;i<fingers;++i)
                manager.TouchBegan({777+i,int(board.mSeedBank->mSeedPackets[i].mX)+20,30});
            Require(manager.mTouchCount==fingers,"Benchmark did not capture every finger");
            context.touches=fingers;
            const char* label=mousePresent ? (fingers==1?"one_touch_with_mouse":"ten_touch_with_mouse") :
                (fingers==1?"one_touch_move_update":"ten_touch_move_update");
            measure(label,fingers==1?30000:10000,
                [](Context& c,unsigned int frame){
                    for(unsigned int i=0;i<c.touches;++i)
                        c.manager->TouchMoved({777+i,430+int(frame&7),350});
                    c.board->UpdateTouchCursors();
                });
            manager.CancelTouches(&board);
        }
    }
}


void ConveyorSelectionRuntime()
{
    const auto savedMode=Lawn::gameMode;
    const auto savedBounds=App::screenBounds;
    const bool savedLandscape=App::landscapeUIActive;
    auto& render=*App::ddInterface->mRenderInterface;
    int checked=0,visible=0;
    for(const bool landscape:{false,true})
    for(const int width:{900,1400})
    for(const int camera:{0,37})
    {
        Lawn::gameMode=GAMEMODE_MINIGAME_COLUMN;Lawn::gameScene=SCENE_PLAYING;
        App::landscapeUIActive=landscape;
        App::screenBounds=Rect(SelectGameViewport(width,600,landscape).left,0,width,600);
        ScopedBoard board;board.mLandscapeHud=landscape;board.mX=camera;board.mY=-7;
        board.mPaused=false;board.mTimeStopEnd.mEndNs = 0;board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs, -1);
        auto& bank=*board.mSeedBank;bank.mX=0;bank.mY=camera?-43:0;bank.mNumPackets=1;
        auto& packet=bank.mSeedPackets[0];packet.mX=91;packet.mY=8;packet.mPacketType=SEED_PEASHOOTER;
        packet.mOffsetX=1;
        for(int step=0;step<4;++step) {
            bank.mBeltPhaseNs=Sexy::TicksToNs(CONVEYOR_SPEED)*step/4;
            Require(packet.ConveyorDrawOffset()==1.0f-step*0.25f,"Moving packet snapped to a logical pixel");
        }
        packet.mOffsetX=0;
        Require(packet.ConveyorDrawOffset()==0.0f,"Settled packet drifted with the belt");
        bank.mBeltPhaseNs=0;
        auto& cursor=*board.mCursorObject;cursor.mCursorType=CURSOR_TYPE_PLANT_FROM_BANK;cursor.mSeedBankIndex=0;
        Image* target=render.CreateRenderImage(width,600);
        const auto draw=[&] {
            {GpuImageDrawScope destination(render,target);Graphics g(target);
             g.mColor=Color::Black;g.FillRect(0,0,width,600);
             g.Translate(board.mX-App::screenBounds.mX,board.mY);board.DrawTouchSelection(&g);}
            render.Flush();return render.ReadImagePixels(*target).pixels;
        };
        for(const int offset:{-30,0,250,470,500,540}) {
            packet.mOffsetX=offset;
            Lawn::gameMode=GAMEMODE_MINIGAME_COLUMN;
            const auto bankBounds=LandscapeHud::BankBounds(board);
            const Rect clip=landscape?Rect(bankBounds.mX+70,bankBounds.mY+8,66,567):
                Rect(App::screenBounds.mX-board.mX+90,bank.mY-board.mY,501,BOARD_HEIGHT);
            const Rect screenClip(clip.mX+board.mX-App::screenBounds.mX,clip.mY+board.mY,clip.mWidth,clip.mHeight);
            const auto pixels=draw();
            int inside=0;
            for(int y=0;y<600;++y)for(int x=0;x<width;++x) {
                const bool colored=(pixels[y*width+x]&0x00ffffff)!=0;
                if(screenClip.Contains(x,y))inside+=colored;
                else Require(!colored,"Selected conveyor card frame escaped the conveyor viewport");
            }
            // A fully visible card must retain its frame, not merely draw nothing.
            if(offset==250) Require(inside>50,"Conveyor clipping removed the visible selection frame");
            visible+=inside; ++checked;
        }
        delete target;
    }
    Lawn::gameMode=savedMode;App::screenBounds=savedBounds;App::landscapeUIActive=savedLandscape;
    Require(checked==48&&visible>0,"Conveyor frame regression did not cover both layouts");
    std::cout<<"PASS conveyor selection: 48 desktop/landscape, narrow/wide, moving camera/intro, entry/middle/exit pixel cases\n";
}

void LandscapeHudRuntime()
{
    {
        InertialScroll scroll;
        scroll.Begin(1,0,0,0);scroll.Move(1,0,-100,50'000'000,-1000,0);
        Require(scroll.position==-100 && scroll.dragging,"Direct touch scroll did not follow the finger");
        Require(scroll.End(1,50'000'000),"Flick was mistaken for a tap");
        const auto release=scroll;
        scroll.Advance(150'000'000,-1000,0);
        Require(scroll.position < -100 && scroll.position > -300,"Flick had no decelerating inertia");
        auto subdivided=release;
        for(int i=1;i<=20;++i)subdivided.Advance(50'000'000+i*5'000'000,-1000,0);
        Require(std::abs(scroll.position-subdivided.position)<0.001f,"Inertia depends on update frequency");
        scroll.Advance(2'000'000'000,-1000,0);Require(scroll.velocity==0,"Inertia failed to stop");
        scroll.Begin(2,0,0,3'000'000'000);scroll.Move(2,0,5000,3'050'000'000,-1000,0);
        Require(scroll.position==0,"Dragging escaped the content boundary");scroll.Cancel();
        AchievementsWidget achievements;achievements.Move(0,0);
        achievements.TouchBegan({44,350,300});achievements.TouchMoved({44,350,200});
        Require(achievements.mY==-100,"Achievements did not follow a touch drag");
        // After the widget moves, the same physical point has a different local Y.
        achievements.TouchMoved({44,350,300});
        Require(achievements.mY==-100,"Moving achievements widget fed its own offset back into dragging");
        achievements.mTouchScroll.sampleTimeNs=ScrollTimeNs()-50'000'000;
        achievements.mTouchScroll.sampleY=300;
        achievements.TouchEnded({44,350,300});
        achievements.mTouchScroll.releaseTimeNs-=50'000'000;
        achievements.Update();
        Require(achievements.mY < -100,"Achievements release did not continue with inertia");
        achievements.TouchBegan({45,350,300});achievements.TouchCanceled({45,350,300});
        Require(!achievements.mTouchScroll.pressed && achievements.mTouchScroll.velocity==0,"Canceled achievements drag retained inertia");
        std::cout<<"PASS touch scrolling: birth-time inertia, frequency independence, bounds, cancellation, moving-widget coordinates\n";
    }
    const auto oldBounds=App::screenBounds;const auto oldMode=Lawn::gameMode;
    const bool oldLandscape=App::landscapeUI;
    const bool oldLandscapeActive=App::landscapeUIActive;
    struct Restore {Rect bounds;GameMode mode;bool landscape;bool active;
        ~Restore(){App::widgetManager->CancelTouches();App::widgetManager->CancelMouseDownState();
            UI::board=nullptr;App::screenBounds=bounds;Lawn::gameMode=mode;App::landscapeUI=landscape;App::landscapeUIActive=active;}
    } restore{oldBounds,oldMode,oldLandscape,oldLandscapeActive};
    App::landscapeUI=true;App::landscapeUIActive=true;Lawn::gameMode=GAMEMODE_ADVENTURE;Lawn::gameScene=SCENE_PLAYING;
    Lawn::playerInfo->mLevel=12;Lawn::playerInfo->mFinishedAdventure=2;
    Lawn::playerInfo->mPurchases[STORE_ITEM_PACKET_UPGRADE]=4;
    Lawn::playerInfo->mPurchases[STORE_ITEM_PLANT_IMITATER]=1;
    Lawn::reanimatorCache->PrebuildCacheFrames();
    ConveyorSelectionRuntime();
    for(const int width:{800,900,950,1000,1067,1333,1400}) {
        App::screenBounds=Rect(SelectGameViewport(width,600,true).left,0,width,600);
        auto& manager=*App::widgetManager;manager.Resize(App::screenBounds,App::screenBounds);
        ScopedBoard board;board.Resize(App::screenBounds.mX,0,width,600);
        board.mX=0;board.mY=0;board.mLevel=12;board.mBackground=BACKGROUND_1_DAY;
        // This isolated HUD fixture skips InitLevel, but DAT64 needs a defined wave list.
        board.mCurrentWave=0;
        board.mNumWaves=1;
        board.mZombiesInWave[0][0]=ZOMBIE_NORMAL;
        board.mZombiesInWave[0][1]=ZOMBIE_INVALID;
        board.mSunMoney=9990;board.mCutScene->mSeedChoosing=false;
        auto& bank=*board.mSeedBank;bank.mX=0;bank.mY=0;bank.mNumPackets=10;
        Require(board.mLandscapeHud,"Setting did not select the horizontal card layout");
        // Cooldown completion must not stop at the landscape-only flash branch.
        for(const bool horizontal:{false,true}) {
            board.mLandscapeHud=horizontal;
            auto& packet=bank.mSeedPackets[1];
            const auto savedPacket=packet;
            packet.mIndex=1;packet.SetPacketType(SEED_SUNFLOWER,SEED_NONE);
            packet.mActive=true;packet.mRefreshing=false;
            for(const auto refresh:{TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER,TUTORIAL_MORESUN_REFRESH_SUNFLOWER}) {
                board.SetTutorialState(refresh);
                packet.FlashIfReady();
                Require(board.mTutorialState==(refresh==TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER?
                    TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER:TUTORIAL_MORESUN_PICK_UP_SUNFLOWER),
                    "Sunflower cooldown did not return to card-pickup teaching state");
            }
            auto& pea=bank.mSeedPackets[0];pea.SetPacketType(SEED_PEASHOOTER,SEED_NONE);pea.mActive=true;
            board.SetTutorialState(TUTORIAL_LEVEL_1_REFRESH_PEASHOOTER);pea.FlashIfReady();
            Require(board.mTutorialState==TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER,
                "Peashooter cooldown did not return to card-pickup teaching state");
            board.SetTutorialState(TUTORIAL_OFF);
            packet.mActive=false;packet.mRefreshing=true;packet.mCooldownDurationNs=(750) * 10'000'000LL;
            packet.mRefreshStartTimeNs=static_cast<std::int64_t>(board.mLevelTimeNs)-3'750'000'000LL;
            auto& renderer=*App::ddInterface->mRenderInterface;
            Image* image=renderer.CreateRenderImage(81,70);
            const auto drawCard=[&](int sun) {
                board.mSunMoney=sun;
                {GpuImageDrawScope target(renderer,image);Graphics g(image);g.mColor=Color::Black;g.FillRect(0,0,81,70);packet.Draw(&g);}
                renderer.Flush();return renderer.ReadImagePixels(*image).pixels;
            };
            const auto poorCooling=drawCard(0),richCooling=drawCard(9990);
            Require(poorCooling==richCooling,"Cooling card changed appearance with sun balance");
            packet.mActive=true;packet.mRefreshing=false;
            const auto poorReady=drawCard(0),richReady=drawCard(9990);
            Require(poorReady!=richReady,"Ready card lost its insufficient-sun appearance");
            delete image;packet=savedPacket;board.mSunMoney=9990;
        }
        board.mLandscapeHud=true;board.SetTutorialState(TUTORIAL_OFF);board.TutorialArrowRemove();

        const auto sun=LandscapeHud::SunBounds(board);
        Require(sun.mX==App::screenBounds.mX&&sun.mY==0&&sun.mWidth==IMAGE_SUNBANK->mWidth&&sun.mHeight==IMAGE_SUNBANK->mHeight,
            "Native sunlight frame is not at the top left");
        for(int i=0;i<10;++i) {
            auto& packet=bank.mSeedPackets[i];packet.mX=board.GetSeedPacketPositionX(i);packet.mY=0;
            packet.mIndex=i;packet.SetPacketType(static_cast<SeedType>(i),SEED_NONE);
            packet.mActive=true;packet.mRefreshing=false;
            const auto card=LandscapeHud::PacketBounds(board,i);
            Require(card.mY>=0&&card.mY+card.mHeight<=600&&card.mX>=App::screenBounds.mX,
                "Horizontal bank does not fit ten visible cards");
            HitResult hit;Require(bank.MouseHitTest(card.mX+40,card.mY+20,&hit)&&hit.mObject==&packet,
                "Drawn horizontal card and actual hit target disagree");
            Require(packet.mY==0&&packet.mX==board.GetSeedPacketPositionX(i),"HUD mutated canonical save coordinates");
        }
        for(const int count:{0,1,6,7,8,9,10}) {
            bank.mNumPackets=count;
            const auto after=LandscapeHud::ShovelBounds(board);
            Require(after.mY==sun.mHeight&&after.mX==App::screenBounds.mX,
                "Shovel moved away from the sunlight counter");
        }
        bank.mNumPackets=10;
        manager.AddWidget(&board);
        struct RemoveBoard {WidgetManager& manager;Board& board;~RemoveBoard(){manager.CancelTouches(&board);manager.RemoveWidget(&board);}} removeBoard{manager,board};
        const auto card=LandscapeHud::PacketBounds(board,0);
        // Widget dispatch is window-relative; Board's own position remains canonical.
        manager.TouchBegan({901,card.mX+40,card.mY+20});manager.TouchEnded({901,card.mX+40,card.mY+20});
        Require(board.mTouchState&&board.mTouchState->selection&&
            board.mTouchState->selection->cursor->mType==SEED_PEASHOOTER,"Horizontal card touch did not retain selection");
        manager.TouchBegan({902,card.mX+40,card.mY+20});manager.TouchEnded({902,card.mX+40,card.mY+20});
        Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL&&bank.mSeedPackets[0].mActive,"Second tap did not cancel the horizontal selected card");
        board.mShowShovel=true;
        const auto shovel=board.GetShovelButtonRect();
        manager.TouchBegan({903,shovel.mX+20,shovel.mY+20});manager.TouchEnded({903,shovel.mX+20,shovel.mY+20});
        Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_SHOVEL,"Horizontal shovel target did not select the tool");
        manager.TouchBegan({904,shovel.mX+20,shovel.mY+20});manager.TouchEnded({904,shovel.mX+20,shovel.mY+20});
        Require(board.mTouchState->selection->cursor->mCursorType==CURSOR_TYPE_NORMAL,"Horizontal shovel did not cancel on a second tap");
        manager.MouseDown(card.mX+40,card.mY+20,1);manager.MouseUp(card.mX+40,card.mY+20,1);
        Require(board.mCursorObject->mCursorType==CURSOR_TYPE_PLANT_FROM_BANK,"Horizontal mouse hit selected a different card");
        board.ClearCursor();board.RefreshSeedPacketFromCursor();
        auto& render=*App::ddInterface->mRenderInterface;
        Image* target=render.CreateRenderImage(width,600);
        const auto drawLawn = [&](Graphics& g) {
            board.DrawBackdrop(&g);
            if (width >= GameViewport::LandscapeMinimumWidth) {
                LawnMower mower{};
                mower.mBoard = &board;
                mower.mPosX = -21;
                mower.mVisible = true;
                mower.mMowerState = MOWER_READY;
                mower.mMowerType = LAWNMOWER_LAWN;
                for (int row=0; row<5; ++row) {
                    mower.mRow = row;
                    mower.mPosY = board.GetPosYBasedOnRow(mower.mPosX+40,row)+23;
                    mower.Draw(&g);
                }
            }
        };
        const Sexy::GameViewport canvas{width,600,App::screenBounds.mX};
        board.mX=canvas.left-canvas.WithinWorld(-220,1180).left;
        {
            GpuImageDrawScope destination(render,target);Graphics g(target);
            g.mColor=Color(50,110,45);g.FillRect(0,0,width,600);g.Translate(board.mX-App::screenBounds.mX,0);
            drawLawn(g);
            LandscapeHud::DrawBank(bank,&g);board.DrawShovel(&g);
            board.mCoinBankFadeCount.Arm(board.mBoardUiTimeNs, 1000);
            board.DrawUICoinBank(&g);
        }
        const auto bounds = LandscapeHud::BankBounds(board);
        Require(bounds.mHeight == 583 && bounds.mWidth <= 57 + LandscapeHud::CoinBankShift && LandscapeHud::CoinBankShift == 200,
            "Coin bank overlaps the last row of cards");
        render.Flush();auto pixels=render.ReadImagePixels(*target);
        Require((pixels.pixels[590*width+1]&0x00ffffff)!=0,"Native backdrop left an unexpected black strip inside the 21:9 canvas");
        board.mX=0;
        Require(ImageLib::WritePNGImage("landscape-hud-"+std::to_string(width)+".png",width,600,pixels.pixels),"Cannot write horizontal HUD proof");
        delete target;
        if (width == GameViewport::LandscapeMinimumWidth) {
            // Exercise the real boundary and row passes while the mower straddles the bank.
            for (int row=0; row<MAX_GRID_SIZE_Y; ++row) {
                board.mPlantRow[row] = row==5 ? PLANTROW_DIRT : PLANTROW_NORMAL;
                board.mIceMinX[row] = 1000;
                board.mIceTimer[row].Arm(board.mFieldTimeNs,0);
                board.mIceParticleID[row] = PARTICLECLUSTERID_NULL;
            }
            board.mCutScene->mPreloaded = true;
            board.mTimeStopEnd.mEndNs = 0;
            board.mBoardFadeOutCounter.Arm(board.mEndSequenceTimeNs,-1);
            const auto mowerSlot = BoardState::lawnMowers.Alloc();
            auto* mower = &BoardState::lawnMowers[mowerSlot];
            mower->LawnMowerInitialize(2);
            mower->mPosX = -80;
            const auto drawEntry = [&](bool visible) {
                mower->mVisible = visible;
                std::unique_ptr<Image> image(render.CreateRenderImage(width,600));
                {
                    GpuImageDrawScope destination(render,image.get());
                    Graphics g(image.get());
                    g.Translate(-App::screenBounds.mX,0);
                    board.DrawGameObjects(&g);
                }
                render.Flush();
                return render.ReadImagePixels(*image);
            };
            for (const auto scene : {SCENE_LEVEL_INTRO, SCENE_PLAYING}) {
                Lawn::gameScene = scene;
                mower->mMowerState = scene==SCENE_LEVEL_INTRO ? MOWER_READY : MOWER_ROLLING_IN;
                const auto hidden = drawEntry(false);
                const auto entering = drawEntry(true);
                Require(entering.pixels!=hidden.pixels,"Entry mower was not drawn");
                for (int y=200;y<400;++y)
                    for (int x=78;x<134;++x)
                        Require(entering.pixels[y*width+x]==hidden.pixels[y*width+x],
                            "Entering mower covered the landscape card bank");
                if (scene==SCENE_PLAYING)
                    Require(ImageLib::WritePNGImage("mower-entry.png",width,600,entering.pixels),"Cannot write mower proof");
            }
            board.FreeLawnMower(mowerSlot);
            Require(!BoardState::lawnMowers.IsAllocated(mowerSlot), "Mower was not released");
        }
        if(width==1333||width==1400) {
            std::vector<unsigned int> referenceHud;
            for(const int camera:{0,-46,-80}) {
                board.Move(camera,0);board.RefreshHudLayout();
                const auto packet=LandscapeHud::PacketBounds(board,0);
                Require(packet.mX+board.mX==App::screenBounds.mX+78,"Native bank anchor inherited the world camera");
                const auto shovelRect=board.GetShovelButtonRect();
                Require(shovelRect.mX+board.mX==App::screenBounds.mX&&shovelRect.mY==sun.mHeight,"Shovel did not occupy the same left column");
                Require(board.mMenuButton->mX+board.mX+board.mMenuButton->mWidth==App::screenBounds.mX+width-2,"Menu moved away from the window edge");
                HitResult cameraHit;
                Require(bank.MouseHitTest(packet.mX+40,packet.mY+20,&cameraHit)&&cameraHit.mObject==&bank.mSeedPackets[0],"Camera-independent card hit failed");
                target=render.CreateRenderImage(width,600);
                {GpuImageDrawScope destination(render,target);Graphics g(target);g.mColor=Color::Black;g.FillRect(0,0,width,600);g.Translate(board.mX-App::screenBounds.mX,0);
                    LandscapeHud::DrawBank(bank,&g);board.DrawShovel(&g);board.DrawTopRightUI(&g);}
                render.Flush();pixels=render.ReadImagePixels(*target);delete target;
                if(referenceHud.empty())referenceHud=pixels.pixels;
                else Require(referenceHud==pixels.pixels,"World camera shifted actual bank/shovel/menu pixels");
            }
            board.Move(0,0);
        }
        if(width==1333) {
            board.mCursorObject->mCursorType=CURSOR_TYPE_PLANT_FROM_BANK;board.mCursorObject->mSeedBankIndex=0;
            target=render.CreateRenderImage(50,70);
            {GpuImageDrawScope destination(render,target);Graphics g(target);g.mColor=Color::Black;g.FillRect(0,0,50,70);
                const auto rect=LandscapeHud::PacketBounds(board,0);g.Translate(-rect.mX,-rect.mY);board.DrawTouchSelection(&g);}
            render.Flush();pixels=render.ReadImagePixels(*target);
            const auto blueCorner = [&](int top) {
                for (int y=top; y<top+15; ++y) for (int x=0; x<18; ++x) {
                    const auto pixel=pixels.pixels[y*50+x];
                    if ((pixel&255)>128 && (pixel&255)>((pixel>>16)&255)) return true;
                }
                return false;
            };
            Require(blueCorner(0) && blueCorner(55) && (pixels.pixels[34*50+25]&0x00ffffff)==0,
                "Selected portrait card did not use the PC frame");
            Require(ImageLib::WritePNGImage("landscape-selection-frame.png",50,70,pixels.pixels),"Cannot write selection frame proof");delete target;board.ClearCursor();
        }
        if(width==900||width==1333||width==1400) {
            const auto savedInterval=Sexy::gUpdateIntervalNs,savedPhase=Sexy::gLegacyTickPhaseNs;
            const auto savedTicks=Sexy::gUpdateTicks;
            Sexy::ApplySimulationStep(10'000'000);
            const auto savedLeft=App::screenBounds.mX;
            // Cover both current bounded canvases and a restored older centered camera.
            for(const int left:{savedLeft,-300}) {
                App::screenBounds.mX=left;
                const GameViewport view{width,600,left};
                const int origin=left-view.WithinWorld(-220,1180).left;
                board.mShakeCounter.Arm(board.mBoardUiTimeNs, 12);board.mShakeAmountX=3;board.mShakeAmountY=0;
                while(board.mShakeCounter.Pending(board.mBoardUiTimeNs)) {
                    board.mBoardUiTimeNs += Sexy::gUpdateIntervalNs;
                    board.UpdateScreenShake();
                    Require(std::abs(board.mX-origin)<=3,"Shake replaced the viewport baseline with x=0");
                }
                Require(board.mX==origin&&board.mY==0,"Shake did not return to its original viewport baseline");
            }
            App::screenBounds.mX=savedLeft;board.Move(-46,0);
            auto* sun=board.AddPickup(350,250,PICKUP_SUN,PICKUP_MOTION_FROM_SKY);
            sun->mX=sun->mOrigin.x=350;sun->mY=sun->mOrigin.y=250;
            sun->mIsBeingCollected=true;sun->mDisappearStartTimeNs=INT64_MAX;
            const auto destination=LandscapeHud::SunBounds(board);
            sun->UpdateCollected(&board);
            Require(std::abs(sun->mX-(350.0f+(destination.mX+15-350.0f)/21.0f))<0.001f&&
                std::abs(sun->mY-(250.0f+(destination.mY-250.0f)/21.0f))<0.001f,"Collected sun moved toward a different coordinate space than its HUD");
            auto* collecting=render.CreateRenderImage(width,600);auto* ordinary=render.CreateRenderImage(width,600);
            const auto drawSun=[&](Image* image,bool collected){
                GpuImageDrawScope draw(render,image);Graphics g(image);g.mColor=Color::Black;g.FillRect(0,0,width,600);
                g.Translate(board.mX-App::screenBounds.mX,0);sun->mIsBeingCollected=collected;sun->Draw(&board, &g, BoardState::pickups.IndexOf(sun));
            };
            drawSun(collecting,true);drawSun(ordinary,false);render.Flush();
            const auto collectingPixels=render.ReadImagePixels(*collecting),ordinaryPixels=render.ReadImagePixels(*ordinary);
            Require(collectingPixels.pixels==ordinaryPixels.pixels,"Sun rendering applied a second HUD offset to already projected coordinates");
            Require(std::any_of(collectingPixels.pixels.begin(),collectingPixels.pixels.end(),[](unsigned int p){return (p&0x00ffffff)!=0;}),"Sun rendering regression compared two empty images");
            delete collecting;delete ordinary;board.FreePickup(BoardState::pickups.IndexOf(sun));board.Move(0,0);
            Sexy::gUpdateIntervalNs=savedInterval;Sexy::gLegacyTickPhaseNs=savedPhase;Sexy::gUpdateTicks=savedTicks;
        }
        Lawn::gameScene=SCENE_LEVEL_INTRO;board.mCutScene->mPreloaded=true;board.mCutScene->mSeedChoosing=true;
        if(width==1333) {
            target=render.CreateRenderImage(width,600);
            {GpuImageDrawScope destination(render,target);Graphics g(target);g.mColor=Color(255,0,255);g.FillRect(0,0,width,600);
                g.Translate(-App::screenBounds.mX,0);board.DrawUITop(&g);}
            render.Flush();pixels=render.ReadImagePixels(*target);
            // Match the PC stage, whose queue is raised above Dave during
            // opening dialogue. Landscape geometry must not move cards/tools
            // into TOP_UI, where Dave would paint over the shovel afterwards.
            Require((pixels.pixels[53*width+108]&0x00ffffff)==0x00ff00ff,"Landscape cards still bypassed the PC bottom UI stage");
            {GpuImageDrawScope destination(render,target);Graphics g(target);g.Translate(-App::screenBounds.mX,0);board.DrawUIBottom(&g);}
            render.Flush();pixels=render.ReadImagePixels(*target);
            Require((pixels.pixels[53*width+108]&0x00ffffff)!=0x00ff00ff,"Landscape cards were missing from the PC bottom UI stage");delete target;
        }
        {
            SeedChooserScreen chooser;
            int x,y;chooser.GetSeedPositionInChooser(6,x,y);
            const int firstRow = chooser.Has7Rows() ? 123 : 128;
            Require(x==490 && y==firstRow, "Desktop chooser columns are misaligned");
            chooser.GetSeedPositionInChooser(8,x,y);
            Require(x==172 && y==firstRow+chooser.mCardLayout->pitchY,"Desktop chooser did not wrap after eight cards");
            chooser.GetSeedPositionInBank(9,x,y);
            Require(x==20&&y==505,"Chooser flight endpoint disagrees with the tenth bank card");
            Require(chooser.mStartButton->mWidth==156&&chooser.mImitaterButton->mWidth==50,
                "Desktop button art/hit size was not configured");
            UI::seedChooserScreen=&chooser;
            struct ClearChooser {~ClearChooser(){UI::seedChooserScreen=nullptr;}} clearChooser{};
            {
                NewOptionsDialog options(false);
                const int selected = chooser.mSeedsInBank;
                for (bool landscape : {false, true}) {
                    options.mLandscapeCheckbox->SetChecked(landscape, true);
                    Require(board.mLandscapeHud == landscape && App::landscapeUIActive == landscape,
                        "Options did not switch the current board layout");
                    Require(chooser.mSeedsInBank == selected, "HUD switch changed the card selection");
                    for (int i = 0; i < NUM_SEEDS_IN_CHOOSER; ++i) {
                        const auto& seed = chooser.mChosenSeeds[i];
                        if (seed.mSeedState == SEED_IN_BANK)
                            chooser.GetSeedPositionInBank(seed.mSeedIndexInBank, x, y);
                        else if (seed.mSeedState == SEED_IN_CHOOSER)
                            chooser.GetSeedPositionInChooser(i, x, y);
                        else continue;
                        Require(seed.mX == x && seed.mY == y, "HUD switch left a card at its old position");
                    }
                }
            }
            board.mCutScene->StartLevelIntro();
            Require(chooser.mY==600,"Horizontal chooser leaked into the opening before sliding on");
            chooser.Move(App::screenBounds.mX,0);chooser.mMouseVisible=true;
            board.mCutScene->mPreloaded=true;board.mCutScene->mSeedChoosing=true;
            {
                ImitaterDialog picker;
                int px,py;picker.GetSeedPosition(4,px,py);
                Require(picker.SeedHitTest(px+40,py+20)==static_cast<SeedType>(4),"Imitater horizontal card hit target disagrees with its layout");
                picker.GetSeedPosition(39,px,py);
                Require(py+70<=picker.mHeight && picker.SeedHitTest(px+25,py+35)==static_cast<SeedType>(39),
                    "Last imitater card is not accessible in the desktop grid");
                target=render.CreateRenderImage(picker.mWidth,picker.mHeight);
                {GpuImageDrawScope destination(render,target);Graphics g(target);g.mColor=Color::Black;g.FillRect(0,0,picker.mWidth,picker.mHeight);picker.Draw(&g);}
                render.Flush();pixels=render.ReadImagePixels(*target);
                auto* frame=render.CreateRenderImage(picker.mWidth,picker.mHeight);
                {GpuImageDrawScope destination(render,frame);Graphics g(frame);g.mColor=Color::Black;g.FillRect(0,0,picker.mWidth,picker.mHeight);picker.LawnDialog::Draw(&g);}
                render.Flush();const auto framePixels=render.ReadImagePixels(*frame);
                for(int yy=0;yy<picker.mHeight;++yy) {
                    if(yy>=112&&yy<112+5*71)continue;
                    for(int xx=0;xx<picker.mWidth;++xx)
                        Require(pixels.pixels[yy*picker.mWidth+xx]==framePixels.pixels[yy*picker.mWidth+xx],("Imitater card/frame pixel mismatch at "+std::to_string(xx)+","+std::to_string(yy)).c_str());
                }
                delete frame;
                Require(ImageLib::WritePNGImage("landscape-imitater-"+std::to_string(width)+".png",picker.mWidth,picker.mHeight,pixels.pixels),"Cannot write imitater proof");delete target;
            }
            manager.AddWidget(&chooser);
            {
                struct RemoveChooser {WidgetManager& manager;SeedChooserScreen& chooser;~RemoveChooser(){manager.RemoveWidget(&chooser);}} removeChooser{manager,chooser};
                manager.SetFocus(&chooser);
                auto* modal=new ImitaterDialog();App::AddDialog(modal);manager.SetFocus(modal);
                const auto before=chooser.mCardScroll.position;
                manager.MouseWheel(-1);
                Require(chooser.mCardScroll.position==before,"Modal wheel scrolled the wrong card list");
                Require(UI::KillDialog(modal->mId),"Cannot close the actual imitater modal");
                App::ProcessSafeDeleteList();
                Require(manager.mFocusWidget==&chooser,"Closing imitater stole wheel focus from the chooser");
                manager.MouseWheel(-1);
                Require(chooser.mCardScroll.position==before,"Chooser wheel did not recover after closing imitater");
                chooser.ScrollCardsTo(0);
                if(width==800)for(const bool horizontal:{true,false})for(const auto id:{DIALOG_NEWOPTIONS,DIALOG_ALMANAC,DIALOG_STORE}) {
                    board.mLandscapeHud=horizontal;chooser.RefreshCardLayout();chooser.ScrollCardsTo(0);
                    Dialog* dialog=id==DIALOG_NEWOPTIONS?static_cast<Dialog*>(new NewOptionsDialog(false)):
                        id==DIALOG_ALMANAC?static_cast<Dialog*>(new AlmanacDialog()):static_cast<Dialog*>(new StoreScreen());
                    App::AddDialog(dialog);manager.SetFocus(dialog);
                    if(id==DIALOG_ALMANAC)UI::KillAlmanacDialog();
                    else if(id==DIALOG_STORE)UI::KillStoreScreen();
                    else UI::KillDialog(id);
                    App::ProcessSafeDeleteList();
                    Require(manager.mFocusWidget==&chooser,"Menu/Almanac/Store returned wheel focus to Board instead of chooser");
                    manager.MouseWheel(-1);
                    Require(chooser.mCardScroll.position==0,"Chooser wheel failed after Menu/Almanac/Store close");
                    chooser.ScrollCardsTo(0);
                }
                board.mLandscapeHud=true;chooser.RefreshCardLayout();chooser.ScrollCardsTo(0);
            }
            const auto count=chooser.mSeedsInBank;
            chooser.MouseWheel(-1);
            Require(chooser.mCardScroll.position==0,"Fully visible PC grid should not scroll");
            chooser.TouchBegan({1200,200,250});
            chooser.TouchMoved({1200,200,150});chooser.TouchEnded({1200,200,150});
            Require(chooser.mCardScroll.position==0 && chooser.mSeedsInBank==count,
                "Chooser drag selected a card or failed to scroll");
            chooser.ScrollCardsTo(0);
            chooser.mCardScroll.Cancel();
            Require(chooser.mImitaterButton->mX==614 && chooser.mImitaterButton->mY==515,
                "Imitater did not remain in its separate right-side addon");
            target=render.CreateRenderImage(width,600);
            {
                GpuImageDrawScope destination(render,target);Graphics g(target);
                g.mColor=Color(50,110,45);g.FillRect(0,0,width,600);
                // The chooser is placed at viewport left by its owner.
                chooser.Draw(&g);
            }
            render.Flush();pixels=render.ReadImagePixels(*target);
            Require(std::count_if(pixels.pixels.begin(),pixels.pixels.end(),[](unsigned int p){return (p&0x00ffffff)!=0x00326e2d;})>100000,"Horizontal chooser was not actually rendered");
            Require(chooser.mAlmanacButton->mX >= chooser.mImitaterButton->mX + SEED_PACKET_WIDTH + 16,
                "Almanac overlaps the imitater addon");
            Require(ImageLib::WritePNGImage("landscape-chooser-"+std::to_string(width)+".png",width,600,pixels.pixels),"Cannot write horizontal chooser proof");delete target;
        }
        Lawn::gameScene=SCENE_PLAYING;board.mCutScene->mSeedChoosing=false;
        const auto save=(std::filesystem::current_path()/("landscape-ui-"+std::to_string(width)+".dat64")).string();
        Require(LawnSaveGame(&board,save),"Could not save the horizontal HUD fixture");
        Require(LawnLoadGame(&board,save),"Could not restore the horizontal HUD fixture");
        Require(board.mLandscapeHud&&bank.mSeedPackets[9].mY==0,"Loading lost the selected HUD or changed saved card coordinates");
        Lawn::gameMode=GAMEMODE_MINIGAME_WALLNUT_BOWLING;
        // StartLevelIntro placed the bank off screen. Check the settled layout.
        board.Move(0,0);bank.mX=0;bank.mY=0;
        bank.mSeedPackets[0].mX=141;bank.mSeedPackets[0].mOffsetX=25;
        const auto beltCard=LandscapeHud::PacketBounds(board,0);
        Require(beltCard.mY==8+FloatRoundToInt(75.f*71/51),"Conveyor canonical X/offset did not map to the vertical belt");
        bank.mNumPackets=1;
        Require(LandscapeHud::ShovelBounds(board).mY==sun.mHeight,
            "Conveyor shovel moved inside the reserved belt when cards were removed");
        bank.mNumPackets=10;
        HitResult hit;Require(bank.MouseHitTest(beltCard.mX+40,beltCard.mY+20,&hit),"Vertical conveyor card is not clickable");
        for(int i=0;i<10;++i) {
            bank.mSeedPackets[i].SetPacketType(static_cast<SeedType>(i), SEED_NONE);
            bank.mSeedPackets[i].mActive=true;
            bank.mSeedPackets[i].mX=board.GetSeedPacketPositionX(i);bank.mSeedPackets[i].mOffsetX=0;
            const auto slot=LandscapeHud::PacketBounds(board,i);
            HitResult beltHit;
            Require(bank.MouseHitTest(slot.mX+49,slot.mY+35,&beltHit) && beltHit.mObject==&bank.mSeedPackets[i],
                "Conveyor card hit area did not follow the left roller");
            Require(slot.mX==App::screenBounds.mX-board.mX+(i<8?78:20) &&
                slot.mY==8+(i<8?i:i-2)*71 && slot.mWidth==50 && slot.mHeight==70,
                "Vertical conveyor did not fill the inner eight before the outer two");
        }
        target=render.CreateRenderImage(width,600);
        {GpuImageDrawScope destination(render,target);Graphics g(target);g.mColor=Color(50,110,45);g.FillRect(0,0,width,600);g.Translate(-App::screenBounds.mX,0);
            drawLawn(g);}
        render.Flush();
        const auto bareLawn = render.ReadImagePixels(*target);
        {GpuImageDrawScope destination(render,target);Graphics g(target);g.Translate(-App::screenBounds.mX,0);
            drawLawn(g);
            LandscapeHud::DrawBank(bank,&g);board.DrawShovel(&g);board.DrawUICoinBank(&g);}
        render.Flush();pixels=render.ReadImagePixels(*target);
        Require(pixels.pixels[55*width+110]!=bareLawn.pixels[55*width+110],"Conveyor card missing");
        for (int y=0; y<sun.mHeight; ++y)
            Require(std::equal(pixels.pixels.begin()+y*width,pixels.pixels.begin()+y*width+70,
                bareLawn.pixels.begin()+y*width),"Conveyor unexpectedly drew the sun counter");
        Require(ImageLib::WritePNGImage("landscape-conveyor-"+std::to_string(width)+".png",width,600,pixels.pixels),"Cannot write compact conveyor proof");delete target;
        for (int index : {7, 9}) {
            auto& moving = bank.mSeedPackets[index];
            moving.mOffsetX = 25;
            const auto slot = LandscapeHud::PacketBounds(board, index);
            const int bottom = LandscapeHud::BankBounds(board).mY + 575;
            HitResult hit;
            Require(bank.MouseHitTest(slot.mX+25, bottom-1, &hit) && hit.mObject == &moving &&
                !bank.MouseHitTest(slot.mX+25, bottom, &hit), "Conveyor input crossed the lower end plate");
            moving.mOffsetX = 0;
        }
        const auto ninth = bank.mSeedPackets[8].mPacketType;
        const auto tenth = bank.mSeedPackets[9].mPacketType;
        bank.RemoveSeed(3);
        Require(bank.GetNumSeedsOnConveyorBelt()==9 && bank.mSeedPackets[7].mPacketType==ninth &&
            bank.mSeedPackets[8].mPacketType==tenth && LandscapeHud::PacketBounds(board,7).mY==576 &&
            LandscapeHud::PacketBounds(board,8).mY==505, "Conveyor overflow did not refill the inner lane");
        Lawn::gameMode=GAMEMODE_ADVENTURE;
        UI::board=nullptr;
        std::cout<<"PASS landscape HUD width="<<width<<": ten cards, teaching cooldown, sun-independent cooldown pixels, touch selection/cancel, conveyor, chooser, DAT64\n";
    }
    {
        Lawn::gameMode=GAMEMODE_MINIGAME_SLOT_MACHINE;Lawn::gameScene=SCENE_PLAYING;
        ScopedBoard slot;slot.mSeedBank->mX=slot.mSeedBank->mY=0;slot.mSunMoney=50;
        Require(!slot.mLandscapeHud&&App::landscapeUIActive,"Slot machine changed card layout instead of only using the global sunlight UI");
        auto& render=*App::ddInterface->mRenderInterface;
        auto* actual=render.CreateRenderImage(78,87);auto* expected=render.CreateRenderImage(78,87);
        {GpuImageDrawScope destination(render,actual);Graphics g(actual);g.mColor=Color::Black;g.FillRect(0,0,78,87);
            g.Translate(slot.mX-App::screenBounds.mX,slot.mY);slot.mSeedBank->DrawSun(&g);}
        {GpuImageDrawScope destination(render,expected);Graphics g(expected);g.mColor=Color::Black;g.FillRect(0,0,78,87);
            g.DrawImage(IMAGE_SUNBANK,0,0);}
        render.Flush();const auto a=render.ReadImagePixels(*actual),b=render.ReadImagePixels(*expected);
        Require(std::equal(a.pixels.begin(),a.pixels.begin()+78*55,b.pixels.begin()),"Slot machine lost the PC sun panel");
        delete actual;delete expected;UI::board=nullptr;
    }
    for(auto mode:{GAMEMODE_MINIGAME_SLOT_MACHINE,GAMEMODE_LIMBO_ZEN_GARDEN,GAMEMODE_TREE_OF_WISDOM}) {
        Lawn::gameMode=mode;ScopedBoard board;Require(!board.mLandscapeHud,"Special mode unexpectedly changed tool/reel layout");UI::board=nullptr;
    }
}

void CheckAttachmentColorTiming()
{
    // Force the Snow Pea fade to start from particle expiry inside the update.
    GeneralReanimation parent;
    parent.ReanimationInitializeType(0, 0, REANIM_SUN, 0);
    parent.mColorOverride = Color(48, 80, 160);
    parent.mEnableExtraAdditiveDraw = true;
    parent.mEnableExtraOverlayDraw = true;
    parent.mExtraOverlayColor = Color(10, 20, 30);

    const auto placement = BoardDrawPlacement::BeforeBackdrop();
    auto* child = Effects::NewAttachedReanimation(0, 0, placement, REANIM_SUN, 0);
    auto* link = parent.AttachReanimToTrackIndex(0, Effects::ReanimationGetID(child), 0, 0);
    Require(link, "Cannot attach tint probe");
    const auto id = Effects::AddTodParticle(0, 0, placement, PARTICLE_SNOWPEA_TRAIL, 0, 0, ParticleOwner::Object);
    auto* cluster = child->AttachParticleToTrackIndex(0, id, 0, 0);
    Require(cluster && cluster->EmitterRosterCount() == 1, "Missing Snow Pea trail");
    auto* source = cluster->FindEmitter(0);
    Require(source && cluster->Definition()->mEmitterDefCount >= 2, "Missing Snow Pea fade definition");
    auto& target = source->EmitterDefinition()->mOnDurationEmitterIndex;
    struct RestoreTarget
    {
        int& index;
        int saved;
        ~RestoreTarget() { index = saved; }
    } restore{target, target};
    target = 1;
    auto* particle = source->SpawnParticle(0, 1, 0);
    Require(particle, "Cannot stage particle expiry");
    particle->mParticleDurationNs = 10'000'000;

    parent.UpdateAt(20'000'000, 20'000'000, /*propagateColor=*/true);
    Require(child->mEnableExtraOverlayDraw && child->mExtraOverlayColor == parent.mExtraOverlayColor &&
        source->mColorOverride == parent.mColorOverride && source->mExtraAdditiveDrawOverride,
        "Tint did not reach a nested attachment");
    auto* fade = cluster->FindEmitter(1);
    Require(fade && fade->mColorOverride == parent.mColorOverride && fade->mExtraAdditiveDrawOverride,
        "An emitter born during the update missed its first tint");

    parent.mColorOverride = Color::White;
    parent.UpdateAt(30'000'000, 10'000'000);
    Require(child->mColorOverride == Color(48, 80, 160) && fade->mColorOverride == child->mColorOverride,
        "An independent update propagated color");
    link->mDontPropogateColor = true;
    parent.mColorOverride = Color::Black;
    parent.UpdateAt(40'000'000, 10'000'000, /*propagateColor=*/true);
    Require(child->mColorOverride == Color(48, 80, 160) && fade->mColorOverride == child->mColorOverride,
        "Blocked tint propagated into a child subtree");
}


void StorePauseClockRuntime(DecodeOnlySoundManager& sounds)
{
    std::cerr<<"Store clock fixture: initialize\n";
    ReanimatorLoadDefinitions(gLawnReanimationArray,static_cast<int>(ReanimationType::NUM_REANIMS));
    struct FreeCatalog { ~FreeCatalog() { TodParticleFreeDefinitions(); ReanimatorFreeDefinitions(); } } freeCatalog;
    TodParticleLoadDefinitions();
    Effects::Session session;
    PlayerInfo profile;
    profile.mLevel=50;
    DummyMusicInterface silentMusicInterface;
    Music music;
    music.SetMusicDisabled(true);
    TodFoleyInitialize(gLawnFoleyParamArray,NUM_FOLEY);
    TodFoley foley;
    ReanimatorCache cache;
    cache.ReanimatorCacheInitialize();
    if(!gVramOnly)
        for (const auto seed:{SEED_GATLINGPEA,SEED_TWINSUNFLOWER,SEED_GLOOMSHROOM,SEED_CATTAIL})
            cache.mPlantImages[seed]=cache.MakeCachedPlantFrame(seed,VARIATION_NORMAL);
    struct RestoreWorld {
        DecodeOnlySoundManager& sounds;
        PlayerInfo* profile;
        Music* music;
        TodFoley* foley;
        MusicInterface* musicInterface;
        ReanimatorCache* cache;
        GameScenes scene;
        std::uint64_t interval=Sexy::gUpdateIntervalNs;
        double ticks=Sexy::gUpdateTicks, steps=Sexy::gStepsPerLegacyTick;
        ~RestoreWorld() {
            UI::KillStoreScreen();
            App::ProcessSafeDeleteList();
            UI::board=nullptr;
            Lawn::playerInfo=profile;
            Lawn::music=music;
            Lawn::soundSystem=foley;
            App::musicInterface=musicInterface;
            Lawn::reanimatorCache=cache;
            Lawn::gameScene=scene;
            sounds.allowSilentPlayback=false;
            Sexy::gUpdateIntervalNs=interval;
            Sexy::gUpdateTicks=ticks;
            Sexy::gStepsPerLegacyTick=steps;
        }
    } restore{sounds,Lawn::playerInfo,Lawn::music,Lawn::soundSystem,App::musicInterface,Lawn::reanimatorCache,Lawn::gameScene};
    Lawn::playerInfo=&profile;
    Lawn::music=&music;
    Lawn::soundSystem=&foley;
    App::musicInterface=&silentMusicInterface;
    Lawn::reanimatorCache=&cache;
    sounds.allowSilentPlayback=true;
    if(gStepEventsOnly) {
        CheckAttachmentColorTiming();
        for (const bool finishPlayback : {false, true})
        {
            auto& animations = *Effects::animations;
            const auto initialSize = animations.Size();
            ReanimationID childId = REANIMATIONID_NULL;
            {
                GeneralReanimation preview;
                preview.ReanimationInitializeType(0, 0, REANIM_FLOWER_POT, 0);
                auto* child = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
                Require(child && preview.AttachReanimToTrackIndex(0, Effects::ReanimationGetID(child), 0, 0), "Preview attachment failed");
                childId = animations.IDOf(child);
                if (finishPlayback)
                {
                    preview.Advance(preview.mPeriodNs);
                    Require(preview.mLoopCount == 1, "Stack preview did not reach its endpoint");
                }
            }
            Require(animations.Size() == initialSize && !animations.Find(childId),
                "Stack preview leaked a child or attachment");
        }
        {
            ReanimationHolder holder;
            holder.InitializeHolder();
            auto spawn = [&]() {
                const auto id = holder.AllocReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
                holder.InsertIndependent(id);
                return holder.Find(id);
            };
            for (const bool prepare : {false, true})
            {
                auto* once = spawn();
                auto* held = spawn();
                once->ChangeLoopType(REANIM_PLAY_ONCE);
                held->ChangeLoopType(REANIM_PLAY_ONCE_AND_HOLD);
                once->ApplyRate(12.0f);
                held->ApplyRate(12.0f);
                const auto onceId = holder.IDOf(once);
                Require(holder.SlotOf(onceId) == 0 && holder.SlotOf(holder.IDOf(held)) == 1 &&
                    holder.PackedID(0) == onceId, "Wrong independent animation slots");
                const auto stale = static_cast<ReanimationID>(onceId ^ (1u << 20));
                Require(!holder.Find(stale) && !holder.Release(stale) && holder.Find(onceId) == once,
                    "An invalid generation resolved to a live animation");
                const auto now = std::max(once->mPeriodNs, held->mPeriodNs);
                if (prepare)
                    for (auto* animation : {once, held})
                        holder.PrepareTimeAt(holder.IDOf(animation), now);
                holder.UpdateIndependent(now, now);
                Require(!holder.Find(onceId) && holder.PackedID(holder.SlotOf(onceId)) == ReanimationHolder::InvalidID &&
                    holder.Size() == 1, "One-shot animation retained its slot");
                Require(holder.IsIndependent(*held) && held->mLoopCount == 1, "Held endpoint was released");
                holder.ReleaseAll();
            }
            auto* first = spawn();
            auto* hidden = spawn();
            const auto releasedID = holder.AllocReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            Require(!holder.IsIndependent(*holder.Find(releasedID)), "Unpublished animation entered the scene index");
            constexpr unsigned sceneCount = ReanimationHolder::PageSize + 2;
            std::vector<unsigned> visited;
            holder.ForEachIndependent([&](unsigned slot, Reanimation& current) {
                visited.push_back(slot);
                if (slot != 0) return;
                holder.Release(holder.IDOf(hidden));
                holder.InsertIndependent(releasedID);
                holder.Release(holder.IDOf(&current));
                auto* reused = spawn();
                Require(reused == first && holder.IsIndependent(*reused),
                    "Reused animation slot missing from the scene index");
                for (unsigned i = 3; i <= sceneCount; ++i)
                    spawn();
            });
            Require(visited.size() == sceneCount && visited.front() == 0 && visited[1] == 1 &&
                    visited[ReanimationHolder::PageSize] == (1u << 16) &&
                    visited.back() == (1u << 16) + 1 && std::ranges::is_sorted(visited),
                "Mutating the scene animation index skipped or repeated an update");
            Require(holder.Size() == sceneCount && holder.IsIndependent(*first),
                "Queued death freed a directly reused slot");
            auto& pool = holder;
            pool.ReleaseAll();
            auto allocate = [&](ReanimationType type) {
                const auto id = holder.AllocReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), type, 0);
                Require(id != REANIMATIONID_INVALID, "Failed to allocate animation with available owner slot");
                return pool.Find(id);
            };
            for (unsigned i = 0; i < holder.PageSize; ++i)
                allocate(REANIM_GARGANTUAR);
            const auto initial = ReanimationHolder::TrackInstanceCount();
            for (unsigned i = 0; i < holder.PageSize; ++i)
                Require(pool[i].StoredTrackCount() == 0, "Default giant allocated track state");
            auto& actor = pool[0];
            actor.SetTruncateDisappearingFramesAll(false);
            Require(!actor.ReadTrack(35).mTruncateDisappearingFrames && actor.StoredTrackCount() == 0,
                "Changing a common flag created per-track overrides");
            auto* stable = &actor.EditTrack(35);
            stable->mShakeX = 0.75f;
            actor.SetTrackColor(3, Color::Black);
            actor.SetTrackClipOverride(7, true);
            Require(actor.StoredTrackCount() == 3 && actor.FindTrack(3) &&
                actor.FindTrack(7) && actor.FindTrack(35) == stable && !actor.FindTrack(34),
                "Track insertion moved a live instance or changed traversal order");
            {
                const auto record = SaveRecordMapping::WriteSaveRecord(actor);
                SaveGameContext firstSave{};
                SyncReanimation(nullptr, &actor, firstSave);
                const auto middle = actor.TrackSlot(7);
                Require(actor.FindTrack(35) == stable && actor.TrackSlot(7) == middle,
                    "Nonsequential reads changed the index");
                SaveGameContext secondSave{};
                SyncReanimation(nullptr, &actor, secondSave);
                Require(!firstSave.mFailed && !secondSave.mFailed &&
                    firstSave.mBuffer.mData == secondSave.mBuffer.mData &&
                    record == SaveRecordMapping::WriteSaveRecord(actor),
                    "Reading track slots changed the saved bytes");

                const auto headSlot = actor.TrackSlot(3);
                const auto tailSlot = actor.TrackSlot(35);
                GeneralReanimation collision;
                SaveRecordMapping::ReadSaveRecord<Reanimation>(collision, record.data());
                Require(collision.TrackSlot(0) == UINT32_MAX && collision.StoredTrackCount() == 0,
                    "Restoring the animation base overwrote its inline track index");
                firstSave.mReading = true;
                firstSave.mBuffer.mReadBitPos = 0;
                SyncReanimation(nullptr, &collision, firstSave);
                Require(firstSave.mFailed && collision.StoredTrackCount() == 0 &&
                    actor.FindTrack(35) == stable, "Restoring into a live slot replaced its owner");

                actor.FreeTracks();
                secondSave.mReading = true;
                secondSave.mBuffer.mReadBitPos = 0;
                SyncReanimation(nullptr, &actor, secondSave);
                stable = actor.FindTrack(35);
                Require(!secondSave.mFailed && actor.StoredTrackCount() == 3 && stable &&
                    actor.TrackSlot(3) == headSlot && actor.TrackSlot(35) == tailSlot &&
                    actor.TrackSlot(7) == middle &&
                    stable->mShakeX == 0.75f, "Loading changed sparse track slots or their order");
            }
            Graphics trackGraphics(nullptr);
            actor.mColorOverride.mAlpha = 0;
            const auto middleSlot = actor.TrackSlot(7);
            Require(&actor.EditTrack(7) == actor.FindTrack(7) && actor.StoredTrackCount() == 3 &&
                !actor.FindTrack(0) && !actor.FindTrack(8) && !actor.FindTrack(36) &&
                !actor.FindTrack(kReanimTrackCapacity - 1),
                "Index lookup duplicated a state or matched an empty slot");
            actor.SetTrackClipOverride(7, false);
            Require(actor.FindTrack(7) && actor.StoredTrackCount() == 3, "Reset released a track before drawing");
            actor.Draw(&trackGraphics);
            Require(actor.TrackSlot(35) != UINT32_MAX && !actor.FindTrack(7),
                "Removing one slot changed another track");
            actor.SetTrackClipOverride(12, true);
            Require(actor.TrackSlot(12) == middleSlot &&
                actor.FindTrack(35) == stable && !actor.FindTrack(7), "Reused track slot kept a stale identity");
            actor.SetTrackColor(3, Color::White);
            actor.SetTrackClipOverride(12, false);
            actor.SetTrackColor(35, Color::White);
            actor.Draw(&trackGraphics);
            Require(actor.StoredTrackCount() == 1 && actor.FindTrack(35) == stable &&
                actor.ReadTrack(35).mShakeX == 0.75f, "Reclaiming other tracks lost a frozen shake");
            pool.Release(pool.IDOf(&actor));
            auto* giant = allocate(REANIM_GARGANTUAR);
            Require(giant->StoredTrackCount() == 0 && giant->ReadTrack(35).mShakeX == 0 &&
                ReanimationHolder::TrackInstanceCount() == initial, "Reused animation retained track state");
            pool.ReleaseAll();
            // Check authored sizes here so runtime index access can trust its caller.
            for (const auto& definition : GeneratedDefinitions::Reanimations)
                Require(static_cast<unsigned>(definition.mTracks.count) <= kReanimTrackCapacity,
                    "Animation exceeds the general track index");
            const auto bodyTracks = [](ReanimationType type) {
                return type == REANIM_NONE ? 0u :
                    static_cast<unsigned>(GeneratedDefinitions::Reanimations[type].mTracks.count);
            };
            for (int i = 0; i < NUM_SEED_TYPES; ++i)
                Require(bodyTracks(GetPlantDefinition(static_cast<SeedType>(i)).mReanimationType) <= kPlantTrackCapacity,
                    "Plant body exceeds its track index");
            for (int i = 0; i < NUM_ZOMBIE_TYPES; ++i)
                Require(bodyTracks(GetZombieDefinition(static_cast<ZombieType>(i)).mReanimationType) <= kZombieTrackCapacity,
                    "Zombie body exceeds its track index");

            auto checkLastTrack = [](Reanimation& fixture) {
                const unsigned limit = fixture.mTrackLimit;
                Require(fixture.StoredTrackCount() == 0, "New track index contains a live slot");
                ReanimatorDefinition sample = GeneratedDefinitions::Reanimations[REANIM_PLANT_SHADOWS];
                std::array<ReanimatorTrack, kReanimTrackCapacity> tracks{};
                std::array<ReanimatorTransform, kReanimTrackCapacity> frames{};
                sample.mTracks = {tracks.data(), static_cast<int>(limit), 1, frames.data()};
                fixture.ReanimationInitialize(0, 0, &sample, 0);
                fixture.EditTrack(limit - 1).mIgnoreClipRect = true;
                Require(fixture.TrackSlot(limit - 1) != UINT32_MAX && fixture.StoredTrackCount() == 1 &&
                    fixture.ReadTrack(limit - 1).mIgnoreClipRect, "Last legal index is inaccessible");
                // Overlapping SIMD loads at the end of 29- and 49-slot arrays
                // must visit every shaking track just once, in definition order.
                for (unsigned i = 0; i < limit; ++i)
                    fixture.EditTrack(i).mShakeOverride = 1.0f;
                Sexy::SRand(1357);
                fixture.UpdateAt(10'000'000, 10'000'000);
                const auto nextRandom = Sexy::Rand();
                Sexy::SRand(1357);
                for (unsigned i = 0; i < limit; ++i)
                {
                    const auto& track = fixture.ReadTrack(i);
                    const float x = Sexy::Rand(2.0f) - 1.0f;
                    const float y = Sexy::Rand(2.0f) - 1.0f;
                    Require(track.mShakeX == x && track.mShakeY == y, "Track update order changed");
                }
                Require(Sexy::Rand() == nextRandom, "Track update consumed extra random samples");
                fixture.ReanimationDelete();
                Require(fixture.StoredTrackCount() == 0, "Free did not restore the empty index");
            };
            PickupBodyReanimation pickupFixture;
            for (const auto type : {REANIM_SUN, REANIM_COIN_SILVER, REANIM_COIN_GOLD, REANIM_DIAMOND})
            {
                Require(bodyTracks(type) <= kPickupTrackCapacity, "Pickup definition exceeds its track index");
                pickupFixture.ReanimationInitializeType(0, 0, type, 0);
                pickupFixture.ChangeLoopType(REANIM_LOOP);
                for (int step = 1; step <= 120; ++step)
                    pickupFixture.UpdateAt(step * 10'000'000LL, 10'000'000);
                Require(pickupFixture.StoredTrackCount() == 0, "Ordinary pickup playback allocated track state");
                pickupFixture.ReanimationDelete();
            }
            checkLastTrack(pickupFixture);
            PlantBodyReanimation plantFixture;
            ZombieBodyReanimation zombieFixture;
            GeneralReanimation genericFixture;
            checkLastTrack(plantFixture);
            checkLastTrack(zombieFixture);
            checkLastTrack(genericFixture);

            // Exercise high sparse indices independently of the credits assets.
            std::array<ReanimatorTrack, 64> tracks{};
            std::array<ReanimatorTransform, 64> keys{};
            auto& wide = GeneratedDefinitions::Reanimations[REANIM_PLANT_SHADOWS];
            struct RestoreDefinition
            {
                ReanimatorDefinition& definition;
                ReanimatorDefinition saved;
                ~RestoreDefinition() { definition = saved; }
            } restore{wide, wide};
            wide.mTracks = {tracks.data(), 64, 1, keys.data()};
            wide.mVariantCount = 1;
            for (unsigned i = 0; i < NUM_REANIMS; ++i)
            {
                const auto type = static_cast<ReanimationType>(i);
                const auto wire = SaveRecordMapping::SavedReanimationType(type);
                Require(SaveRecordMapping::RuntimeReanimationType(wire) == type,
                    "A saved animation type no longer maps to its original definition");
            }
            auto* flag = allocate(REANIM_FLAG);
            auto bytes = SaveRecordMapping::WriteSaveRecord(*flag);
            unsigned number = 0;
            std::memcpy(&number, bytes.data(), sizeof(number));
            Require(number == 140, "The v6.10 flag animation changed its catalog number");
            SaveGameContext flagSave{};
            SyncReanimation(nullptr, flag, flagSave);
            const auto flagID = pool.IDOf(flag);
            pool.Release(flagID);
            flag = allocate(REANIM_SUN);
            SaveRecordMapping::ReadSaveRecord(*flag, bytes.data());
            flagSave.mReading = true;
            flagSave.mBuffer.mReadBitPos = 0;
            SyncReanimation(nullptr, flag, flagSave);
            Require(!flagSave.mFailed && flag->mReanimationType == REANIM_FLAG,
                "The flag reloaded as a different animation");
            pool.ReleaseAll();
            auto* wideMovie = allocate(REANIM_PLANT_SHADOWS);
            Require(wideMovie->Definition()->mTracks.count == 64 && wideMovie->StoredTrackCount() == 0 &&
                wideMovie->ReadTrack(63).mTruncateDisappearingFrames,
                "Default tracks should use the shared state");
            for (unsigned i = 64; i > 0; --i)
                wideMovie->SetTrackClipOverride(i - 1, true);
            Require(wideMovie->StoredTrackCount() == 64 && wideMovie->ReadTrack(63).mIgnoreClipRect,
                "High sparse track index was truncated");
            pool.ReleaseAll();
            Require(ReanimationHolder::TrackInstanceCount() == initial, "Releasing the wide fixture leaked tracks");

            auto* doom = allocate(REANIM_DOOMSHROOM);
            constexpr auto head = ReanimTrackId::DoomShroom_head1;
            const auto index = doom->FindTrackIndex(head);
            auto& attachments = *Effects::animations;
            const auto blink = attachments.AllocReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            Require(blink != REANIMATIONID_INVALID &&
                doom->AttachReanimToTrackIndex(0, blink, 0, 0), "Missing temporary child");
            doom->SetShakeOverride(head, 1.0f);
            Require(attachments.Release(blink), "Failed to unlink temporary child");
            doom->UpdateAt(10'000'000, 10'000'000);
            Require(doom->FindTrack(0), "Update unlinked a detached track before drawing");
            doom->mColorOverride.mAlpha = 0;
            doom->Draw(&trackGraphics);
            Require(doom->StoredTrackCount() == 1 && !doom->FindTrack(0),
                "Reclaiming the detached track also released the shaking track");
            const auto sample = doom->ReadTrack(index);
            doom->SetShakeOverride(head, 0.0f);
            doom->UpdateAt(20'000'000, 10'000'000);
            const auto& stopped = doom->ReadTrack(index);
            Require(stopped.mShakeOverride == 0 && stopped.mShakeX == sample.mShakeX &&
                stopped.mShakeY == sample.mShakeY,
                "Stopping a shake changed the cached offset");
            pool.ReleaseAll();

            // There are more track slots than the gameplay pools can own at once.
            // Supply independent owners to exercise exhaustion and the last valid ID.
            constexpr unsigned capacity = 4096u * 256u;
            constexpr auto lastSlot = 0x00ff0fffu;
            auto* single = allocate(REANIM_PLANT_SHADOWS);
            single->SetTrackClipOverride(1, true);
            auto* held = single->FindTrack(1);
            auto owners = std::make_unique<GeneralReanimation[]>(capacity / kReanimTrackCapacity);
            unsigned ownerCount = 0;
            Reanimation* last = nullptr;
            while (ReanimationHolder::TrackInstanceCount() < capacity)
            {
                last = &owners[ownerCount++];
                last->ReanimationInitializeType(0, 0, REANIM_PLANT_SHADOWS, 0);
                const auto count = std::min(kReanimTrackCapacity, capacity - ReanimationHolder::TrackInstanceCount());
                for (unsigned i = 0; i < count; ++i)
                    last->SetTrackClipOverride(i, true);
            }
            try
            {
                single->SetTrackClipOverride(0, true);
                Require(false, "Full track state pool accepted another entry");
            }
            catch (const std::bad_alloc&)
            {
                Require(single->StoredTrackCount() == 1 && single->FindTrack(1) == held,
                    "Failed insertion lost the original state");
            }
            const unsigned highIndex = last->StoredTrackCount() - 1;
            Require(last->ReadTrack(highIndex).mIgnoreClipRect, "Lost the last track in a full pool");
            last->SetTrackClipOverride(highIndex, false);
            last->mColorOverride.mAlpha = 0;
            last->Draw(&trackGraphics);
            single->SetTrackClipOverride(0, true);
            Require(single->TrackSlot(0) == lastSlot && single->FindTrack(1) == held &&
                ReanimationHolder::TrackInstanceCount() == capacity,
                "A freed high track slot could not be reused");
            SaveGameContext crossPage{};
            SyncReanimation(nullptr, single, crossPage);
            const auto lowSlot = single->TrackSlot(1);
            single->FreeTracks();
            crossPage.mReading = true;
            crossPage.mBuffer.mReadBitPos = 0;
            SyncReanimation(nullptr, single, crossPage);
            Require(!crossPage.mFailed && single->TrackSlot(0) == lastSlot &&
                single->TrackSlot(1) == lowSlot, "Cross-page restore changed slot identity");
            owners.reset();
            pool.ReleaseAll();
            Require(ReanimationHolder::TrackInstanceCount() == initial, "Full track pool leaked states");
            std::cout << "PASS sparse tracks: shared defaults, frozen shake, 1048576 slots, rollback and reuse\n";
        }
        {
            auto& holder = *Effects::animations;
            auto& pool = holder;
            const auto initialSize = pool.Size();
            const auto initialSceneSize = holder.IndependentSlots().size();
            std::vector<ReanimationID> ids;
            while (holder.mAnimations.Size() < holder.Capacity)
            {
                auto id = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
                Require(id != REANIMATIONID_INVALID && Effects::ReanimationTryToGet(id), "Invalid new animation ID");
                ids.push_back(id);
            }
            RequireExhausted([&] {
                (void)Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            });
            Require(holder.IndependentSlots().size() == initialSceneSize, "Full animation pool published a scene slot");
            for (auto id : ids)
                Effects::RemoveReanimation(id);
            Require(pool.Size() == initialSize, "Owned animations were not released immediately");
            AttachmentRef attachment;
            auto* child = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            Require(LinkReanim(attachment, Effects::ReanimationGetID(child), 0, 0), "Failed to attach child");
            for (unsigned i = 1; i < MAX_EFFECTS_PER_ATTACHMENT; ++i)
                Require(LinkReanim(attachment, Effects::NewReanimation(0, 0,
                    BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0), 0, 0), "Failed to fill attachment chain");
            auto* overflow = Effects::NewAttachedReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            auto* particle = Effects::ParticleTryToGet(Effects::AddTodParticle(0, 0, BoardDrawPlacement::BeforeBackdrop(),
                PARTICLE_SEED_PACKET_PICKUP, 0, 0, ParticleOwner::Object));
            const auto overflowId = holder.IDOf(overflow);
            const auto oldCluster = particle->ID();
            Require(!LinkReanim(attachment, Effects::ReanimationGetID(overflow), 0, 0) && !holder.Find(overflowId) &&
                    !LinkParticle(attachment, oldCluster, 0, 0) && !Effects::particles->FindCluster(oldCluster) && FindReanimAttachment(attachment.Get()) == child,
                "Full attachment lost its child or leaked an unregistered effect");
            const auto oldAttachment = attachment;
            const auto childId = holder.IDOf(child);
            Effects::RemoveReanimation(childId);
            const auto reused = holder.AllocReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            Require(reused != childId && ReanimationHolder::SlotOf(reused) == ReanimationHolder::SlotOf(childId) &&
                    holder.PackedID(holder.SlotOf(reused)) == reused &&
                    !holder.Find(childId) && !holder.Release(childId) && FindReanimAttachment(attachment.Get()) && FindReanimAttachment(attachment.Get()) != holder.Find(reused),
                "Detached child still referenced the reused animation slot");
            AttachmentDie(attachment.Get());
            Require(holder.Find(reused), "Retired attachment destroyed a new owner of its old slot");
            Effects::RemoveReanimation(reused);
            Require(pool.Size() == initialSize && !Effects::particles->FindCluster(oldCluster) &&
                !FirstReanim(oldAttachment.Get()),
                "Failed attachment left a live animation or reserved block");
            const auto replacement = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0);
            Require(!ids.empty() && replacement != ids.front() && !holder.Find(ids.front()) &&
                    holder.SlotOf(replacement) == holder.SlotOf(ids.front()) &&
                    holder.Find(replacement) == &holder[holder.SlotOf(replacement)] &&
                    holder.InsertIndependent(replacement) && holder.InsertIndependent(replacement) &&
                    holder.IndependentSlots().size() == initialSceneSize + 1,
                "Reused slot or duplicate registration changed the scene index");
            Effects::RemoveReanimation(replacement);
            Require(!holder.InsertIndependent(replacement), "Dead animation reentered the scene");
        }
        {
            auto& holder = *Effects::particles;
            auto* system = holder.FindCluster(holder.AllocParticleCluster(0, 0, BoardDrawPlacement::BeforeBackdrop(),
                PARTICLE_SEED_PACKET_PICKUP, 0));
            Require(system && system->Definition() == &GeneratedDefinitions::Particles[PARTICLE_SEED_PACKET_PICKUP],
                "Particle cluster did not use the catalog entry");
            const auto slot = system->ID();
            holder.FreeParticleCluster(slot);
            AttachmentRef owner;
            const auto attached = holder.AllocParticleCluster(0, 0, BoardDrawPlacement::BeforeBackdrop(),
                PARTICLE_SEED_PACKET_PICKUP, 0, 0, ParticleOwner::Object);
            Require(attached == slot && LinkParticle(owner, attached, 2, 3) &&
                FirstParticle(owner.Get()) == holder.FindCluster(slot), "Attachment missed the shared slot");
            auto stale = owner;
            holder.FreeParticleCluster(attached);
            const auto replacement = holder.AllocParticleCluster(0, 0, BoardDrawPlacement::BeforeBackdrop(),
                PARTICLE_SEED_PACKET_PICKUP, 0);
            Require(!owner && replacement == slot && !LinkParticle(owner, replacement, 0, 0),
                "A released attachment retained the replacement");
            AttachmentDie(stale.Get());
            Require(holder.FindCluster(replacement), "Stale head reclaimed the independent replacement");
            holder.FreeParticleCluster(replacement);
        }
        CheckStepProductionEvents();
        {
            ScopedBoard level;
            Board& board = level;
            UI::board = &board;
            int row = 0;
            const auto original = BoardState::lawnMowers.Alloc(board, row);
            board.mBonusLawnMowersRemaining = 1;
            auto& mower = BoardState::lawnMowers[original];
            Require(mower.mReanimID == REANIMATIONID_NULL, "Parked mower allocated an animation");
            mower.SquishMower();
            Require(mower.mReanimID == REANIMATIONID_NULL, "Parked mower needed an animation for squish");
            mower.mSquishEndTimeNs = 0;
            board.UpdateGameObjects(0);
            Require(BoardState::lawnMowers.Size() == 1 && BoardState::lawnMowers.IsAllocated(original) &&
                BoardState::lawnMowers[original].mRow == row &&
                BoardState::lawnMowers[original].mMowerState == MOWER_ROLLING_IN && !board.mBonusLawnMowersRemaining,
                "Spare mower must reuse the released slot and roll in exactly once");
            auto& spare = BoardState::lawnMowers[original];
            Require(spare.mReanimID == REANIMATIONID_NULL, "Rolling mower allocated an animation");
            spare.mMowerState = MOWER_READY;
            board.mSuperMowerMode = true;
            spare.EnableSuperMower(true);
            Require(spare.mReanimID == REANIMATIONID_NULL, "Super mode allocated a parked animation");
            spare.StartMower();
            const auto moving = spare.mReanimID;
            auto* animation = Effects::ReanimationTryToGet(moving);
            Require(animation && animation->mAnimRate == 70.0f, "Mower failed to start animation");
            spare.StartMower();
            spare.SquishMower();
            Require(spare.mReanimID == moving && animation->mOverlayMatrix.m11 == 0.22f,
                "Moving mower lost its pose when flattened");
            board.ClearLawnMowers();
            Require(!Effects::ReanimationTryToGet(moving), "Cleared mower leaked its animation");

            const auto cleanerSlot = BoardState::lawnMowers.Alloc(board, row);
            auto& cleaner = BoardState::lawnMowers[cleanerSlot];
            cleaner.mMowerType = LAWNMOWER_POOL;
            cleaner.StartMower();
            auto* cleanerAnimation = Effects::ReanimationTryToGet(cleaner.mReanimID);
            Require(cleanerAnimation && cleanerAnimation->mReanimationType == REANIM_POOL_CLEANER &&
                cleanerAnimation->mAnimRate == 35.0f, "Wrong pool cleaner animation at startup");
            board.ClearLawnMowers();

            std::vector<ReanimationID> occupied;
            while (Effects::animations->Size() < ReanimationHolder::Capacity)
                occupied.push_back(Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_SUN, 0));
            auto& exhausted = BoardState::lawnMowers[BoardState::lawnMowers.Alloc(board, row)];
            RequireExhausted([&] { exhausted.StartMower(); });
            for (const auto id : occupied) Effects::RemoveReanimation(id);
            board.ClearLawnMowers();
            UI::board = nullptr;
        }
        Effects::FreeAll();
        CheckStepBoardTerminalEvents(sounds);
        CheckStepCollectionEvents();
        CheckStepShooterEvents();
        CheckStepActorEvents();
        CheckStepUiEvents();
        CheckStepCueEvents();
        return;
    }
    if(gBattleCardsOnly) {
        cache.PrebuildCacheFrames();LoadSceneAtlases();
        CheckBattleCards();
        FreeSceneAtlases();return;
    }
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_OPENGL)
    if (gAwardLightOnly) {
        auto& render = *App::ddInterface->mRenderInterface;
        auto& gpu = *render.mRenderer;
        Image* screen = App::ddInterface->mScreenImage;
        const int width = screen->mWidth, height = screen->mHeight;
#if defined(PVZ_GPU_VULKAN)
        VkPhysicalDeviceProperties device{};
        vkGetPhysicalDeviceProperties(VulkanContext::physicalDevice, &device);
        std::cout << "Award GPU: " << device.deviceName << "\n";
        const auto waitForGpu = [&]() { App::gpuContext->WaitForFrame(); };
#else
        std::cout << "Award GPU: " << App::gpuContext->adapterDescription << "\n";
        const auto waitForGpu = [&]() { App::gpuContext->WaitIdle(); };
#endif
        for (const int64_t now : {1850000000LL, 3500000000LL}) {
            auto* lights = Effects::particles->FindCluster(Effects::particles->AllocParticleCluster(
                width * .45f, height * .48f, BoardDrawPlacement::BeforeBackdrop(), PARTICLE_SEED_PACKET_PICKUP, 0));
            constexpr int64_t step = 10000000;
            for (int64_t t = step; t <= now; t += step)
                if (lights->Update(step, t, t - step)) break;
            int particles = 0;
            for (int i = 0; i < lights->EmitterRosterCount(); ++i)
                particles += lights->EmitterRosterEmitterAt(i)->ParticleRosterCount();
            auto draw = [&](bool optimized) {
                waitForGpu();
                render.SelectDrawSurface(screen);
                Graphics g(screen);
                g.mColor = Color(24, 70, 32);
                g.FillRect(0, 0, width, height);
                if (optimized) lights->Draw(&g, now);
                else
                {
                    auto emitters = lights->Emitters();
                    for (auto it = emitters.begin(); it != emitters.end(); ++it)
                        (*it).Draw(&g, now, it.slot);
                }
                render.Flush();
            };
            std::vector<unsigned> reference;
            for (bool optimized : {false, true}) {
                draw(optimized);
                waitForGpu();
                const auto start = std::chrono::steady_clock::now();
                for (int frame = 0; frame < 16; ++frame) draw(optimized);
                waitForGpu();
                const auto ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count() / 16;
                auto pixels = gpu.ReadScenePixels();
                std::cout << "Award " << width << "x" << height << " at " << now / 1000000 << "ms particles=" << particles
                    << (optimized ? " optimized " : " original ") << ms << " ms/frame\n";
                if (!optimized) reference = std::move(pixels);
                else {
                    Require(pixels.size() == reference.size(), "Award target size changed");
                    Require(std::count(pixels.begin(), pixels.end(), pixels.front()) < int(pixels.size() * .99),
                        "Award frame has no visible light");
                    uint64_t total = 0, conspicuous = 0;
                    for (size_t i = 0; i < pixels.size(); ++i) {
                        int worst = 0;
                        for (int shift : {0, 8, 16}) {
                            const int error = abs(int((pixels[i] >> shift) & 255) -
                                                  int((reference[i] >> shift) & 255));
                            total += error;
                            worst = std::max(worst, error);
                        }
                        conspicuous += worst > 12;
                    }
                    const double mean = double(total) / (3 * pixels.size());
                    std::cout << "RGB mean error " << mean << ", pixels over 12: "
                        << conspicuous << "/" << pixels.size() << "\n";

                    Require(mean < 2 && conspicuous < pixels.size() / 50, "Award light composition diverged");
                    Require(Effects::particles->mData->mAwardLightBuffer && Effects::particles->mData->mAwardLightBuffer->mHeight == (height+1)/2,
                        "Wrong award light resolution path");
                }
            }
            lights->mParticleHolder->FreeParticleCluster(lights->ID());
            Require(!Effects::particles->mData->mAwardLightBuffer, "Award retained its light buffer after death");
        }
        // Exercise the pickup attachment and board fade through their ordinary entry points.
        Lawn::gameMode = GAMEMODE_ADVENTURE;
        Lawn::gameScene = SCENE_PLAYING;
        ScopedBoard board;
        board.mLevel = 4;
        board.mLevelTimeNs = 0;
        auto* reward = board.AddPickup(360, 280, PICKUP_AWARD_MONEY_BAG, PICKUP_MOTION_FROM_SKY);
        reward->Collect(&board, BoardState::pickups.IndexOf(reward));
        Require(reward->mIsBeingCollected && board.mBoardFadeOutCounter.Pending(board.mEndSequenceTimeNs),
            "Collecting the reward did not start the board fade");
        constexpr int64_t step = 10'000'000;
        Sexy::ApplySimulationStep(step);
        for (int frame = 1; frame <= 650 && !board.mLevelComplete; ++frame) {
            board.mLevelTimeNs = frame * step;
            Effects::animations->mVisualTimeNs = board.mLevelTimeNs;
            Effects::animations->mBattleTimeNs = board.mLevelTimeNs;
            Require(!reward->Update(&board, BoardState::pickups.IndexOf(reward), true), "Award expired before the fade completed");
            if (frame == 185) {
                waitForGpu();
                render.SelectDrawSurface(screen);
                Graphics g(screen);
                reward->Draw(&board, &g, BoardState::pickups.IndexOf(reward));
                board.DrawFadeOut(&g);
                render.Flush();
                Require(Effects::particles->mData->mAwardLightBuffer != nullptr,
                    "Collected reward did not use the light pass");
            }
            board.UpdateLevelEndSequence();
        }
        Require(board.mLevelComplete, "Board fade did not reach completion");
        board.FreePickup(BoardState::pickups.IndexOf(reward));
        Require(!Effects::particles->mData->mAwardLightBuffer, "Reward teardown retained its buffer");
        std::cout << "PASS real award collection, attached light draw, board fade completion and release\n";

        // A shop diamond has no board. Its animation is positioned relative to the scaled icon.
        {
            auto& holder = *Effects::animations;
            const auto used = holder.mAnimations.Size();
            const auto owners = holder.mLooseAttachmentOwners.size();
            std::optional<StorePickup> storeReward;
            auto& reward = storeReward.emplace();
            auto& diamond = reward.item;
            auto* animation = &reward.body;
            Require(animation->mReanimationType == REANIM_DIAMOND && !diamond.mAttachments &&
                holder.mAnimations.Size() == used && holder.mLooseAttachmentOwners.size() == owners,
                "Shop diamond did not use its inline body");
            const float initialX = animation->mOverlayMatrix.m02;
            diamond.mScale = 0.5f;
            diamond.ApplyAttachmentAppearance(Color::Black, UINT32_MAX, animation);
            Require(animation->mOverlayMatrix.m02 == initialX, "Tint-only update moved a pickup");
            Require(!reward.Update(), "Shop diamond finished before collection");
            const auto& matrix = animation->mOverlayMatrix;
            Require(matrix.m02 == diamond.mX + 9.0f - 3.0f && matrix.m12 == diamond.mY + 6.5f + 4.0f &&
                matrix.m00 == diamond.mScale && matrix.m11 == diamond.mScale &&
                animation->mColorOverride == diamond.GetColor(holder.mVisualTimeNs), "Shop diamond transform or color changed");
            const int balance = profile.mCoins;
            diamond.Collect(nullptr, UINT32_MAX);
            for (int i = 0; storeReward && i < 2000; ++i)
                if (storeReward->Update())
                    storeReward.reset();
            Require(!storeReward && profile.mCoins == balance + Pickup::GetCoinValue(PICKUP_DIAMOND),
                "Shop diamond did not finish with a single credit");
            Require(holder.mAnimations.Size() == used && holder.mLooseAttachmentOwners.size() == owners,
                "Shop diamond leaked a child or an owner");
            profile.mCoins = balance;
        }

        // Check both orders of arrow and glow, plus an arrow alone and a burst without arrows.
        struct PickupCase { ParticleEffect effect; int count; int arrow; };
        for (auto test : {PickupCase{PARTICLE_SEED_PACKET, 2, 0}, PickupCase{PARTICLE_AWARD_PICKUP_ARROW, 2, 1},
                          PickupCase{PARTICLE_COIN_PICKUP_ARROW, 1, 0}, PickupCase{PARTICLE_SEED_PACKET_PICKUP, 13, -1}})
        {
            auto* group = Effects::particles->FindCluster(Effects::particles->AllocParticleCluster(0, 0,
                BoardDrawPlacement::BeforeBackdrop(), test.effect, 0, 0, ParticleOwner::Object));
            Pickup owner;
            Require(group && group->EmitterRosterCount() == test.count &&
                LinkParticle(owner.mAttachments, group->ID(), 0, 0) && owner.mAttachments.slot == group->ID(), "Cannot create pickup emitter fixture");
            const Color tint(23, 196, 221, 214);
            owner.mScale = 1.25f;
            owner.ApplyAttachmentAppearance(tint);
            const auto emitters = group->Emitters();
            Require(group->EmitterRosterCount() == test.count, "Missing arrow emitters");
            for (const auto& emitter : emitters)
                Require(emitter.mColorOverride == (emitter.mLocalSlot == test.arrow ? tint : Color::White) &&
                    emitter.mScaleOverride == owner.mScale, "Incorrect arrow tint or glow scale");
            const auto effect = group->mEffectType;
            ReleaseAttachedParticle(owner.mAttachments);
            Require(!owner.mAttachments, "Pickup retained its particle");
            AttachmentRef trackOwner;
            const auto id = Effects::particles->AllocParticleCluster(0, 0, BoardDrawPlacement::BeforeBackdrop(),
                effect, 0, 0, ParticleOwner::Object);
            auto* attached = LinkParticle(trackOwner, id, 0, 0);
            Require(attached != nullptr, "Missing particle for color propagation");
            AttachmentPropogateColor(trackOwner.Get(), Color::Black, true, Color::White, false, Color::White);
            for (const auto& emitter : attached->Emitters())
                Require(emitter.mColorOverride == Color::Black && emitter.mExtraAdditiveDrawOverride,
                    "Track tint and additive mode must reach every emitter");
            AttachmentDie(trackOwner.Get());
        }
        std::cout << "PASS all four pickup groups: direct arrow tint, scale and propagated attachment color\n";
        return;
    }
#endif
    if(gVramOnly) {
#if defined(PVZ_GPU_VULKAN)
        auto& render=*App::ddInterface->mRenderInterface;
        std::ofstream report("gpu-memory.jsonl");
        const auto sample=[&](const char* phase){
            render.Flush();
            const auto json=render.mRenderer->MemorySnapshotJson();
            PROCESS_MEMORY_COUNTERS_EX cpu{};cpu.cb=sizeof(cpu);
            Require(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&cpu),sizeof(cpu)),"Cannot query process memory");
            uint64_t local=0,nonlocal=0;bool dxgiAvailable=false;
            VkPhysicalDeviceIDProperties ids{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};
            VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};properties.pNext=&ids;
            vkGetPhysicalDeviceProperties2(VulkanContext::physicalDevice,&properties);
            IDXGIFactory4* factory=nullptr;IDXGIAdapter3* adapter=nullptr;
            if(ids.deviceLUIDValid&&SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
                LUID luid{};std::memcpy(&luid,ids.deviceLUID,sizeof(luid));
                if(SUCCEEDED(factory->EnumAdapterByLuid(luid,IID_PPV_ARGS(&adapter)))){
                    DXGI_QUERY_VIDEO_MEMORY_INFO a{},b{};
                    dxgiAvailable=SUCCEEDED(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&a))&&SUCCEEDED(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL,&b));
                    local=a.CurrentUsage;nonlocal=b.CurrentUsage;adapter->Release();
                }
                factory->Release();
            }
            report<<"{\"phase\":\""<<phase<<"\",\"memory\":"<<json
                <<",\"gpu\":\""<<properties.properties.deviceName<<"\",\"process_private_bytes\":"<<cpu.PrivateUsage<<",\"working_set_bytes\":"<<cpu.WorkingSetSize
                <<",\"dxgi_available\":"<<(dxgiAvailable?"true":"false")<<",\"dxgi_local_bytes\":"<<local
                <<",\"dxgi_nonlocal_bytes\":"<<nonlocal<<"}\n";report.flush();
            std::cout<<"VRAM "<<phase<<" "<<json<<'\n';
        };
        sample("loaded_resources");
        MagnetAtlas::Load();sample("magnet_atlas_loaded");
        AlmanacAtlas::Load();sample("almanac_atlas_loaded");
        AchievementsAtlas::Load();sample("achievements_atlas_loaded");
        CommonUIAtlas::Load();sample("common_ui_atlas_loaded");
        DesktopUIAtlas::Load();sample("scene_atlases_loaded");
        cache.PrebuildCacheFrames();sample("preview_cache_prebuilt");
        auto* target=render.CreateRenderImage(800,600);
        sample("fixed_probe_target");
        {
            AlmanacDialog dialog;
            for(auto page:{ALMANAC_PAGE_INDEX,ALMANAC_PAGE_PLANTS,ALMANAC_PAGE_ZOMBIES}){
                dialog.SetPage(page);
                {GpuImageDrawScope scope(render,target);Graphics graphics(target);dialog.Draw(&graphics);}
                sample(page==ALMANAC_PAGE_INDEX?"almanac_index":page==ALMANAC_PAGE_PLANTS?"almanac_plants":"almanac_zombies");
            }
        }
        sample("almanac_closed");
        profile.mFinishedAdventure=1;profile.mPurchases[STORE_ITEM_PACKET_UPGRADE]=4;
        std::fill(std::begin(profile.mEarnedAchievements),std::end(profile.mEarnedAchievements),true);
        std::fill(std::begin(profile.mShownAchievements),std::end(profile.mShownAchievements),true);
        {GameSelector selector;{GpuImageDrawScope scope(render,target);Graphics graphics(target);selector.Draw(&graphics);}sample("main_menu");}
        {
            PoolEffect pool;pool.PoolEffectInitialize();ZenGarden garden;
            auto* previousPool=Lawn::poolEffect;auto* previousGarden=Lawn::zenGarden;Lawn::poolEffect=&pool;Lawn::zenGarden=&garden;
            struct RestorePool {PoolEffect* previous;ZenGarden* garden;~RestorePool(){Lawn::KillBoard();App::ProcessSafeDeleteList();Lawn::poolEffect=previous;Lawn::zenGarden=garden;}} restorePool{previousPool,previousGarden};
            Lawn::PreNewGame(GAMEMODE_SURVIVAL_ENDLESS_STAGE_3,false);
            sample("endless_chooser_created");
            UI::KillSeedChooserScreen();Lawn::StartPlaying();
            {GpuImageDrawScope scope(render,target);Graphics graphics(target);UI::board->Draw(&graphics);}
            sample("endless_started_empty_formation");
            Lawn::KillBoard();App::ProcessSafeDeleteList();sample("board_closed");
            Lawn::PreNewGame(GAMEMODE_ADVENTURE,false);UI::KillSeedChooserScreen();Lawn::StartPlaying();
            {GpuImageDrawScope scope(render,target);Graphics graphics(target);UI::board->Draw(&graphics);}
            sample("boss_conveyor_started");
        }
        sample("all_boards_closed");
        delete target;sample("probe_target_destroy_requested");
        cache.ReanimatorCacheDispose();sample("preview_cache_destroy_requested");
        FreeSceneAtlases();sample("scene_atlases_destroy_requested");
        // Flush alone may retain fence-retired allocations. Exercise another
        // image-only submission so retirement is measured separately.
        auto* drain=render.CreateRenderImage(1,1);
        {GpuImageDrawScope scope(render,drain);Graphics graphics(drain);graphics.FillRect(0,0,1,1);}
        render.Flush();delete drain;
        sample("retirement_drained");
        std::cout<<"PASS VRAM allocation baseline (no cache policy change)\n";
        return;
#else
        throw std::runtime_error("VRAM baseline currently requires Vulkan");
#endif
    }
    if(gTouchOnly) {
        CommonUIAtlas::Load();
        if(gLandscapeOnly) {
            // Exercise both startup choices with the real production loader.
            CommonUIAtlas::Free();
            LoadSceneAtlases();
            Require(CommonUIAtlas::Texture && DesktopUIAtlas::Texture, "Shared PC HUD textures missing");
            LandscapeHudRuntime();
            FreeSceneAtlases();
            Require(!CommonUIAtlas::Texture && !DesktopUIAtlas::Texture,
                "UI release retained a texture binding");
            return;
        }
        DesktopUIAtlas::Load();
        struct FreeTouchAtlas { ~FreeTouchAtlas(){DesktopUIAtlas::Free();CommonUIAtlas::Free();} } freeTouchAtlas;
        const auto source=std::filesystem::path(__FILE__).parent_path().parent_path().parent_path()/"assets/runtime/images/touch_selection_frame_blue.png";
        auto* decoded=ImageLib::GetImage(source.string(),false);
        Require(decoded&&decoded->mBits,"Cannot decode independent original TV frame");
        ImageLib::FixTransparentEdges(*decoded); // Match the original ResourceManager upload preparation.
        Image frame;frame.SetBits(decoded->mBits,decoded->mWidth,decoded->mHeight);delete decoded;
        gTouchFrameReference=&frame;
        TouchInputRuntime();TouchAquariumRuntime();TouchGardenRuntime();WhackGraveBusterTouchRuntime();gTouchFrameReference=nullptr;return;
    }
    if(gPlantCatalogOnly) {PlantAttackCatalogRuntime();return;}
    if(gZombieCatalogOnly) {ZombieBehaviorCatalogRuntime();return;}
    if(gMinigameRulesOnly) {MinigameBehaviorRuntime();MinigameRulesRuntime();return;}
    if(gPuzzleRulesOnly) {PuzzleRulesRuntime();return;}
    if(gSurvivalRulesOnly) {
        for (const int hz : {100, 240, 480, 1000})
            SurvivalOwnerClockRuntime(hz);
        SurvivalRulesRuntime();
        return;
    }
    if(gAdventureRulesOnly) {AdventureRulesRuntime();return;}
    if(gHiddenRulesOnly) {HiddenRulesRuntime(sounds);return;}
    if(gGardenRulesOnly) {GardenRulesRuntime();return;}
    if(gIntroRulesOnly) {IntroRulesRuntime(sounds);return;}
    if(gUiRulesOnly) {ToolTipLayoutRuntime();ChallengeUnlockRulesRuntime();SelectorTrophyTouchRuntime();AlmanacRulesRuntime();AwardRulesRuntime();return;}
    if(gAwardRulesOnly) {AwardRulesRuntime();return;}
    if(gAlmanacClockOnly) {RetiredAlphaPngsRuntime();StoreCarBakingRuntime();AlmanacRulesRuntime(true);StandardDialogBakingRuntime();return;}
    if(gActorBirthOnly) {FrameDivisionSampleRuntime();ExplicitReanimationOwnerTime();ActorBirthClockRuntime();return;}
    if(gCreditsOnly) {CreditsMovieOwnerClockRuntime();return;}
    if(gLossRulesOnly) {LossRulesRuntime();return;}
    if(gOpeningRulesOnly) {CheckOpeningFlows(fixtureNestedPump);return;}
    if(gLifecycleRulesOnly) {LateLifecycleRuntime();return;}
    if(gGraveRulesOnly) {GraveSpawnRulesRuntime();return;}
    if(gHudSeamsOnly) {HudAndGraveSeamsRuntime();AtlasTransparentEdges();return;}
    AtlasTransparentEdges();
    FrameDivisionSampleRuntime();
    ExplicitReanimationOwnerTime();
    BoardlessPlantPreviewRuntime();
    CreditsMovieOwnerClockRuntime();
    for (const int hz:{100,240,480,1000}) SurvivalOwnerClockRuntime(hz);
    for (const int hz:{100,240,480,1000}) PoolSparkleOwnerClockRuntime(hz);
    MinigameBehaviorRuntime();
    PlantAttackCatalogRuntime();
    ZombieBehaviorCatalogRuntime();
    MinigameRulesRuntime();
    PuzzleRulesRuntime();
    SurvivalRulesRuntime();
    AdventureRulesRuntime();
    HiddenRulesRuntime(sounds);
    GardenRulesRuntime();
    IntroRulesRuntime(sounds);
    LossRulesRuntime();
    AlmanacRulesRuntime();
    ActorBirthClockRuntime();
    AwardRulesRuntime();
    CheckOpeningFlows(fixtureNestedPump);
    LateLifecycleRuntime();
    GraveSpawnRulesRuntime();
    ScopedBoard board;
    std::cerr<<"Store clock fixture: board initialized\n";
    Lawn::gameScene=GameScenes::SCENE_PLAYING;
    PauseDialogWallClockRuntime(board);
    InitialGraveAppearanceRuntime(board);
    // The opening title owns a Visual deadline from creation, even while
    // Board time is zero; switching to battle must not rebase that deadline.
    for (const int hz:{30,100,240,1000})
    {
        MessageWidget advice;
        const auto savedTime=board.mLevelTimeNs;
        auto& visual=Effects::animations->mVisualTimeNs;
        const auto savedVisual=visual;
        board.mLevelTimeNs=0;
        visual=17'000'000'000LL;
        advice.SetLabel("Pogo Party",MessageStyle::MESSAGE_STYLE_HOUSE_NAME);
        Require(advice.mEndTimeNs==19'500'000'000LL,"Opening title was not anchored to Visual creation time");
        const auto deadline=advice.mEndTimeNs;
        auto elapsed=0LL;
        const auto step=1'000'000'000LL/hz;
        while (elapsed<2'500'000'000LL)
        {
            const auto dt=std::min(step,2'500'000'000LL-elapsed);
            Sexy::gUpdateIntervalNs=dt;
            board.mPaused=true;
            advice.Update(visual);
            Require(advice.mEndTimeNs==deadline,
                "Paused opening title consumed its duration");
            board.mPaused=false;
            const bool battle=elapsed>=1'000'000'000LL;
            if (battle) board.mLevelTimeNs+=dt;
            visual+=dt;
            advice.Update(visual);
            elapsed+=dt;
            Require(advice.IsBeingDisplayed()==(elapsed<2'500'000'000LL),
                "Opening title duration changed across intro/battle clocks");
        }
        Require(advice.mMessageStyle==MessageStyle::MESSAGE_STYLE_OFF,
            "Opening title expiry did not clear its style");
        board.mLevelTimeNs=0;
        advice.SetLabel("Pogo Party",MessageStyle::MESSAGE_STYLE_HOUSE_NAME);
        const auto offset=offsetof(MessageWidget,mEndTimeNs);
        const auto wire=SaveClockProjection::Encode(advice,offset,advice.mEndTimeNs);
        Require(wire==2'500'000'000LL,"Opening title saved an absolute Visual timestamp");
        visual+=7'000'000'000LL;
        advice.mEndTimeNs=SaveClockProjection::Decode(advice,offset,wire);
        SaveClockProjection::Bind(advice);
        Require(advice.mEndTimeNs==visual+2'500'000'000LL,"Opening title did not rebind to restored Visual time");
        Sexy::gUpdateIntervalNs=2'500'000'000ULL;
        visual+=2'500'000'000LL;
        advice.Update(visual);
        Require(!advice.IsBeingDisplayed() && advice.mMessageStyle==MessageStyle::MESSAGE_STYLE_OFF,
            "Opening title could not expire entirely inside the intro at time zero");
        advice.SetLabel("Stay",MessageStyle::MESSAGE_STYLE_HINT_STAY);
        const auto empty = [](SexyChar c) { return c == 0; };
        Require(std::all_of(advice.mLabel + 4, std::end(advice.mLabel), empty) &&
            std::all_of(std::begin(advice.mLabelNext), std::end(advice.mLabelNext), empty),
            "Saved advice buffers contain bytes from a previous title");
        advice.Update(0);
        Require(advice.mEndTimeNs==INT64_MAX,
            "Inactive battle clock consumed an indefinite advice message");
        board.mLevelTimeNs=savedTime;
        visual=savedVisual;
    }
    Sexy::gUpdateIntervalNs=restore.interval;
    PottedGiftPickupRuntime(board);
    auto& holder=*Effects::animations;
    auto* background=Effects::NewReanimationPtr(0,0,BoardDrawPlacement::BeforeBackdrop(),REANIM_PEASHOOTER, Effects::animations->mVisualTimeNs);
    background->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(background));
    background->PlayReanim(ReanimActions::Common::anim_idle(background->mReanimationType),REANIM_LOOP,0ms,12);
    auto* battle=Effects::NewReanimationPtr(0,0,BoardDrawPlacement::BeforeBackdrop(),REANIM_PEASHOOTER, Effects::animations->mBattleTimeNs);
    battle->PlayReanim(ReanimActions::Common::anim_idle(battle->mReanimationType),REANIM_LOOP,0ms,12);
    auto& render=*App::ddInterface->mRenderInterface;
    Image* target=render.CreateRenderImage(800,600);
    struct FreeTarget { Image* image; ~FreeTarget() { delete image; } } freeTarget{target};
    for (const int hz:{100,240,480,1000})
    {
        std::cerr<<"Store clock fixture: "<<hz<<" Hz ordinary pause\n";
        Sexy::gUpdateIntervalNs=1'000'000'000ULL/hz;
        Sexy::gUpdateTicks=100.0/hz;
        Sexy::gStepsPerLegacyTick=hz/100.0;
        const auto phase=background->SamplePlayback().phaseNs;
        const auto battleTime=holder.mBattleTimeNs;
        board.Pause(true);
        for (int frame=0;frame<hz;++frame) Lawn::UpdateFrames();
        Require(background->SamplePlayback().phaseNs==phase && holder.mBattleTimeNs==battleTime,
            "Ordinary pause advanced the background pose or battle clock");
        board.Pause(false);
        background->UpdateAt(holder.mVisualTimeNs, Sexy::gUpdateIntervalNs);
        Require(background->SamplePlayback().phaseNs==phase,
            "Resuming an ordinary pause consumed elapsed UI time");
        for (const bool inLevel:{false,true})
        {
            std::cerr<<"Store clock fixture: opening "<<(inLevel ? "level" : "menu")<<" Store\n";
            UI::board=inLevel ? &board : nullptr;
            auto* store=UI::ShowStoreScreen();
            std::cerr<<"Store clock fixture: drawing Store\n";
            Require(board.mPaused==inLevel,"Store modal did not preserve the expected board pause");
            {
                GpuImageDrawScope destination(render,target);
                Graphics graphics(target);
                store->Draw(&graphics);
            }
            std::cerr<<"Store clock fixture: drawing completed, updating entry\n";
            for (int frame=0;frame<3*hz;++frame)
            {
                try { Lawn::UpdateFrames(); }
                catch (...) { std::cerr<<"Store entry update failed at frame "<<frame<<'\n'; throw; }
            }
            Require(CrazyDave::state!=CRAZY_DAVE_ENTERING && CrazyDave::state!=CRAZY_DAVE_OFF,
                "Store Crazy Dave did not complete his entry animation");
            std::cerr<<"Store clock fixture: entry completed, navigating\n";
            for (const int button:{store->mNextButton->mId,store->mPrevButton->mId})
            {
                const auto previousPage=store->mPage;
                store->ButtonDepress(button);
                Require(store->mPage!=previousPage && store->mHatchTimer.Pending(store->mHatchTimeNs),
                    "Store page button did not start its hatch transition");
                for (int frame=0;frame<hz;++frame) Lawn::UpdateFrames();
                Require(store->mHatchTimer.Due(store->mHatchTimeNs) && !store->mPrevButton->mDisabled &&
                    !store->mNextButton->mDisabled,"Store hatch remained closed after page navigation");
            }
            constexpr int nestedDialogId=41000;
            std::cerr<<"Store clock fixture: navigation completed, removing Store\n";
            if (inLevel)
            {
                auto* nested=new Dialog(nullptr,nullptr,nestedDialogId,true,"","","",Dialog::BUTTONS_NONE);
                nested->Resize(0,0,100,100);
                App::AddDialog(nested);
            }
            UI::KillStoreScreen();
            std::cerr<<"Store clock fixture: Store removed\n";
            App::ProcessSafeDeleteList();
            if (inLevel)
            {
                Require(board.mPaused && background->SamplePlayback().phaseNs==phase,
                    "Removing Store under another modal did not restore the paused background pose");
                for (int frame=0;frame<hz;++frame) Lawn::UpdateFrames();
                Require(background->SamplePlayback().phaseNs==phase,
                    "Background pose advanced under the modal remaining after Store closed");
                UI::KillDialog(nestedDialogId);
                App::ProcessSafeDeleteList();
                background->UpdateAt(holder.mVisualTimeNs, Sexy::gUpdateIntervalNs);
                battle->UpdateAt(holder.mBattleTimeNs, Sexy::gUpdateIntervalNs);
                Require(background->SamplePlayback().phaseNs==phase && holder.mBattleTimeNs==battleTime,
                    "Store resume advanced a paused background animation or battle clock");
            }
            Require(!board.mPaused,"Closing the Store and its modal left the board paused");
            // The menu case deliberately had no board. Consume its visual time
            // before measuring the next paused in-level interval.
            background->RebaseTime(holder.mVisualTimeNs);
        }
        UI::board=&board;
        std::cout<<"PASS Store clocks "<<hz<<" Hz: menu/level Dave entry, next/prev hatch, pause/resume poses and battle clock\n";
    }
}

void ProjectileAtlasPixels()
{
    auto& render=*App::ddInterface->mRenderInterface;
    const auto& definition=GeneratedDefinitions::Projectiles;
    ProjectileLoadResources();
    struct FreeResources {
        ~FreeResources() { ProjectileFreeResources(); DefinitionFreeAtlasImages(); }
    } freeResources;
    ImageLib::Image* decoded=ImageLib::GetImage("compiled/atlases/projectiles.atlas.png",false);
    // Independent 600p reference. These regions were checked against the
    // source PNG pixels, separately from the generated UVs under test.
    constexpr int atlasWidth=221, atlasHeight=140;
    constexpr Rect bodyRegions[]{
        {86,81,28,28},{87,111,28,28},{117,112,30,27},{165,1,55,48},
        {52,81,32,27},{165,51,55,48},{0,0,0,0},{182,101,38,38},
        {116,92,30,16},{149,108,31,31},{64,117,21,22},{1,1,162,78},
        {1,81,49,50},{86,81,28,28}};
    constexpr Rect shadowRegions[]{{116,81,21,9},{137,81,21,9}};
    Require(decoded && decoded->mBits && decoded->mWidth==atlasWidth &&
        decoded->mHeight==atlasHeight,"Cannot decode projectile atlas oracle");
    struct FreeDecoded { ImageLib::Image* image; ~FreeDecoded() { delete image; } } freeDecoded{decoded};
    ImageLib::FixTransparentEdges(*decoded); // Same transparent RGB preparation as atlas upload.
    Effects::Session session;
    PlayerInfo profile;
    profile.mLevel=1;
    auto* previousProfile=Lawn::playerInfo;
    Lawn::playerInfo=&profile;
    struct RestoreWorld {
        PlayerInfo* previousProfile;
        ~RestoreWorld() {
            UI::board=nullptr;
            Lawn::playerInfo=previousProfile;
        }
    } restoreWorld{previousProfile};
    ScopedBoard board;
    Projectile projectile;
    auto& rotation = projectile.mRotation;
    projectile.mAttachments = {};
    projectile.ProjectileInitialize(120,120,BoardDrawPlacement::BeforeBackdrop(),0,ProjectileType::PROJECTILE_PEA);
    Require(projectile.mWidth==40 && projectile.mHeight==40,
        "Pea initialization changed collision/save dimensions");
    projectile.ProjectileInitialize(120,120,BoardDrawPlacement::BeforeBackdrop(),0,ProjectileType::PROJECTILE_COBBIG);
    Require(projectile.mWidth==162 && projectile.mHeight==78,
        "Cob initialization lost the original unscaled collision dimensions");
    projectile.mX=100;projectile.mY=100;
    projectile.mPosX=100.375f;projectile.mPosY=100.625f;projectile.mPosZ=-3.25f;
    projectile.mShadowY=130;
    projectile.mOnHighGround=false;
    projectile.mRow=0;
    constexpr int width=360,height=300;
    Image* target=render.CreateRenderImage(width,height);
    struct FreeTarget { Image* image; ~FreeTarget() { delete image; } } freeTarget{target};
    const auto sourceImage=[&](Image& image,const Rect& source) {
        if (!source.mWidth) return;
        std::vector<unsigned> pixels(source.mWidth*source.mHeight);
        for (int y=0;y<source.mHeight;++y)
            std::copy_n(decoded->mBits+(source.mY+y)*decoded->mWidth+source.mX,
                source.mWidth,pixels.data()+y*source.mWidth);
        image.SetBits(pixels.data(),source.mWidth,source.mHeight);
    };
    const auto compare=[&](auto&& actual,auto&& reference,const char* label,
        const SexyMatrix3* nearestTransform,const Rect* nearestSource,const Color& sampleColor) {
        const auto draw=[&](auto&& operation) {
            {
                GpuImageDrawScope destination(render,target);
                Graphics graphics(target);
                graphics.mColor=Color::Black;
                graphics.FillRect(Rect(0,0,width,height));
                graphics.TranslateF(110.25f,90.5f);
                graphics.mColorizeImages=true;
                graphics.mColor=Color(160,210,120,230);
                operation(graphics);
            }
            render.Flush();
            return render.ReadImagePixels(*target);
        };
        const auto expected=draw(reference);
        const auto result=draw(actual);
        unsigned boundaryDifferences=0;
        int maximumDifference=0;
        for (int i=0;i<width*height;++i)
            try { Pixel(result,i,expected.pixels[i],2); }
            catch (...) {
                bool boundaryMatch=false;
                if (nearestTransform && nearestSource)
                {
                    const auto& m=*nearestTransform;
                    const float determinant=m.m00*m.m11-m.m01*m.m10;
                    const float ix=m.m11/determinant, iy=-m.m01/determinant;
                    const float jx=-m.m10/determinant, jy=m.m00/determinant;
                    const float dx=i%width+0.5f-m.m02,dy=i/width+0.5f-m.m12;
                    const float sx=ix*dx+iy*dy+nearestSource->mWidth*0.5f;
                    const float sy=jx*dx+jy*dy+nearestSource->mHeight*0.5f;
                    // Rasterized vertices have subpixel precision. At most
                    // two 1/256-pixel steps, mapped back through this matrix,
                    // bound a nearest-sampling texel-boundary ambiguity.
                    const float ex=(std::abs(ix)+std::abs(iy))/128.0f+0.0001f;
                    const float ey=(std::abs(jx)+std::abs(jy))/128.0f+0.0001f;
                    const bool edgeX=std::abs(sx-std::round(sx))<=ex;
                    const bool edgeY=std::abs(sy-std::round(sy))<=ey;
                    if ((edgeX || edgeY) && sx>=-ex && sy>=-ey &&
                        sx<=nearestSource->mWidth+ex && sy<=nearestSource->mHeight+ey)
                    {
                        for (int cy=0;cy<(edgeY ? 2 : 1);++cy)
                            for (int cx=0;cx<(edgeX ? 2 : 1);++cx)
                            {
                                const int x=edgeX ? int(std::round(sx))-1+cx : int(std::floor(sx));
                                const int y=edgeY ? int(std::round(sy))-1+cy : int(std::floor(sy));
                                unsigned candidate=0xff000000u;
                                if (x>=0 && y>=0 && x<nearestSource->mWidth && y<nearestSource->mHeight)
                                {
                                    const unsigned pixel=decoded->mBits[
                                        (nearestSource->mY+y)*decoded->mWidth+nearestSource->mX+x];
                                    const float alpha=float(pixel>>24)*sampleColor.mAlpha/(255.0f*255.0f);
                                    const auto channel=[&](int shift,int tint) {
                                        return unsigned(std::lround(float((pixel>>shift)&255)*tint/255.0f*alpha));
                                    };
                                    candidate|=channel(16,sampleColor.mRed)<<16 |
                                        channel(8,sampleColor.mGreen)<<8 | channel(0,sampleColor.mBlue);
                                }
                                bool matches=true;
                                for (int shift:{0,8,16,24})
                                    matches&=std::abs(int((result.pixels[i]>>shift)&255)-
                                        int((candidate>>shift)&255))<=2;
                                boundaryMatch|=matches;
                            }
                    }
                }
                if (boundaryMatch)
                {
                    ++boundaryDifferences;
                    for (int shift:{0,8,16,24})
                        maximumDifference=std::max(maximumDifference,
                            std::abs(int((result.pixels[i]>>shift)&255)-
                                int((expected.pixels[i]>>shift)&255)));
                    continue;
                }
                std::cerr<<label<<" type="<<int(projectile.mProjectileType)
                    <<" rotation="<<rotation
                    <<" motion="<<int(projectile.mMotionType)
                    <<" creationTimeNs="<<projectile.mCreationTimeNs
                    <<" pixel="<<i%width<<","<<i/width
                    <<" actual="<<std::hex<<result.pixels[i]
                    <<" expected="<<expected.pixels[i]<<std::dec<<'\n';
                throw;
            }
        if (boundaryDifferences)
            std::cout<<"Nearest texel boundaries type="<<int(projectile.mProjectileType)
                <<" rotation="<<rotation<<" motion="<<int(projectile.mMotionType)
                <<" creationTimeNs="<<projectile.mCreationTimeNs<<" pixels="<<boundaryDifferences
                <<" maxChannelDelta="<<maximumDifference
                <<" (all match adjacent CPU texels; all other pixels exact within2)\n";
    };
    for (int type=0;type<14;++type)
    {
        projectile.mProjectileType=static_cast<ProjectileType>(type);
        const auto& visual=definition.mProjectiles[type];
        const auto& oldRegion=bodyRegions[type];
        Require(visual.mSource.mWidth==oldRegion.mWidth &&
            visual.mSource.mHeight==oldRegion.mHeight &&
            visual.mSource.mU0==float(oldRegion.mX)/atlasWidth &&
            visual.mSource.mV0==float(oldRegion.mY)/atlasHeight &&
            visual.mSource.mU1==float(oldRegion.mX+oldRegion.mWidth)/atlasWidth &&
            visual.mSource.mV1==float(oldRegion.mY+oldRegion.mHeight)/atlasHeight,
            "Generated projectile UV differs from the preserved pixel layout");
        Image body;
        sourceImage(body,oldRegion);
        for (const std::int64_t ageNs:{0LL,123'456'789LL,300'000'000LL})
            for (const bool rotated:{false,true})
                for (const bool mirror:{false,true})
                {
                    projectile.mCreationTimeNs=
                        static_cast<std::int64_t>(board.mLevelTimeNs)-ageNs;
                    rotation=rotated ? 0.37f : 0.0f;
                    projectile.mMotionType=mirror ? ProjectileMotion::MOTION_BEE_BACKWARDS :
                        ProjectileMotion::MOTION_STRAIGHT;
                    float scale=visual.mScale;
                    if (type==int(ProjectileType::PROJECTILE_PUFF))
                        scale=TodAnimateCurveNs(0,300'000'000,ageNs,0.3f,1.0f,Curves::Linear)*(visual.mScale/0.3f);
                    SexyTransform2D nearestTransform;
                    TodScaleRotateTransformMatrix(nearestTransform,
                        projectile.mPosX-projectile.mX+body.mWidth*0.5f+110.25f,
                        projectile.mPosZ+projectile.mPosY-projectile.mY+body.mHeight*0.5f+90.5f,
                        rotation,scale,scale);
                    const bool nearest=rotated || !FloatApproxEqual(scale,1);
                    compare([&](Graphics& g) { projectile.Draw(&g); },[&](Graphics& g) {
                        if (!visual.mSource.mWidth) return;
                        const Rect source(0,0,body.mWidth,body.mHeight);
                        if (!rotated && FloatApproxEqual(scale,1))
                            g.DrawImageMirror(&body,Rect(0,0,body.mWidth,body.mHeight),source,mirror);
                        else {
                            SexyTransform2D transform;
                            TodScaleRotateTransformMatrix(transform,
                                projectile.mPosX-projectile.mX+body.mWidth*0.5f+g.mTransX,
                                projectile.mPosZ+projectile.mPosY-projectile.mY+body.mHeight*0.5f+g.mTransY,
                                rotation,scale,scale);
                            TodBltMatrix(&g,&body,transform,g.mClipRect,Color::White,g.mDrawMode,source);
                        }
                    },"Projectile body atlas differs from standalone legacy draw",
                        nearest ? &nearestTransform : nullptr,&oldRegion,Color::White);
                }
        static constexpr struct { float x,y,scale,stretch; bool skip; } shadows[]{
            {3,0,1,1,false},{-1,0,1.3f,1,false},{3,10,1.6f,1,false},
            {3,10,1.6f,1,false},{0,0,1,1,true},{3,10,1.6f,1,false},
            {0,0,1.4f,1,false},{7,0,1,1,false},{0,0,1,1,false},
            {0,0,1,1,false},{3,10,1.6f,1,false},{57,0,1,3,false},
            {3,10,1.6f,1,false},{3,0,1,1,false}};
        for (int night=0;night<2;++night)
            for (bool lobbed:{false,true})
            {
                board.mBackground=night ? BackgroundType::BACKGROUND_2_NIGHT :
                    BackgroundType::BACKGROUND_1_DAY;
                projectile.mMotionType=lobbed ? ProjectileMotion::MOTION_LOBBED :
                    ProjectileMotion::MOTION_STRAIGHT;
                Image shadow;
                sourceImage(shadow,shadowRegions[night]);
                const auto& params=shadows[type];
                const float scale=params.scale*(lobbed ? 200.0f/203.25f : 1.0f);
                SexyTransform2D nearestTransform;
                TodScaleRotateTransformMatrix(nearestTransform,
                    projectile.mPosX-projectile.mX+params.x+110.25f+shadow.mWidth*0.5f*scale*params.stretch,
                    projectile.mShadowY-projectile.mY+params.y+90.5f+shadow.mHeight*0.5f*scale,
                    0,scale*params.stretch,scale);
                compare([&](Graphics& g) { projectile.DrawShadow(&g); },[&](Graphics& g) {
                    if (params.skip) return;
                    TodDrawImageRectScaledF(&g,&shadow,
                        projectile.mPosX-projectile.mX+params.x,
                        projectile.mShadowY-projectile.mY+params.y,
                        Rect(0,0,shadow.mWidth,shadow.mHeight),scale*params.stretch,scale);
                },"Projectile shadow atlas differs from standalone legacy draw",
                    (scale*params.stretch!=1 || scale!=1) ? &nearestTransform : nullptr,
                    &shadowRegions[night],Color(160,210,120,230));
            }
    }
    std::cout<<"PASS actual projectile body/shadow atlas pixels: all14 types, both shadow cels, "
        "source offsets, scale, rotation, mirrors, puff ages, lobbed shadows and collision dimensions\n";
}

void PoolScenePixels()
{
    auto& render=*App::ddInterface->mRenderInterface;
    PoolEffect pool;
    pool.PoolEffectInitialize();
    for (const long long step : {33'333'333LL,10'000'000LL,4'166'666LL,1'000'000LL})
    {
        pool.mBirthTimeNs=pool.mSampleTimeNs=0;
        long long now=0,expectedAge=0;
        for (int i=0;i<200;++i)
        {
            const auto actual=step+i%3;
            now+=actual;
            const bool frozen=i%17<5;
            pool.PoolEffectUpdate(now,frozen?0:actual);
            if (!frozen) expectedAge+=actual;
            Require(pool.mSampleTimeNs-pool.mBirthTimeNs==expectedAge,
                "Pool birth-time phase drifted through jitter/freeze");
            if (i%11==0)
            {
                pool.PoolEffectUpdate(now,actual);
                Require(pool.mSampleTimeNs-pool.mBirthTimeNs==expectedAge,
                    "Two pool owners advanced the same timestamp twice");
            }
        }
        // Ice/repick/paused paths skip the update entirely. Resume must translate
        // birth by that gap instead of adding it to the visual phase.
        const auto birthBefore=pool.mBirthTimeNs;
        now+=3'000'000'000LL;
        pool.PoolEffectUpdate(now,0);
        Require(pool.mBirthTimeNs==birthBefore+3'000'000'000LL &&
            pool.mSampleTimeNs-pool.mBirthTimeNs==expectedAge,
            "Pool freeze gap was not absorbed by birth");
        now+=step;
        pool.PoolEffectUpdate(now,step);expectedAge+=step;
        Require(pool.mSampleTimeNs-pool.mBirthTimeNs==expectedAge,
            "Pool resume jumped phase");
        now+=17'000'000'000LL+step;
        pool.PoolEffectUpdate(now,step);expectedAge+=step;
        Require(pool.mSampleTimeNs-pool.mBirthTimeNs==expectedAge,
            "Pool inherited inactive scene time when changing owner");
        now=123;
        pool.PoolEffectUpdate(now,0);
        Require(pool.mSampleTimeNs-pool.mBirthTimeNs==expectedAge,
            "Pool clock epoch rebind changed phase");
        const auto oldBirth=pool.mBirthTimeNs,oldSample=pool.mSampleTimeNs;
        bool rejected=false;
        try { pool.PoolEffectUpdate(now,~0ull); }
        catch (const std::overflow_error&) { rejected=true; }
        Require(rejected && pool.mBirthTimeNs==oldBirth && pool.mSampleTimeNs==oldSample,
            "Invalid pool interval mutated the clock sample");
    }
    std::cout<<"PASS pool birth clock: 30/100/240/1000Hz jitter, freeze/resume, duplicate owner, scene gap and epoch rebind\n";
    pool.mSampleTimeNs=970'000'000;
    pool.mBirthTimeNs=0;
    render.SetCausticsTimeNs(970'000'000ull);
    for (int width:{800,1400})
    {
        Image* target=render.CreateRenderImage(width,600);
        struct Cleanup { Image* image; ~Cleanup() { delete image; } } cleanup{target};
        for (bool night:{false,true})
        {
            const auto draw=[&](bool legacy) {
                {
                    GpuImageDrawScope destination(render,target);
                    Graphics g(target);
                    g.mColor=Color::Black;
                    g.FillRect(0,0,width,600);
                    g.mTransX=width==1400 ? 230.f : 0.f;
                    g.DrawImage(night ? IMAGE_BACKGROUND4 : IMAGE_BACKGROUND3,-220,0);
                    if (!legacy) pool.PoolEffectDraw(&g,night);
                    else
                    {
                        // Static water is now part of the map. Compare the live
                        // caustic overlay against the original triangle evaluator.
                        for (unsigned layer=2;layer<3;++layer)
                        {
                            auto p=PoolGpuChecks::Parameters(97,layer,night,GpuBlend::Normal,false,false);
                            p.width=720.0f;
                            p.height=159.0f;
                            p.transX=p.transY=0;
                            p.clip={g.mClipRect.mX,g.mClipRect.mY,g.mClipRect.mWidth,g.mClipRect.mHeight};
                            p.transX=g.mTransX;
                            p.transY=g.mTransY;
                            p.samplingFlags=pool.mCausticImage->mGpuSamplingFlags;
                            PoolGpuChecks::Pool(*render.mRenderer,render.CreateImageTexture(pool.mCausticImage),p,false);
                        }
                    }
                }
                render.Flush();
                return render.ReadImagePixels(*target);
            };
            const auto expected=draw(true);
            const auto actual=draw(false);
            unsigned maxDelta=0;
            for (std::size_t i=0;i<actual.pixels.size();++i)
                for (unsigned shift:{0,8,16,24})
                    maxDelta=std::max(maxDelta,unsigned(std::abs(
                        int((actual.pixels[i]>>shift)&255)-int((expected.pixels[i]>>shift)&255))));
            std::cout<<"pool scene width="<<width<<" night="<<night<<" max="<<maxDelta<<'\n';
            const auto name="pool-scene-"+std::to_string(width)+(night ? "-night" : "-day");
            Require(ImageLib::WritePNGImage(name+"-legacy.png",width,600,expected.pixels) &&
                ImageLib::WritePNGImage(name+"-gpu.png",width,600,actual.pixels),
                "Cannot write pool scene diagnostic");
            Require(maxDelta<=3,"Actual PoolEffectDraw differs from legacy Graphics triangle path");
        }
    }
}

void SeedPacketCooldownPixels()
{
    auto& render=*App::ddInterface->mRenderInterface;
    Require(CommonUIAtlas::Texture && CommonUIAtlas::SeedCards[SEED_BEGHOULED_BUTTON_SHUFFLE].mWidth,
        "Cooldown test requires the resident shuffle card in the common UI atlas");
    std::unique_ptr<Image> target(render.CreateRenderImage(80,100));
    const auto capture=[&](float fraction,int grayness) {
        {
            GpuImageDrawScope destination(render,target.get());
            Graphics g(target.get());
            g.mColor=Color::Black;g.FillRect(0,0,80,100);
            // The shuffle card has a baked face with no separate plant thumbnail.
            DrawSeedPacket(&g,10,10,SEED_BEGHOULED_BUTTON_SHUFFLE,SEED_NONE,
                fraction,grayness,false,false);
        }
        render.Flush();
        return render.ReadImagePixels(*target).pixels;
    };
    const auto ready=capture(0,128), dark=capture(1,255);
    Require(ready!=dark,"Actual fully dark seed packet did not differ from its ready base");
    std::vector<unsigned int> previous;
    for (const auto [fraction,edge]:{std::pair{.25f,19},std::pair{.5f,36},std::pair{.75f,53}})
    {
        const auto actual=capture(fraction,255);
        unsigned changedTop=0,unchangedBottom=0;
        for (int y=0;y<100;++y)for(int x=0;x<80;++x)
        {
            const bool covered=x>=10 && x<60 && y>=10 && y<10+edge;
            const unsigned expected=covered ? dark[y*80+x] : ready[y*80+x];
            Require(actual[y*80+x]==expected,
                "Actual seed cooldown overlay leaked below its reveal edge or changed the ready portion");
            if(covered && dark[y*80+x]!=ready[y*80+x])++changedTop;
            if(x>=10 && x<60 && y>=10+edge && y<80 && actual[y*80+x]==ready[y*80+x])++unchangedBottom;
        }
        Require(changedTop>0 && unchangedBottom>0,"Cooldown fixture did not cover both dark and ready pixels");
        Require(previous.empty() || previous!=actual,"Different cooldown fractions produced the same full-gray packet");
        previous=actual;
    }
    std::cout<<"PASS actual DrawSeedPacket cooldown: production atlas, quarter/half/three-quarter edges, dark upper and unchanged ready lower pixels\n";
}

void AllResourceGroups()
{
    DecodeOnlySoundManager sounds;
    ResourceManager manager;
    struct RestoreAppManagers
    {
        ResourceManager& resources;
        ResourceManager* previousResources;
        SoundManager* previousSounds;
        ~RestoreAppManagers()
        {
            TodWarmDispose();
            resources.DeleteResources();
            App::resourceManager=previousResources;
            App::soundManager=previousSounds;
            App::CleanSharedImages();
        }
    } restore{manager,App::resourceManager,App::soundManager};
    App::resourceManager=&manager;
    App::soundManager=&sounds;
    Require(manager.ParseResourcesFile("compiled/resources.compiled"),
        "Cannot parse production resource plans for full loading");
    Require(manager.GetNumResources()==RESOURCE_LOAD_PLAN_RECORD_COUNT &&
        manager.GetNumImages()==RESOURCE_LOAD_IMAGE_COUNT &&
        manager.GetNumSounds()==168 && manager.GetNumFonts()==21,
        "Production resource acceptance counts changed");
    unsigned expectedVolumeCalls=0,expectedPanCalls=0,loadedGroups=0;
    std::vector<SharedImageMap::key_type> imageRecipes;
    for (unsigned group=1;group<=RESOURCE_GROUP_COUNT;++group)
    {
        auto* plan=manager.mPendingPlans[group];
        Require(plan!=nullptr,"Production group has no loading plan");
        for (const auto& image:plan->mImages)
        {
            Require(!image.mFromProgram && !image.mUnavailable,
                "Production image coverage requires a loadable image recipe");
            imageRecipes.emplace_back(StringToUpper(image.mPath),image.mVariant);
        }
        sounds.expected=plan->mSounds;
        sounds.nextExpected=0;
        for (const auto& sound:sounds.expected)
        {
            expectedVolumeCalls+=sound.mVolume>=0;
            expectedPanCalls+=sound.mPanning!=0;
        }
        try
        {
            Require(manager.LoadResources(static_cast<ResourceGroupId>(group)),
                "A production resource group failed actual loading");
        }
        catch (...)
        {
            std::cerr<<"Full resource loading failed in group "<<group<<'\n';
            throw;
        }
        Require(!manager.mLoadPlan && !manager.mPendingPlans[group] &&
            sounds.nextExpected==sounds.expected.size(),
            "Completed group retained its plan or skipped sound records");
        ++loadedGroups;
        TodWarmDrainAll();
    }
    sounds.expected.clear();
    Require(loadedGroups==RESOURCE_GROUP_COUNT && sounds.loads==168 && sounds.GetNumSounds()==168 &&
        sounds.volumeCalls==expectedVolumeCalls && sounds.panCalls==expectedPanCalls,
        "Full sound load skipped a resource or its volume/pan setup");
    Require(std::all_of(manager.mPendingPlans.begin(),manager.mPendingPlans.end(),
        [](const auto* plan){return plan==nullptr;}),
        "Full loading retained temporary plan metadata");
    unsigned loadedImages=0;
    for (const auto& recipe:imageRecipes)
    {
        const auto cached=App::sharedImageMap.find(recipe);
        Require(cached!=App::sharedImageMap.end() && cached->second.mRefCount.load()>0,
            "Loaded image recipe lacks its counted cache ownership");
        auto* image=cached->second.mImage;
        Require(image && image->mTexture && !image->mPendingDecoded,
            "Loaded image recipe lacks its GPU texture or retains CPU pixels");
        ++loadedImages;
    }
    std::array<Image**,6> namedImages{
        &IMAGE_BLANK,&IMAGE_POPCAP_LOGO,&IMAGE_TITLESCREEN,&IMAGE_SHOVEL,
        &IMAGE_BRAIN,&IMAGE_COINBANK};
    for (auto** image:namedImages)
        Require(*image && (*image)->mTexture && !(*image)->mPendingDecoded,
            "Resource loading failed to publish a named GPU-only image");
    std::array<_Font**,21> fonts{
        &FONT_BRIANNETOD32,&FONT_BRIANNETOD32PLAIN,&FONT_BRIANNETOD32BLACK,&FONT_BRIANNETOD16,&FONT_BRIANNETOD12,
        &FONT_CONTINUUMBOLD14,&FONT_CONTINUUMBOLD14OUTLINE,&FONT_DWARVENTODCRAFT12,
        &FONT_DWARVENTODCRAFT15,&FONT_DWARVENTODCRAFT18,&FONT_DWARVENTODCRAFT18BRIGHTGREENINSET,
        &FONT_DWARVENTODCRAFT18GREENINSET,&FONT_DWARVENTODCRAFT18YELLOW,&FONT_DWARVENTODCRAFT24,
        &FONT_DWARVENTODCRAFT36BRIGHTGREENINSET,&FONT_DWARVENTODCRAFT36GREENINSET,
        &FONT_HOUSEOFTERROR16,&FONT_HOUSEOFTERROR20,&FONT_HOUSEOFTERROR28,&FONT_PICO129,&FONT_TINYBOLD};
    for (auto** font:fonts)
    {
        auto* bitmap=dynamic_cast<ImageFont*>(*font);
        Require(bitmap && bitmap->mFontData && bitmap->mFontData->mInitialized,
            "A named font global was not loaded");
        for (const auto& layer:bitmap->mFontData->mFontLayerList)
        {
            auto* glyphs=layer.mImage.mImage;
            Require(glyphs && glyphs->mTexture && !glyphs->mPendingDecoded,
                "Loaded font glyphs retained CPU pixels or lacked a GPU texture");
        }
    }
    Require(loadedImages==RESOURCE_LOAD_IMAGE_COUNT,"Full loading skipped an image recipe");
    if(gStepEventsOnly||gBattleCardsOnly||gVramOnly||gPlantCatalogOnly||gZombieCatalogOnly||gMinigameRulesOnly||gPuzzleRulesOnly||gSurvivalRulesOnly||gAdventureRulesOnly||gHiddenRulesOnly||gGardenRulesOnly||gIntroRulesOnly||gUiRulesOnly||gAwardRulesOnly||gAlmanacClockOnly||gActorBirthOnly||gCreditsOnly||gLossRulesOnly||gOpeningRulesOnly||gLifecycleRulesOnly||gGraveRulesOnly||gHudSeamsOnly||gTouchOnly)
    {
        StorePauseClockRuntime(sounds);
        DefinitionFreeAtlasImages();
        return;
    }
    CommonUIAtlas::Load();
    SeedPacketCooldownPixels();
    ProjectileAtlasPixels();
    PoolScenePixels();
    StorePauseClockRuntime(sounds);
    {
        auto& render=*App::ddInterface->mRenderInterface;
        Image* target=render.CreateRenderImage(800,600);
        try
        {
            GpuImageDrawScope destination(render,target);
            Graphics graphics(target);
            CheckQuitDialogRuntime(graphics);
            App::ProcessSafeDeleteList();
        }
        catch (...) { delete target; CommonUIAtlas::Free(); throw; }
        delete target;
    }
    CommonUIAtlas::Free();
    DefinitionFreeAtlasImages();
    std::cout<<"PASS actual Quit confirmation: target-free layout, body, yes/no buttons and clean dialog release\n";
    TodWarmDispose();
    manager.DeleteResources();
    manager.DeleteResources();
    Require(sounds.releases==168 && !sounds.invalidReleases && !sounds.GetNumSounds(),
        "Sound shutdown leaked or released a handle twice");
    for (auto** font:fonts) Require(!*font,"Font shutdown left a named global dangling");
    for (auto** image:namedImages)
        Require(!*image,"Image shutdown left a named global dangling");
    App::CleanSharedImages();
    for (const auto& recipe:imageRecipes)
        Require(App::sharedImageMap.find(recipe)==App::sharedImageMap.end(),
            "Image shutdown retained a resource owner in the shared cache");
    std::cout<<"PASS all "<<loadedGroups<<" resource groups / "<<RESOURCE_LOAD_PLAN_RECORD_COUNT
        <<" resources: "<<RESOURCE_LOAD_IMAGE_COUNT<<" GPU-only images, "
        "20 named fonts, 168 real sound decodes, volume/pan setup, all plans discarded, "
        "complete release and repeated shutdown\n";
}

void ResourceLoadingOwnership()
{
    auto& manager=*App::resourceManager;
    Require(manager.ParseResourcesFile("compiled/resources.compiled"),
        "Cannot parse production NRSC4 resource plans");
    auto title=manager.mPendingPlans[static_cast<unsigned>(ResourceGroupId::LoaderBar)]->mImages[0];
    Require(manager.LoadResources(ResourceGroupId::Init) && IMAGE_BLANK && IMAGE_POPCAP_LOGO,
        "Explicit image group did not bind named globals");
    Require(!manager.mLoadPlan &&
        !manager.mPendingPlans[static_cast<unsigned>(ResourceGroupId::Init)],
        "Completed group retained its loading metadata");
    Require(manager.LoadResources(ResourceGroupId::LoadingFonts) && FONT_HOUSEOFTERROR28,
        "Explicit font group did not bind named globals");
    ResourceManager::FontRes source;
    source.mFont=FONT_HOUSEOFTERROR28;
    ResourceManager::FontRes reference;
    reference.mReference=&source;
    _Font* clone=nullptr;
    Require(manager.LoadFont(reference,clone) && clone && clone!=source.mFont,
        "Temporary font reference failed to clone the named font");
    Require(dynamic_cast<ImageFont*>(clone)->mFontData==
        dynamic_cast<ImageFont*>(source.mFont)->mFontData,
        "Referenced font lost shared FontData ownership");
    manager.ReleaseFont(clone);
    manager.ReleaseFont(clone);
    manager.DeleteResources(ResourceGroupId::Init);
    auto& titlePlan=*manager.mPendingPlans[static_cast<unsigned>(ResourceGroupId::LoaderBar)];
    Require(ResourceLoadBindings::LoadStep(manager,titlePlan,ResourceGroupId::LoaderBar,title.mRecord)
        && IMAGE_TITLESCREEN,
        "Cannot load title image through its generated named owner");
    auto alias=title;
    SharedImageRef aliasOwner;
    Require(manager.LoadImage(alias,IMAGE_BLANK,aliasOwner) && IMAGE_BLANK==IMAGE_TITLESCREEN,
        "Identical image recipes failed to share the cache object");
    auto* shared=IMAGE_BLANK;
    TodWarmDrainAll();
    ReleaseTitleScreenResource(&manager);
    ReleaseTitleScreenResource(&manager);
    Require(!IMAGE_TITLESCREEN && IMAGE_BLANK==shared && aliasOwner.mImage==shared &&
        aliasOwner.mSharedImage && aliasOwner.mSharedImage->mRefCount.load()==1,
        "Title release cleared an independently owned image alias");
    manager.ReleaseImage(IMAGE_BLANK,aliasOwner);
    manager.ReleaseImage(IMAGE_BLANK,aliasOwner);
    Require(!IMAGE_BLANK && !aliasOwner.mImage && !aliasOwner.mSharedImage,
        "Independent alias release retained its named target or cache reference");
    TodWarmDispose();
    App::CleanSharedImages();
    std::cout<<"PASS NRSC4 explicit groups: plan disposal, named image/font ownership, "
        "temporary font clone, title release, independent shared aliases\n";
}

void ResourceLoadingShutdown()
{
    auto& manager=*App::resourceManager;
    TodWarmDispose();
    manager.DeleteResources();
    manager.DeleteResources();
    Require(!FONT_HOUSEOFTERROR28 && !manager.mLoadPlan &&
        std::all_of(manager.mPendingPlans.begin(),manager.mPendingPlans.end(),
            [](const auto* plan){return plan==nullptr;}),
        "Shutdown retained named fonts or temporary resource plans");
    App::CleanSharedImages();
    std::cout<<"PASS resource shutdown: all pending plans freed and repeated release safe\n";
}

void ParticleDefinitionsAndFrames(const char* pakPath)
{
    Require(!pakPath || (Pak::Mount(pakPath)),
        "Cannot mount the production particle package");
    AllResourceGroups();
    if (gActorBirthOnly) ReanimationAppearanceDefinitions();
    if(gStepEventsOnly||gBattleCardsOnly||gVramOnly||gPlantCatalogOnly||gZombieCatalogOnly||gMinigameRulesOnly||gPuzzleRulesOnly||gSurvivalRulesOnly||gAdventureRulesOnly||gHiddenRulesOnly||gGardenRulesOnly||gIntroRulesOnly||gUiRulesOnly||gAwardRulesOnly||gAlmanacClockOnly||gActorBirthOnly||gCreditsOnly||gLossRulesOnly||gOpeningRulesOnly||gLifecycleRulesOnly||gGraveRulesOnly||gHudSeamsOnly||gTouchOnly) return;
    ResourceLoadingOwnership();
    ReanimationAppearanceDefinitions();
    constexpr ParticleEffect fireEffect=ParticleEffect::PARTICLE_ZOMBIE_BOSS_FIREBALL;
    constexpr ParticleEffect glassesEffect=ParticleEffect::PARTICLE_ZOMBIE_SUNGLASS;
    constexpr ParticleEffect trailEffect=ParticleEffect::PARTICLE_BOSS_ICE_BALL;
    constexpr ParticleEffect selectedEffects[]{fireEffect,glassesEffect,trailEffect};
    // Keep cleanup inside the application's lifetime, including rollback after a failed check.
    try
    {
        TodParticleLoadDefinitions();
        ParticleDrawReference::LoadRenderDefinitions();
        ParticleRuntimeDrawChecks(*App::ddInterface->mRenderInterface);
        Require(gParticleAllDefinitionDataLoaded.load() &&
            GeneratedDefinitions::ActiveParticleCount == ParticleEffect::NUM_PARTICLES,
            "Public particle loader did not publish the static catalog");
        for (int d=0;d<GeneratedDefinitions::ActiveParticleCount;++d)
        {
            const auto& definition=GeneratedDefinitions::Particles[d];
            Require(definition.mVariantCount>0 &&
                definition.mEmitterDefCount>=0 &&
                (definition.mEmitterDefCount==0 || definition.mEmitterDefs),
                "Static particle catalog has incomplete behavior data");
            for (unsigned v=0;v<definition.mVariantCount;++v)
            {
                bool hasImage=false;
                for (unsigned f=0;f<definition.mImageRectCount;++f)
                    hasImage|=definition.mImageRects[v*definition.mImageRectCount+f].mWidth>0;
                Require(!hasImage || definition.mTextures[v],
                    "Static particle catalog has an unbound atlas");
            }
        }
        constexpr int expectedCounts[]{2,1,2};
        for (int d=0;d<3;++d)
        {
            auto& definition=GeneratedDefinitions::Particles[selectedEffects[d]];
            Require(definition.mVariantCount>0 && definition.mEmitterDefCount==expectedCounts[d],
                "Loaded particle emitter count changed");
            unsigned next=0;
            for (int e=0;e<definition.mEmitterDefCount;++e)
            {
                const auto& emitter=definition.mEmitterDefs[e];
                Require(emitter.mImageRectOffset==next,
                    "Particle rectangle offsets are not consecutive");
                next+=emitter.mImageRectCount;
            }
            Require(next==definition.mImageRectCount,"Particle rectangle row length changed");
            for (unsigned v=0;v<definition.mVariantCount;++v)
            {
                Require(definition.mTextures[v],"Loaded appearance has no resident atlas");
                for (unsigned f=0;f<definition.mImageRectCount;++f)
                {
                    const auto& r=definition.mImageRects[v*definition.mImageRectCount+f];
                    Require(r.mU0>0 && r.mV0>0 && r.mWidth>0 && r.mHeight>0 &&
                        r.mU0<r.mU1 && r.mV0<r.mV1 && r.mU1<1 && r.mV1<1,
                        "Loaded particle frame is outside its resident atlas");
                }
            }
        }
        auto& fire=GeneratedDefinitions::Particles[fireEffect];
        const auto emitterCount=fire.mEmitterDefCount;
        const auto rectangleCount=fire.mImageRectCount;
        const std::vector<ParticleRegion> originalRectangles(fire.mImageRects,
            fire.mImageRects+fire.mVariantCount*fire.mImageRectCount);
        const auto& duration=fire.mEmitterDefs[0].mParticleDuration;
        const std::vector<FloatParameterTrackNode> originalDurationNodes(duration.mNodes,
            duration.mNodes+duration.mCountNodes);
        Require(fire.mVariantCount==2,"Fire/ice appearances were published as separate effects");
        for (unsigned v=0;v<2;++v)
        {
            for (int e=0;e<2;++e)
            {
                const auto& emitter=fire.mEmitterDefs[e];
                Require(emitter.mImageFrames==2 && emitter.mImageRectCount==(e==0 ? 4 : 2),
                    "Fire/ice logical frames or available override frames changed");
                for (int f=0;f<emitter.mImageRectCount;++f)
                {
                    const auto& rect=fire.mImageRects[v*fire.mImageRectCount+emitter.mImageRectOffset+f];
                    Require(2 * (rect.mLeft - rect.mLocalX) == (v==0 ? 112 : 87) &&
                        2 * (rect.mTop - rect.mLocalY) == (v==0 ? 74 : 46),
                        "Fire/ice variant lost its own source frame dimensions");
                }
            }
        }
        auto& glasses=GeneratedDefinitions::Particles[glassesEffect].mEmitterDefs[0];
        Require(glasses.mImageFrames==4 && glasses.mImageRectCount==4,
            "Sunglasses frames changed");
        const auto& noImage=GeneratedDefinitions::Particles[trailEffect].mEmitterDefs[1];
        Require(noImage.mImageRectCount==0 && noImage.mImageFrames==1,
            "No-image emitter lost its logical frame count");

        // Independently checked against the 600p source frames. The source
        // margins locate each trimmed sprite on its logical canvas.
        struct PackedFrame { Rect pixels; int left, top; };
        const PackedFrame fireRectangles[]{
            {{1,74,106,67},0,3}, {{1,1,105,71},0,1}, {{1,143,39,21},33,26},
            {{42,143,17,14},44,29}, {{1,143,39,21},33,26}, {{42,143,17,14},44,29}};
        const PackedFrame iceRectangles[]{
            {{1,1,87,46},0,0}, {{1,49,70,35},9,5}, {{1,86,23,24},32,11},
            {{73,49,15,16},36,15}, {{1,86,23,24},32,11}, {{73,49,15,16},36,15}};
        const PackedFrame glassesRectangles[]{
            {{1,1,61,29},0,9}, {{1,32,61,29},0,9}, {{1,63,61,29},0,9}, {{1,94,61,29},0,9}};
        const PackedFrame snowRectangles[]{
            {{26,86,20,20},0,0}, {{48,86,20,20},0,0}, {{70,86,19,20},1,0}};
        Image fireAtlas, iceAtlas, glassesAtlas;
        Image* referenceAtlases[]{&fireAtlas,&iceAtlas,&glassesAtlas};
        const char* referencePaths[]{"compiled/atlases/fireball_burst.atlas.png",
            "compiled/atlases/ice_trail.atlas.png",
            "compiled/particles/zombiefutureglasses.atlas.png"};
        const int referenceWidths[]{108,90,63},referenceHeights[]{165,111,124};
        const std::span<const PackedFrame> frames[]{fireRectangles,iceRectangles,glassesRectangles};
        for (int atlas=0;atlas<3;++atlas)
        {
            ImageLib::Image* decoded=ImageLib::GetImage(referencePaths[atlas],false);
            struct FreeDecoded { ImageLib::Image* image; ~FreeDecoded() { delete image; } } cleanup{decoded};
            Require(decoded && decoded->mBits && decoded->mWidth==referenceWidths[atlas] &&
                decoded->mHeight==referenceHeights[atlas],"Particle pixel oracle PNG dimensions changed");
            // Reconstruct each sprite's 600p one-pixel gutter from the known
            // source rectangles, independently of the generated border table.
            for (const auto& frame : frames[atlas])
            {
                const auto& rect=frame.pixels;
                const int right=rect.mX+rect.mWidth-1, bottom=rect.mY+rect.mHeight-1;
                for (int y=rect.mY-1;y<=bottom+1;++y)
                    for (int x=rect.mX-1;x<=right+1;++x)
                    {
                        const int srcY=std::clamp(y,rect.mY,bottom);
                        const int srcX=std::clamp(x,rect.mX,right);
                        decoded->mBits[y*decoded->mWidth+x]=decoded->mBits[srcY*decoded->mWidth+srcX];
                    }
            }
            ImageLib::FixTransparentEdges(*decoded);
            referenceAtlases[atlas]->SetBits(decoded->mBits,decoded->mWidth,decoded->mHeight);
        }
        const auto checkUV=[&](const ParticleRegion& actual,const PackedFrame& frame,int atlas) {
            const auto& pixel=frame.pixels;
            const int width=referenceWidths[atlas],height=referenceHeights[atlas];
            Require(actual.mLeft==frame.left && actual.mTop==frame.top,
                "Particle crop moved relative to its logical canvas");
            const auto closeUV=[](float left,float right) { return std::abs(left-right)<0.000001f; };
            Require(actual.mWidth==pixel.mWidth && actual.mHeight==pixel.mHeight &&
                closeUV(actual.mU0,float(pixel.mX)/width) &&
                closeUV(actual.mV0,float(pixel.mY)/height) &&
                closeUV(actual.mU1,float(pixel.mX+pixel.mWidth)/width) &&
                closeUV(actual.mV1,float(pixel.mY+pixel.mHeight)/height),
                "Generated particle UVs disagree with the original pixel rectangles");
        };
        for (unsigned f=0;f<6;++f)
        {
            checkUV(fire.mImageRects[f],fireRectangles[f],0);
            checkUV(fire.mImageRects[6+f],iceRectangles[f],1);
        }
        for (unsigned f=0;f<4;++f)
            checkUV(GeneratedDefinitions::Particles[glassesEffect].mImageRects[f],glassesRectangles[f],2);
        for (unsigned f=0;f<3;++f)
            checkUV(GeneratedDefinitions::Particles[trailEffect].mImageRects[f],snowRectangles[f],1);

        {
            auto particleStorage = std::make_unique<TodParticleData>();
            auto& data = *particleStorage;
            data.Initialize();
            TodParticleHolder holder(&data);
            struct PoolCleanup {
                TodParticleData& data;
                ~PoolCleanup() { data.Dispose(); }
            } poolCleanup{data};
            const auto systemCount=holder.mClusters.Size();
            bool invalidVariantRejected=false;
            try { holder.AllocParticleCluster(0,0,BoardDrawPlacement::BeforeBackdrop(),fireEffect, 0,2); }
            catch (const std::out_of_range&) { invalidVariantRejected=true; }
            Require(invalidVariantRejected && holder.mClusters.Size()==systemCount,
                "Invalid particle variant consumed a system pool slot");
            bool invalidEffectRejected = false;
            try { holder.AllocParticleCluster(0,0,BoardDrawPlacement::BeforeBackdrop(),PARTICLE_NONE,0); }
            catch (const std::out_of_range&) { invalidEffectRejected = true; }
            Require(invalidEffectRejected && holder.mClusters.Size()==systemCount,
                "Invalid particle effect consumed a cluster slot");
            auto* fireSystem=holder.FindCluster(holder.AllocParticleCluster(0,0,BoardDrawPlacement::BeforeBackdrop(),fireEffect, 0,0));
            auto* iceSystem=holder.FindCluster(holder.AllocParticleCluster(0,0,BoardDrawPlacement::BeforeBackdrop(),fireEffect, 0,1));
            Require(fireSystem && iceSystem && fireSystem->mVariant==0 && iceSystem->mVariant==1 &&
                fireSystem->Definition()==iceSystem->Definition() &&
                fireSystem->EmitterRosterCount()>0 && iceSystem->EmitterRosterCount()>0,
                "Fire/ice allocation lost the shared root or selected variant");
            Require(fireSystem->EmitterRosterEmitterAt(0)->EmitterDefinition()==
                iceSystem->EmitterRosterEmitterAt(0)->EmitterDefinition(),
                "Particle appearance selection copied emitter behavior");
            auto* system=holder.FindCluster(holder.AllocParticleCluster(0,0,BoardDrawPlacement::BeforeBackdrop(),glassesEffect, 0));
            Require(system && system->EmitterRosterCount()==1,
                "Cannot initialize the real sunglasses particle emitter");
            auto* emitter=system->EmitterRosterEmitterAt(0);
            auto& render=*App::ddInterface->mRenderInterface;
            std::unique_ptr<Image> target(render.CreateRenderImage(256,256));
            // The interpolation cache is indexed by the real particle slot.
            const auto sampleID=holder.mParticles.Alloc();
            auto& particle=*holder.FindParticle(sampleID);
            const auto drawAppearance=[&](TodParticleCluster* selected,bool reference) {
                {
                    GpuImageDrawScope destination(render,target.get());
                    Graphics graphics(target.get());
                    graphics.mColor=Color::Black;
                    graphics.FillRect(Rect(0,0,256,256));
                    TodQuadGroup triangles;
                    auto* selectedEmitter=selected->EmitterRosterEmitterAt(0);
                    if (reference)
                    {
                        const auto v=selected->mVariant;
                        SexyMatrix3 transform;
                        // Fire frame zero is cropped to 106x67 at (0,3) inside 112x74.
                        TodScaleRotateTransformMatrix(transform,v==0 ? 125.f : 128.f,v==0 ? 127.5f : 128.f,0,1,1);
                        const int mode=TestBit(selectedEmitter->EmitterDefinition()->mParticleFlags,
                            ParticleFlags::PARTICLE_ADDITIVE) ? Graphics::DRAWMODE_ADDITIVE :
                            Graphics::DRAWMODE_NORMAL;
                        triangles.AddQuad(&graphics,referenceAtlases[v],transform,graphics.mClipRect,
                            Color::White,mode,v==0 ? fireRectangles[0].pixels : iceRectangles[0].pixels);
                    }
                    else
                    {
                        particle.mParticleEmitter=selectedEmitter;
                        selectedEmitter->mFrameOverride=0;
                        ParticleDrawReference::ParticleRenderParams values{};
                        values.mParticleScale=values.mParticleStretch=1;
                        values.mPosX=values.mPosY=128;
                        ParticleDrawReference::RenderParticle(&graphics,&particle,Color::White,&values,&triangles,0);
                    }
                    triangles.DrawGroup(&graphics);
                }
                render.Flush();
                return render.ReadImagePixels(*target).pixels;
            };
            const auto firePixels=drawAppearance(fireSystem,true);
            const auto icePixels=drawAppearance(iceSystem,true);
            Require(firePixels!=icePixels && drawAppearance(fireSystem,false)==firePixels &&
                drawAppearance(iceSystem,false)==icePixels,
                "Shared fire/ice behavior sampled the wrong variant texture or rectangle row");
            {
                GpuImageDrawScope destination(render,target.get());
                Graphics graphics(target.get());
                graphics.mColor=Color::Black;
                graphics.FillRect(Rect(0,0,256,256));
                TodParticleEmitter noImageEmitter{};
                TodParticleCluster empty;
                empty.mParticleHolder = &holder;
                empty.mEffectType = static_cast<ParticleEffect>(trailEffect);
                noImageEmitter.mParticleCluster = &empty;
                noImageEmitter.mDefinitionIndex = empty.EmitterIndex(1);
                TodParticle noImageParticle{};
                noImageParticle.mParticleEmitter=&noImageEmitter;
                ParticleDrawReference::ParticleRenderParams values{};
                TodQuadGroup triangles;
                ParticleDrawReference::RenderParticle(&graphics,&noImageParticle,Color::White,&values,&triangles,0);
                empty.Draw(&graphics,0);
                triangles.DrawGroup(&graphics);
            }
            render.Flush();
            const auto noImagePixels=render.ReadImagePixels(*target).pixels;
            Require(std::all_of(noImagePixels.begin(),noImagePixels.end(),
                [](auto pixel){ return pixel==0xff000000u; }),
                "No-image or zero-emitter particle wrote pixels");
            particle.mParticleEmitter=emitter;
            particle.mImageFrame=0;
            const auto draw=[&](bool reference, int frame, bool clipped=false) {
                {
                    GpuImageDrawScope destination(render,target.get());
                    Graphics graphics(target.get());
                    graphics.mColor=Color::Black;
                    graphics.FillRect(Rect(0,0,256,256));
                    TodQuadGroup triangles;
                    if (reference)
                    {
                        SexyMatrix3 transform;
                        TodScaleRotateTransformMatrix(transform,
                            clipped ? 143.25f : 128.f,clipped ? 135.5f : 127.5f,0,1,1);
                        triangles.AddQuad(&graphics,&glassesAtlas,transform,graphics.mClipRect,
                            Color::White,Graphics::DRAWMODE_NORMAL,
                            clipped ? Rect(16,94,38,27) : glassesRectangles[frame].pixels);
                    }
                    else
                    {
                        ParticleDrawReference::ParticleRenderParams values{};
                        values.mParticleScale=values.mParticleStretch=1;
                        values.mPosX=values.mPosY=128;
                        ParticleDrawReference::RenderParticle(&graphics,&particle,Color::White,&values,&triangles,0);
                    }
                    triangles.DrawGroup(&graphics);
                }
                render.Flush();
                return render.ReadImagePixels(*target).pixels;
            };
            const auto first=draw(true,0), last=draw(true,3);
            Require(first!=last,"Sunglasses source frames do not distinguish frame selection");
            Require(std::any_of(last.begin(),last.end(),[](auto p){return (p&0xFFFFFFu)!=0;}),
                "Particle reference draw produced no visible pixels");
            system->OverrideFrame(3);
            Require(emitter->mFrameOverride==3 && draw(false,0)==last,
                "Public sunglasses override selected the wrong atlas rectangle");
            system->OverrideFrame(999);
            Require(draw(false,0)==last,"Particle frame upper clamp changed");
            system->OverrideFrame(-2);
            Require(draw(false,0)==first,"Particle frame lower clamp changed");
            system->OverrideFrame(-1);
            particle.mImageFrame=3;
            Require(draw(false,0)==last,"Particle fixed random frame was not retained");
            const int animated=glasses.mAnimated;
            glasses.mAnimated=1;
            particle.mParticleDurationNs = std::int64_t(101) * 10'000'000;
            particle.mBirthTimeNs = 0 - (990'000'000);
            Require(draw(false,0)==last,"Particle lifetime animation selected the wrong frame");
            particle.mBirthTimeNs = 0 - (0);
            Require(draw(false,0)==first,"Particle lifetime animation did not return to frame zero");
            glasses.mAnimated=animated;
            // 61x48 logical geometry: left=.25 rounds to 15 source pixels,
            // left+right=.375 removes 23; top=.125 removes 6, and
            // top+bottom=.375 removes 18. Position keeps the original float
            // shifts (15.25,6). The packed sprite covers y=[9,38), so
            // the requested y=[6,36) exposes 27 rows centered at 135.5.
            FloatParameterTrackNode clipNodes[]{
                {0,.25f,.25f,1,1},{0,.125f,.125f,1,1},
                {0,.125f,.125f,1,1},{0,.25f,.25f,1,1}};
            ParticleDrawReference::ScopedRenderData binding(glasses);
            auto& croppedRender = binding.target;
            croppedRender.mClipLeft={&clipNodes[0],1};
            croppedRender.mClipRight={&clipNodes[1],1};
            croppedRender.mClipTop={&clipNodes[2],1};
            croppedRender.mClipBottom={&clipNodes[3],1};
            particle.mImageFrame=3;
            Require(draw(false,0,true)==draw(true,3,true),
                "Particle UV crop changed rounded pixels or logical center shifts");
            holder.mParticles.Free(sampleID);
        }
        ParticleDrawReference::ClearRenderDefinitions();
        TodParticleFreeDefinitions();
        Require(!GeneratedDefinitions::ActiveParticleCount && !gParticleAllDefinitionDataLoaded.load(),
            "Public particle free left published definition state");
        DefinitionFreeAtlasImages();
        TodParticleLoadDefinitions();
        Require(GeneratedDefinitions::Particles[fireEffect].mVariantCount==2 &&
            GeneratedDefinitions::Particles[fireEffect].mTextures[1],
            "Repeated particle load lost a root appearance atlas");
        const auto& reloaded=GeneratedDefinitions::Particles[fireEffect];
        Require(reloaded.mEmitterDefCount==emitterCount && reloaded.mImageRectCount==rectangleCount &&
            std::equal(originalRectangles.begin(),originalRectangles.end(),reloaded.mImageRects,
                [](const ParticleRegion& a,const ParticleRegion& b) {
                    return a.mU0==b.mU0 && a.mV0==b.mV0 && a.mU1==b.mU1 && a.mV1==b.mV1 &&
                        a.mWidth==b.mWidth && a.mHeight==b.mHeight && a.mLeft==b.mLeft &&
                        a.mTop==b.mTop && a.mLocalX==b.mLocalX && a.mLocalY==b.mLocalY;
                }) &&
            reloaded.mEmitterDefs[0].mParticleDuration.mCountNodes==int(originalDurationNodes.size()) &&
            std::equal(originalDurationNodes.begin(),originalDurationNodes.end(),
                reloaded.mEmitterDefs[0].mParticleDuration.mNodes,
                [](const FloatParameterTrackNode& a,const FloatParameterTrackNode& b) {
                    return a.mTime==b.mTime && a.mLow==b.mLow && a.mHigh==b.mHigh &&
                        a.mCurveType==b.mCurveType && a.mDistribution==b.mDistribution;
                }),
            "Repeated compiled particle load changed emitter, geometry or track values");
        ParticleDrawReference::ClearRenderDefinitions();
        TodParticleFreeDefinitions();
        DefinitionFreeAtlasImages();
    }
    catch (...)
    {
        ParticleDrawReference::ClearRenderDefinitions();
        TodParticleFreeDefinitions();
        DefinitionFreeAtlasImages();
        throw;
    }
    ResourceLoadingShutdown();
    std::cout<<"PASS static production particles: catalog validation, flat appearance rows, shared behavior, "
        "fire/ice dimensions and pixels, no-image, logical frames, sunglasses override, frame clamps, "
        "animation pixels, repeated load and release\n";
}
void TitleGrassRevealPixels()
{
    auto& render=*App::ddInterface->mRenderInterface;
    constexpr unsigned int grassColor=0xff29b74d;
    Image grass, transparent;
    std::vector<unsigned int> grassBits(314*8,grassColor);
    unsigned int clear=0;
    grass.SetBits(grassBits.data(),314,8);
    transparent.SetBits(&clear,1,1);
    Effects::Session session;
    struct RestoreTitleWorld {
        Rect bounds;
        Image* title=IMAGE_TITLESCREEN;
        Image* logo=IMAGE_PVZ_LOGO;
        Image* dirt=IMAGE_LOADBAR_DIRT;
        Image* grass=IMAGE_LOADBAR_GRASS;
        GpuTexture* cap=GeneratedDefinitions::Reanimations[REANIM_SODROLL].mTexture;
        ~RestoreTitleWorld() {
            App::screenBounds=bounds;
            IMAGE_TITLESCREEN=title;
            IMAGE_PVZ_LOGO=logo;
            IMAGE_LOADBAR_DIRT=dirt;
            IMAGE_LOADBAR_GRASS=grass;
            GeneratedDefinitions::Reanimations[REANIM_SODROLL].mTexture=cap;
        }
    } restore{App::screenBounds};
    App::screenBounds=Rect(0,0,800,600);
    IMAGE_TITLESCREEN=IMAGE_PVZ_LOGO=IMAGE_LOADBAR_DIRT=&transparent;
    GeneratedDefinitions::Reanimations[REANIM_SODROLL].mTexture=render.CreateImageTexture(&transparent);
    IMAGE_LOADBAR_GRASS=&grass;
    TitleScreen title;
    title.mTitleState=TITLESTATE_SCREEN;
    title.mLoaderScreenIsLoaded=true;
    title.mNeedToInit=false;
    title.mLoadingThreadComplete=false;
    title.mWidth=800;
    title.mHeight=600;
    title.mStartButton->mX=240;
    title.mStartButton->mY=300;
    std::unique_ptr<Image> target(render.CreateRenderImage(800,600));
    for (const Point translation:{Point(0,0),Point(13,9)})
        for (const int width:{0,1,157,313,314,400})
        {
            title.mCurBarWidth=static_cast<float>(width);
            {
                GpuImageDrawScope destination(render,target.get());
                Graphics graphics(target.get());
                graphics.mColor=Color::Black;
                graphics.FillRect(Rect(0,0,800,600));
                graphics.Translate(translation.mX,translation.mY);
                title.Draw(&graphics);
            }
            const auto pixels=render.ReadImagePixels(*target).pixels;
            const int startX=240+translation.mX, startY=283+translation.mY;
            // Check every pixel of all lawn rows, including both sides of the
            // revealed edge. The production Draw selects the source region.
            for (int y=startY; y<startY+8; ++y)
                for (int x=0; x<800; ++x)
                    Require(pixels[y*800+x]==
                        (x>=startX && x<startX+std::min(width,314) ? grassColor : 0xff000000),
                        "TitleScreen grass appeared beyond its revealed animation width");
        }
    std::cout<<"PASS actual TitleScreen grass reveal: widths 0/1/157/313/314/400, translated draw and unrevealed black pixels\n";
}

void PrecomputedTransparentEdges()
{
    auto& render = *App::ddInterface->mRenderInterface;
    constexpr int width = 9, height = 7;
    std::array<unsigned int, width * height> pixels;
    for (unsigned int i = 0; i < pixels.size(); ++i)
        pixels[i] = ((i % 4 == 0 ? 0u : (i % 3 == 0 ? 97u : 255u)) << 24) |
            (((i * 71) & 255) << 16) | (((i * 53) & 255) << 8) | ((i * 137) & 255);
    Image original, repaired;
    original.SetBits(pixels.data(), width, height);
    repaired.SetBits(pixels.data(), width, height);
    original.mGpuSamplingFlags |= GpuVertex::kAlphaEdgeFilter;
    FixPixelsOnAlphaEdgeForBlending(&repaired);
    Require(repaired.mGpuSamplingFlags == 0, "Plain loading image retained runtime sanding");
    for (unsigned int i = 0; i < pixels.size(); ++i)
        Require((pixels[i] >> 24) ? repaired.mPendingDecoded->mBits[i] == pixels[i] :
            (repaired.mPendingDecoded->mBits[i] >> 24) == 0,
            "Edge repair changed visible pixels or alpha");
    // A second loading pass must not propagate hidden RGB into later neighbors.
    const std::vector<unsigned int> once(repaired.mPendingDecoded->mBits,
        repaired.mPendingDecoded->mBits + pixels.size());
    FixPixelsOnAlphaEdgeForBlending(&repaired);
    Require(std::equal(once.begin(), once.end(), repaired.mPendingDecoded->mBits),
        "Edge repair was not idempotent");
    std::unique_ptr<Image> target(render.CreateRenderImage(73, 61));
    for (float offset : {0.f, .375f})
    {
        const auto capture = [&](Image& source) {
            {
                GpuImageDrawScope destination(render, target.get());
                Graphics graphics(target.get());
                graphics.mColor = Color(35, 71, 109, 255);
                graphics.FillRect(Rect(0, 0, 73, 61));
                TodDrawImageRectScaledF(&graphics, &source, 5.f + offset, 4.f + offset,
                    Rect(0, 0, width, height), 6.125f, 5.375f);
            }
            return render.ReadImagePixels(*target).pixels;
        };
        const auto expected = capture(original), actual = capture(repaired);
        for (unsigned int i = 0; i < actual.size(); ++i)
            for (unsigned int shift : {0u, 8u, 16u, 24u})
                Require(std::abs(int((actual[i] >> shift) & 255) -
                    int((expected[i] >> shift) & 255)) <= 2,
                    "Precomputed edge repair differs from shader reference");
    }
    Require(!repaired.mPendingDecoded, "Repaired image retained loading pixels after upload");
    std::cout << "PASS precomputed transparent edges: alpha, visible RGB, idempotency, bilinear, upload-discard\n";
}

}

int main(int argc, char** argv)
{
    gBattleCardsOnly=argc==3 && std::string_view(argv[2])=="card-atlas";
    gStepEventsOnly=argc==3 && std::string_view(argv[2])=="step-events";
    gAwardLightOnly=argc==3 && std::string_view(argv[2])=="award-light";
    gVramOnly=gAwardLightOnly || (argc==3 && std::string_view(argv[2])=="gpu-memory");
    gPlantCatalogOnly=argc==3 && std::string_view(argv[2])=="plant-attacks";
    gIce3Only=argc==3 && std::string_view(argv[2])=="ice3";
    gZombieCatalogOnly=gIce3Only || (argc==3 && std::string_view(argv[2])=="zombie-behavior");
    gMinigameRulesOnly=argc==3 && std::string_view(argv[2])=="minigame-rules";
    gPuzzleRulesOnly=argc==3 && std::string_view(argv[2])=="puzzle-rules";
    gSurvivalRulesOnly=argc==3 && std::string_view(argv[2])=="survival-rules";
    gAdventureRulesOnly=argc==3 && std::string_view(argv[2])=="adventure-rules";
    gHiddenRulesOnly=argc==3 && std::string_view(argv[2])=="hidden-rules";
    gGardenRulesOnly=argc==3 && std::string_view(argv[2])=="garden-rules";
    gIntroRulesOnly=argc==3 && std::string_view(argv[2])=="intro-rules";
    gUiRulesOnly=argc==3 && std::string_view(argv[2])=="ui-rules";
    gAwardRulesOnly=argc==3 && std::string_view(argv[2])=="award-rules";
    gAlmanacClockOnly=argc==3 && std::string_view(argv[2])=="almanac-clock";
    gActorBirthOnly=argc==3 && std::string_view(argv[2])=="actor-birth";
    gCreditsOnly=argc==3 && std::string_view(argv[2])=="credits";
    gLossRulesOnly=argc==3 && std::string_view(argv[2])=="loss-rules";
    gOpeningRulesOnly=argc==3 && std::string_view(argv[2])=="opening-rules";
    gLifecycleRulesOnly=argc==3 && std::string_view(argv[2])=="lifecycle-rules";
    gGraveRulesOnly=argc==3 && std::string_view(argv[2])=="grave-rules";
    gHudSeamsOnly=argc==3 && std::string_view(argv[2])=="hud-seams";
    gTouchPerf=argc==3 && std::string_view(argv[2])=="touch-perf";
    gLandscapeOnly=argc==3 && std::string_view(argv[2])=="landscape-ui";
    gTouchOnly=gLandscapeOnly||gTouchPerf||(argc==3 && std::string_view(argv[2])=="touch-input");
    std::cout<<std::unitbuf;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    AddVectoredExceptionHandler(1,SuppressFixtureCrashDialogs);
    try
    {
        // Puzzle records can save from real production callbacks. Keep all
        // such writes under this fixture process, never in a player directory.
        const auto userData=std::filesystem::absolute("fixture-user-data")/std::to_string(GetCurrentProcessId());
        std::filesystem::create_directories(userData);
        if (argc == 3 && std::string_view(argv[2]) == "session-restart")
        {
            SessionRestart(argv[1], userData);
            return 0;
        }
        HiddenWindow window;
        Sexy::SetAppDataFolder(userData.string());
        Lawn::Initialize();
        struct ReleaseSession { ~ReleaseSession() { Lawn::Release(); } } releaseSession;

        App::primaryThreadId=CurrentNativeThreadIdentity();
        App::scaleHDREnabled=false;
        App::readFromRegistry=false;
        const bool loadPackageFirst = gBattleCardsOnly || gAwardRulesOnly || gCreditsOnly || gUiRulesOnly ||
            gAlmanacClockOnly || gGardenRulesOnly || gMinigameRulesOnly || gPuzzleRulesOnly || gAwardLightOnly ||
            gZombieCatalogOnly;
        if (loadPackageFirst) {
            Require(Pak::Mount(argv[1]), "Cannot mount test package");
            App::resolution = RenderResolution::FromPackage();
        }
        App::width=800;App::height=600;
#if defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_D3D9) || defined(PVZ_GPU_D3D12)
        App::gpuContext=std::make_unique<GpuContext>(window.handle,false,false);
#else
        VulkanInitConfig init{};
        init.appInfo.pApplicationName="Image runtime tests";
        init.features.shaderFloat64=VK_TRUE;
        VkSwapchainCreateInfoKHR swapchain{
            .sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
            .imageFormat=VK_FORMAT_B8G8R8A8_UNORM,
            .imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
            .imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
            .compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            .presentMode=VK_PRESENT_MODE_FIFO_KHR,
            .clipped=VK_TRUE};
        App::gpuContext=std::make_unique<GpuContext>(init,window.handle,swapchain);
#endif
        App::ddInterface=new DDInterface();
        Require(App::ddInterface->Init(window.handle,true)==DDInterface::RESULT_OK,
            "Cannot initialize public image runtime");
        if(!gStepEventsOnly&&!gVramOnly&&!gBattleCardsOnly&&!gMinigameRulesOnly&&!gPuzzleRulesOnly&&!gZombieCatalogOnly&&!gTouchOnly) {
        WrappedTextMeasurements();
        PoolGpuChecks::Run(*App::ddInterface->mRenderInterface->mRenderer);
        PrecomputedTransparentEdges();
        FontUploadAndCopies();
        SourceRectangleDraws();
        NecessaryLocalClipDraws();
        TitleGrassRevealPixels();
        AtlasButtonStates();
        SharedReferences();
        ReanimationAppearancePixels();
        ReanimationFullscreenPixels();
        }
        Require(argc==2||gStepEventsOnly||gBattleCardsOnly||gVramOnly||gPlantCatalogOnly||gZombieCatalogOnly||gMinigameRulesOnly||gPuzzleRulesOnly||gSurvivalRulesOnly||gAdventureRulesOnly||gHiddenRulesOnly||gGardenRulesOnly||gIntroRulesOnly||gUiRulesOnly||gAwardRulesOnly||gAlmanacClockOnly||gActorBirthOnly||gCreditsOnly||gLossRulesOnly||gOpeningRulesOnly||gLifecycleRulesOnly||gGraveRulesOnly||gHudSeamsOnly||gTouchOnly,"Pass the production main.pak64 path and optional focused case");
        ParticleDefinitionsAndFrames(loadPackageFirst ? nullptr : argv[1]);
    }
    catch (const ResourceManagerException& error)
    {
        std::cerr<<"FAIL image runtime resource: reason="<<int(error.error.reason)
            <<" record="<<error.error.record<<" value="<<error.error.value
            <<" offset="<<error.error.offset<<'\n';
        return 1;
    }
    catch (const std::exception& error)
    {
        std::cerr<<"FAIL image runtime: "<<error.what()<<'\n';
        return 1;
    }
}

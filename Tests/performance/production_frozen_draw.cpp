#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "LawnApp.h"
#include "Resources.h"
#include "Lawn/Board.h"
#include "Lawn/Plant.h"
#include "Lawn/Zombie.h"
#include "Lawn/System/PlayerInfo.h"
#include "Lawn/System/ProfileMgr.h"
#include "Lawn/System/PoolEffect.h"
#include "Sexy.TodLib/TodCommon.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "SexyAppFramework/graphics/DDInterface.h"
#include "SexyAppFramework/graphics/RenderInterface.h"
#include "SexyAppFramework/graphics/Image.h"
#include "SexyAppFramework/graphics/Graphics.h"
#include "SexyAppFramework/widget/WidgetManager.h"
#include "SexyAppFramework/platform/windows/WindowApi.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <thread>


namespace {
void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}
}

int main(int argc, char** argv)
{
    using namespace Sexy;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    try {
        Require(argc == 3, "Pass paired Release runtime directory and existing output directory");
        Require(SetProcessAffinityMask(GetCurrentProcess(), 0x4000), "Cannot pin LP14");
        Require(NativeWindowsWindowApi::EnableSystemDpiAwareness(), "Cannot set DPI awareness");
        const std::filesystem::path output(argv[2]);
        gTodStringFormats = gLawnStringFormats;
        gTodStringFormatCount = gLawnStringFormatCount;
        Lawn::Initialize();
        App::changeDirTo = argv[1];
        App::readFromRegistry = false;
        App::cmdLineParsed = true;
        Cheats::todCheatKeys = true;
        App::onlyAllowOneCopyToRun = false;
        App::noSoundNeeded = true;
        App::showFPS = false;
        Lawn::Load();
        Require(!App::loadingFailed, "Init resource failure");
        App::StartLoadingThread();
        const auto started = std::chrono::steady_clock::now();
        while (!App::loadingThreadCompleted.load(std::memory_order_acquire)) {
            Lawn::UpdateApp();
            Require(std::chrono::steady_clock::now() - started < std::chrono::seconds(120), "Loading timeout");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (App::loadingThread.joinable()) App::loadingThread.join();
        App::RethrowLoadingThreadError();
        App::loaded = true;
        Lawn::LoadingThreadCompleted();
        if (!Lawn::playerInfo) Lawn::playerInfo = Profiles::manager->AddProfile("FixedDraw");
        Lawn::playerInfo->mFinishedAdventure = 1;
        Lawn::playerInfo->mLevel = 50;
        Lawn::LoadingCompleted();
        UI::KillGameSelector();
        Require(!App::loadingFailed, "Runtime resources failed");
        RECT bounds{0, 0, 800, 600};
        const auto style = static_cast<DWORD>(GetWindowLongPtrW(App::window, GWL_STYLE));
        const auto extended = static_cast<DWORD>(GetWindowLongPtrW(App::window, GWL_EXSTYLE));
        Require(NativeWindowsWindowApi::AdjustClientRect(bounds, style, extended, App::window), "Cannot size fixture window");
        Require(SetWindowPos(App::window, nullptr, 0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE), "Cannot resize fixture window");
        App::UpdateWindowGeometry();
        SRand(0x13579bd);
        Lawn::PreNewGame(GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_3, false);
        Lawn::StartPlaying();
        auto& board = *UI::board;
        board.mLevelTimeNs = 1000ULL * 10000000ULL;
        SRand(0x13579bd);
        constexpr std::array<SeedType, 4> seeds{SEED_PEASHOOTER, SEED_SUNFLOWER, SEED_WALLNUT, SEED_SNOWPEA};
        constexpr std::array<ZombieType, 4> zombies{ZOMBIE_NORMAL, ZOMBIE_TRAFFIC_CONE, ZOMBIE_PAIL, ZOMBIE_FLAG};
        constexpr std::array<int, 4> rows{0, 1, 4, 5};
        for (int row = 0; row < 4; ++row) for (int col = 0; col < 8; ++col)
            board.AddPlant(col, rows[row], seeds[(col + row) % 4]);
        for (int row = 0; row < 4; ++row) for (int col = 0; col < 10; ++col) {
            auto* zombie = board.AddZombieInRow(zombies[(col + row) % 4], rows[row], 0);
            zombie->mX = 320.0f + col * 43.0f;
            zombie->mVelX = 0;
        }
        Lawn::poolEffect->mSampleTimeNs = 2'560'000'000;
        Lawn::poolEffect->mBirthTimeNs = 0;
        auto& render = *App::ddInterface->mRenderInterface;
        auto& gpu = *render.mRenderer;
        Require(gpu.sceneWidth == 800 && gpu.sceneHeight == 600, "Fixture requires 800x600 scene");
        const auto frozenDrawCount = board.mDrawCount;
        const auto clock = board.mLevelTimeNs;
        const auto plants = BoardState::plants.Size();
        const auto count = BoardState::zombies.Size();
        Require(plants == 32 && count == 40, "Fixture population differs");
        render.Flush();
        render.SetCausticsTimeNs(2'560'000'000ull);
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        auto draw = [&] {
            board.mDrawCount = frozenDrawCount;
            SRand(0x2468ace);
            render.Flush();
            App::ddInterface->mScreenImage->FillRect(Rect(0, 0, 800, 600), Color::Black, Graphics::DRAWMODE_NORMAL);
            App::widgetManager->MarkAllDirty();
            LARGE_INTEGER begin, end;
            ULONG64 first, last;
            QueryThreadCycleTime(GetCurrentThread(), &first);
            QueryPerformanceCounter(&begin);
            Require(App::widgetManager->DrawScreen(), "Widget draw failed");
            QueryPerformanceCounter(&end);
            QueryThreadCycleTime(GetCurrentThread(), &last);
            render.Flush();
            return std::pair{(end.QuadPart - begin.QuadPart) * 1e6 / frequency.QuadPart, last - first};
        };
        for (int i = 0; i < 128; ++i) draw();
        const auto pixels = gpu.ReadScenePixels();
        Require(pixels.size() == 800 * 600, "Unexpected readback size");
        std::ofstream binary(output / "frozen-draw-pixels.bin", std::ios::binary);
        binary.write(reinterpret_cast<const char*>(pixels.data()), pixels.size() * sizeof(pixels[0]));
        binary.close();
        std::ofstream samples(output / "frozen-draw-perf.csv");
        samples << "round,sample,draw_cpu_us,thread_cycles,plants,zombies\n";
        samples.setf(std::ios::fixed); samples.precision(3);
        for (int round = 0; round < 20; ++round) {
            for (int sample = 0; sample < 32; ++sample) {
                const auto measured = draw();
                samples << round << ',' << sample << ',' << measured.first << ',' << measured.second << ',' << plants << ',' << count << '\n';
            }
            Require(gpu.ReadScenePixels() == pixels, "Frozen pixels changed within run");
            Require(board.mLevelTimeNs == clock && BoardState::plants.Size() == plants && BoardState::zombies.Size() == count, "Frozen state changed");
        }
        samples.close();
        std::printf("PASS frozen DrawScreen 128 warmup, 640 samples, 32 plants, 40 zombies, 800x600; flush/readback excluded\n");
        Lawn::Shutdown();
        Lawn::Release();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}

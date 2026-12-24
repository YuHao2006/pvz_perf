// Standalone functional regression. Uses only its own fixture application/window;
// no loading thread, Board, save mutation or interaction with other game processes.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>
#include "LawnApp.h"
#include "SexyAppFramework/widget/WidgetManager.h"
#include "SexyAppFramework/graphics/DDInterface.h"
#include "SexyAppFramework/graphics/RenderInterface.h"
#include "SexyAppFramework/platform/windows/WindowApi.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>

namespace {
void Require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
void Memory(const char* stage) {
    PROCESS_MEMORY_COUNTERS_EX counters{};counters.cb=sizeof(counters);
    Require(K32GetProcessMemoryInfo(GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),sizeof(counters))!=FALSE,
        "GetProcessMemoryInfo failed");
    std::printf("memory,%s,working_set_mib=%.3f,private_commit_mib=%.3f\n",stage,
        double(counters.WorkingSetSize)/(1024*1024),double(counters.PrivateUsage)/(1024*1024));
    std::fflush(stdout);
}
// The renderer now selects its presentation scale from the package height
// and client extent. Exercise it with the same hidden entry as --probe-renderer.
void Check(int height)
{
    Lawn::Initialize();
    Require(!UI::board && !App::window && !App::gpuContext && !App::ddInterface,
        "A previous session retained native state");
    Require(!App::closeRequested && !App::shuttingDown && !App::loadingThreadStarted &&
        !App::loadingThreadCompleted && !App::loaded && !Lawn::cacheFramesPrebuilt &&
        !App::applicationTimeNs && !App::drawCount && !App::updateCount,
        "A previous session retained game state");
    App::primaryThreadId = CurrentNativeThreadIdentity();
    gHInstance = GetModuleHandle(nullptr);
    App::resolution.height = height;
    App::RegisterWindowClasses();
    const Rect bounds(0, 0, App::width, App::height);
    App::widgetManager->Resize(bounds, bounds);
    App::MakeWindow();
    App::InitializeNativePresentation();

    const auto& renderer = *App::ddInterface->mRenderInterface->mRenderer;
#if defined(PVZ_GPU_VULKAN)
    Require(renderer.SceneTargetExtent().height == static_cast<unsigned>(height),
        "Scene height differs from the resource declaration");
#endif
    const auto counts = renderer.GetScaleCounts();
    std::printf("scale,%d,programs=%zu,lookups=%zu,writable_images=%zu\n",
        height, counts.programs, counts.lookups, counts.writableImages);
    Require(!counts.writableImages, "Direct presentation allocated a custom scale chain");
    Require(!App::nativeWindowShown && !App::loadingThreadStarted,
        "The renderer probe started a visible game");
    Memory("initialized");

    // Leave observable state behind so the next run detects stale globals.
    App::applicationTimeNs = 1'234'000;
    App::drawCount = 5;
    App::updateCount = 3;
    Lawn::cacheFramesPrebuilt = true;
    Lawn::CloseRequestAsync();
    Lawn::Release();
    Require(!App::sessionOpen && !App::window && !App::hiddenWindow && !App::gpuContext &&
        !App::ddInterface && !App::widgetManager && !App::resourceManager && !Profiles::manager,
        "Session teardown retained a native resource");
    Memory("released");
}
}

int main(int argc, char** argv)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    try {
        Require(argc == 2, "Pass the paired Release runtime directory");
        std::filesystem::current_path(std::filesystem::absolute(argv[1]));
        Require(NativeWindowsWindowApi::EnableSystemDpiAwareness(), "Cannot set DPI awareness");
        Memory("before_init");
        for (int height : {600, 1200, 2400, 600})
            Check(height);
        std::puts("PASS renderer residency across four native sessions");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL renderer residency: %s\n", error.what());
        Lawn::Release();
        return 1;
    }
}

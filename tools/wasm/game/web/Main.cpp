#include "LawnApp.h"
#include "Lawn/Board.h"
#include "Resources.h"
#include "paklib/PakInterface.h"
#include "Sexy.TodLib/TodStringFile.h"
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <emscripten.h>

extern "C" {
EMSCRIPTEN_KEEPALIVE int pvz_web_scene() { return App::sessionOpen ? static_cast<int>(Lawn::gameScene) : -1; }
EMSCRIPTEN_KEEPALIVE int pvz_web_has_board() { return App::sessionOpen && UI::board ? 1 : 0; }
EMSCRIPTEN_KEEPALIVE int pvz_web_paused() { return App::sessionOpen && UI::board && UI::board->mPaused; }
EMSCRIPTEN_KEEPALIVE int pvz_web_active() { return App::sessionOpen && App::active; }
EMSCRIPTEN_KEEPALIVE unsigned int pvz_web_updates() { return App::sessionOpen ? App::updateCount : 0; }
EMSCRIPTEN_KEEPALIVE unsigned int pvz_web_draws() { return App::sessionOpen ? App::drawCount : 0; }
EMSCRIPTEN_KEEPALIVE int pvz_web_loading_complete() {
    return App::sessionOpen && App::loadingThreadCompleted.load(std::memory_order_acquire)
        && Lawn::cacheFramesPrebuilt;
}
}
int main() {
    setenv("PVZ_APPDATA_DIR", "/persist/development-v331/", 1);
    try {
        gTodStringFormats = gLawnStringFormats;
        gTodStringFormatCount = gLawnStringFormatCount;
        Lawn::Initialize();
        App::tabletPC = EM_ASM_INT({ return Module.pvzMobileInput ? 1 : 0; });
        App::changeDirTo = "/";
        App::isWindowed = true;
        App::onlyAllowOneCopyToRun = false;
        App::cmdLineParsed = true;
        Lawn::Load();
        App::Start();
        Lawn::Shutdown();
        App::RethrowLoadingThreadError();
        Lawn::Release();
        // The Wasm instance and mounted save filesystem survive Quit. App-owned
        // GPU/audio resources are gone; release the package mapping so the next
        // app cannot accumulate a second mapping of the same preloaded bytes.
        Pak::Reset();
        EM_ASM({ Module.pvzOnQuit?.(); });
    } catch (const std::exception& error) {
        Lawn::Release();
        Pak::Reset();
        emscripten_log(EM_LOG_ERROR, "pvz_perf Web: %s", error.what());
        EM_ASM({ Module.pvzOnError?.(UTF8ToString(Number($0))); }, error.what());
        return 1;
    } catch (...) {
        Lawn::Release();
        Pak::Reset();
        EM_ASM({ Module.pvzOnError?.('游戏初始化或运行时出现未知异常'); });
        return 1;
    }
    return 0;
}

#include "SexyAppBase.h"
#include "platform/NativeWindow.h"
#include "graphics/GpuBackend.h"
#include "graphics/GameViewport.h"
#include "graphics/DDInterface.h"
#include "graphics/RenderInterface.h"
#include "widget/WidgetManager.h"
#include <stdexcept>
using namespace Sexy;
void App::MakeWindow() {
    if (App::nativeWindow || App::gpuContext) throw std::logic_error("Browser game window already exists");
    NativeWindowConfig config;
    config.title = App::title;
    config.width = GameViewport::MaximumWidth;
    config.height = App::height;
    config.visible = false;
    config.callback = QueueNativeWindowEvent;
    App::nativeWindow = std::make_unique<NativeWindow>(config);
    App::window = App::nativeWindow.get();
    App::gpuContext = std::make_unique<GpuContext>(App::window, false, false);
    App::useExternalHWND = false;
    App::externalHWND = nullptr;
    App::isPhysWindowed = true;
    App::ddInterface = new DDInterface();
    if (App::InitDDInterface() != DDInterface::RESULT_OK) throw std::runtime_error("WebGL display initialization failed");
    App::widgetManager->mImage = App::ddInterface->mScreenImage;
    App::widgetManager->MarkAllDirty();
    App::active = App::nativeWindow->Focused;
    App::physMinimized = App::minimized = false;
    App::nativeWindowReady = true;
    App::RehupFocus();
    App::EnforceCursor();
}

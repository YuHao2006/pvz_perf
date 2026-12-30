#include "SexyAppBase.h"
#include "MacWindow.h"
#include "graphics/DDInterface.h"
#include "graphics/GpuBackend.h"
#include "graphics/GameViewport.h"
#include "graphics/RenderInterface.h"
#include "widget/WidgetManager.h"
#include "misc/KeyCodes.h"
#include "misc/StableTime.h"
#ifdef PVZ_IOS
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
// MacTypes declares Point and Rect before LawnApp brings Sexy's names into scope.
#include "LawnApp.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace Sexy;

namespace {
Sexy::Point LogicalMouse(double x, double y)
{
    int sceneX = -1, sceneY = -1;
    App::MapWindowMouse(x, y, sceneX, sceneY);
    return {sceneX, sceneY};
}

void RecordCommand(int command)
{
    App::WriteDemoTimingBlock();
    App::demoBuffer.WriteNumBits(0, 1);
    App::demoBuffer.WriteNumBits(command, 5);
}

void RecordMousePosition(double x, double y)
{
    if (!App::recordingDemoBuffer || App::shuttingDown) return;
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    const int dx = ix - App::lastDemoMouseX, dy = iy - App::lastDemoMouseY;
    if (std::abs(dx) < 32 && std::abs(dy) < 32) {
        if (dx || dy) {
            App::WriteDemoTimingBlock();
            App::demoBuffer.WriteNumBits(1, 1);
            App::demoBuffer.WriteNumBits(0, 1);
            App::demoBuffer.WriteNumBits(dx, 6);
            App::demoBuffer.WriteNumBits(dy, 6);
        }
    } else {
        RecordCommand(DEMO_MOUSE_POSITION);
        App::demoBuffer.WriteNumBits(ix, 12);
        App::demoBuffer.WriteNumBits(iy, 12);
    }
    App::lastDemoMouseX = ix;
    App::lastDemoMouseY = iy;
}

void QueueEvent(void*, const MacWindowEvent& event)
{
    if (App::shuttingDown || (!App::deferredMessages.empty() &&
        App::deferredMessages.back().kind == MacEventKind::Close)) return;
    App::deferredMessages.push_back(event);
}

void ApplyMousePosition(double x, double y, bool nativeInside)
{
    if (App::switchingScreenMode) return;
    if (App::nativeResizePending && !App::physMinimized) App::UpdateWindowGeometry();
    const auto position = LogicalMouse(x, y);
    const auto& window = *App::nativeWindow;
    const bool inside = nativeInside && x >= 0 && y >= 0 &&
        x < window.Width && y < window.Height &&
        App::screenBounds.Contains(position.mX, position.mY);
    const bool moved = position.mX != App::widgetManager->mLastMouseX ||
        position.mY != App::widgetManager->mLastMouseY || inside != App::mouseIn;
    App::mouseIn = inside;
    App::ddInterface->mNextCursorX = App::ddInterface->mCursorX = position.mX;
    App::ddInterface->mNextCursorY = App::ddInterface->mCursorY = position.mY;
    if (inside || App::widgetManager->mDownButtons)
        App::widgetManager->MouseMove(position.mX, position.mY);
    else {
        App::widgetManager->mLastMouseX = position.mX;
        App::widgetManager->mLastMouseY = position.mY;
    }
    if (!inside) App::widgetManager->MouseExit(position.mX, position.mY);
    if (moved) App::lastUserInputTick = SexyGetTickCount();
}

void ApplyMouseButton(int button, bool pressed,
                      double x, double y, int clickCount)
{
    if (button < 0 || button > 2)
        throw std::invalid_argument("Unknown Cocoa mouse button");
    if (App::switchingScreenMode) return;
    const unsigned mask = button == 0 ? 1u : button == 1 ? 2u : 4u;
    if (!pressed && !((App::widgetManager->mActualDownButtons |
                      App::widgetManager->mDownButtons) & mask)) return;
    // Button coordinates belong to the queued event, never the latest poll.
    App::NativeMouseMove(x, y);
    const auto position = LogicalMouse(x, y);
    const int baseCount = button == 1 ? -1 : button == 2 ? 3 : 1;
    int count = baseCount;
    if (pressed && button != 2 && clickCount > 0 && clickCount % 2 == 0) count *= 2;
    if (!App::mouseIn) {
        if (!pressed) {
            RecordMousePosition(x, y);
            if (App::recordingDemoBuffer && !App::shuttingDown) {
                App::WriteDemoTimingBlock();
                App::demoBuffer.WriteNumBits(1, 1);
                App::demoBuffer.WriteNumBits(1, 1);
                App::demoBuffer.WriteNumBits(0, 1);
                App::demoBuffer.WriteNumBits(baseCount, 3);
            }
            App::widgetManager->MouseUp(std::clamp(position.mX, 0, App::width - 1),
                std::clamp(position.mY, 0, App::height - 1), baseCount);
            App::widgetManager->CancelMouseDownState();
        }
        return;
    }
    RecordMousePosition(x, y);
    if (App::recordingDemoBuffer && !App::shuttingDown) {
        App::WriteDemoTimingBlock();
        App::demoBuffer.WriteNumBits(1, 1);
        App::demoBuffer.WriteNumBits(1, 1);
        App::demoBuffer.WriteNumBits(pressed ? 1 : 0, 1);
        App::demoBuffer.WriteNumBits(count, 3);
    }
    // AppKit delivers the matching mouse-up to this view after an outside drag.
    if (pressed) App::widgetManager->MouseDown(position.mX, position.mY, count);
    else App::widgetManager->MouseUp(position.mX, position.mY, count);
}
}

void App::RequestNativeClose()
{
    MacWindowEvent event{};
    event.kind = MacEventKind::Close;
    QueueEvent(nullptr, event);
}

void App::ProcessMacWindowEvent(const MacWindowEvent& event)
{
    switch (event.kind) {
    case MacEventKind::Close:
        if (App::recordingDemoBuffer && !App::shuttingDown) RecordCommand(DEMO_CLOSE);
        Lawn::CloseRequestAsync();
        App::manualShutdown = true;
        Lawn::Shutdown();
        return;
    case MacEventKind::Resize:
        App::nativeResizePending = true;
        App::physMinimized = event.minimized;
        App::gpuContext->surfaceSuspended = event.minimized;
        if (App::minimized != event.minimized) {
            App::minimized = event.minimized;
            if (App::muteOnLostFocus) {
                if (event.minimized) App::Mute(true); else App::Unmute(true);
            }
            if (!event.minimized) App::widgetManager->MarkAllDirty();
        }
        App::RehupFocus();
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(DEMO_SIZE);
            App::demoBuffer.WriteBoolean(event.minimized);
        }
        return;
    case MacEventKind::Focus:
        App::NativeFocusChanged(event.focused);
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(DEMO_ACTIVATE_APP);
            App::demoBuffer.WriteNumBits(event.focused ? 1 : 0, 1);
        }
        return;
    default: break;
    }
    if (App::playingDemoBuffer) return;
    App::lastUserInputTick = SexyGetTickCount();
    switch (event.kind) {
#ifdef PVZ_IOS
    case MacEventKind::TouchStart: case MacEventKind::TouchMove: case MacEventKind::TouchEnd: case MacEventKind::TouchCancel:{
        if(App::nativeResizePending&&!App::physMinimized)App::UpdateWindowGeometry();
        const auto point=LogicalMouse(event.x,event.y);
        const TouchEvent touch{event.contact,point.mX,point.mY};
        if(event.kind==MacEventKind::TouchStart){if(App::screenBounds.Contains(point.mX,point.mY))App::widgetManager->TouchBegan(touch);}
        else if(event.kind==MacEventKind::TouchMove)App::widgetManager->TouchMoved(touch);
        else if(event.kind==MacEventKind::TouchEnd)App::widgetManager->TouchEnded(touch);
        else App::widgetManager->TouchCanceled(touch);
        break;
    }
#endif
    case MacEventKind::MouseButton:
        if (!App::sehOccurred)
            ApplyMouseButton(event.button, event.pressed, event.x, event.y, event.clickCount);
        break;
    case MacEventKind::MouseWheel: {
        App::nativeWheelRemainder += event.y;
        const int steps = static_cast<int>(App::nativeWheelRemainder);
        App::nativeWheelRemainder -= steps;
        if (steps) {
            if (App::recordingDemoBuffer && !App::shuttingDown) {
                RecordCommand(DEMO_MOUSE_WHEEL);
                App::demoBuffer.WriteNumBits(steps, 8);
            }
            App::widgetManager->MouseWheel(steps);
        }
        break;
    }
    case MacEventKind::Key: {
        if (!event.key) break;
        const auto key = static_cast<KeyCode>(event.key);
        if (key == KEYCODE_CONTROL) App::ctrlDown = event.pressed;
        if (key == KEYCODE_MENU) App::altDown = event.pressed;
        if (key == KEYCODE_RETURN && event.pressed && App::altDown) {
            if (!App::altEnterDown) {
                App::altEnterDown = true;
                App::RequestScreenMode(!App::isWindowed);
            }
            break;
        }
        if (key == KEYCODE_RETURN && !event.pressed && App::altEnterDown) {
            App::altEnterDown = false;
            break;
        }
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(event.pressed ? DEMO_KEY_DOWN : DEMO_KEY_UP);
            App::demoBuffer.WriteNumBits(event.key, 8);
        }
        if (event.pressed) App::DispatchKeyDown(static_cast<int>(event.key));
        else App::widgetManager->KeyUp(key);
        break;
    }
    case MacEventKind::Text:
        if (App::altEnterDown || event.text > static_cast<unsigned>(std::numeric_limits<SexyChar>::max()))
            break;
        if constexpr (sizeof(SexyChar) == 1)
            if (event.text >= 128) break;
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(DEMO_KEY_CHAR);
            App::demoBuffer.WriteNumBits(sizeof(SexyChar) == 2, 1);
            App::demoBuffer.WriteNumBits(event.text, sizeof(SexyChar) * 8);
        }
        App::widgetManager->KeyChar(static_cast<SexyChar>(event.text));
        break;
    case MacEventKind::Close: case MacEventKind::Resize: case MacEventKind::Focus:
        break;
    }
}

void App::MapWindowMouse(double x, double y, int& sceneX, int& sceneY)
{
    const auto& window = *App::nativeWindow;
    if (window.Width <= 0 || window.Height <= 0 ||
        window.DrawableWidth <= 0 || window.DrawableHeight <= 0) {
        sceneX = sceneY = -1;
        return;
    }
    const auto rect = App::ddInterface->mRenderInterface->mRenderer->PresentRect(
        window.DrawableWidth, window.DrawableHeight);
    const auto point = WindowPointToScene(x, y, window.Width, window.Height,
        window.DrawableWidth, window.DrawableHeight, rect,
        App::screenBounds.mWidth, App::screenBounds.mHeight);
    sceneX = point.x + App::screenBounds.mX;
    sceneY = point.y + App::screenBounds.mY;
}

void App::RegisterWindowClasses()
{
    // Cocoa has no class registration. Establish the real process application.
    if (![NSThread isMainThread])
        throw std::logic_error("Cocoa application must start on the main thread");
#ifndef PVZ_IOS
    [NSApplication sharedApplication];
#endif
    App::isWideWindow = sizeof(SexyChar) == sizeof(wchar_t);
}

void App::MakeWindow()
{
    if (App::nativeWindow || App::gpuContext)
        throw std::logic_error("Cocoa game window already exists");
    App::RegisterWindowClasses();
    // HDR metadata/EDR policy must be supplied by the renderer before enabling it.
    if (App::scaleHDREnabled)
        throw std::logic_error("Cocoa HDR display policy is not implemented");
    MacWindowConfig config;
    config.title = App::title;
    config.width = GameViewport::MaximumWidth;
    config.height = App::height;
    config.minimumWidth = App::landscapeUI ? Sexy::GameViewport::LandscapeMinimumWidth : 800;
    config.minimumHeight = 600;
    config.resolution = App::resolution;
    config.callback = QueueEvent;
    App::nativeWindow = std::make_unique<MacWindow>(config);
    App::window = App::nativeWindow.get();
    App::gpuContext = std::make_unique<GpuContext>(App::window,
        std::getenv("PVZ_METAL_VALIDATION") != nullptr, App::scaleHDREnabled);
    App::useExternalHWND = false;
    App::externalHWND = nullptr;
    App::isPhysWindowed = true;
    App::ddInterface = new DDInterface();
    if (App::InitDDInterface() != DDInterface::RESULT_OK)
        throw std::runtime_error("Cocoa Metal display initialization failed");
    App::widgetManager->mImage = App::ddInterface->mScreenImage;
    App::widgetManager->MarkAllDirty();
    App::active = App::nativeWindow->Focused;
    App::physMinimized = App::minimized = false;
    App::nativeWindowReady = true;
    App::RehupFocus();
    App::EnforceCursor();
}

void App::PumpWindowEvents()
{
    App::nativeWindow->PumpEvents();
    const auto now = SexyGetTickCount();
    if (now - App::lastTimerTime > 500) App::lastBigDelayTime = now;
    App::lastTimerTime = now;
}

bool App::ProcessDeferredMessages(bool singleMessage)
{
    while (!App::shuttingDown && !App::deferredMessages.empty()) {
        const auto event = App::deferredMessages.front();
        App::deferredMessages.pop_front();
        App::ProcessMacWindowEvent(event);
        if (singleMessage) break;
    }
    if (!App::shuttingDown && App::nativeResizePending && !App::physMinimized &&
        !App::switchingScreenMode && (App::deferredMessages.empty() || !singleMessage))
        App::UpdateWindowGeometry();
    return !App::deferredMessages.empty();
}

void App::ResizeWindowClient(int width, int height)
{
    if (App::nativeFullscreen) throw std::logic_error("Cannot resize a fullscreen Cocoa client");
    App::nativeWindow->Resize(width, height);
    App::nativeResizePending = true;
}
void App::SetWindowFullscreen(bool fullscreen)
{
    if (fullscreen == App::nativeFullscreen) return;
    App::nativeWindow->SetFullscreen(fullscreen);
    App::nativeFullscreen = fullscreen;
    App::nativeResizePending = true;
}
void App::UpdateWindowGeometry()
{
    App::nativeResizePending = true;
    auto& render = *App::ddInterface->mRenderInterface;
    if (render.mSceneBegun) render.Flush();
    const int prepared = App::ddInterface->PrepareScreenMode(App::window, App::isWindowed);
    if (prepared == DDInterface::RESULT_DEFERRED) return;
    if (prepared != DDInterface::RESULT_OK)
        throw NativeDisplayError(NativeDisplayOperation::PrepareScreenMode, prepared);
    const int resized = App::ddInterface->ResizePreparedPresent();
    if (resized == DDInterface::RESULT_DEFERRED) return;
    if (resized != DDInterface::RESULT_OK)
        throw NativeDisplayError(NativeDisplayOperation::ResizePreparedPresent, resized);
    App::nativeResizePending = false;
#ifdef PVZ_IOS
    // UIKit can change drawable pixels without changing game-space geometry.
    // WidgetManager::Resize cancels every captured finger, including taps
    // whose release is still in the native event queue.
    if (App::widgetManager->mWidth != App::width || App::widgetManager->mHeight != App::height ||
        App::widgetManager->mMouseDestRect != App::screenBounds ||
        App::widgetManager->mMouseSourceRect != App::ddInterface->mVisibleGameRect)
#endif
    App::widgetManager->Resize(App::screenBounds, App::ddInterface->mVisibleGameRect);
    App::widgetManager->MarkAllDirty();
}
void App::UpdateMonitorState()
{
    App::UpdateWindowGeometry();
    App::nativeTopologyPending = false;
    App::ClearUpdateBacklog(false);
}
void App::UpdateHdrDisplay()
{
    if (App::scaleHDREnabled)
        throw std::logic_error("Cocoa HDR display policy is not implemented");
}
void App::ApplyScreenMode(bool windowed, bool force)
{
    if (App::switchingScreenMode) return;
    if (App::forceWindowed) windowed = true;
    else if (App::forceFullscreen) windowed = false;
    if (App::isWindowed == windowed && !force) return;
    App::switchingScreenMode = true;
    struct Reset { bool& flag; ~Reset() { flag = false; } } reset{App::switchingScreenMode};
    App::widgetManager->CancelMouseDownState();
    App::ClearKeysDown();
    auto& render = *App::ddInterface->mRenderInterface;
    render.Flush();
    App::SetWindowFullscreen(!windowed);
    App::isWindowed = windowed;
    App::isPhysWindowed = true;
    App::UpdateWindowGeometry();
    render.PresentRetainedFrame();
    App::ClearUpdateBacklog(false);
}

POINT App::ReadNativeMousePosition()
{
    const auto pointer = App::nativeWindow->SamplePointer();
    return {static_cast<LONG>(std::floor(pointer.x)), static_cast<LONG>(std::floor(pointer.y))};
}
void App::SampleNativeMousePosition()
{
    // Called once by UpdateFrames, the existing 100 Hz logical heartbeat.
    if (App::playingDemoBuffer || !App::active || App::physMinimized || App::switchingScreenMode) return;
    if (!App::nativeWindowShown) return;
    if (!App::nativeWindow->BeginMouseSample(App::updateCount)) return;
    const auto pointer = App::nativeWindow->SamplePointer();
    RecordMousePosition(pointer.x, pointer.y);
    ApplyMousePosition(pointer.x, pointer.y, pointer.inside);
    App::EnforceCursor();
}
void App::NativeMouseMove(double x, double y)
{
    ApplyMousePosition(x, y, true);
    App::EnforceCursor();
}
void App::NativeMouseLeave()
{
    App::mouseIn = false;
    App::widgetManager->MouseExit(App::widgetManager->mLastMouseX, App::widgetManager->mLastMouseY);
    App::EnforceCursor();
}
void App::NativeMouseButton(int button, bool pressed, double x, double y, double time)
{
    if (button < 0 || button > 2) throw std::invalid_argument("Unknown Cocoa mouse button");
    int clicks = 1;
    // Synthetic/probe entry only; real events use AppKit's clickCount directly.
    if (pressed) {
        if (button != 2 && time >= App::nativeLastClickTime[button] &&
            time - App::nativeLastClickTime[button] <=
#ifdef PVZ_IOS
            0.5
#else
            NSEvent.doubleClickInterval
#endif
             &&
            std::abs(x - App::nativeLastClickX[button]) <= 4 &&
            std::abs(y - App::nativeLastClickY[button]) <= 4) {
            clicks = 2;
            App::nativeLastClickTime[button] = -1000;
        } else App::nativeLastClickTime[button] = time;
        App::nativeLastClickX[button] = x;
        App::nativeLastClickY[button] = y;
    }
    ApplyMouseButton(button, pressed, x, y, clicks);
}
void App::NativeMouseWheel(int delta)
{
    MacWindowEvent event{};
    event.kind = MacEventKind::MouseWheel;
    event.y = delta / 120.0;
    App::ProcessMacWindowEvent(event);
}
void App::NativeFocusChanged(bool focused)
{
    App::active = focused;
    if (!focused) {
        App::altEnterDown = false;
        App::ctrlDown = App::altDown = false;
        App::widgetManager->CancelMouseDownState();
        App::nativeLastClickTime.fill(-1000);
        App::ClearKeysDown();
        App::NativeMouseLeave();
    }
    App::RehupFocus();
}
void App::EnforceCursor() { App::UpdateNativeCursorSelection(); }
void App::UpdateNativeCursorSelection()
{
    if (!App::nativeWindow) return;
    if (App::overrideCursor)
        throw std::logic_error("Cocoa cursor overrides require an owned native cursor API");
    MacCursor cursor = MacCursor::Arrow;
    const int selected = App::sehOccurred || !App::mouseIn ? CURSOR_POINTER : App::cursorNum;
    switch (selected) {
    case CURSOR_POINTER: break;
    case CURSOR_HAND: cursor = MacCursor::Hand; break;
    case CURSOR_TEXT: cursor = MacCursor::Text; break;
    case CURSOR_DRAGGING: case CURSOR_SIZEALL: cursor = MacCursor::Move; break;
    case CURSOR_CIRCLE_SLASH: cursor = MacCursor::Forbidden; break;
    case CURSOR_SIZEWE: cursor = MacCursor::ResizeHorizontal; break;
    case CURSOR_SIZENS: cursor = MacCursor::ResizeVertical; break;
    case CURSOR_SIZENESW: cursor = MacCursor::ResizeNorthEast; break;
    case CURSOR_SIZENWSE: cursor = MacCursor::ResizeNorthWest; break;
    case CURSOR_WAIT: cursor = MacCursor::Wait; break;
    case CURSOR_NONE: case CURSOR_CUSTOM: cursor = MacCursor::Hidden; break;
    default: throw std::invalid_argument("Unknown game cursor");
    }
    App::nativeWindow->ApplyCursor(cursor);
    App::nativeCursorIndex = static_cast<int>(cursor);
    App::sysCursor = cursor != MacCursor::Hidden;
}
void App::DestroyGameWindow()
{
    App::nativeWindowReady = App::nativeWindowShown = false;
    if (App::gpuContext) App::gpuContext->WaitIdle();
    App::gpuContext.reset();
    App::window = nullptr;
    App::nativeWindow.reset();
    App::deferredMessages.clear();
}

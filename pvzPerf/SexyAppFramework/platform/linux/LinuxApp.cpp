#include "SexyAppBase.h"
#include "LawnApp.h"
#include "SexyAppFramework/platform/NativeWindow.h"
#if defined(__ANDROID__)
#include "SexyAppFramework/platform/android/AndroidWindow.h"
#include "SexyAppFramework/platform/Audio.h"
#include <android/log.h>
#endif
#include "LinuxInput.h"
#include "graphics/DDInterface.h"
#include "graphics/GpuBackend.h"
#include "graphics/GameViewport.h"
#include "graphics/RenderInterface.h"
#include "widget/WidgetManager.h"
#include "misc/KeyCodes.h"
#include "misc/StableTime.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <vector>

using namespace Sexy;

namespace {

// Linux has no shared X11/Wayland desktop setting for double-click thresholds.
constexpr double DoubleClickSeconds = 0.5;
constexpr double DoubleClickDistance = 4.0;

Point LogicalMouse(double x, double y)
{
    int sceneX = 0, sceneY = 0;
    App::MapWindowMouse(x, y, sceneX, sceneY);
    return {sceneX, sceneY};
}

void RecordMousePosition(int x, int y)
{
    if (!App::recordingDemoBuffer || App::shuttingDown)
        return;
    const int dx = x - App::lastDemoMouseX, dy = y - App::lastDemoMouseY;
    if (std::abs(dx) < 32 && std::abs(dy) < 32) {
        if (dx || dy) {
            App::WriteDemoTimingBlock();
            App::demoBuffer.WriteNumBits(1, 1);
            App::demoBuffer.WriteNumBits(0, 1);
            App::demoBuffer.WriteNumBits(dx, 6);
            App::demoBuffer.WriteNumBits(dy, 6);
        }
    } else {
        App::WriteDemoTimingBlock();
        App::demoBuffer.WriteNumBits(0, 1);
        App::demoBuffer.WriteNumBits(DEMO_MOUSE_POSITION, 5);
        App::demoBuffer.WriteNumBits(x, 12);
        App::demoBuffer.WriteNumBits(y, 12);
    }
    App::lastDemoMouseX = x;
    App::lastDemoMouseY = y;
}

void RecordCommand(int command)
{
    App::WriteDemoTimingBlock();
    App::demoBuffer.WriteNumBits(0, 1);
    App::demoBuffer.WriteNumBits(command, 5);
}

void ApplyMousePosition(double x, double y, bool nativeInside)
{
    if (App::switchingScreenMode) return;
    if (App::nativeResizePending && !App::physMinimized)
        App::UpdateWindowGeometry();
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
    if (inside || App::widgetManager->mDownButtons) {
        App::widgetManager->MouseMove(position.mX, position.mY);
    } else {
        App::widgetManager->mLastMouseX = position.mX;
        App::widgetManager->mLastMouseY = position.mY;
    }
    if (!inside)
        App::widgetManager->MouseExit(position.mX, position.mY);
    if (moved)
        App::lastUserInputTick = SexyGetTickCount();
}

} // namespace

void Sexy::QueueNativeWindowEvent(void*, const NativeWindowEvent& event)
{
    // Stop accepting application input after close, just like the Win32 queue.
    if (!App::deferredMessages.empty() &&
        App::deferredMessages.back().kind == NativeWindowEventKind::Close)
        return;
    App::deferredMessages.push_back(event);
}

void App::RequestNativeClose()
{
    NativeWindowEvent event{};
    event.kind = NativeWindowEventKind::Close;
    QueueNativeWindowEvent(nullptr, event);
}

void App::ProcessNativeWindowEvent(const NativeWindowEvent& event)
{
    using Kind = NativeWindowEventKind;
    if (event.kind == Kind::Close) {
        if (App::recordingDemoBuffer && !App::shuttingDown)
            RecordCommand(DEMO_CLOSE);
        Lawn::CloseRequestAsync();
        App::manualShutdown = true;
        Lawn::Shutdown();
        return;
    }
    if (event.kind == Kind::Resize) {
#if defined(__ANDROID__)
        // Touch coordinates are window-local. Keep their mapping extent in
        // sync with the resized native window, including split/freeform mode.
        if (!event.minimized && event.width > 0 && event.height > 0) {
            App::nativeWindow->Width = event.width;
            App::nativeWindow->Height = event.height;
        }
#endif
        App::nativeResizePending = true;
        App::physMinimized = event.minimized;
        App::gpuContext->NotifySurfaceSuspended(event.minimized);
#if defined(__ANDROID__)
        // 恢复时 glue 交回的可能是新的 ANativeWindow；旧 VkSurface 绑死
        // 已释放的旧窗口——只重建交换链不够，必须连 surface 一起换绑。
        if (!event.minimized) {
            if (auto* resumed = AttachedAndroidNativeWindow(); resumed != App::window) {
                App::gpuContext->NotifySurfaceWindow(resumed);
                App::window = resumed;
                if (App::ddInterface) App::ddInterface->mHWnd = resumed;
            }
        }
#endif
        if (App::minimized != event.minimized) {
            App::minimized = event.minimized;
            if (App::muteOnLostFocus) {
                if (event.minimized) App::Mute(true);
                else App::Unmute(true);
            }
            if (!event.minimized) App::widgetManager->MarkAllDirty();
        }
        App::RehupFocus();
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(DEMO_SIZE);
            App::demoBuffer.WriteBoolean(event.minimized);
        }
        return;
    }
    if (event.kind == Kind::Focus) {
#if defined(__ANDROID__)
        // 后台/回焦：挂起/恢复 BASS 输出（音乐+音效一起停，与桌面离焦静音对齐）
        SetAndroidAudioSuspended(!event.focused);
#endif
        App::NativeFocusChanged(event.focused);
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(DEMO_ACTIVATE_APP);
            App::demoBuffer.WriteNumBits(event.focused ? 1 : 0, 1);
        }
        return;
    }
    if (App::playingDemoBuffer)
        return;
    switch (event.kind) {
    case Kind::MouseCanceled:
        App::widgetManager->CancelMouseDownState();
        break;
    case Kind::TouchBegan: case Kind::TouchMoved: case Kind::TouchEnded: case Kind::TouchCanceled: {
        if (App::sehOccurred) break;
        if (App::nativeResizePending && !App::physMinimized) App::UpdateWindowGeometry();
        const auto position = LogicalMouse(event.x, event.y);
        const TouchEvent touch{event.touchId, position.mX, position.mY};
        App::lastUserInputTick = SexyGetTickCount();
        switch (event.kind) {
        case Kind::TouchBegan:
            if (App::screenBounds.Contains(touch.x, touch.y)) App::widgetManager->TouchBegan(touch);
            break;
        case Kind::TouchMoved: App::widgetManager->TouchMoved(touch); break;
        case Kind::TouchEnded: App::widgetManager->TouchEnded(touch); break;
        case Kind::TouchCanceled: App::widgetManager->TouchCanceled(touch); break;
        default: break;
        }
        break;
    }
    case Kind::MouseButton:
        if (!App::sehOccurred) {
            App::lastUserInputTick = SexyGetTickCount();
            App::NativeMouseButton(event.button, event.pressed, event.x, event.y,
                                  static_cast<double>(event.timeMs) / 1000.0);
        }
        break;
    case Kind::MouseWheel: {
        // NativeWindow wheel Y is already in steps; keep smooth remainders.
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
        App::lastUserInputTick = SexyGetTickCount();
        break;
    }
    case Kind::Key: {
        const auto value = NativeInput::EngineKeyFromNative(event.key);
        if (!value) break;
        const auto key = static_cast<KeyCode>(value);
        App::lastUserInputTick = SexyGetTickCount();
        // A held space must not open the pause dialog and then dismiss it via
        // auto-repeat. Keep Text events repeating for editable text fields.
        if (key == KEYCODE_SPACE && event.pressed &&
            (event.repeat || App::widgetManager->mKeyDown[KEYCODE_SPACE]))
            break;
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
        if (event.pressed && key == KEYCODE_F4 && App::altDown) {
            if (App::recordingDemoBuffer && !App::shuttingDown)
                RecordCommand(DEMO_CLOSE);
            Lawn::CloseRequestAsync();
            App::manualShutdown = true;
            Lawn::Shutdown();
            break;
        }
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(event.pressed ? DEMO_KEY_DOWN : DEMO_KEY_UP);
            App::demoBuffer.WriteNumBits(value, 8);
        }
        if (event.pressed) {
            App::DispatchKeyDown(value);
        } else {
            App::widgetManager->KeyUp(key);
        }
        break;
    }
    case Kind::Text:
        if constexpr (sizeof(SexyChar) == 1)
            if (event.text >= 128) break;
        // Ctrl+Shift+D is consumed by DispatchKeyDown, including its text event.
        if (App::widgetManager->mKeyDown['D'] &&
            App::widgetManager->mKeyDown[KEYCODE_CONTROL] &&
            App::widgetManager->mKeyDown[KEYCODE_SHIFT] &&
            !App::widgetManager->mKeyDown[KEYCODE_MENU] &&
            (event.text == 4 || event.text == 'D' || event.text == 'd'))
            break;
        if (App::altEnterDown) break;
        App::lastUserInputTick = SexyGetTickCount();
        if (App::recordingDemoBuffer && !App::shuttingDown) {
            RecordCommand(DEMO_KEY_CHAR);
            App::demoBuffer.WriteNumBits(sizeof(SexyChar) == 2, 1);
            App::demoBuffer.WriteNumBits(event.text, sizeof(SexyChar) * 8);
        }
        App::widgetManager->KeyChar(static_cast<SexyChar>(event.text));
        break;
    case Kind::MouseLeave: case Kind::MouseEnter:
        // Native focus/cursor state is already current. Repeated boundary
        // crossings must not drive widget hover work outside the heartbeat.
        break;
    case Kind::MouseMove:
        throw std::logic_error("Native motion must not drive Linux UI callbacks");
    case Kind::Close: case Kind::Resize: case Kind::Focus:
        break;
    }
}

void App::MapWindowMouse(double x, double y, int& sceneX, int& sceneY)
{
    const int width = App::nativeWindow->Width, height = App::nativeWindow->Height;
    const auto rect = App::ddInterface->mRenderInterface->mRenderer->PresentRect(width, height);
    const auto position = WindowPointToScene(x, y, width, height,
        width, height, rect, App::screenBounds.mWidth, App::screenBounds.mHeight);
    sceneX = position.x + App::screenBounds.mX;
    sceneY = position.y + App::screenBounds.mY;
}

void App::PumpWindowEvents()
{
    App::nativeWindow->PumpEvents();
    const auto now = SexyGetTickCount();
    if (now - App::lastTimerTime > 500) App::lastBigDelayTime = now;
    App::lastTimerTime = now;
    // Application actions are deferred until the common FIFO drain point.
    // Geometry is committed there, after all preceding native events.
}

bool App::ProcessDeferredMessages(bool singleMessage)
{
    while (!App::shuttingDown && !App::deferredMessages.empty()) {
        const auto event = App::deferredMessages.front();
        App::deferredMessages.pop_front();
        App::ProcessNativeWindowEvent(event);
        if (singleMessage) break;
    }
    if (!App::shuttingDown && App::nativeResizePending && !App::physMinimized &&
        !App::switchingScreenMode && (App::deferredMessages.empty() || !singleMessage))
        App::UpdateWindowGeometry();
    return !App::deferredMessages.empty();
}

void App::ResizeWindowClient(int width, int height)
{
    if (App::nativeFullscreen)
        throw std::logic_error("Cannot resize a fullscreen client as a window");
    App::nativeWindow->Resize(width, height);
}

void App::SetWindowFullscreen(bool fullscreen)
{
    if (fullscreen == App::nativeFullscreen) return;
    App::nativeWindow->SetFullscreen(fullscreen);
    App::nativeFullscreen = fullscreen;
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
#if !defined(__ANDROID__)
    if (App::scaleHDREnabled)
        throw std::logic_error("Linux HDR output is not implemented");
#endif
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
    App::widgetManager->MarkAllDirty();
    // Wait for the compositor's actual configure dimensions before resizing WSI.
    App::ClearUpdateBacklog(false);
}

POINT App::ReadNativeMousePosition()
{
    const auto pointer = App::nativeWindow->SamplePointer();
    return {static_cast<int>(std::floor(pointer.x)), static_cast<int>(std::floor(pointer.y))};
}

void App::SampleNativeMousePosition()
{
    if (App::playingDemoBuffer || !App::active || App::physMinimized || App::switchingScreenMode) return;
    if (!App::nativeWindowShown) return;
    const auto pointer = App::nativeWindow->SamplePointer();
    RecordMousePosition(static_cast<int>(std::floor(pointer.x)),
                        static_cast<int>(std::floor(pointer.y)));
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
    if (button < 0 || button > 2)
        throw std::invalid_argument("Unknown Linux mouse button");
    if (App::switchingScreenMode) return;
    const unsigned mask = button == 0 ? 1u : button == 1 ? 2u : 4u;
    if (!pressed && !((App::widgetManager->mActualDownButtons |
                      App::widgetManager->mDownButtons) & mask))
        return;
    // This is the event's coordinate, never a fresh pointer query.
    App::NativeMouseMove(x, y);
    if (!App::mouseIn) {
        if (!pressed) {
            const auto position = LogicalMouse(x, y);
            App::widgetManager->MouseUp(std::clamp(position.mX, 0, App::width - 1),
                std::clamp(position.mY, 0, App::height - 1), button == 1 ? -1 : button == 2 ? 3 : 1);
            App::widgetManager->CancelMouseDownState();
        }
        return;
    }
    const auto position = LogicalMouse(x, y);
    int count = button == 1 ? -1 : button == 2 ? 3 : 1;
    if (pressed) {
        if (button != 2 && time >= App::nativeLastClickTime[button] &&
            time - App::nativeLastClickTime[button] <= DoubleClickSeconds &&
            std::abs(x - App::nativeLastClickX[button]) <= DoubleClickDistance &&
            std::abs(y - App::nativeLastClickY[button]) <= DoubleClickDistance) {
            count *= 2;
            App::nativeLastClickTime[button] = -1000;
        } else {
            App::nativeLastClickTime[button] = time;
        }
        App::nativeLastClickX[button] = x;
        App::nativeLastClickY[button] = y;
    }
    if (App::recordingDemoBuffer && !App::shuttingDown) {
        RecordMousePosition(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)));
        App::WriteDemoTimingBlock();
        App::demoBuffer.WriteNumBits(1, 1);
        App::demoBuffer.WriteNumBits(1, 1);
        App::demoBuffer.WriteNumBits(pressed ? 1 : 0, 1);
        App::demoBuffer.WriteNumBits(count, 3);
    }
    // X11 and Wayland deliver the implicit button grab through release.
    if (pressed) App::widgetManager->MouseDown(position.mX, position.mY, count);
    else App::widgetManager->MouseUp(position.mX, position.mY, count);
    App::EnforceCursor();
}

void App::NativeMouseWheel(int delta)
{
    // Compatibility entry for existing synthetic input: 120 units per step.
    App::nativeWheelRemainder += delta / 120.0;
    const int steps = static_cast<int>(App::nativeWheelRemainder);
    App::nativeWheelRemainder -= steps;
    if (steps) App::widgetManager->MouseWheel(steps);
}

void App::NativeFocusChanged(bool focused)
{
    App::active = focused;
    if (!focused) {
        App::altEnterDown = false;
        App::ctrlDown = App::altDown = false;
        App::widgetManager->CancelTouches();
        App::widgetManager->CancelMouseDownState();
        App::nativeLastClickTime.fill(-1000);
        App::ClearKeysDown();
        App::NativeMouseLeave();
    }
    App::RehupFocus();
}

void App::EnforceCursor()
{
    App::UpdateNativeCursorSelection();
}

void App::UpdateNativeCursorSelection()
{
    if (!App::nativeWindow) return;
    if (App::overrideCursor)
        throw std::logic_error("Linux cursor overrides must use NativeCursor, not borrowed native handles");
    NativeCursor cursor = NativeCursor::Arrow;
    const int selected = App::sehOccurred || !App::mouseIn ? CURSOR_POINTER : App::cursorNum;
    switch (selected) {
    case CURSOR_POINTER: break;
    case CURSOR_HAND: cursor = NativeCursor::Hand; break;
    case CURSOR_TEXT: cursor = NativeCursor::Text; break;
    case CURSOR_DRAGGING: case CURSOR_SIZEALL: cursor = NativeCursor::Move; break;
    case CURSOR_CIRCLE_SLASH: cursor = NativeCursor::Forbidden; break;
    case CURSOR_SIZEWE: cursor = NativeCursor::ResizeHorizontal; break;
    case CURSOR_SIZENS: cursor = NativeCursor::ResizeVertical; break;
    case CURSOR_SIZENESW: cursor = NativeCursor::ResizeNorthEast; break;
    case CURSOR_SIZENWSE: cursor = NativeCursor::ResizeNorthWest; break;
    case CURSOR_WAIT: cursor = NativeCursor::Wait; break;
    case CURSOR_NONE: case CURSOR_CUSTOM: cursor = NativeCursor::Hidden; break;
    default: throw std::invalid_argument("Unknown game cursor");
    }
    App::nativeWindow->ApplyCursor(cursor);
    App::nativeCursorIndex = static_cast<int>(cursor);
    App::sysCursor = cursor != NativeCursor::Hidden;
}

void App::DestroyGameWindow()
{
    App::nativeWindowReady = false;
    App::nativeWindowShown = false;
    App::gpuContext.reset();
    App::window = nullptr;
    App::nativeWindow.reset();
}

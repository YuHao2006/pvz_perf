#include "SexyAppBase.h"
#include "LawnApp.h"
#include "graphics/DDInterface.h"
#include "graphics/Image.h"
#include "graphics/RenderInterface.h"
#include "graphics/GpuBackend.h"
#include "graphics/GameViewport.h"
#include "widget/WidgetManager.h"
#include "misc/StableTime.h"
#include "misc/Debug.h"
#include "misc/FrameCounterMath.h"
#include "misc/DemoDialogTemplate.h"
#include "misc/DemoJumpTime.h"
#include "WindowApi.h"
#include "Common.h"
#include <windowsx.h>
#include <mmsystem.h>
#include <regstr.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <utility>

using namespace Sexy;

void App::RequestNativeClose() {
    SendMessageW(App::window, WM_CLOSE, 0, 0);
}

namespace {
#if defined(PVZ_GPU_VULKAN)
void WriteVulkanDeviceReport(const VulkanContext& context) {
    // One overwritten startup report, never a per-frame trace. Keep this in
    // the Windows host so the Vulkan library has no application-path policy.
    std::ofstream report(GetLogFilePath("gpu-device.txt"), std::ios::trunc);
    if (!report) return; // An unwritable diagnostic directory cannot disable play.
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(context.physicalDevice, &properties);
    report << "Selection: loader order, first compatible GPU; CPU only as last resort\n"
        << "Device: " << properties.deviceName << '\n'
        << "Device type: " << properties.deviceType << " (CPU/software="
        << (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) << ")\n"
        << "Device Vulkan API: " << VK_API_VERSION_MAJOR(properties.apiVersion)
        << '.' << VK_API_VERSION_MINOR(properties.apiVersion)
        << '.' << VK_API_VERSION_PATCH(properties.apiVersion) << '\n'
        << "Driver version (vendor encoding): " << properties.driverVersion << '\n'
        << "Vendor/device: 0x" << std::hex << properties.vendorID
        << "/0x" << properties.deviceID << std::dec << '\n'
        << "Graphics/present queue families: " << context.graphicsFamily
        << '/' << context.presentFamily << '\n';
#if !defined(PVZ_VULKAN_LEGACY)
    VkPhysicalDeviceVulkan12Properties details{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES};
    VkPhysicalDeviceProperties2 queried{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &details};
    vkGetPhysicalDeviceProperties2(context.physicalDevice, &queried);
    report << "Driver: " << details.driverName << '\n'
        << "Driver info: " << details.driverInfo << '\n'
        << "Native non-uniform sampled-image indexing: "
        << details.shaderSampledImageArrayNonUniformIndexingNative << '\n';
#endif
}
#endif
constexpr UINT NativeTouchMessage = WM_APP + 0x305;
constexpr unsigned int TouchCancel = 0x80000000u;
constexpr unsigned int TouchCancelAll = 0x40000000u;
bool TouchPromotedMouse() {
    return (static_cast<ULONG_PTR>(GetMessageExtraInfo()) & 0xFFFFFF80u) == 0xFF515780u;
}
constexpr char MainWindowClass[] = "pvz_perf";
constexpr char HiddenWindowClass[] = "pvz_perf_hidden";
[[noreturn]] void WindowFailure(const char* operation) {
    throw std::runtime_error(std::string(operation)+" failed: "+std::to_string(GetLastError()));
}
RECT ClientRect(HWND window) {
    RECT rect{};
    if(!GetClientRect(window,&rect)) WindowFailure("GetClientRect");
    return rect;
}
int MinimumClientWidth() {
    return App::landscapeUI ? Sexy::GameViewport::LandscapeMinimumWidth : 800;
}
Point LogicalMouse(double x,double y) {
    int sx=0,sy=0;
    App::MapWindowMouse(x,y,sx,sy);
    return Point(sx,sy);
}
void SetStyle(HWND window,int index,LONG_PTR style) {
    SetLastError(ERROR_SUCCESS);
    const auto previous=SetWindowLongPtrW(window,index,style);
    if(!previous && GetLastError()!=ERROR_SUCCESS) WindowFailure("SetWindowLongPtr");
}
// The application owns one main native window; MakeWindow resets this state.
GameViewport nativeStartupViewport;


}

void App::MapWindowMouse(double x,double y,int& sx,int& sy) {
    const auto client=ClientRect(App::window);
    const int width=client.right,height=client.bottom;
    if(width<=0 || height<=0) {sx=sy=-1;return;}
    const auto rect=App::ddInterface->mRenderInterface->mRenderer->PresentRect(width,height);
    const auto point=WindowPointToScene(x,y,width,height,width,height,rect,
        App::screenBounds.mWidth,App::screenBounds.mHeight);
    sx=point.x+App::screenBounds.mX;sy=point.y+App::screenBounds.mY;
}

void App::MakeWindow() {
    if(App::window || App::gpuContext) throw std::logic_error("Game window already exists");
    if constexpr (!NativeWindowsWindowApi::HdrOutput) App::scaleHDREnabled=false;
    App::title="pvz_perf";
    const DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|
        WS_THICKFRAME|WS_MAXIMIZEBOX;
    const DWORD exStyle=WS_EX_APPWINDOW;
    const POINT preferred{App::preferredX < 0 ? 0 : App::preferredX,
        App::preferredY < 0 ? 0 : App::preferredY};
    const auto monitor = MonitorFromPoint(preferred, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO monitorInfo{sizeof(monitorInfo)};
    if(!monitor || !GetMonitorInfoW(monitor,&monitorInfo)) WindowFailure("GetMonitorInfo(startup)");
    const auto& display = monitorInfo.rcMonitor;
    nativeStartupViewport = GameViewport::Fit(display.right-display.left,display.bottom-display.top);
    const bool savedSize = App::windowClientWidth > 0 && App::windowClientHeight > 0;
    if (savedSize || App::resolution.height > 600) {
        const int requestedWidth = savedSize ? App::windowClientWidth : 1920;
        const int requestedHeight = savedSize ? App::windowClientHeight : 1200;
        const auto& work = monitorInfo.rcWork;
        RECT border{};
        if (!NativeWindowsWindowApi::AdjustClientRect(border, style, exStyle, nullptr))
            WindowFailure("AdjustClientRect");
        const int maxWidth = work.right - work.left - (border.right - border.left);
        const int maxHeight = work.bottom - work.top - (border.bottom - border.top);
        nativeStartupViewport.width = std::clamp(requestedWidth, MinimumClientWidth(),
                                                 std::max(MinimumClientWidth(), maxWidth));
        nativeStartupViewport.height = std::clamp(requestedHeight, 600, std::max(600, maxHeight));
    }
    nativeStartupViewport.width = std::max(nativeStartupViewport.width, MinimumClientWidth());
    RECT bounds{0,0,nativeStartupViewport.width,nativeStartupViewport.height};
    if(!NativeWindowsWindowApi::AdjustClientRect(bounds,style,exStyle,nullptr))
        WindowFailure("AdjustClientRect");
    App::window=CreateWindowExA(exStyle,MainWindowClass,App::title.c_str(),style,
        App::preferredX<0?CW_USEDEFAULT:App::preferredX,App::preferredY<0?CW_USEDEFAULT:App::preferredY,
        bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,gHInstance,nullptr);
    if(!App::window) WindowFailure("CreateWindowEx");
#if defined(PVZ_GPU_D3D9)
    App::scaleHDREnabled=false;
    App::gpuContext=std::make_unique<GpuContext>(App::window,false,false);
#elif defined(PVZ_GPU_OPENGL)
    App::scaleHDREnabled=false;
    App::gpuContext=std::make_unique<GpuContext>(App::window,
        getenv("PVZ_OPENGL_VALIDATION")!=nullptr,false);
#elif defined(PVZ_GPU_D3D12)
    App::gpuContext=std::make_unique<GpuContext>(App::window,
        getenv("PVZ_VULKAN_VALIDATION")!=nullptr,App::scaleHDREnabled);
#else
    VulkanInitConfig init{};
    init.resolution = App::resolution;
    init.appInfo.pApplicationName="pvz_perf";
    init.enableValidation=getenv("PVZ_VULKAN_VALIDATION")!=nullptr;
    // 不再要求 shaderFloat64：字体内核已是纯整数实现，fp64 是 NVIDIA 有而
    // Intel 消费卡（Arc 核显）没有的特性，曾被此行全灭候选卡。

    VkSwapchainCreateInfoKHR swapchain{
        .sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .imageFormat=VK_FORMAT_B8G8R8A8_UNORM,
        .imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
        .imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode=VK_PRESENT_MODE_MAILBOX_KHR,
        .clipped=VK_TRUE
    };
    if(App::scaleHDREnabled) {
        init.extraExtensions.push_back(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
        swapchain.imageFormat=VK_FORMAT_R16G16B16A16_SFLOAT;
        swapchain.imageColorSpace=VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT;
    }
    App::gpuContext=std::make_unique<GpuContext>(init,App::window,swapchain);
    WriteVulkanDeviceReport(*App::gpuContext);
    App::scaleHDREnabled = App::scaleHDREnabled &&
        App::gpuContext->swapchainColorSpace == VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT;
#endif
    App::ResolveHDRAutoParams();
    App::useExternalHWND=false;App::externalHWND=nullptr;App::isPhysWindowed=true;
    App::ddInterface=new DDInterface();
    if(App::InitDDInterface()!=DDInterface::RESULT_OK)
        throw std::runtime_error("Native Vulkan display initialization failed");
    App::widgetManager->mImage=App::ddInterface->mScreenImage;
    App::widgetManager->MarkAllDirty();
    App::active=GetFocus()==App::window;
    App::physMinimized=App::minimized=false;
    App::nativeWindowReady=true;
#if _WIN32_WINNT < 0x0602
    if (!RegisterTouchWindow(App::window, 0)) WindowFailure("RegisterTouchWindow");
#endif
    App::RehupFocus();
    App::EnforceCursor();
}

void App::RegisterWindowClasses() {
    App::isWideWindow=sizeof(SexyChar)==sizeof(wchar_t);
    WNDCLASSA windowClass{};
    windowClass.style=CS_DBLCLKS;
#if defined(PVZ_GPU_OPENGL)
    windowClass.style|=CS_OWNDC;
#endif
    windowClass.hIcon=LoadIconA(gHInstance,"IDI_MAIN_ICON");
    windowClass.hInstance=gHInstance;
    windowClass.lpfnWndProc=App::WindowProc;
    windowClass.lpszClassName=MainWindowClass;
    if(!RegisterClassA(&windowClass)) WindowFailure("RegisterClass(pvz_perf)");
    windowClass.style=0;windowClass.hIcon=nullptr;
    windowClass.lpszClassName=HiddenWindowClass;
    if(!RegisterClassA(&windowClass)) WindowFailure("RegisterClass(pvz_perf_hidden)");
    App::hiddenWindow=CreateWindowExA(0,HiddenWindowClass,App::title.c_str(),0,0,0,0,0,
        nullptr,nullptr,gHInstance,nullptr);
    if(!App::hiddenWindow) WindowFailure("CreateWindowEx(pvz_perf_hidden)");
}

void App::PumpWindowEvents() {
    MSG message{};
    // The first peek also services the window during loading and idle periods.
    // Leave time for game updates even if input arrives continuously.
    constexpr int maxMessagesPerPump = 32;
    constexpr DWORD nonMotion = (QS_ALLINPUT | QS_ALLPOSTMESSAGE) & ~QS_MOUSEMOVE;
    for (int count = 0; count < maxMessagesPerPump; ++count) {
        if (!PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) break;
        if(message.message==WM_QUIT) {
            Lawn::Shutdown();
            break;
        }
        if(message.hwnd==App::window &&
            (message.message==WM_MOUSEMOVE || message.message==WM_MOUSELEAVE)) {
            if (message.message == WM_MOUSEMOVE && !TouchPromotedMouse()) {
                App::nativeMouseMotionPending = true;
            }
            if (message.message == WM_MOUSEMOVE && !HIWORD(GetQueueStatus(nonMotion))) break;
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
        if(App::windowMessageError)
            std::rethrow_exception(std::exchange(App::windowMessageError,{}));
    }
    if(App::windowMessageError)
        std::rethrow_exception(std::exchange(App::windowMessageError,{}));
    if(App::shuttingDown || !App::nativeWindowReady) return;
    if(App::nativeTopologyPending) {
        App::UpdateMonitorState();
    }
    {
        App::UpdateHdrDisplay();
    }
    if(App::nativeResizePending && !App::physMinimized && !App::switchingScreenMode) {
        App::UpdateWindowGeometry();
    }
}

HMONITOR App::TargetMonitor() {
    const auto monitor=MonitorFromWindow(App::window,MONITOR_DEFAULTTONEAREST);
    if(!monitor) WindowFailure("MonitorFromWindow");
    return monitor;
}

DEVMODEW App::TargetVideoMode() {
    MONITORINFOEXW info{};
    info.cbSize=sizeof(info);
    if(!GetMonitorInfoW(App::TargetMonitor(),&info)) WindowFailure("GetMonitorInfo");
    DEVMODEW mode{};
    mode.dmSize=sizeof(mode);
    if(!EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode))
        WindowFailure("EnumDisplaySettings");
    return mode;
}

void App::ResizeWindowClient(int width,int height) {
    if(width<=0 || height<=0) throw std::invalid_argument("Invalid window client size");
    if(App::nativeFullscreen) throw std::logic_error("Cannot resize a fullscreen client as a window");
    if (!App::nativeWindowShown) {
        width = nativeStartupViewport.width;
        height = nativeStartupViewport.height;
    }
    width = std::max(width, MinimumClientWidth());
    height = std::max(height, 600);
    RECT rect{0,0,width,height};
    const auto style=DWORD(GetWindowLongPtrW(App::window,GWL_STYLE));
    const auto exStyle=DWORD(GetWindowLongPtrW(App::window,GWL_EXSTYLE));
    if(!NativeWindowsWindowApi::AdjustClientRect(rect,style,exStyle,App::window))
        WindowFailure("AdjustClientRect");
    if(!SetWindowPos(App::window,nullptr,0,0,rect.right-rect.left,rect.bottom-rect.top,
        SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)) WindowFailure("SetWindowPos");
    App::nativeResizePending=true;
}

void App::SetWindowFullscreen(bool fullscreen) {
    if(fullscreen==App::nativeFullscreen) return;
    const auto currentStyle=GetWindowLongPtrW(App::window,GWL_STYLE);
    const auto visibility=currentStyle&WS_VISIBLE;
    if(fullscreen) {
        MONITORINFO info{sizeof(info)};
        if(!GetMonitorInfoW(App::TargetMonitor(),&info)) WindowFailure("GetMonitorInfo");
        if(!GetWindowRect(App::window,&App::nativeSavedWindowRect)) WindowFailure("GetWindowRect");
        App::nativeSavedWindowStyle=currentStyle;
        App::nativeSavedWindowExStyle=GetWindowLongPtrW(App::window,GWL_EXSTYLE);
        SetStyle(App::window,GWL_STYLE,WS_POPUP|WS_CLIPSIBLINGS|WS_CLIPCHILDREN|visibility);
        SetStyle(App::window,GWL_EXSTYLE,WS_EX_APPWINDOW);
        const auto& rect=info.rcMonitor;
        if(!SetWindowPos(App::window,HWND_TOP,rect.left,rect.top,rect.right-rect.left,
            rect.bottom-rect.top,SWP_FRAMECHANGED|SWP_NOACTIVATE)) WindowFailure("SetWindowPos");
    }else{
        SetStyle(App::window,GWL_STYLE,(App::nativeSavedWindowStyle&~LONG_PTR(WS_VISIBLE))|visibility);
        SetStyle(App::window,GWL_EXSTYLE,App::nativeSavedWindowExStyle);
        const auto& rect=App::nativeSavedWindowRect;
        if(!SetWindowPos(App::window,nullptr,rect.left,rect.top,rect.right-rect.left,
            rect.bottom-rect.top,SWP_FRAMECHANGED|SWP_NOZORDER|SWP_NOACTIVATE))
            WindowFailure("SetWindowPos");
    }
    App::nativeFullscreen=fullscreen;
    App::nativeResizePending=true;
    App::hdrTargetPending=true;
}

template<class State>
static void UpdateWindowsHdr(State& state)
{
    if constexpr (BuildConfig::Windows == BuildConfig::WindowsApi::Win10) {
        if (!state.observer || App::shuttingDown || App::physMinimized) return;
        if (App::hdrTargetPending || App::hdrTopologyGeneration != App::nativeMonitorGeneration) {
            state.observer->Rebind(App::TargetMonitor(), App::hdrTopologyGeneration != App::nativeMonitorGeneration);
            App::hdrTopologyGeneration = App::nativeMonitorGeneration;
            App::hdrTargetPending = false;
        }
        if (App::hdrDisplayRevision == state.observer->Revision()) return;
        const auto snapshot = state.observer->Snapshot();
        const auto params = snapshot.display.Params(App::scaleHDRStrength);
        auto& render = *App::ddInterface->mRenderInterface;
        render.Flush();
        render.mRenderer->SetHdrParams(params);
        App::scaleHDRPaperWhite = params.paperWhiteNits;
        App::scaleHDRMaxNits = params.peakNits;
        App::scaleHDRReinhardPaperNits = params.reinhardPaperNits;
        App::hdrDisplayRevision = snapshot.revision;
        App::widgetManager->MarkAllDirty();
    }
}

void App::UpdateHdrDisplay() {
    if constexpr (NativeWindowsWindowApi::HdrOutput) {
        UpdateWindowsHdr(App::nativeHdrState);
    }
}



void App::UpdateMonitorState() {
    if(App::switchingScreenMode) return;
    App::switchingScreenMode=true;
    struct Reset {bool& flag;~Reset(){flag=false;}} reset{App::switchingScreenMode};
    auto& render=*App::ddInterface->mRenderInterface;
    render.Flush();
    if(App::nativeFullscreen) {
        MONITORINFO info{sizeof(info)};
        if(!GetMonitorInfoW(App::TargetMonitor(),&info)) WindowFailure("GetMonitorInfo");
        const auto& rect=info.rcMonitor;
        if(!SetWindowPos(App::window,nullptr,rect.left,rect.top,rect.right-rect.left,
            rect.bottom-rect.top,SWP_NOZORDER|SWP_NOACTIVATE)) WindowFailure("SetWindowPos");
    }
    App::UpdateWindowGeometry();
    App::nativeTopologyPending=false;
    App::widgetManager->MarkAllDirty();
    App::ClearUpdateBacklog(false);
}

void App::UpdateWindowGeometry() {
    App::nativeResizePending=true;
    auto& render=*App::ddInterface->mRenderInterface;
    if(render.mSceneBegun) render.Flush();
    const int prepared=App::ddInterface->PrepareScreenMode(App::window,App::isWindowed);
    if(prepared==DDInterface::RESULT_DEFERRED) return;
    if(prepared!=DDInterface::RESULT_OK)
        throw NativeDisplayError(NativeDisplayOperation::PrepareScreenMode,prepared);
    const int resized=App::ddInterface->ResizePreparedPresent();
    if(resized==DDInterface::RESULT_DEFERRED) return;
    if(resized!=DDInterface::RESULT_OK)
        throw NativeDisplayError(NativeDisplayOperation::ResizePreparedPresent,resized);
    if (!App::nativeFullscreen && !IsZoomed(App::window) && !IsIconic(App::window)) {
        const auto client = ClientRect(App::window);
        App::windowClientWidth = client.right;
        App::windowClientHeight = client.bottom;
    }
    App::nativeResizePending=false;
    App::widgetManager->Resize(App::screenBounds,App::ddInterface->mVisibleGameRect);
    App::widgetManager->MarkAllDirty();
}

void App::ApplyScreenMode(bool windowed,bool force) {
    if(App::switchingScreenMode) return;
    if(App::forceWindowed) windowed=true;
    else if(App::forceFullscreen) windowed=false;
    if(App::isWindowed==windowed && !force) return;
    App::switchingScreenMode=true;
    struct Reset {bool& flag;~Reset(){flag=false;}} reset{App::switchingScreenMode};
    App::ReleaseCursorClip();
    App::widgetManager->CancelMouseDownState();App::ClearKeysDown();
    auto& render=*App::ddInterface->mRenderInterface;
    render.Flush();
    App::SetWindowFullscreen(!windowed);
    App::isWindowed=windowed;App::isPhysWindowed=true;
    App::UpdateWindowGeometry();
    App::UpdateHdrDisplay();
    render.PresentRetainedFrame();
    App::ClearUpdateBacklog(false);
}

POINT App::ReadNativeMousePosition() {
    POINT position{};
    if(!GetCursorPos(&position)) WindowFailure("GetCursorPos");
    if(!ScreenToClient(App::window,&position)) WindowFailure("ScreenToClient");
    return position;
}
void App::SampleNativeMousePosition() {
    if(App::playingDemoBuffer || !App::active || App::physMinimized || App::switchingScreenMode) return;
    if(!App::nativeWindowShown) return;
    if (App::nativeTouchOwnsCursor && !App::nativeMouseMotionPending) return;
    const auto position = App::ReadNativeMousePosition();
    App::nativeMouseMotionPending = false;
    if(App::recordingDemoBuffer && !App::shuttingDown) {
        const int dx=position.x-App::lastDemoMouseX,dy=position.y-App::lastDemoMouseY;
        if(std::abs(dx)<32 && std::abs(dy)<32) {
            if(dx || dy) {
                App::WriteDemoTimingBlock();
                App::demoBuffer.WriteNumBits(1,1);
                App::demoBuffer.WriteNumBits(0,1);
                App::demoBuffer.WriteNumBits(dx,6);
                App::demoBuffer.WriteNumBits(dy,6);
            }
        } else {
            App::WriteDemoTimingBlock();
            App::demoBuffer.WriteNumBits(0,1);
            App::demoBuffer.WriteNumBits(DEMO_MOUSE_POSITION,5);
            App::demoBuffer.WriteNumBits(position.x,12);
            App::demoBuffer.WriteNumBits(position.y,12);
        }
        App::lastDemoMouseX=position.x;App::lastDemoMouseY=position.y;
    }
    {
        App::NativeMouseMove(position.x,position.y);
    }
    // Client WM_SETCURSOR is suppressed; the heartbeat owns native application.
    if(App::nativeWindowShown && (App::mouseIn || GetCapture()==App::window)) {
        ::SetCursor(App::nativeAppliedCursor);
    }
}
void App::NativeMouseMove(double x,double y) {
    if(App::switchingScreenMode) return;
    App::nativeTouchOwnsCursor = false;
    if(App::nativeResizePending && !App::physMinimized) App::UpdateWindowGeometry();
    const auto pos=LogicalMouse(x,y);
    const auto client=ClientRect(App::window);
    const bool inside=x>=0 && y>=0 && x<client.right && y<client.bottom &&
        App::screenBounds.Contains(pos.mX,pos.mY);
    const bool moved=pos.mX!=App::widgetManager->mLastMouseX ||
        pos.mY!=App::widgetManager->mLastMouseY || inside!=App::mouseIn;
    App::mouseIn=inside;
    App::ddInterface->mNextCursorX = pos.mX;
    App::ddInterface->mNextCursorY = pos.mY;
    App::ddInterface->mCursorX = pos.mX;
    App::ddInterface->mCursorY = pos.mY;
    if(inside || App::widgetManager->mDownButtons) App::widgetManager->MouseMove(pos.mX,pos.mY);
    else {App::widgetManager->mLastMouseX=pos.mX;App::widgetManager->mLastMouseY=pos.mY;}
    if(!inside) App::widgetManager->MouseExit(pos.mX,pos.mY);
    App::EnforceCursor();
    if(moved) App::lastUserInputTick=SexyGetTickCount();
}
void App::QueueNativeTouch(unsigned int id, unsigned int flags, double x, double y) {
    if (!App::nativeWindowReady || App::switchingScreenMode) return;
    App::nativeTouchOwnsCursor = true;
    const auto point = LogicalMouse( x, y);
    if ((flags & TOUCHEVENTF_DOWN) && !App::screenBounds.Contains(point.mX, point.mY)) return;
    MSG message{};
    message.hwnd = App::window;
    message.message = NativeTouchMessage;
    message.wParam = WPARAM(id) | (WPARAM(flags) << 32);
    message.lParam = LPARAM(static_cast<unsigned int>(point.mX)) |
        LPARAM(static_cast<unsigned long long>(static_cast<unsigned int>(point.mY)) << 32);
    App::deferredMessages.push_back(message);
    App::nativeTouchOwnsCursor = true;
}
void App::NativeMouseLeave() {
    App::mouseIn=false;
    App::widgetManager->MouseExit(App::widgetManager->mLastMouseX,App::widgetManager->mLastMouseY);
    App::EnforceCursor();
}
void App::NativeMouseButton(int button,bool pressed,double x,double y,double time) {
    if(button<0 || button>2) throw std::invalid_argument("Unknown mouse button");
    if(App::switchingScreenMode) return;
    const unsigned mask=button==0?1u:button==1?2u:4u;
    if(!pressed && !((App::widgetManager->mActualDownButtons|App::widgetManager->mDownButtons)&mask)) return;
    App::NativeMouseMove(x,y);
    if(!App::mouseIn) {
        if(!pressed) {
            const auto pos=LogicalMouse(x,y);
            App::widgetManager->MouseUp(std::clamp(pos.mX,0,App::width-1),
                std::clamp(pos.mY,0,App::height-1),button==1?-1:button==2?3:1);
            App::widgetManager->CancelMouseDownState();
            if(GetCapture()==App::window) ReleaseCapture();
        }
        return;
    }
    const auto pos=LogicalMouse(x,y);
    int count=button==1?-1:button==2?3:1;
    if(pressed) {
        if(button!=2 && time>=App::nativeLastClickTime[button] &&
            time-App::nativeLastClickTime[button]<=GetDoubleClickTime()/1000.0 &&
            std::abs(x-App::nativeLastClickX[button])<=GetSystemMetrics(SM_CXDOUBLECLK)/2.0 &&
            std::abs(y-App::nativeLastClickY[button])<=GetSystemMetrics(SM_CYDOUBLECLK)/2.0) {
            count*=2;App::nativeLastClickTime[button]=-1000;
        }else App::nativeLastClickTime[button]=time;
        App::nativeLastClickX[button]=x;App::nativeLastClickY[button]=y;
        if(App::nativeWindowShown) SetCapture(App::window);
        App::widgetManager->MouseDown(pos.mX,pos.mY,count);
    }else{
        App::widgetManager->MouseUp(pos.mX,pos.mY,count);
        if(!App::widgetManager->mDownButtons && GetCapture()==App::window) ReleaseCapture();
    }
    App::EnforceCursor();
}
void App::NativeMouseWheel(int delta) {
    App::nativeWheelRemainder+=delta/double(WHEEL_DELTA);
    const int steps=int(App::nativeWheelRemainder);
    App::nativeWheelRemainder-=steps;
    if(steps) App::widgetManager->MouseWheel(steps);
}
void App::NativeFocusChanged(bool focused) {
    App::active=focused;
    if(focused) App::hdrTargetPending=true;
    else {
        App::widgetManager->CancelTouches();
        App::widgetManager->CancelMouseDownState();App::nativeLastClickTime.fill(-1000);
        App::ClearKeysDown();App::ReleaseCursorClip();App::NativeMouseLeave();
    }
    App::RehupFocus();
}

void App::EnforceCursor() { App::UpdateNativeCursorSelection(); }
void App::UpdateNativeCursorSelection() {
    if(!App::window) return;
    const int cursor=(App::sehOccurred || !App::mouseIn)?CURSOR_POINTER:App::cursorNum;
    const bool overrideCursor=App::mouseIn && !App::sehOccurred && App::overrideCursor;
    const bool hidden=!overrideCursor && (cursor==CURSOR_NONE || cursor==CURSOR_CUSTOM);
    LPCWSTR resource=reinterpret_cast<LPCWSTR>(IDC_ARROW);
    int index=0;
    if(!overrideCursor) switch(cursor) {
    case CURSOR_HAND:resource=reinterpret_cast<LPCWSTR>(IDC_HAND);index=1;break;
    case CURSOR_TEXT:resource=reinterpret_cast<LPCWSTR>(IDC_IBEAM);index=2;break;
    case CURSOR_DRAGGING:case CURSOR_SIZEALL:resource=reinterpret_cast<LPCWSTR>(IDC_SIZEALL);index=3;break;
    case CURSOR_CIRCLE_SLASH:resource=reinterpret_cast<LPCWSTR>(IDC_NO);index=4;break;
    case CURSOR_SIZEWE:resource=reinterpret_cast<LPCWSTR>(IDC_SIZEWE);index=5;break;
    case CURSOR_SIZENS:resource=reinterpret_cast<LPCWSTR>(IDC_SIZENS);index=6;break;
    case CURSOR_SIZENESW:resource=reinterpret_cast<LPCWSTR>(IDC_SIZENESW);index=7;break;
    case CURSOR_SIZENWSE:resource=reinterpret_cast<LPCWSTR>(IDC_SIZENWSE);index=8;break;
    case CURSOR_WAIT:resource=reinterpret_cast<LPCWSTR>(IDC_WAIT);index=9;break;
    case CURSOR_POINTER:case CURSOR_NONE:case CURSOR_CUSTOM:break;
    default:throw std::invalid_argument("Unknown game cursor");
    }
    HCURSOR selected=App::overrideCursor;
    if(!overrideCursor) {
        if(!App::nativeCursors[index]) {
            App::nativeCursors[index]=LoadCursorW(nullptr,resource);
            if(!App::nativeCursors[index]) WindowFailure("LoadCursor");
        }
        selected=hidden?nullptr:App::nativeCursors[index];
    }else index=-2;
    App::nativeAppliedCursor=selected;App::nativeCursorIndex=index;App::sysCursor=!hidden;
}

void App::DestroyGameWindow() {
    App::nativeWindowReady=false;App::nativeWindowShown=false;
    ResetWindowsHdr(App::nativeHdrState);
    App::gpuContext.reset();
    if(App::window) {
        if(!DestroyWindow(App::window)) WindowFailure("DestroyWindow");
        App::window=nullptr;
    }
    // Both handles are now gone, so a later session can register these classes again.
    if (gHInstance) {
        UnregisterClassA(MainWindowClass, gHInstance);
        UnregisterClassA(HiddenWindowClass, gHInstance);
    }
    App::nativeCursors.fill(nullptr);App::nativeAppliedCursor=nullptr;
}

static INT_PTR CALLBACK MarkerListDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	(void)lParam;
	switch (msg)
	{
		case WM_INITDIALOG:
		{
			HWND aListBox = GetDlgItem(hwnd,100);

			DWORD       dwExtent = 0;
			HDC         hDCListBox;
			HFONT       hFontOld, hFontNew;
			TEXTMETRIC  tm; 
			RECT aRect;
			SIZE aSize;

			hDCListBox = GetDC(aListBox); 
			hFontNew = (HFONT)SendMessage(aListBox, WM_GETFONT, 0, 0); 
			hFontOld = (HFONT)SelectObject(hDCListBox, hFontNew); 
			GetTextMetrics(hDCListBox, (LPTEXTMETRIC)&tm); 
			GetClientRect(hwnd, &aRect);
			MoveWindow(aListBox,10,10,aRect.right-aRect.left-20,aRect.bottom-aRect.top-20,FALSE);
			for (App::DemoMarkerList::iterator anItr = App::demoMarkerList.begin(); anItr != App::demoMarkerList.end(); ++anItr)
			{
				if (anItr->second <= App::updateCount)
					continue;

				const auto aTotalSeconds = FrameCounterMath::RemainingSeconds(App::demoLength, anItr->second, App::frameTime);
				const auto aSeconds = aTotalSeconds%60;
				const auto aMinutes = (aTotalSeconds/60)%60;
				const auto anHours = (aTotalSeconds/3600);

				SexyString aStr = StrFormat(("%s (%02llu:%02llu:%02llu)"), anItr->first.c_str(), static_cast<unsigned long long>(anHours), static_cast<unsigned long long>(aMinutes), static_cast<unsigned long long>(aSeconds));
				GetTextExtentPoint32(hDCListBox, aStr.c_str(), aStr.length(), &aSize);
				dwExtent = std::max (aSize.cx + tm.tmAveCharWidth, (LONG)dwExtent);
				SendMessage(aListBox, LB_SETHORIZONTALEXTENT, dwExtent, 0);
				LRESULT anIndex = SendMessage(aListBox, LB_ADDSTRING, 0, (LPARAM)aStr.c_str());
				SendMessage(aListBox, LB_SETITEMDATA, anIndex, anItr->second);
			}
	
			SelectObject(hDCListBox, hFontOld);
			ReleaseDC(aListBox, hDCListBox); 

			return TRUE;
		}

		case WM_CLOSE:
			EndDialog(hwnd,0);
			return TRUE;

		case WM_COMMAND:
			if (HIWORD(wParam)==LBN_DBLCLK)
			{
				HWND aListBox = GetDlgItem(hwnd,100);

				int anIndex = SendMessage(aListBox,LB_GETCURSEL,0,0);
				if (anIndex >= 0)
				{
					const auto aMarkerData = SendMessage(aListBox,LB_GETITEMDATA,anIndex,0);
					if (aMarkerData == LB_ERR) return TRUE;
					const auto anUpdateTime = static_cast<std::uint32_t>(aMarkerData);
					if (anUpdateTime > App::updateCount)
					{
						App::fastForwardToUpdateNum = anUpdateTime;
						EndDialog(hwnd,0);
					}
				}
				return TRUE;
			}
			break;

	}

	return FALSE;
}


static int ListDemoMarkers()
{
    alignas(DWORD) std::array<std::byte, DemoTools::DialogTemplateCapacity> storage{};
    const auto* dialog = DemoTools::BuildDialogTemplate(
        storage, DemoTools::DialogKind::Markers);
    const INT_PTR result = DialogBoxIndirect(
        gHInstance, dialog, App::window, MarkerListDialogProc);
    App::lastTime = SexyGetTickCount();
    return static_cast<int>(result);
}

static INT_PTR CALLBACK JumpToTimeDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	(void)lParam;
	switch (msg)
	{
		case WM_INITDIALOG:
		{
			HWND anEdit = GetDlgItem(hwnd,100);
			SendMessage(anEdit, EM_SETLIMITTEXT, 499, 0);
			HKEY aGameKey;
			std::string aKeyName = RemoveTrailingSlash("SOFTWARE\\" + App::regKey);
			if (RegOpenKeyExA(HKEY_CURRENT_USER, aKeyName.c_str(), 0, KEY_READ | KEY_WRITE, &aGameKey) == ERROR_SUCCESS)
			{
				char aBuf[1024];
				DWORD aLength = 1000;
				DWORD aType = REG_SZ;
				if (RegQueryValueExA(aGameKey, "DemoJumpTime", 0, &aType, (uchar*) aBuf, &aLength) == ERROR_SUCCESS)
				{
					aBuf[aLength] = 0;
					SetWindowTextA(anEdit,aBuf);
					SendMessage(anEdit,EM_SETSEL,0,-1);
				}
				RegCloseKey(aGameKey);
			}
			return TRUE;
		}
		break;

		case WM_CLOSE:
			EndDialog(hwnd,0);
			return TRUE;

		case WM_COMMAND:
			if (HIWORD(wParam)==BN_CLICKED)
			{
				if (LOWORD(wParam)==IDOK)
				{
					char aBuf[512] = {};
					HWND anEdit = GetDlgItem(hwnd,100);
					GetWindowTextA(anEdit,aBuf,500);
					std::optional<std::uint32_t> aTarget;
					if (GetWindowTextLengthA(anEdit) < 500)
						aTarget = DemoTools::ParseJumpTarget(aBuf, App::demoLength, App::frameTime);
					if (!aTarget) {
						MessageBoxA(hwnd, "Enter non-negative whole-number time components separated by colons (for example 90 or 1:30). The value must fit in 64 bits.",
							"Invalid demo time", MB_OK | MB_ICONWARNING);
						return TRUE;
					}

					HKEY aGameKey;
					std::string aKeyName = RemoveTrailingSlash("SOFTWARE\\" + App::regKey);
					if (RegOpenKeyExA(HKEY_CURRENT_USER, aKeyName.c_str(), 0, KEY_READ | KEY_WRITE, &aGameKey) == ERROR_SUCCESS)
					{
						RegSetValueExA(aGameKey, "DemoJumpTime", 0, REG_SZ, (const BYTE*)aBuf, strlen(aBuf)+1);
						RegCloseKey(aGameKey);
					}

					App::fastForwardToUpdateNum = *aTarget;


				}
					
				EndDialog(hwnd,0);
				return TRUE;
			}
			break;
	}

	return FALSE;
}

static int DemoJumpToTime()
{
    alignas(DWORD) std::array<std::byte, DemoTools::DialogTemplateCapacity> storage{};
    const auto* dialog = DemoTools::BuildDialogTemplate(
        storage, DemoTools::DialogKind::JumpTime);
    const INT_PTR result = DialogBoxIndirect(
        gHInstance, dialog, App::window, JumpToTimeDialogProc);
    App::lastTime = SexyGetTickCount();
    return static_cast<int>(result);
}

static void ToggleDemoSoundVolume()
{
	if (App::musicVolume == 0.0)
		App::SetMusicVolume(App::demoMusicVolume);
	else
	{
		App::demoMusicVolume = App::musicVolume;
		App::SetMusicVolume(0.0);
	}

	if (App::sfxVolume == 0.0)
		App::SetSfxVolume(App::demoSfxVolume);
	else
	{
		App::demoSfxVolume = App::sfxVolume;
		App::SetSfxVolume(0.0);
	}
}

static DWORD gPowerSaveTick = 0;
static bool ScreenSaverWindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &theResult)
{
	static bool gCreated = false;
	static int gMouseMoveCount = 0;
	static int gLastMouseX = 0, gLastMouseY = 0;
	static bool gClosed = false;
	typedef BOOL (WINAPI *VERIFYPWDPROC)(HWND);
	static VERIFYPWDPROC aPasswordFunc = NULL;
	HMODULE aPasswordLib = NULL;

	if (gClosed)
		return false;

	switch (uMsg)
	{
		case WM_CREATE:
		{
			if (gCreated)
				return false;

			gCreated = true;
			POINT aMousePoint;
			GetCursorPos(&aMousePoint);
			gLastMouseX = aMousePoint.x;
			gLastMouseY = aMousePoint.y;

			// Password checking stuff for 95/98/ME
			OSVERSIONINFO aVersion;
			aVersion.dwOSVersionInfoSize = sizeof(aVersion);
			GetVersionEx(&aVersion);
			if (aVersion.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS)
			{
				HKEY hKey;
				if (RegOpenKey(HKEY_CURRENT_USER, REGSTR_PATH_SCREENSAVE ,&hKey) == ERROR_SUCCESS)
				{
					DWORD aCheckPwd = 0;
					DWORD aSize = sizeof(DWORD);
					DWORD aType;
					LONG aResult = RegQueryValueEx(hKey, REGSTR_VALUE_USESCRPASSWORD, NULL, &aType, (PBYTE) &aCheckPwd, &aSize);
					if (aResult==ERROR_SUCCESS && aCheckPwd)
					{
						aPasswordLib = LoadLibrary(TEXT("PASSWORD.CPL"));
						if (aPasswordLib)
						{
							aPasswordFunc = (VERIFYPWDPROC)GetProcAddress(aPasswordLib, "VerifyScreenSavePwd");
							// prevents user from ctrl-alt-deleting the screensaver etc to avoid typing in a password
							int aPrev;
							SystemParametersInfo(SPI_SCREENSAVERRUNNING, TRUE, &aPrev, 0); 
						}

					}
					RegCloseKey(hKey);
				}
			}
			return false;
		}
		break;

		case WM_SYSCOMMAND:
		{
			switch (wParam)
			{
				case SC_CLOSE:
				case SC_SCREENSAVE:
				case SC_NEXTWINDOW:
				case SC_PREVWINDOW:
					theResult = FALSE;
					return true;

				default:
					return false;
			}
		}
		break;

		case WM_MOUSEMOVE:
		{
			int aMouseX = LOWORD(lParam);
			int aMouseY = HIWORD(lParam);
			if (aMouseX!=gLastMouseX || aMouseY!=gLastMouseY)
			{
				gLastMouseX = aMouseX;
				gLastMouseY = aMouseY;
				gMouseMoveCount++;
			}

			if (gMouseMoveCount < 4)
			{
				theResult = 0;
				return true;
			}
		}
		break;

		case WM_NCACTIVATE:
		case WM_ACTIVATE:
		case WM_ACTIVATEAPP:
		{
			if (wParam != FALSE)
				return false;
		}
		break;

		case WM_CLOSE:
		case WM_LBUTTONDOWN:
		case WM_RBUTTONDOWN:
		case WM_MBUTTONDOWN:
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			break;

		default:
			return false;
	}

	if (App::window!=hWnd) // wrong window
		return false;

	if (GetTickCount()-gPowerSaveTick < 1000) // powersave just went on so ignore certain messages that seem to come on certain os's at that time
	{
		switch (uMsg)
		{
			case WM_MOUSEMOVE: 
			case WM_NCACTIVATE:
			case WM_ACTIVATE: 
			case WM_ACTIVATEAPP:
			case WM_CLOSE: 
				return false;
		}
	}

	if (aPasswordFunc && App::sessionOpen && App::initialized) // need to verify password before closing
	{
		App::noDefer = true;							// so the app doesn't draw over the password dialog
	    
		gClosed = true; // prevent this function from doing anything while in the password dialog
		BOOL aPasswordResult = aPasswordFunc(hWnd);
		gClosed = false; // let this functino work again

		if (App::sessionOpen)
		{
			App::noDefer = false;
			App::ClearUpdateBacklog();
		}

		if (!aPasswordResult) // bad password
		{
			// Get new mouse coordinate
			POINT aMousePoint;
			GetCursorPos(&aMousePoint);
			gLastMouseX = aMousePoint.x;
			gLastMouseY = aMousePoint.y;
			gMouseMoveCount = 0;

			return false;
		}


		// can turn this SPI_SCREENSAVERRUNNING off now since screensaver is about to stop
		int aPrev;
		SystemParametersInfo(SPI_SCREENSAVERRUNNING, FALSE, &aPrev, 0); 

		// good password -> close and unload dll
		FreeLibrary(aPasswordLib);
		aPasswordLib = NULL;
		aPasswordFunc = NULL;
	}
	
	// Screen saver should shutdown
	gClosed = true;
	PostMessage(hWnd, WM_CLOSE, 0, 0);

	return false;
}

LRESULT CALLBACK App::WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST && TouchPromotedMouse()) return 0;
	if (uMsg == WM_MOUSEMOVE || uMsg == WM_MOUSELEAVE)
		return 0;
	if (uMsg == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT)
		return TRUE;
	if (App::sessionOpen && App::isScreenSaver)
	{
		LRESULT aResult;
		if (ScreenSaverWindowProc(hWnd,uMsg,wParam,lParam,aResult))
			return aResult;
	}

    // Sizing can run synchronously before CreateWindowEx returns the handle.
    const bool creatingMain = !App::window && uMsg == WM_GETMINMAXINFO;
    if (!App::sessionOpen || (!creatingMain && hWnd != App::window && hWnd != App::hiddenWindow))
        return DefWindowProc(hWnd, uMsg, wParam, lParam);

	try
	{
	if (uMsg == WM_GETMINMAXINFO &&
		!App::nativeFullscreen &&
		(GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_THICKFRAME) &&
		(hWnd == App::window || !App::window))
	{
		RECT border{};
		if (!NativeWindowsWindowApi::AdjustClientRect(border,
			DWORD(GetWindowLongPtrW(hWnd, GWL_STYLE)),
			DWORD(GetWindowLongPtrW(hWnd, GWL_EXSTYLE)), hWnd))
			WindowFailure("AdjustClientRect");
        auto& info = *reinterpret_cast<MINMAXINFO*>(lParam);
        info.ptMinTrackSize = {MinimumClientWidth() + border.right - border.left,
                               600 + border.bottom - border.top};
        return 0;
	}
	if (!App::nativeWindowReady)
		return DefWindowProc(hWnd, uMsg, wParam, lParam);

#if _WIN32_WINNT >= 0x0602
    if (uMsg == WM_POINTERCAPTURECHANGED) {
        App::QueueNativeTouch(GET_POINTERID_WPARAM(wParam), TouchCancel, 0, 0);
        return 0;
    }
    if (uMsg == WM_POINTERDOWN || uMsg == WM_POINTERUPDATE || uMsg == WM_POINTERUP) {
        const auto id = GET_POINTERID_WPARAM(wParam);
        POINTER_INPUT_TYPE type{};
        if (GetPointerType(id, &type) && type == PT_TOUCH) {
            POINTER_TOUCH_INFO points[32]{};
            unsigned int count = 32;
            if (!GetPointerFrameTouchInfo(id, &count, points)) {
                App::QueueNativeTouch(0, TouchCancelAll, 0, 0);
                return 0;
            }
            POINT origin{};
            if (!ClientToScreen(hWnd, &origin)) {
                App::QueueNativeTouch(0, TouchCancelAll, 0, 0);
                return 0;
            }
            for (unsigned int i = 0; i < count; ++i) {
                const auto& info = points[i].pointerInfo;
                unsigned int flags = 0;
                if (info.pointerFlags & POINTER_FLAG_CANCELED) flags = TouchCancel;
                else if (info.pointerFlags & POINTER_FLAG_DOWN) flags = TOUCHEVENTF_DOWN;
                else if (info.pointerFlags & POINTER_FLAG_UP) flags = TOUCHEVENTF_UP;
                else if (info.pointerFlags & POINTER_FLAG_INCONTACT) flags = TOUCHEVENTF_MOVE;
                if (!flags) continue;
                const auto point = info.ptPixelLocation;
                App::QueueNativeTouch(info.pointerId, flags, point.x - origin.x, point.y - origin.y);
            }
            SkipPointerFrameMessages(id);
            return 0;
        }
    }
#else
    if (uMsg == WM_TOUCH) {
        const auto handle = reinterpret_cast<HTOUCHINPUT>(lParam);
        struct CloseTouch { HTOUCHINPUT handle; ~CloseTouch(){CloseTouchInputHandle(handle);} } close{handle};
        TOUCHINPUT points[32]{};
        const unsigned int count = LOWORD(wParam);
        if (count > 32 || !GetTouchInputInfo(handle, count, points, sizeof(TOUCHINPUT))) {
            App::QueueNativeTouch(0, TouchCancelAll, 0, 0);
            return 0;
        }
        POINT origin{};
        if (!ClientToScreen(hWnd, &origin)) return 0;
        for (unsigned int i = 0; i < count; ++i)
            App::QueueNativeTouch(points[i].dwID, points[i].dwFlags,
                points[i].x / 100.0 - origin.x, points[i].y / 100.0 - origin.y);
        return 0;
    }
#endif

	auto deferMessage = [&] {
		MSG message{};
		message.hwnd = hWnd; message.message = uMsg;
		message.wParam = wParam; message.lParam = lParam;
		App::deferredMessages.push_back(message);
	};
	switch (uMsg)
	{
	case WM_KILLFOCUS:
		if (hWnd == App::window)
		{
			App::altEnterDown = false;
			App::active = false;
			App::ReleaseCursorClip();
			deferMessage();
		}
		break;
	case WM_CANCELMODE:
		// DefWindowProc cancels native menu/scroll modes and releases mouse
		// capture. Capture and ClipCursor are independent state machines: the
		// application is still the active fullscreen foreground window here, so
		// cancelling capture must not release its visible-game-area confinement.
        App::widgetManager->CancelTouches();
		break;
	case WM_SETFOCUS:
		if (hWnd == App::window)
		{
			App::active = true;
			App::UpdateCursorClip();
			deferMessage();
		}
		break;
	case WM_CAPTURECHANGED:
		if (reinterpret_cast<HWND>(lParam) != hWnd)
        {
			App::widgetManager->CancelMouseDownState();
        }
		break;
	case WM_DPICHANGED:
		if (!App::nativeFullscreen)
		{
			const auto& rect = *reinterpret_cast<const RECT*>(lParam);
			const auto client = ClientRect(hWnd);
            RECT bounds{0, 0, std::max<LONG>(client.right, MinimumClientWidth()),
                        std::max<LONG>(client.bottom, 600)};
			if (!NativeWindowsWindowApi::AdjustClientRect(bounds,
				DWORD(GetWindowLongPtrW(hWnd, GWL_STYLE)),
				DWORD(GetWindowLongPtrW(hWnd, GWL_EXSTYLE)), hWnd))
				WindowFailure("AdjustClientRect");
			if (!SetWindowPos(hWnd, nullptr, rect.left, rect.top,
				bounds.right - bounds.left, bounds.bottom - bounds.top,
				SWP_NOZORDER | SWP_NOACTIVATE))
				throw std::runtime_error("WM_DPICHANGED SetWindowPos failed");
		}
		App::nativeResizePending = true;
		App::hdrTargetPending = true;
		return 0;

	//  TODO: switch to killfocus/setfocus?
//	case WM_KILLFOCUS:
//	case WM_SETFOCUS:
//	if ((!App::playingDemoBuffer))
//	{
//		if (hWnd == App::window)
//			App::active = uMsg==WM_SETFOCUS;
//	}
//	//Fallthrough

	case WM_TIMER:
		// The timer is only a wake-up plus mouse enter/exit bookkeeping. Handle
		// it synchronously instead of parking it in the
		// deferred queue: a parked timer splits otherwise-consecutive mouse
		// messages and taxes the deferred drain one 10ms tick per message,
		// which turns click bursts into visible stutter.
		if ((!App::noDefer))
			App::ProcessTimerMessage(hWnd);
		return 0;

	case WM_ACTIVATEAPP:
		if ((!App::playingDemoBuffer))
		{
			if (hWnd == App::window)
			{
				App::active = wParam != 0;
				if (wParam == 0)
					App::ReleaseCursorClip();
				else
					App::UpdateCursorClip();
			}
		}
		//Fallthrough	

	case WM_SIZE:
	case WM_MOVE:
	case WM_LBUTTONDOWN:		
	case WM_RBUTTONDOWN:
	case WM_MBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
	case WM_RBUTTONDBLCLK:
	case WM_LBUTTONUP:
	case WM_RBUTTONUP:		
	case WM_MBUTTONUP:		
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
	case WM_KEYUP:
	case WM_SYSKEYUP:
	case WM_CHAR:	
	case WM_CLOSE:
	case WM_MOUSEWHEEL:
	case WM_DISPLAYCHANGE:
	case WM_SYSCOLORCHANGE:
		{


			/*if ((App::noDefer))
			{
				// Check to see if we should be windowed
				WINDOWPLACEMENT aWindowPlacement;
				aWindowPlacement.length = sizeof(aWindowPlacement);
				if (GetWindowPlacement(App::window, &aWindowPlacement))
				{
					if (aWindowPlacement.showCmd == SW_SHOWMINIMIZED)
					{
						App::Redraw(NULL);
					}
				}
			}*/

			if ((!App::noDefer))
			{
				if (hWnd == App::window)
				{
					if (uMsg == WM_SIZE) App::nativeResizePending = true;
					if (uMsg == WM_MOVE) App::hdrTargetPending = true;
					if (uMsg == WM_DISPLAYCHANGE)
					{
						++App::nativeMonitorGeneration;
						App::nativeTopologyPending = true;
						App::hdrTargetPending = true;
					}
				}
				bool keyDown = (uMsg==WM_KEYDOWN) || (uMsg==WM_SYSKEYDOWN);

				if ((keyDown) || (uMsg==WM_KEYUP) || (uMsg == WM_SYSKEYUP))
				{	
					if (wParam == VK_CONTROL)
						App::ctrlDown = keyDown;
					if (wParam == VK_MENU)
						App::altDown = keyDown;
				}

				

				if (App::playingDemoBuffer)
				{
					if (uMsg==WM_CHAR)
					{
						switch (wParam)
						{
						case '+':
							App::updateMultiplier *= 1.5;
							break;
						case '-':
							App::updateMultiplier /= 1.5;
							break;
						case '=':
							App::updateMultiplier = 1;
							break;
						case 'p':
						case 'P':
							App::paused = !App::paused;
							App::ClearUpdateBacklog();
							break;

						case 'n':
						case 'N':
							App::fastForwardToUpdateNum = App::updateCount+1;
							App::fastForwardStep = true;
							break;

						case 'm':
						case 'M':
							App::fastForwardToMarker = true;
							break;

						case 'l':
						case 'L':
							ListDemoMarkers();
							break;

						case 'j':
						case 'J':
							DemoJumpToTime();
							break;

						case 's':
						case 'S':
							ToggleDemoSoundVolume();
							break;

						case '4':
							// Fast foward to 120 seconds before it ends
							App::fastForwardToUpdateNum = FrameCounterMath::BeforeEnd(App::demoLength, 120000 / App::frameTime);
							break;
						case '5':
							// Fast foward to 90 seconds before it ends
							App::fastForwardToUpdateNum = FrameCounterMath::BeforeEnd(App::demoLength, 90000 / App::frameTime);
							break;
						case '6':
							// Fast foward to 60 seconds before it ends
							App::fastForwardToUpdateNum = FrameCounterMath::BeforeEnd(App::demoLength, 60000 / App::frameTime);
							break;
						case '7':
							// Fast foward to 30 seconds before it ends
							App::fastForwardToUpdateNum = FrameCounterMath::BeforeEnd(App::demoLength, 30000 / App::frameTime);
							break;
						case '8':
							// Fast foward to 10 seconds before it ends
							App::fastForwardToUpdateNum = FrameCounterMath::BeforeEnd(App::demoLength, 10000 / App::frameTime);
							break;
						case '9':
							// Fast foward to 5 seconds before it ends
							App::fastForwardToUpdateNum = FrameCounterMath::BeforeEnd(App::demoLength, 5000 / App::frameTime);
							break;
						case '0':						
							// Fast forward to the end
							App::fastForwardToUpdateNum = App::demoLength;
							break;

						}
					}
					else if (uMsg==WM_KEYDOWN)
						App::DebugKeyDown(wParam);
				}

				bool pushMessage = true;

				if (App::deferredMessages.size() > 0)
				{
					// Don't add any more messages after WM_CLOSE
					MSG* aMsg = &App::deferredMessages.back();

					if (aMsg->message == WM_CLOSE)
						pushMessage = false;
					if ((uMsg == WM_TIMER) && (uMsg == aMsg->message))
						pushMessage = false; // Don't need more timer messages


					if (pushMessage && (uMsg==WM_SYSCOLORCHANGE || uMsg==WM_DISPLAYCHANGE)) // kill duplicate SysColorChange() events.
					{
						WindowsMessageList::iterator aMsgListItr = App::deferredMessages.begin();
						while (pushMessage && aMsgListItr != App::deferredMessages.end())
						{
							MSG& aMsg = *aMsgListItr;

							if (aMsg.message == WM_SYSCOLORCHANGE || aMsg.message == WM_DISPLAYCHANGE)
								pushMessage = false;

							++aMsgListItr;
						}
					}
				}

					if (uMsg == WM_SYSKEYDOWN && wParam == VK_RETURN)
					{
						WindowsMessageList::iterator anItr =
							App::deferredMessages.begin();
						while (anItr != App::deferredMessages.end())
						{
							const MSG& aQueuedMsg = *anItr;
							if (aQueuedMsg.message == WM_SYSKEYDOWN &&
								aQueuedMsg.wParam == VK_RETURN)
							{
								// A held Alt+Enter can produce repeated system-key
								// messages before the deferred queue is drained. Keep
								// only the first queued rising edge.
								pushMessage = false;
								break;
							}
							++anItr;
						}
					}


				if (pushMessage)
				{
					MSG msg;
					msg.hwnd = hWnd;
					msg.message = uMsg;
					msg.lParam = lParam;
					msg.wParam = wParam;

					App::deferredMessages.push_back(msg);
				}

				if (uMsg == WM_SIZE)
				{
					App::physMinimized = wParam == SIZE_MINIMIZED;
					if (hWnd == App::window && App::gpuContext)
					{
#if defined(PVZ_GPU_D3D12)
						App::gpuContext->surfaceSuspended = App::physMinimized;
#else
						App::gpuContext->NotifySurfaceSuspended(App::physMinimized);
#endif
					}
					if (App::physMinimized)
						App::ReleaseCursorClip();
				}
					else if (uMsg == WM_SYSKEYDOWN || uMsg == WM_SYSKEYUP)
					{
						// Own the complete Alt+Enter chord. Letting Return/Alt key-up
						// reach DefWindowProc after the mode transaction can re-enter
						// native menu/capture handling and undo the final focus/clip state.
						if (wParam == VK_RETURN || wParam == VK_MENU)
							return 0;
						if (uMsg == WM_SYSKEYDOWN && wParam != VK_F4)
							return 0;
					}

				else if (uMsg == WM_CLOSE)
				{
					App::ReleaseCursorClip();
					
					Lawn::CloseRequestAsync();
					return 0;
				}
			}			
		}
		break;

	case WM_ENABLE:
		{
			App::isDisabled = wParam == 0;
			if (App::isDisabled)
				App::ReleaseCursorClip();
			else
				App::UpdateCursorClip();
		}
		break;

	case WM_QUERYOPEN:
		if (!App::AppCanRestore())
			return 0;
		break;

	case WM_SYSCHAR:
		if (App::IsAltKeyUsed(wParam))
			return 0;
		break;

	case WM_NCLBUTTONDOWN:
		{
//			App::processInTimer = true;
			LRESULT aResult = DefWindowProc(hWnd, uMsg, wParam, lParam);
//			App::processInTimer = false;
			App::ClearUpdateBacklog();
			return aResult;
		}
		break;


	case WM_SYSCOMMAND:
		if (wParam==SC_MONITORPOWER)
		{
			gPowerSaveTick = GetTickCount();
			if (!App::allowMonitorPowersave || !App::loaded)
				return FALSE;
		}
		if (wParam==SC_SCREENSAVE && (!App::loaded || !App::isPhysWindowed))
			return FALSE;

		break;

	case WM_DESTROY:
		{
				App::ReleaseCursorClip();
		}
		break;	
	case WM_ERASEBKGND:
		return TRUE;		
	case WM_ENDSESSION:
		App::ReleaseCursorClip();
		Lawn::Shutdown();
		break;
	case WM_PAINT:
		if ((App::initialized) && (!gInAssert) && (!App::sehOccurred))
		{
			RECT aClientRect;
			GetClientRect(hWnd, &aClientRect);			

			PAINTSTRUCT ps;
			BeginPaint(hWnd, &ps);			
			
			App::widgetManager->MarkAllDirty();


			EndPaint(hWnd, &ps);

			return 0;
		}
		break;
	}

	if (App::notifyGameMessage != 0 &&
		uMsg == App::notifyGameMessage && hWnd == App::window)
	{
		// Oh, we are trying to open another instance of ourselves.
		// Bring up the original window instead
		App::HandleNotifyGameMessage(wParam);
		return 0;
	}

	if (App::isWideWindow)
		return DefWindowProcW(hWnd, uMsg, wParam, lParam);
	else
		return DefWindowProcA(hWnd, uMsg, wParam, lParam);
	}
	catch (...)
	{
		App::windowMessageError = std::current_exception();
		return 0;
	}
}


void App::ProcessTimerMessage(HWND)
{
    // Mouse position and enter/leave are owned by the logical update heartbeat.
    const DWORD now = SexyGetTickCount();
    if (now - App::lastTimerTime > 500) App::lastBigDelayTime = now;
    App::lastTimerTime = now;
}

// Widget actions run after the native pump, outside WindowProc. This retains
// button ordering without re-entering the game from a synchronous OS message.
void App::ProcessMessageNow(UINT uMsg, WPARAM wParam, LPARAM lParam, HWND hWnd)
{
	// WM_CLOSE must always shut the app down, even while a demo buffer is
	// playing (the original deferred path handled it outside the demo guard).
	if (uMsg == WM_CLOSE)
	{
		if ((hWnd == App::window) || (hWnd == App::hiddenWindow))
		{
			// This should short-circuit all demo calls, otherwise we will get
			//  all sorts of weird asserts because we are changing
			//  program flow
			App::manualShutdown = true;

			Lawn::Shutdown();
		}
		return;
	}

	if (App::playingDemoBuffer)
		return;

	switch (uMsg)
    {
    case NativeTouchMessage: {
        const unsigned int flags = static_cast<unsigned int>(wParam >> 32);
        const TouchEvent event{0x100000000ULL | static_cast<unsigned int>(wParam),
            static_cast<int>(static_cast<unsigned int>(lParam)),
            static_cast<int>(static_cast<unsigned long long>(lParam) >> 32)};
        App::nativeTouchOwnsCursor = true;
        App::lastUserInputTick = SexyGetTickCount();
        if (flags & TouchCancelAll) App::widgetManager->CancelTouches();
        else if (flags & TouchCancel) App::widgetManager->TouchCanceled(event);
        else if (flags & TOUCHEVENTF_DOWN) App::widgetManager->TouchBegan(event);
        else if (flags & TOUCHEVENTF_UP) App::widgetManager->TouchEnded(event);
        else if (flags & TOUCHEVENTF_MOVE) App::widgetManager->TouchMoved(event);
        break;
    }
	case WM_KILLFOCUS:
		App::NativeFocusChanged(false);
		break;
	case WM_SETFOCUS:
		App::NativeFocusChanged(true);
		break;
	case WM_MOUSELEAVE:
		App::NativeMouseLeave();
		break;
//  TODO: switch to killfocus/setfocus?
//	case WM_KILLFOCUS:
//	case WM_SETFOCUS:
	case WM_ACTIVATEAPP:
		if ((hWnd == App::window) && (!gInAssert) && (!App::sehOccurred) && (!App::shuttingDown))
		{
			App::NativeFocusChanged(wParam != 0);

			if ((App::active) && (!App::isWindowed))
				App::widgetManager->MarkAllDirty();

		}
		break;
	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_MBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
	case WM_RBUTTONDBLCLK:
	case WM_LBUTTONUP:
	case WM_RBUTTONUP:
	case WM_MBUTTONUP:
		if ((!gInAssert) && (!App::sehOccurred))
		{
			const int x = GET_X_LPARAM(lParam);
			const int y = GET_Y_LPARAM(lParam);
			App::lastUserInputTick = SexyGetTickCount();
			const int button=(uMsg==WM_RBUTTONDOWN || uMsg==WM_RBUTTONUP ||
				uMsg==WM_RBUTTONDBLCLK)?1:(uMsg==WM_MBUTTONDOWN || uMsg==WM_MBUTTONUP)?2:0;
			const bool pressed=uMsg!=WM_LBUTTONUP && uMsg!=WM_RBUTTONUP && uMsg!=WM_MBUTTONUP;
			App::NativeMouseButton(button,pressed,x,y,GetTickCount64()/1000.0);
		}
		break;
	case WM_MOUSEWHEEL:
		App::NativeMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
		break;
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
		App::lastUserInputTick = SexyGetTickCount();

		// Alt+Enter is an application-owned fullscreen toggle.  Route it through
		// the same transaction used by the options checkbox, rather than letting
		// the focused widget interpret the Return key independently.
		if (uMsg == WM_SYSKEYDOWN && wParam == VK_RETURN)
		{
			if (!App::altEnterDown)
			{
				App::altEnterDown = true;
				App::RequestScreenMode(!App::isWindowed);
			}
			break;
		}

		App::DispatchKeyDown(static_cast<int>(wParam));
		break;

	case WM_KEYUP:
	case WM_SYSKEYUP:
		App::lastUserInputTick = SexyGetTickCount();
		if (uMsg == WM_SYSKEYUP && wParam == VK_RETURN)
		{
			App::altEnterDown = false;
			break;
		}
		App::widgetManager->KeyUp((KeyCode) wParam);
		break;
	case WM_CHAR:
		App::lastUserInputTick = SexyGetTickCount();
		if constexpr (sizeof(SexyChar) == 1)
			if (wParam >= 128) break;
		App::widgetManager->KeyChar((SexyChar) wParam);
		break;
	case WM_MOVE:
		{
			if ((hWnd == App::window) && (App::isWindowed))
			{
				WINDOWPLACEMENT aWindowPlacment;
				aWindowPlacment.length = sizeof(aWindowPlacment);

				GetWindowPlacement(hWnd, &aWindowPlacment);
				if ((aWindowPlacment.showCmd == SW_SHOW) ||
					(aWindowPlacment.showCmd == SW_SHOWNORMAL))
				{
					App::preferredX = aWindowPlacment.rcNormalPosition.left;
					App::preferredY = aWindowPlacment.rcNormalPosition.top;
				}
			}
			if (hWnd == App::window && !App::isWindowed)
				App::UpdateCursorClip();
		}
		break;
	case WM_SIZE:
		{
			bool isMinimized = wParam == SIZE_MINIMIZED;

				if ((hWnd == App::window) && (!App::shuttingDown) && (isMinimized != App::minimized))
				{
					App::minimized = isMinimized;

					// We don't want any sounds (or music) playing while its minimized
					if (App::minimized)
					{
						if (App::muteOnLostFocus)
							App::Mute(true);
					}
					else
					{
						if (App::muteOnLostFocus)
							App::Unmute(true);

						App::widgetManager->MarkAllDirty();
					}
				}

				App::RehupFocus();
				if (hWnd == App::window && !isMinimized && !App::isWindowed)
					App::UpdateCursorClip();


		}
		break;
	case WM_TIMER:
		App::ProcessTimerMessage(hWnd);
		break;

	case WM_SYSCOLORCHANGE:
	case WM_DISPLAYCHANGE:
		App::widgetManager->SysColorChangedAll();
		App::widgetManager->MarkAllDirty();
		if (uMsg == WM_DISPLAYCHANGE && !App::isWindowed)
			App::UpdateCursorClip();
		break;
	}

}

// Why did I defer messages?  Oh, incase a dialog comes up such as a crash
//  it won't keep crashing and stuff
bool App::ProcessDeferredMessages(bool singleMessage)
{
	while (App::deferredMessages.size() > 0)
	{
		MSG aMsg = App::deferredMessages.front();
		App::deferredMessages.pop_front();



		UINT uMsg = aMsg.message;
		LPARAM lParam = aMsg.lParam;
		WPARAM wParam = aMsg.wParam;
		HWND hWnd = aMsg.hwnd;

		if ((App::recordingDemoBuffer) && (!App::shuttingDown))
		{
			switch (uMsg)
			{
//  TODO: switch to killfocus/setfocus?
//			case WM_SETFOCUS:
//			case WM_KILLFOCUS:
//				if (hWnd == App::window)
//				{					
//					App::WriteDemoTimingBlock();
//					App::demoBuffer.WriteNumBits(0, 1);
//					App::demoBuffer.WriteNumBits(DEMO_ACTIVATE_APP, 5);
//					App::demoBuffer.WriteNumBits(uMsg==WM_SETFOCUS ? 1 : 0, 1);
//				}
//				break;			
	
			case WM_ACTIVATEAPP:
				if (hWnd == App::window)
				{					
					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_ACTIVATE_APP, 5);
					App::demoBuffer.WriteNumBits((wParam != 0) ? 1 : 0, 1);
				}
				break;			

			case WM_SIZE:
				{
					bool isMinimized = wParam == SIZE_MINIMIZED;

					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_SIZE, 5);
					App::demoBuffer.WriteBoolean(isMinimized);
				}
				break;
			case WM_LBUTTONDOWN:
			case WM_RBUTTONDOWN:
			case WM_MBUTTONDOWN:
			case WM_LBUTTONDBLCLK:
			case WM_RBUTTONDBLCLK:
			case WM_LBUTTONUP:
			case WM_RBUTTONUP:
			case WM_MBUTTONUP:
			case WM_MOUSEMOVE:
				{
					int aCurX = (short) LOWORD(lParam);
					int aCurY = (short) HIWORD(lParam);

					int aDiffX = aCurX - App::lastDemoMouseX;
					int aDiffY = aCurY - App::lastDemoMouseY;

					if ((abs(aCurX - App::lastDemoMouseX) < 32) && (abs(aCurY - App::lastDemoMouseY) < 32))
					{
						if ((aDiffX != 0) || (aDiffY != 0))
						{
							App::WriteDemoTimingBlock();
							App::demoBuffer.WriteNumBits(1, 1);
							App::demoBuffer.WriteNumBits(0, 1);
							App::demoBuffer.WriteNumBits(aDiffX, 6);
							App::demoBuffer.WriteNumBits(aDiffY, 6);
						}						
					}
					else
					{
						App::WriteDemoTimingBlock();
						App::demoBuffer.WriteNumBits(0, 1);
						App::demoBuffer.WriteNumBits(DEMO_MOUSE_POSITION, 5);
						App::demoBuffer.WriteNumBits(aCurX, 12);
						App::demoBuffer.WriteNumBits(aCurY, 12);
					}

					bool down = true;
					int aBtnNum = 0;
					switch (uMsg)
					{
						case WM_LBUTTONDOWN:
							aBtnNum = 1;
							break;
						case WM_RBUTTONDOWN:
							aBtnNum = -1;
							break;
						case WM_MBUTTONDOWN:
							aBtnNum = 3;
							break;
						case WM_LBUTTONDBLCLK:
							aBtnNum = 2;
							break;
						case WM_RBUTTONDBLCLK:
							aBtnNum = -2;
							break;
						case WM_LBUTTONUP:
							aBtnNum = 1;
							down = false;
							break;
						case WM_RBUTTONUP:
							aBtnNum = -1;
							down = false;
							break;
						case WM_MBUTTONUP:
							aBtnNum = 3;
							down = false;
							break;
					}

					if (aBtnNum != 0)
					{
						App::WriteDemoTimingBlock();
						App::demoBuffer.WriteNumBits(1, 1);
						App::demoBuffer.WriteNumBits(1, 1);
						App::demoBuffer.WriteNumBits(down ? 1 : 0, 1);
						App::demoBuffer.WriteNumBits(aBtnNum, 3);
					}

					App::lastDemoMouseX = aCurX;
					App::lastDemoMouseY = aCurY;
				}
				break;
			case WM_MOUSEWHEEL:
				{
					int aZDelta = ((short)HIWORD(wParam)) / 120;

					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_MOUSE_WHEEL, 5);
					App::demoBuffer.WriteNumBits(aZDelta, 8);
				}
				break;
			case WM_KEYDOWN:
			case WM_SYSKEYDOWN:
				{
					KeyCode aKeyCode = (KeyCode) wParam;

					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_KEY_DOWN, 5);
					App::demoBuffer.WriteNumBits(aKeyCode, 8);
				}
				break;
			case WM_KEYUP:	
			case WM_SYSKEYUP:
				{
					KeyCode aKeyCode = (KeyCode) wParam;

					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_KEY_UP, 5);
					App::demoBuffer.WriteNumBits((int) aKeyCode, 8);
				}
				break;
			case WM_CHAR:
				{
					SexyChar aChar = (SexyChar) wParam;

					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_KEY_CHAR, 5);
					App::demoBuffer.WriteNumBits(sizeof(SexyChar) == 2, 1);
					App::demoBuffer.WriteNumBits(aChar, sizeof(SexyChar)*8);
				}				
				break;	
			case WM_CLOSE:
				if ((hWnd == App::window) || (hWnd == App::hiddenWindow))
				{
					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_CLOSE, 5);
				}
				break;
			}

			// int aBufferSize = App::demoBuffer.GetDataLen(); // Why?
		}

		if (!App::playingDemoBuffer || uMsg == WM_CLOSE)
			App::ProcessMessageNow(uMsg, wParam, lParam, hWnd);

		if (singleMessage)
			break;
	}

	return (App::deferredMessages.size() > 0);
}


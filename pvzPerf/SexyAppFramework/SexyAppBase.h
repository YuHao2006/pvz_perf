#pragma once
#include "Common.h"
#include "graphics/RenderResolution.h"
#include "platform/NativeHandles.h"
#include "misc/Rect.h"
#include "graphics/Color.h"
#include "misc/Buffer.h"
#include "misc/CritSect.h"
#include "graphics/SharedImage.h"
#include "graphics/ImageDiagnostics.h"
#include "graphics/GpuBackend.h"
#include "misc/Ratio.h"
#include "misc/FrameTiming.h"
#include <atomic>
#include <functional>
#include <thread>
#include <cstdint>
#include <memory>
#include <array>
#include <exception>
#include <deque>
#if defined(_WIN32)
#include "platform/windows/HdrPolicy.h"
#elif defined(__APPLE__)
#include "platform/macos/MacWindow.h"
#elif !defined(_WIN32)
#include "platform/NativeWindow.h"
#endif

extern HMODULE gDSoundDLL;


namespace ImageLib
{
	class Image;
};

namespace Sexy
{

class WidgetManager;
class DDInterface;
class VulkanHdrDisplayObserver;
class Image;
class Widget;
class SoundManager;
class MusicInterface;
class Dialog;
class _Font;

class ResourceManager;

class WidgetSafeDeleteInfo
{
public:
	int						mUpdateAppDepth;
	Widget*					mWidget;
};


typedef std::vector<WidgetSafeDeleteInfo> WidgetSafeDeleteList;
typedef std::set<Image*> GpuImageSet;
typedef std::map<int, Dialog*> DialogMap;
typedef std::vector<Dialog*> DialogList;
#ifdef _WIN32
typedef std::deque<MSG> WindowsMessageList;
#endif
typedef std::vector<std::string> StringVector;
//typedef std::basic_string<TCHAR> tstring; // string of TCHARs

typedef std::map<std::string, SexyString> StringSexyStringMap;
typedef std::map<std::string, std::string> StringStringMap;
typedef std::map<std::string, std::wstring> StringWStringMap;
typedef std::map<std::string, bool> StringBoolMap;
typedef std::map<std::string, int> StringIntMap;
typedef std::map<std::string, double> StringDoubleMap;
typedef std::map<std::string, StringVector> StringStringVectorMap;

enum
{
	CURSOR_POINTER,
	CURSOR_HAND,
	CURSOR_DRAGGING,
	CURSOR_TEXT,
	CURSOR_CIRCLE_SLASH,
	CURSOR_SIZEALL,
	CURSOR_SIZENESW,
	CURSOR_SIZENS,
	CURSOR_SIZENWSE,
	CURSOR_SIZEWE,	
	CURSOR_WAIT,
	CURSOR_NONE,
	CURSOR_CUSTOM,
	NUM_CURSORS
};

enum
{
	DEMO_MOUSE_POSITION,	
	DEMO_ACTIVATE_APP,
	DEMO_SIZE,
	DEMO_KEY_DOWN,
	DEMO_KEY_UP,
	DEMO_KEY_CHAR,
	DEMO_CLOSE,
	DEMO_MOUSE_ENTER,
	DEMO_MOUSE_EXIT,
	DEMO_LOADING_COMPLETE,
	DEMO_REGISTRY_GETSUBKEYS,
	DEMO_REGISTRY_READ,
	DEMO_REGISTRY_WRITE,
	DEMO_REGISTRY_ERASE,	
	DEMO_FILE_EXISTS,
	DEMO_FILE_READ,
	DEMO_FILE_WRITE,
	DEMO_SYNC,
	DEMO_ASSERT_STRING_EQUAL,
	DEMO_ASSERT_INT_EQUAL,
	DEMO_MOUSE_WHEEL,
	DEMO_HANDLE_COMPLETE,
	DEMO_VIDEO_DATA,
	DEMO_IDLE = 31
};

enum {
	FPS_ShowFPS,
	FPS_ShowCoords,
	Num_FPS_Types
};

enum
{
	UPDATESTATE_MESSAGES,
	UPDATESTATE_PROCESS_1,
	UPDATESTATE_PROCESS_2,
	UPDATESTATE_PROCESS_DONE
};

typedef std::map<HANDLE, int> HandleToIntMap;

namespace App
{
    // One game session can be opened and released repeatedly in this process.
    extern bool sessionOpen;
    extern std::atomic<bool> closeRequested;
    void Initialize();
    void Release();

#ifndef _WIN32
#ifdef __APPLE__
    extern std::unique_ptr<MacWindow> nativeWindow;
#else
    extern std::unique_ptr<NativeWindow> nativeWindow;
#endif
#endif
    extern RenderResolution resolution;
    extern std::unique_ptr<GpuContext> gpuContext;
    extern std::array<HCURSOR, 10> nativeCursors;
    extern int nativeCursorIndex;
    extern HCURSOR nativeAppliedCursor;
    extern bool nativeResizePending;
    extern uint64_t nativeMonitorGeneration;
    extern bool nativeTopologyPending;
    extern bool nativeWindowReady;
    extern bool nativeWindowShown;
    extern int windowClientWidth;
    extern int windowClientHeight;
    extern bool nativeFullscreen;
    extern RECT nativeSavedWindowRect;
    extern LONG_PTR nativeSavedWindowStyle;
    extern LONG_PTR nativeSavedWindowExStyle;
#ifdef _WIN32
    extern NativeWindowsHdrState nativeHdrState;
#endif
    extern uint64_t hdrDisplayRevision;
    extern uint64_t hdrTopologyGeneration;
    extern bool hdrTargetPending;
    extern std::exception_ptr windowMessageError;
    extern std::array<double, 3> nativeLastClickTime;
    extern std::array<double, 3> nativeLastClickX;
    extern std::array<double, 3> nativeLastClickY;
    extern double nativeWheelRemainder;
    extern bool nativeTouchOwnsCursor;
    extern bool nativeMouseMotionPending;
    void QueueNativeTouch(unsigned int id, unsigned int flags, double x, double y);
    void PumpWindowEvents();
    void RequestNativeClose();
    void DrainWindowMessages();
    void RegisterWindowClasses();
    void UpdateWindowGeometry();
    void UpdateMonitorState();
    void UpdateHdrDisplay();
    void ResizeWindowClient(int width, int height);
    void SetWindowFullscreen(bool fullscreen);
#ifdef _WIN32
    NativeMonitorHandle TargetMonitor();
    DEVMODEW TargetVideoMode();
#endif
    void UpdateNativeCursorSelection();
    void MapWindowMouse(double windowX, double windowY, int& sceneX, int& sceneY);
    void NativeMouseMove(double x, double y);
    POINT ReadNativeMousePosition();
    void SampleNativeMousePosition();
    void NativeMouseButton(int button, bool pressed, double x, double y, double time);
    void NativeMouseWheel(int delta);
    void NativeMouseLeave();
    void NativeFocusChanged(bool focused);
    void DestroyGameWindow();
    extern std::string fullCompanyName;
    extern std::string prodName;
    extern SexyString title;
    extern std::string regKey;
    extern std::string changeDirTo;
    extern int preferredX;
    extern int preferredY;
    extern int width;
    extern int height;
    extern int fullscreenBits;
    extern float musicVolume;
    extern double sfxVolume;
    extern float demoMusicVolume;
    extern double demoSfxVolume;
    extern bool noSoundNeeded;
    extern bool cmdLineParsed;
    extern bool allowExtendedChars;
    extern bool onlyAllowOneCopyToRun;
    extern UINT notifyGameMessage;
    extern bool betaValidate;
    extern WidgetManager* widgetManager;
    extern DialogMap dialogMap;
    extern DialogList dialogList;
    extern NativeThreadId primaryThreadId;
    extern std::thread loadingThread;
    extern bool sehOccurred;
    extern std::atomic<bool> shuttingDown;
    extern bool exitToTop;
    extern bool isWindowed;
    extern bool isPhysWindowed;
    extern bool forceFullscreen;
    extern bool forceWindowed;
    extern bool initialized;
    extern NativeWindowHandle window;
    extern NativeWindowHandle hiddenWindow;
    extern bool useExternalHWND;
    extern NativeWindowHandle externalHWND;
    extern bool isScreenSaver;
    extern bool allowMonitorPowersave;
#ifdef _WIN32
    extern WindowsMessageList deferredMessages;
#elif defined(__APPLE__)
    extern std::deque<MacWindowEvent> deferredMessages;
#else
    extern std::deque<NativeWindowEvent> deferredMessages;
#endif
    extern bool noDefer;
    extern bool tabletPC;
    extern DDInterface* ddInterface;
    extern MusicInterface* musicInterface;
    extern bool readFromRegistry;
    extern std::string productVersion;
    extern HCURSOR overrideCursor; // Borrowed shared/native cursor; not owned by the game.
    extern DWORD lastTimerTime;
    extern DWORD lastBigDelayTime;
    extern bool muteOnLostFocus;
    extern SharedImageMap sharedImageMap;
    extern std::atomic<bool> cleanupSharedImages;
    extern int nonDrawCount;
    extern int frameTime;
    extern FrameTiming frameTiming;
    extern bool autoDetectFrameRate;
    extern bool unlockAllLevels; // Menu-only unlock override; never modifies profile progress.
    extern bool landscapeUI; // settings.json preference; keep on mobile fallback.
    extern bool landscapeUIActive; // Resolved at startup and when the player changes the layout.
    extern bool hasPendingDraw;
    extern unsigned long long pendingUpdatesAccNs;
    extern unsigned long long updateFTimeAccNs;
    extern unsigned long long framePacingPhaseNs; // Wall-clock overshoot of the presentation interval.
    extern unsigned long long simulationPhaseNs; // Already simulated part of the next logical interval.
    extern FrameDeadline::TimePoint lastTimeCheck;
    extern DWORD lastTime;
    extern DWORD lastUserInputTick;
    extern std::uint32_t drawCount;
    extern std::uint32_t updateCount;
    extern std::int64_t applicationTimeNs; // Monotonic logical app clock; continues through board pauses.
    extern int updateAppState;
    extern double updateMultiplier;
    extern bool paused;
    extern std::uint32_t fastForwardToUpdateNum;
    extern bool fastForwardToMarker;
    extern bool fastForwardStep;
    extern int cursorNum;
    extern SoundManager* soundManager;
    extern bool mouseIn;
    extern bool active;
    extern bool minimized;
    extern bool physMinimized;
    extern bool isDisabled;
    extern bool hasFocus;
    extern bool showFPS;
    extern bool autoStartLoadingThread;
    extern std::atomic<bool> loadingThreadStarted;
    extern std::atomic<bool> loadingThreadCompleted;
    extern bool loaded;
    extern bool yieldMainThread;
    extern std::atomic<bool> loadingFailed;
    extern bool sysCursor;
    extern bool customCursorsEnabled;
    extern bool isWideWindow;
    extern std::atomic<int> numLoadingThreadTasks;
    extern std::atomic<int> completedLoadingThreadTasks;
    // For recording/playback of program control
    extern bool recordingDemoBuffer;
    extern bool playingDemoBuffer;
    extern bool manualShutdown;
    extern Buffer demoBuffer;
    extern std::uint32_t demoLength;
    extern int lastDemoMouseX;
    extern int lastDemoMouseY;
    extern std::uint32_t lastDemoUpdateCnt;
    extern bool demoNeedsCommand;
    extern bool demoIsShortCmd;
    extern int demoCmdNum;
    typedef std::pair<std::string, std::uint32_t> DemoMarker;
    typedef std::vector<DemoMarker> DemoMarkerList;
    extern DemoMarkerList demoMarkerList;
    extern bool debugKeysEnabled;
    extern bool ctrlDown;
    extern bool altDown;
    extern bool altEnterDown;
    extern bool switchingScreenMode;
    extern Rect screenBounds;
    // Optional source-art bounds for horizontal framing; zero width means centered.
    // scale.json 顶级 HDR 对象：启用时交换链切 HDR10/PQ（运行时不可切换，
    // 仅启动时应用一次；请求后若显示器/Windows/交换链不满足则立即失败）。
    // 唯一暴露项 = strength（AutoHDRStrength 同义，默认 1）。亮度锚
    // 不暴露、不回写：paperWhite/maxTV/reinhardPaper 全部来自显示器
    // 运行时探测（微软 AutoHDR 同源，启动读一次，不轮询）。
    // 渲染为 AutoHDR 复刻（dxgi.dll Sdr2HdrData 反汇编重建）；无饱和度
    // 参数（Windows 校准色度矩阵已作用于全部内容）。
    extern bool scaleHDREnabled;
    extern float scaleHDRPaperWhite; // nits ↔ PaperWhiteNits
    extern float scaleHDRMaxNits; // nits ↔ MaxTVNits（私有查询/面板元数据）
    extern float scaleHDRReinhardPaperNits; // nits ↔ ReinhardPaperWhiteNits（SDR 白公式）
    extern float scaleHDRStrength; // ↔ AutoHDRStrength（唯一可调）
    extern ResourceManager* resourceManager;
    void RehupFocus();
    void ClearKeysDown();
    void ApplyScreenMode();
    void ApplyScreenMode(bool wantWindowed);
    void ApplyScreenMode(bool wantWindowed, bool force);
    bool ProcessDeferredMessages(bool singleMessage);
#if defined(__APPLE__)
    void ProcessMacWindowEvent(const MacWindowEvent& event);
#elif !defined(_WIN32)
    void ProcessNativeWindowEvent(const NativeWindowEvent& event);
#endif
#ifdef _WIN32
    void ProcessTimerMessage(NativeWindowHandle hWnd);
    void ProcessMessageNow(UINT uMsg, WPARAM wParam, LPARAM lParam, NativeWindowHandle hWnd);
#endif
    void UpdateFTimeAcc();
    bool Process(bool allowSleep = true);
    void UpdateFrames();
    bool DoUpdateFrames();
    void DoUpdateFramesF(float theFrac);
    void MakeWindow();
    void EnforceCursor();
    // Loading thread methods
    void LoadingThreadProcStub();
    void WaitForLoadingThread();
    void ProcessSafeDeleteList();
    void DoExit(int theCode);
    bool DeferImageDiagnostics(unsigned request);
    void ProcessPendingImageDiagnostics();
    std::optional<std::vector<ImageDiagnosticRecord>> CaptureImageDiagnostics(bool includePixels);
    void TakeScreenshot();
    void DumpProgramInfo();
    void ShowMemoryUsage();
    // Registry helpers
    bool RegistryRead(const std::string& theValueName, unsigned int* theType, uchar* theValue, unsigned int* theLength);
#ifdef _WIN32
    bool RegistryReadKey(const std::string& theValueName, unsigned int* theType, uchar* theValue, unsigned int* theLength, HKEY theMainKey = HKEY_CURRENT_USER);
#endif
    bool RegistryWrite(const std::string& theValueName, unsigned int theType, const uchar* theValue, unsigned int theLength);
    // Demo recording helpers
    void ProcessDemo();
    // Common overrides:
    MusicInterface* CreateMusicInterface();
    void WriteToRegistry();
    void ReadFromRegistry();
    void DetectTargetFrameRate();
    // Public methods
    void BeginPopup();
    void EndPopup();
    int MsgBox(const std::string &theText, const std::string &theTitle = "Message", int theFlags = MB_OK);
    int MsgBox(const std::wstring &theText, const std::wstring &theTitle = L"Message", int theFlags = MB_OK);
    void Popup(const std::string& theString);
    void Popup(const std::wstring& theString);
    void LogScreenSaverError(const std::string &theError);
    void SafeDeleteWidget(Widget* theWidget);
    std::string GetProductVersion(const std::string& thePath);
    void SEHOccured();
    std::string GetGameSEHInfo();
    void UpdateCursorClip();
    void ReleaseCursorClip();
    void Shutdown();
    void DoParseCmdLine();
    void ParseCmdLine(const std::string& theCmdLine);
    void HandleCmdLineParam(const std::string& theParamName, const std::string& theParamValue);
    void HandleNotifyGameMessage(int theType);
    void HandleGameAlreadyRunning();
    void Start();
    void Load();
    void PlayPannedSample(int theSoundNum, int thePan);
    bool IsMuted();
    void SetMusicVolume(float theVolume);
    void SetSfxVolume(double theVolume);
    void Mute(bool autoMute = false);
    void Unmute(bool autoMute = false);
    void StartLoadingThread();
    void RethrowLoadingThreadError();
    double GetLoadingThreadProgress();
    void CopyToClipboard(const std::string& theString);
    std::string GetClipboard();
    void SetCursor(int theCursorNum);
    void EnableCustomCursors(bool enabled);
    [[nodiscard("caller owns the returned Image")]]
    Image* GetImage(const std::string& theFileName, bool commitBits = true,
    bool lookForAlphaImage = false);
    SharedImageRef SetSharedImage(const std::string& theFileName, unsigned theVariant, Image* theImage, bool* isNew);
    SharedImageRef GetSharedImage(const std::string& theFileName, unsigned theVariant = 0, bool* isNew = NULL);
    // The initializer runs only for a new image, before it becomes visible to
    // cache hits. Existing callers retain their serial hit/reconfiguration rules.
    SharedImageRef GetPreparedSharedImage(const std::string& file, unsigned variant,
    bool* isNew, const std::function<void(Image*)>& prepare, bool lookForAlphaImage = false);
    SharedImageRef LoadSharedImage(const std::string& file, unsigned variant,
    bool* isNew, const std::function<Image*()>& load);
    void CleanSharedImages();
    void SetCursorImage(int theCursorNum, Image* theImage);
    [[nodiscard("caller owns the returned Image")]]
    Image* CreateColorizedImage(Image* theImage, const Color& theColor);
    [[nodiscard("caller owns the returned Image")]]
    Image* CopyImage(Image* theImage, const Rect& theRect);
    [[nodiscard("caller owns the returned Image")]]
    Image* CopyImage(Image* theImage);
    void AddGpuImage(Image* image);
    void RemoveGpuImage(Image* image);
    void Remove3DData(Image* theMemoryImage);
    // The sole user-facing display request. Input and UI callers provide only
    // the desired logical mode and scale policy; transaction details remain
    // internal so every source receives the same completion semantics.
    void RequestScreenMode(bool wantWindowed);
    void SetAlphaDisabled(bool isDisabled);
    Dialog* OpenDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
    Dialog* GetDialog(int theDialogId);
    void AddDialog(int theDialogId, Dialog* theDialog);
    void AddDialog(Dialog* theDialog);
    bool RemoveDialog(int theDialogId, bool removeWidget, bool deleteWidget);
    bool RemoveDialog(int theDialogId);
    bool RemoveDialog(Dialog* theDialog);
    int GetDialogCount();
    bool IsAltKeyUsed(WPARAM wParam);
    void DispatchKeyDown(int theKey);
    bool DebugKeyDown(int theKey);
    //	bool			DebugKeyDownAsync(int theKey, bool ctrlDown, bool altDown);
    void DemoSyncRefreshRate();
    //	bool			CheckSignature(const Buffer& theBuffer, const std::string& theFileName);
    bool DrawDirtyStuff();
    void Redraw(Rect* theClipRect);
    // Resource access methods
    void ShowResourceError(bool doExit = false);
    // Demo access methods
    bool PrepareDemoCommand(bool required);
    void RequireDemoCommand(int expected);
    void WriteDemoTimingBlock();
    void WriteDemoBuffer();
    void ArmDemoFlushAtExit(); // -record 时挂 atexit 落盘（析构路径不保证执行）
    bool ReadDemoBuffer(std::string &theError); //UNICODE
    void DemoSyncBuffer(Buffer* theBuffer);
    void DemoSyncString(std::string* theString);
    void DemoSyncInt(int* theInt);
    void DemoSyncBool(bool* theBool);
    void DemoAssertStringEqual(const std::string& theString);
    void DemoAssertIntEqual(int theInt);
    void DemoAddMarker(const std::string& theString);
    void DemoRegisterHandle(HANDLE theHandle);
    void DemoWaitForHandle(HANDLE theHandle);
    bool DemoCheckHandle(HANDLE theHandle);
    // Registry access methods
    bool RegistryGetSubKeys(const std::string& theKeyName, StringVector* theSubKeys);
    bool RegistryReadString(const std::string& theValueName, std::string* theString);
    bool RegistryReadInteger(const std::string& theValueName, int* theValue);
    bool RegistryReadBoolean(const std::string& theValueName, bool* theValue);
    bool RegistryReadData(const std::string& theValueName, uchar* theValue, unsigned int* theLength);
    bool RegistryWriteString(const std::string& theValueName, const std::string& theString);
    bool RegistryWriteInteger(const std::string& theValueName, int theValue);
    bool RegistryWriteBoolean(const std::string& theValueName, bool theValue);
    bool RegistryWriteData(const std::string& theValueName, const uchar* theValue, unsigned int theLength);
    bool RegistryEraseKey(const SexyString& theKeyName);
    void RegistryEraseValue(const SexyString& theValueName);
    // File access methods
    bool WriteBufferToFile(const std::string& theFileName, const Buffer* theBuffer);
    bool ReadBufferFromFile(const std::string& theFileName, Buffer* theBuffer, bool dontWriteToDemo = false); //UNICODE
    bool WriteBytesToFile(const std::string& theFileName, const void *theData, unsigned int theDataLen);
    bool FileExists(const std::string& theFileName);
    bool EraseFile(const std::string& theFileName);
    // Misc methods
    void DoMainLoop();
    bool UpdateAppStep(bool* updated);
    bool UpdateApp();
    int InitDDInterface();
    void LoadHdrConfig();
    void ResolveHDRAutoParams();
    void InitializeNativePresentation();
    void ClearUpdateBacklog(bool relaxForASecond = false);
    bool AppCanRestore();
#ifdef _WIN32
    LRESULT CALLBACK WindowProc(NativeWindowHandle hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
#endif
}
}

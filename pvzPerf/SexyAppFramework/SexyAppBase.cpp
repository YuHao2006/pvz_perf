#include "graphics/GpuBackend.h"
#include "LawnApp.h"
#include <stdexcept>
#include <charconv>
#include "platform/ApplicationHost.h"
#include "platform/SaveFileWriter.h"
#include "SexyAppBase.h"
#include "misc/FloatingPointMode.h"
#include <optional>
#include "misc/SEHCatcher.h"
#include <cstring>
#include <cstdlib>
#include "widget/WidgetManager.h"
#include "widget/Widget.h"
#include "misc/Debug.h"
#include "misc/KeyCodes.h"
#include "misc/FrameCounterMath.h"
#include "misc/DemoJumpTime.h"
#include "misc/DemoFileReader.h"
#include "misc/DemoReplayDispatch.h"
#include <array>
#include "misc/StableTime.h"
#include "JsonDoc.h"
#include "graphics/DDInterface.h"
#include "graphics/RenderInterface.h"
#include "graphics/Image.h"
#include "graphics/Font.h"
#include "graphics/Image.h"
#include "widget/Dialog.h"
#include "imagelib/ImageLib.h"
#include "graphics/ImageDiagnostics.h"
#include <filesystem>
#include "platform/Audio.h"
#if defined(__APPLE__)
#include "platform/macos/MacWindow.h"
#elif !defined(_WIN32)
#include "platform/NativeWindow.h"
#endif
#include "misc/Rect.h"
#include "misc/PerfTimer.h"
#include "Sexy.TodLib/TodDebug.h"
#include "misc/MTRand.h"
#include "misc/ModVal.h"
#include "Common.h"
#ifdef _WIN32
#include <process.h>
#include <direct.h>
#include <regstr.h>
#include <shlobj.h>
#else
#include <unistd.h>
#include "platform/ErrorDialog.h"
#ifdef __APPLE__
#include "platform/macos/MacSystem.h"
#endif
#include <fcntl.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <spawn.h>
#include <signal.h>
extern char** environ;
#endif
#include <cerrno>
#include <cctype>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <memory>
#include <filesystem>
#include <time.h>
#include <math.h>
#include <cstdlib>
#include "misc/ResourceManager.h"
#include "sound/BassMusicInterface.h"
#include "misc/AutoCrit.h"
#include <optional>
#include <future>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <charconv>
#include "misc/Debug.h"
#include "paklib/PakInterface.h"
#include <string>

#include "sound/DummyMusicInterface.h"

#include "misc/memmgr.h"
#if defined(__ANDROID__)
#include <android/log.h>
#endif

using namespace Sexy;

#if defined(PVZ_TEST_SCHEDULER)
namespace SchedulerProbe {
    extern bool active;
    bool Update();
    bool Draw();
}
#elif defined(PVZ_TEST_DIALOG_PUMP)
extern std::function<bool(bool*)> fixtureNestedPump;
#endif

namespace
{
// Groups of 80-byte data
const char DYNAMIC_DATA_BLOCK[400] =
	"DYN00000PACPOPPOPCAPPACPOPPOPCAPBUILDINFOMARKERPACPOPPOPCAPPACPOPPOPCAPXXXXXXXXX"
	"00000000PACPOPPOPCAPPACPOPPOPCAPBUILDINFOMARKERPACPOPPOPCAPPACPOPPOPCAPXXXXXXXXX";

const char* BUILD_INFO_MARKER		= DYNAMIC_DATA_BLOCK + 80;

int BuildNumber()
{
    char digits[9]{};
    std::memcpy(digits, BUILD_INFO_MARKER, 8);
    return std::atoi(digits);
}

std::string BuildDate()
{
    return BuildNumber() ? BUILD_INFO_MARKER + 8 : "";
}
}

namespace
{
#if defined(__linux__) && !defined(__ANDROID__)
std::string TransferClipboard(const std::string* input)
{
	// Native selection owners must outlive the caller; xclip/wl-copy provide
	// that lifetime. Arguments are fixed and user text only travels over stdin.
#if defined(SEXY_WINDOW_WAYLAND)
	static constexpr const char* copyArgs[] = {"wl-copy", "--type", "text/plain;charset=utf-8", nullptr};
	static constexpr const char* pasteArgs[] = {"wl-paste", "--no-newline", "--type", "text", nullptr};
#else
	static constexpr const char* copyArgs[] = {"xclip", "-selection", "clipboard", "-in", nullptr};
	static constexpr const char* pasteArgs[] = {"xclip", "-selection", "clipboard", "-out", nullptr};

	int endpoints[2];
	if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, endpoints) != 0)
		throw std::runtime_error("Cannot create native clipboard transport");
	struct Endpoints {
		int parent, child;
		~Endpoints() { if (parent >= 0) close(parent); if (child >= 0) close(child); }
	} sockets{endpoints[0], endpoints[1]};
	for (int* descriptor : {&sockets.parent, &sockets.child})
	{
		if (*descriptor >= 3) continue;
		const int duplicate = fcntl(*descriptor, F_DUPFD_CLOEXEC, 3);
		if (duplicate < 0) throw std::runtime_error("Cannot reserve native clipboard descriptor");
		close(*descriptor);
		*descriptor = duplicate;
	}
	posix_spawn_file_actions_t actions;
	int status = posix_spawn_file_actions_init(&actions);
	if (status) throw std::runtime_error("Cannot initialize native clipboard process actions");
	struct Actions {
		posix_spawn_file_actions_t& value;
		~Actions() { posix_spawn_file_actions_destroy(&value); }
	} actionLifetime{actions};
	status = posix_spawn_file_actions_adddup2(&actions, sockets.child,
		input ? STDIN_FILENO : STDOUT_FILENO);
	if (!status) status = posix_spawn_file_actions_addclose(&actions, sockets.parent);
	if (!status) status = posix_spawn_file_actions_addclose(&actions, sockets.child);
	if (status) throw std::runtime_error("Cannot configure native clipboard process");
	const auto args = input ? copyArgs : pasteArgs;
	pid_t process;
	status = posix_spawnp(&process, args[0], &actions, nullptr,
		const_cast<char* const*>(args), environ);
	if (status)
		throw std::runtime_error(std::string("Native clipboard requires ") + args[0] +
			": " + std::strerror(status));
	close(sockets.child);
	sockets.child = -1;
	struct Process {
		pid_t id;
		~Process() {
			if (id > 0) {
				kill(id, SIGTERM);
				while (waitpid(id, nullptr, 0) < 0 && errno == EINTR) {}
			}
		}
	} child{process};
	std::string output;
	if (input)
	{
		size_t written = 0;
		while (written < input->size())
		{
			const auto count = send(sockets.parent, input->data() + written,
				input->size() - written, MSG_NOSIGNAL);
			if (count < 0 && errno == EINTR) continue;
			if (count <= 0) throw std::runtime_error("Native clipboard copy failed");
			written += static_cast<size_t>(count);
		}
		shutdown(sockets.parent, SHUT_WR);
	}
	else
	{
		char buffer[4096];
		for (;;)
		{
			const auto count = read(sockets.parent, buffer, sizeof(buffer));
			if (count < 0 && errno == EINTR) continue;
			if (count < 0) throw std::runtime_error("Native clipboard paste failed");
			if (!count) break;
			output.append(buffer, static_cast<size_t>(count));
		}
	}
	int result = 0;
	while (waitpid(process, &result, 0) < 0)
		if (errno != EINTR) throw std::runtime_error("Cannot wait for native clipboard transfer");
	child.id = -1;
	if (!WIFEXITED(result) || WEXITSTATUS(result) != 0)
		throw std::runtime_error(std::string("Native clipboard transfer failed: ") + args[0]);
	return output;
}
#endif
#endif
unsigned int RuntimeTick()
{
#ifdef _WIN32
	return GetTickCount();
#else
	return SexyGetTickCount();
#endif
}
std::string SettingsPath()
{
#ifdef _WIN32
	if (const char* path = std::getenv("PVZ_SETTINGS_FILE"); path && *path) return path;
	return App::sessionOpen && !App::changeDirTo.empty()
		? AddTrailingSlash(App::changeDirTo, true) + "settings.json"
		: "settings.json";
#else
	static const std::string path = [] {
		if (const char* overridePath = std::getenv("PVZ_SETTINGS_FILE"); overridePath && *overridePath)
			return std::filesystem::absolute(overridePath).lexically_normal().string();
		return GetAppDataFolder() + "settings.json";
	}();
	return path;
#endif
}

#ifdef _WIN32
bool GetFullscreenMonitorRect(HWND theWindow, RECT& outRect)
{
	HMONITOR aMonitor = MonitorFromWindow(
		theWindow,
		MONITOR_DEFAULTTONEAREST);
	MONITORINFO aInfo;
	ZeroMemory(&aInfo, sizeof(aInfo));
	aInfo.cbSize = sizeof(aInfo);
	if (aMonitor != NULL && GetMonitorInfo(aMonitor, &aInfo))
	{
		outRect = aInfo.rcMonitor;
		return outRect.right > outRect.left && outRect.bottom > outRect.top;
	}

	outRect.left = 0;
	outRect.top = 0;
	outRect.right = GetSystemMetrics(SM_CXSCREEN);
	outRect.bottom = GetSystemMetrics(SM_CYSCREEN);
	return outRect.right > outRect.left && outRect.bottom > outRect.top;
}
#endif
}

namespace
{
const int DEMO_FILE_ID = 0x42BEEF78;
const int DEMO_VERSION = 2;
}  // namespace

namespace Sexy::App
{
    bool sessionOpen{};
    std::atomic<bool> closeRequested{};
#ifndef _WIN32
#ifdef __APPLE__
    std::unique_ptr<MacWindow> nativeWindow{};
#else
    std::unique_ptr<NativeWindow> nativeWindow{};
#endif
    static int instanceLockFd = -1;
#endif
    RenderResolution resolution{};
    std::unique_ptr<GpuContext> gpuContext{};
    std::array<HCURSOR, 10> nativeCursors{};
    int nativeCursorIndex = -1;
    HCURSOR nativeAppliedCursor = nullptr;
    bool nativeResizePending = false;
    uint64_t nativeMonitorGeneration = 0;
    bool nativeTopologyPending = false;
    bool nativeWindowReady = false;
    bool nativeWindowShown = false;
    int windowClientWidth = 0;
    int windowClientHeight = 0;
    bool nativeFullscreen = false;
    RECT nativeSavedWindowRect{};
    LONG_PTR nativeSavedWindowStyle = 0;
    LONG_PTR nativeSavedWindowExStyle = 0;
#ifdef _WIN32
    NativeWindowsHdrState nativeHdrState{};
#endif
    uint64_t hdrDisplayRevision = 0;
    uint64_t hdrTopologyGeneration = 0;
    bool hdrTargetPending=false;
    std::exception_ptr windowMessageError{};
    std::array<double, 3> nativeLastClickTime{-1000,-1000,-1000};
    std::array<double, 3> nativeLastClickX{};
    std::array<double, 3> nativeLastClickY{};
    double nativeWheelRemainder = 0;
    bool nativeTouchOwnsCursor = false;
    bool nativeMouseMotionPending = false;
#ifdef _WIN32
#endif
    static unsigned int randSeed{};
    std::string fullCompanyName{};
    std::string prodName{};
    SexyString title{};
    std::string regKey{};
    std::string changeDirTo{};
    static double relaxUpdateBacklogCount{};
    int preferredX{};
    int preferredY{};
    int width{};
    int height{};
    int fullscreenBits{};
    float musicVolume{};
    double sfxVolume{};
    float demoMusicVolume{};
    double demoSfxVolume{};
    bool noSoundNeeded{};
    bool cmdLineParsed{};
    bool allowExtendedChars{};
    static HANDLE mutex{};
    bool onlyAllowOneCopyToRun{};
    UINT notifyGameMessage{};
    bool betaValidate{};
    WidgetManager* widgetManager{};
    DialogMap dialogMap{};
    DialogList dialogList{};
    NativeThreadId primaryThreadId{};
    std::thread loadingThread{};
    bool sehOccurred{};
    std::atomic<bool> shuttingDown{};
    bool exitToTop{};
    bool isWindowed{};
    bool isPhysWindowed{};
    bool forceFullscreen{};
    bool forceWindowed{};
    bool initialized{};
    static DWORD timeLoaded{};
    NativeWindowHandle window{};
    NativeWindowHandle hiddenWindow{};
    bool useExternalHWND{};
    NativeWindowHandle externalHWND{};
    bool isScreenSaver{};
    bool allowMonitorPowersave{};
#ifdef _WIN32
    WindowsMessageList deferredMessages{};
#elif defined(__APPLE__)
    std::deque<MacWindowEvent> deferredMessages{};
#else
    std::deque<NativeWindowEvent> deferredMessages{};
#endif
    bool noDefer{};
    bool tabletPC{};
    DDInterface* ddInterface{};
    static bool alphaDisabled{};
    MusicInterface* musicInterface{};
    bool readFromRegistry{};
    std::string productVersion{};
    static Image* cursorImages[NUM_CURSORS]{};
    HCURSOR overrideCursor{};
    DWORD lastTimerTime{};
    DWORD lastBigDelayTime{};
    static int muteCount{};
    static int autoMuteCount{};
    static bool demoMute{};
    bool muteOnLostFocus{};
    static GpuImageSet gpuImageSet{};
    SharedImageMap sharedImageMap{};
    std::atomic<bool> cleanupSharedImages{};
    int nonDrawCount{};
    int frameTime{};
    FrameTiming frameTiming{};
    bool autoDetectFrameRate = true;
    bool unlockAllLevels = false;
    bool landscapeUI = false;
    bool landscapeUIActive = false;
    static bool isDrawing{};
    static bool redrawInProgress{};
    static bool lastDrawWasEmpty{};
    bool hasPendingDraw{};
    unsigned long long pendingUpdatesAccNs{};
    unsigned long long updateFTimeAccNs{};
    unsigned long long framePacingPhaseNs = 0;
    unsigned long long simulationPhaseNs = 0;
    FrameDeadline::TimePoint lastTimeCheck{};
    DWORD lastTime{};
    DWORD lastUserInputTick{};
    std::uint32_t drawCount{};
    std::uint32_t updateCount{};
    std::int64_t applicationTimeNs = 0;
    int updateAppState{};
    static int updateAppDepth{};
    double updateMultiplier{};
    bool paused{};
    std::uint32_t fastForwardToUpdateNum{};
    bool fastForwardToMarker{};
    bool fastForwardStep{};
    static DWORD lastDrawTick{};
    static DWORD nextDrawTick{};
    static int stepMode{};
    int cursorNum{};
    SoundManager* soundManager{};
    static WidgetSafeDeleteList safeDeleteList{};
    bool mouseIn{};
    static bool running{};
    bool active{};
    bool minimized{};
    bool physMinimized{};
    bool isDisabled{};
    bool hasFocus{};
    bool showFPS{};
    static int showFPSMode{};
    bool autoStartLoadingThread{};
    std::atomic<bool> loadingThreadStarted{};
    std::atomic<bool> loadingThreadCompleted{};
    bool loaded{};
    bool yieldMainThread{};
    std::atomic<bool> loadingFailed{};
    bool sysCursor{};
    bool customCursorsEnabled{};
    static bool customCursorDirty{};
    bool isWideWindow{};
    std::atomic<int> numLoadingThreadTasks{};
    std::atomic<int> completedLoadingThreadTasks{};
    bool recordingDemoBuffer{};
    bool playingDemoBuffer{};
    bool manualShutdown{};
    static std::string demoPrefix{};
    static std::string demoFileName{};
    Buffer demoBuffer{};
    std::uint32_t demoLength{};
    int lastDemoMouseX{};
    int lastDemoMouseY{};
    std::uint32_t lastDemoUpdateCnt{};
    bool demoNeedsCommand{};
    bool demoIsShortCmd{};
    int demoCmdNum{};
    static std::uint32_t demoCmdOrder{};
    static bool demoLoadingComplete{};
    static HandleToIntMap handleToIntMap{};
    static int curHandleNum{};
    DemoMarkerList demoMarkerList{};
    bool debugKeysEnabled{};
    bool ctrlDown{};
    bool altDown{};
    bool altEnterDown{};
    bool switchingScreenMode{};
    static bool cursorClipActive{};
    static RECT cursorClipRect{};
    static int syncRefreshRate{};
    static bool vSyncUpdates{};
    static bool vSyncBroken{};
    static int vSyncBrokenCount{};
    static DWORD vSyncBrokenTestStartTick{};
    static DWORD vSyncBrokenTestUpdates{};
    static bool waitForVSync{};
    Rect screenBounds{};
    static bool hdrRequested = false;
    bool scaleHDREnabled = false;
    float scaleHDRPaperWhite = 80.0f;
    float scaleHDRMaxNits = 1000.0f;
    float scaleHDRReinhardPaperNits = 0.0f;
    float scaleHDRStrength = 1.0f;
    ResourceManager* resourceManager{};
    static std::exception_ptr loadingThreadError{};
    static unsigned pendingImageDiagnostics = 0;
    static bool imageDiagnosticsActive = false;
}


namespace Sexy
{
// 命名污染审计：仅本 TU 使用，声明自对应头文件下沉（内部链接）。
static SEHCatcher gSEHCatcher;
}

HMODULE gDSoundDLL = NULL;
#ifdef _WIN32
static HMODULE gVersionDLL = NULL;

//typedef struct { UINT cbSize; DWORD dwTime; } LASTINPUTINFO;
namespace
{
typedef BOOL (WINAPI*GetLastInputInfoFunc)(LASTINPUTINFO *plii);
GetLastInputInfoFunc gGetLastInputInfoFunc = NULL;
}  // namespace
#endif
static bool gScreenSaverActive = false;
static PerfTimer gFPSTimer;
static int gFrameCount;
static bool gForceDisplay = false;
static int gFPSDisplay;


#ifndef SPI_GETSCREENSAVERRUNNING
#define SPI_GETSCREENSAVERRUNNING 114
#endif


static Image* gFPSImage = NULL;
static Image* gDemoTimeLeftImage = nullptr;

//////////////////////////////////////////////////////////////////////////

namespace
{
#ifdef _WIN32
typedef HRESULT (WINAPI *SHGetFolderPathFunc)(HWND, int, HANDLE, DWORD, LPTSTR);
void* GetSHGetFolderPath(const char* theDLL, HMODULE* theMod)
{
	HMODULE aMod = LoadLibrary(theDLL);
	SHGetFolderPathFunc aFunc = NULL;

	if (aMod != NULL)
	{
		*((void**)&aFunc) = (void*)GetProcAddress(aMod, "SHGetFolderPathA");
		if (aFunc == NULL)
		{
			FreeLibrary(aMod);
			aMod = NULL;
		}
	}	

	*theMod = aMod;
	return (void *)aFunc;
}
#endif
}  // namespace

//////////////////////////////////////////////////////////////////////////

void App::Initialize()
{
    if (sessionOpen)
        throw std::logic_error("Application session already initialized");

    sessionOpen = true;
    closeRequested = false;
    gScreenSaverActive = false;
    gForceDisplay = false;
    gFrameCount = 0;
    gFPSDisplay = 0;
    lastTime = 0;
    lastBigDelayTime = 0;
    randSeed = 0;
    regKey.clear();
    demoBuffer.Clear();

    // A new run in the same process starts with fresh native and timing state.
#ifndef _WIN32
    instanceLockFd = -1;
#endif
    resolution = {};
    nativeCursors = {};
    nativeCursorIndex = -1;
    nativeAppliedCursor = nullptr;
    nativeResizePending = false;
    nativeMonitorGeneration = 0;
    nativeTopologyPending = false;
    nativeWindowReady = false;
    nativeWindowShown = false;
    windowClientWidth = 0;
    windowClientHeight = 0;
    nativeFullscreen = false;
    nativeSavedWindowRect = {};
    nativeSavedWindowStyle = 0;
    nativeSavedWindowExStyle = 0;
    hdrDisplayRevision = 0;
    hdrTopologyGeneration = 0;
    hdrTargetPending = false;
    nativeLastClickTime.fill(-1000);
    nativeLastClickX = {};
    nativeLastClickY = {};
    nativeWheelRemainder = 0;
    nativeTouchOwnsCursor = false;
    nativeMouseMotionPending = false;
    autoDetectFrameRate = true;
    unlockAllLevels = false;
    landscapeUI = false;
    landscapeUIActive = false;
    frameTiming = {};
    simulationPhaseNs = framePacingPhaseNs = 0;
    applicationTimeNs = 0;
    demoIsShortCmd = false;
    hdrRequested = false;
    scaleHDREnabled = false;
    scaleHDRPaperWhite = 80.0f;
    scaleHDRMaxNits = 1000.0f;
    scaleHDRReinhardPaperNits = 0.0f;
    scaleHDRStrength = 1.0f;
    pendingImageDiagnostics = 0;
    imageDiagnosticsActive = false;
    screenBounds = {};


#ifdef _WIN32
	gVersionDLL = LoadLibraryA("version.dll");
	gDSoundDLL = LoadLibraryA("dsound.dll");
	gGetLastInputInfoFunc = (GetLastInputInfoFunc) GetProcAddress(GetModuleHandleA("user32.dll"),"GetLastInputInfo");
#endif

	//ImageLib::InitJPEG2000();

	App::mutex = NULL;
	App::notifyGameMessage = 0;

#ifdef _DEBUG
	App::onlyAllowOneCopyToRun = false;
#else
	App::onlyAllowOneCopyToRun = true;
#endif

	// Extract product version
#ifdef _WIN32
	char aPath[_MAX_PATH];
	GetModuleFileNameA(NULL, aPath, 256);
	App::productVersion = App::GetProductVersion(aPath);
	App::changeDirTo = GetFileDir(aPath);
#else
	App::productVersion = "1.0.0";
	App::changeDirTo = GetExecutableDirectory();
#endif

	App::noDefer = false;
	App::timeLoaded = RuntimeTick();
	App::sehOccurred = false;
	App::prodName = "Product";
	App::title = ("SexyApp");
	App::shuttingDown = false;
	App::exitToTop = false;
	App::width = 640;
	App::height = 480;
	App::fullscreenBits = 16;
	App::isWindowed = true;
	App::isPhysWindowed = true;
	App::preferredX = -1;
	App::preferredY = -1;
	App::isScreenSaver = false;
	App::allowMonitorPowersave = true;
	App::window = NULL;
	App::ddInterface = NULL;
	App::musicInterface = NULL;
	App::hiddenWindow = NULL;
	App::useExternalHWND = false;
	App::externalHWND = NULL;
	App::frameTime = 10;
	App::nonDrawCount = 0;
	App::drawCount = 0;
	App::updateCount = 0;
	App::updateAppState = 0;
	App::updateAppDepth = 0;
	App::pendingUpdatesAccNs = 0;
	App::updateFTimeAccNs = 0;
	App::hasPendingDraw = true;
	App::isDrawing = false;
	App::redrawInProgress = false;
	App::lastDrawWasEmpty = false;

	App::lastTimeCheck = {};
	App::updateMultiplier = 1;
	App::paused = false;
	App::fastForwardToUpdateNum = 0;
	App::fastForwardToMarker = false;
	App::fastForwardStep = false;
	App::soundManager = NULL;
	App::cursorNum = CURSOR_POINTER;
	App::mouseIn = false;
	App::running = false;
	App::active = true;
	App::minimized = false;
	App::physMinimized = false;
	App::isDisabled = false;
	App::loaded = false;
	App::yieldMainThread = false;
	App::loadingFailed = false;
	App::loadingThreadStarted = false;
	App::autoStartLoadingThread = true;
	App::loadingThreadCompleted = false;
	App::numLoadingThreadTasks = 0;
	App::completedLoadingThreadTasks = 0;
	App::lastDrawTick = SexyGetTickCount();
	// These clocks are read by the first pre-Start frame.  Leaving them
	// uninitialized lets the screen-saver probe suppress the title screen
	// before App::Start() has a chance to establish the real input epoch.
	App::lastUserInputTick = App::lastDrawTick;
	App::lastTimerTime = App::lastDrawTick;
	App::nextDrawTick = SexyGetTickCount();
	App::sysCursor = true;
	App::forceFullscreen = false;
	App::forceWindowed = false;
	App::hasFocus = true;
	App::customCursorsEnabled = false;
	App::customCursorDirty = false;
	App::overrideCursor = NULL;
	App::initialized = false;
	App::readFromRegistry = false;
	App::cmdLineParsed = false;
	App::ctrlDown = false;
	App::altDown = false;
	App::altEnterDown = false;
	App::switchingScreenMode = false;
	App::cursorClipActive = false;
	App::cursorClipRect = {};
	App::stepMode = 0;
	App::cleanupSharedImages = false;
	App::allowExtendedChars = true;
	App::musicVolume = 0.85f;
	App::sfxVolume = 0.85;
	App::demoMusicVolume = App::demoSfxVolume = 0.0;
	App::muteCount = 0;
	App::autoMuteCount = 0;
	App::demoMute = false;
	App::muteOnLostFocus = true;
	App::curHandleNum = 0;
	App::showFPS = false;
	App::showFPSMode = FPS_ShowFPS;
	App::alphaDisabled = false;
	App::debugKeysEnabled = false;
	App::noSoundNeeded = false;

	App::syncRefreshRate = 100;
	App::vSyncUpdates = false;
	App::vSyncBroken = false;
	App::vSyncBrokenCount = 0;
	App::vSyncBrokenTestStartTick = 0;
	App::vSyncBrokenTestUpdates = 0;
	App::waitForVSync = false;
	App::relaxUpdateBacklogCount = 0;
	App::isWideWindow = false;

	std::fill_n(App::cursorImages, NUM_CURSORS, nullptr);

	App::demoPrefix = "popcap";
	App::betaValidate = false;
	App::demoFileName = App::demoPrefix + ".dmo";
	App::playingDemoBuffer = false;
	App::manualShutdown = false;
	App::recordingDemoBuffer = false;
	App::lastDemoMouseX = 0;
	App::lastDemoMouseY = 0;
	App::lastDemoUpdateCnt = 0;
	App::demoNeedsCommand = true;
	App::demoLoadingComplete = false;
	App::demoLength = 0;
	App::demoCmdNum = 0;
	App::demoCmdOrder = static_cast<std::uint32_t>(-1); // Means we haven't processed any demo commands yet

	App::widgetManager = new WidgetManager();
	App::resourceManager = new ResourceManager();

	App::primaryThreadId = {};

#ifdef _WIN32
	if (GetSystemMetrics(86)) // check for tablet pc
	{
		App::tabletPC = true;
	}
	else
		App::tabletPC = false;
#else
	App::tabletPC = false;
#endif
}

void App::Release()
{
    if (!sessionOpen)
        return;

	App::WriteDemoBuffer();
	App::ReleaseCursorClip();
	if (App::loadingThreadStarted && !App::loadingThreadCompleted)
		App::loadingFailed = true;
	App::WaitForLoadingThread();
	App::Shutdown();
    App::ProcessSafeDeleteList();

	DialogMap::iterator aDialogItr = App::dialogMap.begin();
	while (aDialogItr != App::dialogMap.end())
	{
		App::widgetManager->RemoveWidget(aDialogItr->second);
		delete aDialogItr->second;
		++aDialogItr;
	}
	App::dialogMap.clear();
	App::dialogList.clear();
	
#ifdef _WIN32
	if (App::hiddenWindow != NULL)
	{
		HWND aWindow = App::hiddenWindow;
		App::hiddenWindow = NULL;
		DestroyWindow(aWindow);
	}	
#endif
	
	delete App::widgetManager;
	App::widgetManager = nullptr;
	delete App::resourceManager;
	App::resourceManager = nullptr;
	delete gFPSImage;
	gFPSImage = NULL;
	delete gDemoTimeLeftImage;
	gDemoTimeLeftImage = nullptr;
	
	SharedImageMap::iterator aSharedImageItr = App::sharedImageMap.begin();
	while (aSharedImageItr != App::sharedImageMap.end())
	{
		SharedImage* aSharedImage = &aSharedImageItr->second;
		DBG_ASSERTE(aSharedImage->mRefCount == 0);		
		delete (aSharedImage->mImage);
		App::sharedImageMap.erase(aSharedImageItr++);
	}
	
	delete App::ddInterface;
	App::ddInterface = nullptr;
	delete App::musicInterface;
	App::musicInterface = nullptr;
	delete App::soundManager;
	App::soundManager = nullptr;

	App::DestroyGameWindow();

    sessionOpen = false;
    initialized = false;
    active = false;
    hasFocus = false;
    applicationTimeNs = 0;
    windowMessageError = {};
    loadingThreadError = {};
    deferredMessages.clear();
    safeDeleteList.clear();
    gpuImageSet.clear();
    handleToIntMap.clear();
    demoMarkerList.clear();
    demoBuffer.Clear();

#ifdef _WIN32
	if (App::mutex)
		::CloseHandle(App::mutex);
    App::mutex = nullptr;

	if (gDSoundDLL) FreeLibrary(gDSoundDLL);
	if (gVersionDLL) FreeLibrary(gVersionDLL);
	gDSoundDLL = nullptr;
	gVersionDLL = nullptr;
#else
	if (App::instanceLockFd >= 0) close(App::instanceLockFd);
    App::instanceLockFd = -1;
#endif
}

void App::DrainWindowMessages()
{
    App::ProcessDeferredMessages(false);
}

void App::ClearUpdateBacklog(bool relaxForASecond)
{
	App::lastTimeCheck = std::chrono::time_point_cast<std::chrono::nanoseconds>(
		FrameDeadline::Clock::now());
	App::updateFTimeAccNs = 0;
    App::pendingUpdatesAccNs = 0;
    App::framePacingPhaseNs = App::simulationPhaseNs = 0;

	if (relaxForASecond)
		App::relaxUpdateBacklogCount = 1000;
}

bool App::AppCanRestore()
{
	return !App::isDisabled;
}

bool App::ReadDemoBuffer(std::string &theError)
{
    DemoTools::DemoContainer parsed;
    if (!DemoTools::ReadDemoContainer(App::demoFileName, App::productVersion, parsed, theError))
        return false;

    // Commit only a complete v1/v2 container. Buffer owns the allocation directly;
    // no intermediate marker/command buffer and no appending to a prior session.
    App::demoBuffer.mData.swap(parsed.commands);
    App::demoBuffer.mDataBitSize = static_cast<int>(App::demoBuffer.mData.size() * 8);
    App::demoBuffer.mReadBitPos = 0;
    App::demoBuffer.mWriteBitPos = App::demoBuffer.mDataBitSize;
    App::demoMarkerList.swap(parsed.markers);
    App::demoLength = parsed.duration;
    App::randSeed = parsed.seed;
    SRand(App::randSeed);
    return true;
}

void App::WriteDemoBuffer()
{
	if (App::recordingDemoBuffer)
	{
		FILE* aFP = fopen(App::demoFileName.c_str(), "w+b");

		if (aFP != NULL)
		{
			unsigned int aFileID = DEMO_FILE_ID;
			fwrite(&aFileID, 4, 1, aFP);		

			unsigned int aVersion = DEMO_VERSION;
			fwrite(&aVersion, 4, 1, aFP);
			
			fwrite(&App::randSeed, 4, 1, aFP);

			ushort aStrLen = App::productVersion.length();
			fwrite(&aStrLen, 2, 1, aFP);		
			fwrite(App::productVersion.c_str(), 1, App::productVersion.length(), aFP);

			Buffer aMarkerBuffer;
			aMarkerBuffer.WriteLong(App::demoMarkerList.size());
			for (DemoMarkerList::iterator aMarkerItr = App::demoMarkerList.begin(); aMarkerItr != App::demoMarkerList.end(); ++aMarkerItr)
			{
				aMarkerBuffer.WriteString(aMarkerItr->first);
				aMarkerBuffer.WriteLong(static_cast<std::int32_t>(aMarkerItr->second));
			}
			int aMarkerBufferSize = aMarkerBuffer.GetDataLen();
			fwrite(&aMarkerBufferSize, 4, 1, aFP);
			fwrite(aMarkerBuffer.GetDataPtr(), aMarkerBufferSize, 1, aFP);

			const std::uint32_t aDemoLength = App::updateCount;
			fwrite(&aDemoLength, 4, 1, aFP);

			fwrite(App::demoBuffer.GetDataPtr(), 1, App::demoBuffer.GetDataLen(), aFP);
			fclose(aFP);
		}
		App::recordingDemoBuffer = false;  // 幂等：Win32 清理分支与析构路径各调一次也只写一盘
	}
}

// A fast native exit can bypass the normal shutdown path.
void App::ArmDemoFlushAtExit()
{
    static const int registered = std::atexit([] {
        if (App::sessionOpen)
            App::WriteDemoBuffer();
    });
    (void)registered;
}

void App::DemoSyncBuffer(Buffer* theBuffer)
{
	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return;

		App::RequireDemoCommand(DEMO_SYNC);

		unsigned int aLen = App::demoBuffer.ReadLong();
		
		theBuffer->Clear();
		for (int i = 0; i < (int) aLen; i++)
			theBuffer->WriteByte(App::demoBuffer.ReadByte());
	}
	else if (App::recordingDemoBuffer)
	{
		App::WriteDemoTimingBlock();
		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_SYNC, 5);
		App::demoBuffer.WriteLong(theBuffer->GetDataLen());
		App::demoBuffer.WriteBytes((uchar*) theBuffer->GetDataPtr(), theBuffer->GetDataLen());
	}
}

void App::DemoSyncString(std::string* theString)
{
	Buffer aBuffer;
	aBuffer.WriteString(*theString);
	App::DemoSyncBuffer(&aBuffer);
	*theString = aBuffer.ReadString();
}

void App::DemoSyncInt(int* theInt)
{
	Buffer aBuffer;
	aBuffer.WriteLong(*theInt);
	App::DemoSyncBuffer(&aBuffer);
	*theInt = aBuffer.ReadLong();
}

void App::DemoSyncBool(bool* theBool)
{
	Buffer aBuffer;
	aBuffer.WriteBoolean(*theBool);
	App::DemoSyncBuffer(&aBuffer);
	*theBool = aBuffer.ReadBoolean();
}

void App::DemoAssertStringEqual(const std::string& theString)
{
	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return;

		App::RequireDemoCommand(DEMO_ASSERT_STRING_EQUAL);

		std::string aString = App::demoBuffer.ReadString();
		DBG_ASSERTE(aString == theString);
	}
	else if (App::recordingDemoBuffer)
	{
		App::WriteDemoTimingBlock();
		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_ASSERT_STRING_EQUAL, 5);
		App::demoBuffer.WriteString(theString);
	}
}

void App::DemoAddMarker(const std::string& theString)
{
	if (App::playingDemoBuffer)
	{
		App::fastForwardToMarker = false;
	}
	else if (App::recordingDemoBuffer)
	{
		App::demoMarkerList.push_back(DemoMarker(theString,App::updateCount));
	}
}

void App::DemoRegisterHandle(HANDLE theHandle)
{
	if ((App::recordingDemoBuffer) || (App::playingDemoBuffer))
	{
		// Insert the handle into a map with an auto-incrementing number so
		//  we can match up the auto-incrementing numbers with the handle
		//  later on, as handles may not be the same between executions
		std::pair<HandleToIntMap::iterator, bool> aPair = App::handleToIntMap.insert(HandleToIntMap::value_type(theHandle, App::curHandleNum));
		(void)aPair; // unused in Release mode
		DBG_ASSERT(aPair.second);
		App::curHandleNum++;
	}
}

#ifdef _WIN32
void App::DemoWaitForHandle(HANDLE theHandle)
{
	WaitForSingleObject(theHandle, INFINITE);
	
	if ((App::recordingDemoBuffer) || (App::playingDemoBuffer))
	{
		// Remove the handle from our waiting map
		HandleToIntMap::iterator anItr = App::handleToIntMap.find(theHandle);
		DBG_ASSERT(anItr != App::handleToIntMap.end());
		App::handleToIntMap.erase(anItr);
	}
}

bool App::DemoCheckHandle(HANDLE theHandle)
{
	if (App::playingDemoBuffer)
	{	
		// We only need to try to get the result if we think we are waiting for one	
		if (App::PrepareDemoCommand(false))
		{
			if ((!App::demoIsShortCmd) && (App::demoCmdNum == DEMO_HANDLE_COMPLETE))
			{
				// Find auto-incrementing handle num from handle
				HandleToIntMap::iterator anItr = App::handleToIntMap.find(theHandle);
				DBG_ASSERT(anItr != App::handleToIntMap.end());

				int anOldBufferPos = App::demoBuffer.mReadBitPos;

				// Since we don't require a demo result entry to be here, we must verify
				//  that this is referring to us
				int aDemoHandleNum = App::demoBuffer.ReadLong();
				
				if (aDemoHandleNum == anItr->second)
				{
					// Alright, this was the handle we were waiting for!
					App::demoNeedsCommand = true;

					// Actually wait for our local buddy to complete
					WaitForSingleObject(theHandle, INFINITE);
					App::handleToIntMap.erase(anItr);

					return true;
				}
				else
				{
					// Not us, go back
					App::demoBuffer.mReadBitPos = anOldBufferPos;
				}
			}
		}

		return false;	
	}
	else 
	{
		if (WaitForSingleObject(theHandle, 0) == WAIT_OBJECT_0)
		{
			if (App::recordingDemoBuffer)
			{
				// Find auto-incrementing handle num from handle
				HandleToIntMap::iterator anItr = App::handleToIntMap.find(theHandle);
				DBG_ASSERT(anItr != App::handleToIntMap.end());

				App::WriteDemoTimingBlock();
				App::demoBuffer.WriteNumBits(0, 1);
				App::demoBuffer.WriteNumBits(DEMO_HANDLE_COMPLETE, 5);
				App::demoBuffer.WriteLong(anItr->second);

				App::handleToIntMap.erase(anItr);
			}

			return true;
		}

		return false;
	}
}

#else
void App::DemoWaitForHandle(HANDLE)
{
	throw std::logic_error("Win32 demo wait handles are unavailable on Linux; loading uses std::thread");
}
bool App::DemoCheckHandle(HANDLE)
{
	throw std::logic_error("Win32 demo wait handles are unavailable on Linux; loading uses std::thread");
}
#endif

void App::DemoAssertIntEqual(int theInt)
{
	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return;

		App::RequireDemoCommand(DEMO_ASSERT_INT_EQUAL);

		int anInt = App::demoBuffer.ReadLong();
		(void)anInt; // unused in Release mode
		DBG_ASSERTE(anInt == theInt);
	}
	else if (App::recordingDemoBuffer)
	{		
		App::WriteDemoTimingBlock();
		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_ASSERT_INT_EQUAL, 5);
		App::demoBuffer.WriteLong(theInt);
	}
}

Dialog* App::OpenDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	UI::KillDialog(theDialogId);

	Dialog* aDialog = UI::NewDialog(theDialogId, isModal, theDialogHeader, theDialogLines, theDialogFooter, theButtonMode);

	App::AddDialog(theDialogId, aDialog);

	return aDialog;
}


Dialog*	App::GetDialog(int theDialogId)
{
	DialogMap::iterator anItr = App::dialogMap.find(theDialogId);

	if (anItr != App::dialogMap.end())
		return anItr->second;

	return NULL;
}

bool App::RemoveDialog(int theDialogId, bool removeWidget, bool deleteWidget)
{
	DialogMap::iterator anItr = App::dialogMap.find(theDialogId);

	if (anItr != App::dialogMap.end())
	{
		Dialog* aDialog = anItr->second;

		// set the result to something else so DoMainLoop knows that the dialog is gone 
		// in case nobody else sets mResult		
		if (aDialog->mResult == 0x7FFFFFFF)
			aDialog->mResult = 0;
		
		DialogList::iterator aListItr = std::find(App::dialogList.begin(),App::dialogList.end(),aDialog);
		if (aListItr != App::dialogList.end())
			App::dialogList.erase(aListItr);
		
		App::dialogMap.erase(anItr);

		if (removeWidget || deleteWidget)
		App::widgetManager->RemoveWidget(aDialog);

		if (aDialog->mIsModal)
		{			
			UI::ModalClose();
			App::widgetManager->RemoveBaseModal(aDialog);
		}				

		if (deleteWidget)
		App::SafeDeleteWidget(aDialog);
		
		return true;
	}

	return false;
}

bool App::RemoveDialog(int theDialogId)
{
	return App::RemoveDialog(theDialogId,true,true);
}

bool App::RemoveDialog(Dialog* theDialog)
{
	// An earlier dialog can remain alive on its waiting caller's stack after
	// another instance has reused the same id. Close the requested object only.
	if (App::GetDialog(theDialog->mId) != theDialog)
		return false;
	return UI::KillDialog(theDialog->mId);
}

int App::GetDialogCount()
{
	return App::dialogMap.size();
}

void App::AddDialog(int theDialogId, Dialog* theDialog)
{
	UI::KillDialog(theDialogId);

	if (theDialog->mWidth == 0)
	{
		// Set the dialog position ourselves
		int aWidth = App::width/2;
		theDialog->Resize((App::width - aWidth)/2, App::height / 5, aWidth, theDialog->GetPreferredHeight(aWidth));
	}

	App::dialogMap.insert(DialogMap::value_type(theDialogId, theDialog));
	App::dialogList.push_back(theDialog);

	App::widgetManager->AddWidget(theDialog);
	if (theDialog->mIsModal)
	{
		App::widgetManager->AddBaseModal(theDialog);
		UI::ModalOpen();
	}
}

void App::AddDialog(Dialog* theDialog)
{
	App::AddDialog(theDialog->mId, theDialog);
}

std::string App::GetProductVersion(const std::string& thePath)
{	
#ifdef _WIN32
	// Dynamically Load Version.dll
	typedef DWORD (APIENTRY *GetFileVersionInfoSizeFunc)(LPSTR lptstrFilename, LPDWORD lpdwHandle);
	typedef BOOL (APIENTRY *GetFileVersionInfoFunc)(LPSTR lptstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData);
	typedef BOOL (APIENTRY *VerQueryValueFunc)(const LPVOID pBlock, LPSTR lpSubBlock, LPVOID * lplpBuffer, PUINT puLen);

    const auto aGetFileVersionInfoSizeFunc = reinterpret_cast<GetFileVersionInfoSizeFunc>(
        GetProcAddress(gVersionDLL, "GetFileVersionInfoSizeA"));
    const auto aGetFileVersionInfoFunc = reinterpret_cast<GetFileVersionInfoFunc>(
        GetProcAddress(gVersionDLL, "GetFileVersionInfoA"));
    const auto aVerQueryValueFunc = reinterpret_cast<VerQueryValueFunc>(
        GetProcAddress(gVersionDLL, "VerQueryValueA"));
    if (!aGetFileVersionInfoSizeFunc || !aGetFileVersionInfoFunc || !aVerQueryValueFunc)
        return {};

	// Get Product Version
	std::string aProductVersion;
	
	uint aSize = aGetFileVersionInfoSizeFunc((char*) thePath.c_str(), 0);
	if (aSize > 0)		
	{
		uchar* aVersionBuffer = new uchar[aSize];
		aGetFileVersionInfoFunc((char*) thePath.c_str(), 0, aSize, aVersionBuffer);	
		char* aBuffer;
		if (aVerQueryValueFunc(aVersionBuffer, 
				  (char*)"\\StringFileInfo\\040904B0\\ProductVersion",
				  (void**) &aBuffer, 
				  &aSize))
		{
			aProductVersion = aBuffer;
		}
		else if (aVerQueryValueFunc(aVersionBuffer, 
				  (char*)"\\StringFileInfo\\040904E4\\ProductVersion", 
				  (void**) &aBuffer, 
				  &aSize))
		{
			aProductVersion = aBuffer;
		}

		delete[] aVersionBuffer;	
	}

	return aProductVersion;
#else
	(void)thePath;
	return "1.0.0";
#endif
}

void App::WaitForLoadingThread()
{
	// Teardown also joins here. Rethrow only at an explicit main-thread barrier.
	if (App::loadingThread.joinable())
		App::loadingThread.join();
}

void App::SetCursorImage(int theCursorNum, Image* theImage)
{
	if ((theCursorNum >= 0) && (theCursorNum < NUM_CURSORS))
	{
		App::cursorImages[theCursorNum] = theImage;
		App::EnforceCursor();
	}
}

void App::TakeScreenshot()
{
	if (!App::ddInterface || !App::ddInterface->mRenderInterface || !App::ddInterface->mRenderInterface->mRenderer)
		throw std::logic_error("Screenshot requires an initialized Vulkan scene");
	auto& render = *App::ddInterface->mRenderInterface;
	render.Flush();
	const auto pixels = render.mRenderer->ReadScenePixels();
	ImageLib::Image image;
	image.mWidth = render.mRenderer->sceneWidth;
	image.mHeight = render.mRenderer->sceneHeight;
	image.mBits = new unsigned int[pixels.size()];
	std::copy(pixels.begin(), pixels.end(), image.mBits);

	// Capture the logical canvas, not the desktop or a scaled/HDR swapchain.
	// Portable data root also keeps automated probes away from live user files.
	const auto directory = std::filesystem::path(GetAppDataFolder()) / "screenshots";
	std::filesystem::create_directories(directory);
	std::filesystem::path path;
	for (std::uint64_t number = 1;; ++number)
	{
		path = directory / ("screenshot-" + std::to_string(number) + ".png");
		if (!std::filesystem::exists(path)) break;
	}
	if (!ImageLib::WritePNGImage(path.string(), &image))
		throw std::runtime_error("Cannot write Vulkan screenshot: " + path.string());
	App::ClearUpdateBacklog(false);
}

bool App::DeferImageDiagnostics(unsigned request)
{
    if (CurrentNativeThreadIdentity() != App::primaryThreadId)
        throw std::logic_error("Image diagnostics must run on the application thread");
    if (!App::loaded || (App::loadingThreadStarted && !App::loadingThreadCompleted.load(std::memory_order_acquire)) ||
        App::loadingFailed || App::shuttingDown || App::isDrawing || App::switchingScreenMode || App::imageDiagnosticsActive)
    {
        App::pendingImageDiagnostics |= request;
        return true;
    }
    return false;
}

void App::ProcessPendingImageDiagnostics()
{
    if (!App::pendingImageDiagnostics || App::DeferImageDiagnostics(0))
        return;
    const auto requests = std::exchange(App::pendingImageDiagnostics, 0u);
    if (requests & 1) App::DumpProgramInfo();
    if (requests & 2) App::ShowMemoryUsage();
}

std::optional<std::vector<ImageDiagnosticRecord>> App::CaptureImageDiagnostics(bool includePixels)
{
    if (CurrentNativeThreadIdentity() != App::primaryThreadId || !App::loaded ||
        (App::loadingThreadStarted && !App::loadingThreadCompleted.load(std::memory_order_acquire)) ||
        App::loadingFailed || App::shuttingDown || App::isDrawing || App::switchingScreenMode)
        throw std::logic_error("Image diagnostic snapshot requires a loaded, idle application thread");
    if (!App::ddInterface || !App::ddInterface->mRenderInterface)
        throw std::logic_error("Image diagnostic snapshot requires the native renderer");

    // Production pixel construction/mutation after loading belongs to the main
    // thread. This lock excludes registry cleanup/removal while values are copied.
    // It is not permission for arbitrary worker threads to mutate live images.
    AutoCrit lock(App::ddInterface->mCritSect);
    // Initializers register images before all pixel fields are published.
    // Check readiness while holding the same lock that starts/publishes a cache
    // load; no new initializer can begin between this check and the snapshot.
    // Never wait for a loader while holding its publication/registry lock.
    for (const auto& entry : App::sharedImageMap)
        if (entry.second.mLoadReady.valid() &&
            entry.second.mLoadReady.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return std::nullopt;
    auto& render = *App::ddInterface->mRenderInterface;
    if (includePixels) render.Flush();
    std::vector<ImageDiagnosticRecord> records;
    records.reserve(App::gpuImageSet.size());
    for (const auto* image : App::gpuImageSet)
    {
        ImageDiagnosticRecord record;
        record.path = "<generated GPU image>";
        for (const auto& entry : App::sharedImageMap)
            if (entry.second.mImage == image) {
                record.path = entry.first.first;
                break;
            }
        record.width = image->mWidth; record.height = image->mHeight;
        record.cpu = MeasureImageCpuUsage(*image);
        record.traits = std::string(image->mForcedMode ? "forced " : "") + (image->mHasAlpha ? "alpha " : "") +
            (image->mHasTrans ? "trans " : "");
        if (image->mTexture)
            record.gpuTexels = ImageTexelBytes(image->mWidth, image->mHeight);
        const bool screen = image == App::ddInterface->mScreenImage;
        if (screen) record.gpuTexels = AddImageBytes(record.gpuTexels, ImageTexelBytes(record.width, record.height));
        if (!includePixels) record.pixelStatus = "metadata only";
        else if (record.width == 0 || record.height == 0) record.pixelStatus = "empty image";
        else if (!image->mTexture && !screen)
            record.pixelStatus = "no GPU pixels available; no pixels synthesized";
        else
        {
            record.pixels = render.ReadImagePixels(*image);
            record.pixelStatus = screen ? "native screen" : "native GPU";
        }
        records.push_back(std::move(record));
    }
    AppendAtlasTextureDiagnostics(render, records, includePixels);
    std::stable_sort(records.begin(), records.end(), [](const auto& a, const auto& b) {
        return a.Total() > b.Total();
    });
    return records; // No image references survive beyond the lock.
}

void App::DumpProgramInfo()
{
    if (App::DeferImageDiagnostics(1)) return;
    ImageDiagnosticActivity active(App::imageDiagnosticsActive);
    const auto records = App::CaptureImageDiagnostics(true);
    if (!records) { App::pendingImageDiagnostics |= 1; return; }
    WriteImageDiagnosticDump(std::filesystem::path(GetLogFilePath("image-dumps")), *records);
    App::ClearUpdateBacklog(false);
}

double App::GetLoadingThreadProgress()
{
	if (App::loaded)
		return 1.0;
	if (!App::loadingThreadStarted)
		return 0.0;
	if (App::numLoadingThreadTasks == 0)
		return 0.0;
	return std::min(App::completedLoadingThreadTasks / (double) App::numLoadingThreadTasks, 1.0);
}

#ifdef _WIN32
bool App::RegistryWrite(const std::string& theValueName, unsigned int theType, const uchar* theValue, unsigned int theLength)
{
	if (App::regKey.length() == 0)
		return false;

	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return true;

		App::RequireDemoCommand(DEMO_REGISTRY_WRITE);

		return App::demoBuffer.ReadNumBits(1, false) != 0;
	}

	HKEY aGameKey;
	
	std::string aKeyName = RemoveTrailingSlash("SOFTWARE\\" + App::regKey);
	std::string aValueName;

	int aSlashPos = (int) theValueName.rfind('\\');
	if (aSlashPos != -1)
	{
		aKeyName += "\\" + theValueName.substr(0, aSlashPos);
		aValueName = theValueName.substr(aSlashPos + 1);
	}
	else
	{
		aValueName = theValueName;
	}

	int aResult = RegOpenKeyExA(HKEY_CURRENT_USER, aKeyName.c_str(), 0, KEY_WRITE, &aGameKey);
	if (aResult != ERROR_SUCCESS)
	{
		DWORD aDisp;
		aResult = RegCreateKeyExA(HKEY_CURRENT_USER, aKeyName.c_str(), 0, (char *)"Key", REG_OPTION_NON_VOLATILE,
			KEY_ALL_ACCESS, NULL, &aGameKey, &aDisp);
	}

	if (aResult != ERROR_SUCCESS)
	{
		if (App::recordingDemoBuffer)
		{
			App::WriteDemoTimingBlock();
			App::demoBuffer.WriteNumBits(0, 1);
			App::demoBuffer.WriteNumBits(DEMO_REGISTRY_WRITE, 5);
			App::demoBuffer.WriteNumBits(0, 1); // failure
		}

		return false;
	}
		
	RegSetValueExA(aGameKey, aValueName.c_str(), 0, theType, theValue, theLength);
	RegCloseKey(aGameKey);

	if (App::recordingDemoBuffer)
	{
		App::WriteDemoTimingBlock();
		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_REGISTRY_WRITE, 5);
		App::demoBuffer.WriteNumBits(1, 1); // success
	}

	return true;
}

bool App::RegistryWriteString(const std::string& theValueName, const std::string& theString)
{
	return App::RegistryWrite(theValueName, REG_SZ, (uchar*) theString.c_str(), theString.length());
}

bool App::RegistryWriteInteger(const std::string& theValueName, int theValue)
{
	return App::RegistryWrite(theValueName, REG_DWORD, (uchar*) &theValue, sizeof(int));
}

bool App::RegistryWriteBoolean(const std::string& theValueName, bool theValue)
{
	int aValue = theValue ? 1 : 0;
	return App::RegistryWrite(theValueName, REG_DWORD, (uchar*) &aValue, sizeof(int));
}

bool App::RegistryWriteData(const std::string& theValueName, const uchar* theValue, unsigned int theLength)
{
	return App::RegistryWrite(theValueName, REG_BINARY, (uchar*) theValue, theLength);
}

#else
bool App::RegistryWrite(const std::string&, unsigned int, const uchar*, unsigned int) { return false; }
bool App::RegistryWriteString(const std::string&, const std::string&) { return false; }
bool App::RegistryWriteInteger(const std::string&, int) { return false; }
bool App::RegistryWriteBoolean(const std::string&, bool) { return false; }
bool App::RegistryWriteData(const std::string&, const uchar*, unsigned int) { return false; }
#endif

void App::WriteToRegistry()
{
	JsonDoc aDoc;
	aDoc.LoadFile(SettingsPath());
	aDoc.SetInt("targetFps", App::frameTiming.mTargetFps);
	aDoc.SetBool("autoDetectFrameRate",App::autoDetectFrameRate);
    aDoc.SetBool("landscapeUI",App::landscapeUI);
    aDoc.SetBool("hdr",App::hdrRequested);
    aDoc.SetFloat("hdrStrength",App::scaleHDRStrength);
    aDoc.SetBool("unlockAllLevels",App::unlockAllLevels);
#if defined(__ANDROID__)
    aDoc.SetBool("hdr", false);
#endif
    // Persist slider percentages, not mixer gain. The original SFX slider's
    // full-scale gain is 0.65; both JSON fields still range from 0 to 100.
    aDoc.SetInt("musicVolume", std::llround(std::clamp(App::musicVolume, 0.0f, 1.0f) * 100.0));
    aDoc.SetInt("sfxVolume", std::llround(std::clamp(App::sfxVolume / 0.65, 0.0, 1.0) * 100.0));
	aDoc.SetInt("muted", (App::muteCount - App::autoMuteCount > 0) ? 1 : 0);
	aDoc.SetString("screenMode", App::isWindowed ? "windowed" : "fullscreen");
	aDoc.SetInt("preferredX", App::preferredX);
#ifdef _WIN32
    aDoc.SetInt("windowWidth", App::windowClientWidth);
    aDoc.SetInt("windowHeight", App::windowClientHeight);
#endif
	aDoc.SetInt("preferredY", App::preferredY);
	aDoc.SetInt("customCursors", App::customCursorsEnabled ? 1 : 0);
	aDoc.SetInt("waitForVSync", App::waitForVSync ? 1 : 0);
#ifdef _WIN32
	aDoc.SaveFile(SettingsPath());
#else
	if (!aDoc.SaveFile(SettingsPath()))
		throw std::runtime_error("Cannot write Linux settings file: " + SettingsPath());
#endif
}

#ifdef _WIN32
bool App::RegistryEraseKey(const SexyString& _theKeyName)
{
	std::string theKeyName = SexyStringToStringFast(_theKeyName);
	if (App::regKey.length() == 0)
		return false;

	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return true;

		App::RequireDemoCommand(DEMO_REGISTRY_ERASE);

		return App::demoBuffer.ReadNumBits(1, false) != 0;
	}	
	
	std::string aKeyName = RemoveTrailingSlash("SOFTWARE\\" + App::regKey) + "\\" + theKeyName;

	int aResult = RegDeleteKeyA(HKEY_CURRENT_USER, aKeyName.c_str());
	if (aResult != ERROR_SUCCESS)
	{
		if (App::recordingDemoBuffer)
		{
			App::WriteDemoTimingBlock();
			App::demoBuffer.WriteNumBits(0, 1);
			App::demoBuffer.WriteNumBits(DEMO_REGISTRY_ERASE, 5);
			App::demoBuffer.WriteNumBits(0, 1); // failure
		}

		return false;
	}		

	if (App::recordingDemoBuffer)
	{
		App::WriteDemoTimingBlock();
		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_REGISTRY_ERASE, 5);
		App::demoBuffer.WriteNumBits(1, 1); // success
	}

	return true;
}

void App::RegistryEraseValue(const SexyString& _theValueName)
{
	std::string theValueName = SexyStringToStringFast(_theValueName);
	if (App::regKey.length() == 0)
		return;

	HKEY aGameKey;	
	std::string aKeyName = RemoveTrailingSlash("SOFTWARE\\" + App::regKey);
	std::string aValueName;

	int aSlashPos = (int) theValueName.rfind('\\');
	if (aSlashPos != -1)
	{
		aKeyName += "\\" + theValueName.substr(0, aSlashPos);
		aValueName = theValueName.substr(aSlashPos + 1);
	}
	else
	{
		aValueName = theValueName;
	}

	int aResult = RegOpenKeyExA(HKEY_CURRENT_USER, aKeyName.c_str(), 0, KEY_WRITE, &aGameKey);
	if (aResult == ERROR_SUCCESS)
	{		
		RegDeleteValueA(aGameKey, aValueName.c_str());
		RegCloseKey(aGameKey);
	}
}

bool App::RegistryGetSubKeys(const std::string& theKeyName, StringVector* theSubKeys)
{
	theSubKeys->clear();

	if (App::regKey.length() == 0)
		return false;

	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return true;

		App::RequireDemoCommand(DEMO_REGISTRY_GETSUBKEYS);

		bool success = App::demoBuffer.ReadNumBits(1, false) != 0;
		if (!success)
			return false;

		int aNumKeys = App::demoBuffer.ReadLong();

		for (int i = 0; i < aNumKeys; i++)
			theSubKeys->push_back(App::demoBuffer.ReadString());

		return true;
	}
	else
	{
		HKEY aKey;
		
		std::string aKeyName = RemoveTrailingSlash(RemoveTrailingSlash("SOFTWARE\\" + App::regKey) + "\\" + theKeyName);
		int aResult = RegOpenKeyExA(HKEY_CURRENT_USER, aKeyName.c_str(), 0, KEY_READ, &aKey);
		
		if (aResult == ERROR_SUCCESS)
		{		
			for (int anIdx = 0; ; anIdx++)
			{
				char aStr[1024];

				aResult = RegEnumKeyA(aKey, anIdx, aStr, 1024);
				if (aResult != ERROR_SUCCESS)
					break;

				theSubKeys->push_back(aStr);
			}

			RegCloseKey(aKey);

			if (App::recordingDemoBuffer)
			{
				App::WriteDemoTimingBlock();
				App::demoBuffer.WriteNumBits(0, 1);
				App::demoBuffer.WriteNumBits(DEMO_REGISTRY_GETSUBKEYS, 5);
				App::demoBuffer.WriteNumBits(1, 1); // success
				App::demoBuffer.WriteLong(theSubKeys->size());

				for (int i = 0; i < (int) theSubKeys->size(); i++)
					App::demoBuffer.WriteString((*theSubKeys)[i]);
			}

			return true;
		}
		else
		{
			if (App::recordingDemoBuffer)
			{
				App::WriteDemoTimingBlock();
				App::demoBuffer.WriteNumBits(0, 1);
				App::demoBuffer.WriteNumBits(DEMO_REGISTRY_GETSUBKEYS, 5);
				App::demoBuffer.WriteNumBits(0, 1); // failure
			}

			return false;	
		}
	}
}

bool App::RegistryRead(const std::string& theValueName, unsigned int* theType, uchar* theValue, unsigned int* theLength)
{
	return App::RegistryReadKey(theValueName, theType, theValue, theLength, HKEY_CURRENT_USER);
}

bool App::RegistryReadKey(const std::string& theValueName, unsigned int* theType, uchar* theValue, unsigned int* theLength, HKEY theKey)
{
	if (App::regKey.length() == 0)
		return false;

	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return false;

		App::RequireDemoCommand(DEMO_REGISTRY_READ);

		bool success = App::demoBuffer.ReadNumBits(1, false) != 0;
		if (!success)
			return false;

		*theType = App::demoBuffer.ReadLong();

		unsigned int aLen = App::demoBuffer.ReadLong();
		*theLength = aLen;
		
		if (*theLength >= aLen)
		{			
			App::demoBuffer.ReadBytes(theValue, aLen);
			return true;
		}
		else
		{
			for (int i = 0; i < (int) aLen; i++)
				App::demoBuffer.ReadByte();
			return false;
		}		
	}
	else
	{		
		HKEY aGameKey;

		std::string aKeyName = RemoveTrailingSlash("SOFTWARE\\" + App::regKey);
		std::string aValueName;

		int aSlashPos = (int) theValueName.rfind('\\');
		if (aSlashPos != -1)
		{
			aKeyName += "\\" + theValueName.substr(0, aSlashPos);
			aValueName = theValueName.substr(aSlashPos + 1);
		}
		else
		{
			aValueName = theValueName;
		}		

		if (RegOpenKeyExA(theKey, aKeyName.c_str(), 0, KEY_READ, &aGameKey) == ERROR_SUCCESS)
		{
			DWORD nativeType = 0, nativeLength = *theLength;
			const auto result = RegQueryValueExA(aGameKey, aValueName.c_str(), 0,
				&nativeType, (uchar*)theValue, &nativeLength);
			*theType = static_cast<unsigned int>(nativeType);
			*theLength = static_cast<unsigned int>(nativeLength);
			if (result == ERROR_SUCCESS)
			{
				if (App::recordingDemoBuffer)
				{
					App::WriteDemoTimingBlock();
					App::demoBuffer.WriteNumBits(0, 1);
					App::demoBuffer.WriteNumBits(DEMO_REGISTRY_READ, 5);
					App::demoBuffer.WriteNumBits(1, 1); // success
					App::demoBuffer.WriteLong(*theType);
					App::demoBuffer.WriteLong(*theLength);
					App::demoBuffer.WriteBytes(theValue, *theLength);
				}

				RegCloseKey(aGameKey);
				return true;	
			}

			RegCloseKey(aGameKey);
		}

		if (App::recordingDemoBuffer)
		{
			App::WriteDemoTimingBlock();
			App::demoBuffer.WriteNumBits(0, 1);
			App::demoBuffer.WriteNumBits(DEMO_REGISTRY_READ, 5);
			App::demoBuffer.WriteNumBits(0, 1); // failure
		}
		
		return false;
	}
}

// aStr isn't initialised lmao
bool App::RegistryReadString(const std::string& theKey, std::string* theString)
{
	char aStr[1024];
	
	unsigned int aType;
	unsigned int aLen = sizeof(aStr) - 1;
	if (!App::RegistryRead(theKey, &aType, (uchar*) aStr, &aLen))
		return false;

	if (aType != REG_SZ)
		return false;

	aStr[aLen] = 0;

	*theString = aStr;
	return true;
}

bool App::RegistryReadInteger(const std::string& theKey, int* theValue)
{
	unsigned int aType;
	unsigned int aLong;
	unsigned int aLen = 4;
	if (!App::RegistryRead(theKey, &aType, (uchar*) &aLong, &aLen))
		return false;

	if (aType != REG_DWORD)
		return false;

	*theValue = aLong;
	return true;
}

bool App::RegistryReadBoolean(const std::string& theKey, bool* theValue)
{
	int aValue;
	if (!App::RegistryReadInteger(theKey, &aValue))
		return false;
	
	*theValue = aValue != 0;
	return true;
}

bool App::RegistryReadData(const std::string& theKey, uchar* theValue, unsigned int* theLength)
{		
	unsigned int aType;
	if (!App::RegistryRead(theKey, &aType, (uchar*) theValue, theLength))
		return false;

	if (aType != REG_BINARY)
		return false;
	
	return true;
}

#else
bool App::RegistryEraseKey(const SexyString&) { return false; }
void App::RegistryEraseValue(const SexyString&) {}
bool App::RegistryGetSubKeys(const std::string&, StringVector*) { return false; }
bool App::RegistryRead(const std::string&, unsigned int*, uchar*, unsigned int*) { return false; }
bool App::RegistryReadString(const std::string&, std::string*) { return false; }
bool App::RegistryReadInteger(const std::string&, int*) { return false; }
bool App::RegistryReadBoolean(const std::string&, bool*) { return false; }
bool App::RegistryReadData(const std::string&, uchar*, unsigned int*) { return false; }
#endif

static std::string LowerScaleText(const std::string& theText);

void App::DetectTargetFrameRate()
{
	if (!App::autoDetectFrameRate) return;
#ifdef _WIN32
	MONITORINFOEXW monitorInfo{};
	monitorInfo.cbSize=sizeof(monitorInfo);
	DEVMODEW mode{};
	mode.dmSize=sizeof(mode);
	const auto monitor=MonitorFromWindow(App::window,MONITOR_DEFAULTTONEAREST);
	const double refreshRate=monitor && GetMonitorInfoW(monitor,&monitorInfo) &&
		EnumDisplaySettingsW(monitorInfo.szDevice,ENUM_CURRENT_SETTINGS,&mode)
		? mode.dmDisplayFrequency : 0;
#else
	const double refreshRate=App::nativeWindow ? App::nativeWindow->RefreshRate() : 0;
#endif
	App::frameTiming=FrameTiming::FromDisplayRefreshRate(refreshRate);
	ApplySimulationStep(App::frameTiming.mIntervalNs);
	JsonDoc settings;
	if (!settings.LoadFile(SettingsPath())) return;
	settings.SetInt("targetFps",App::frameTiming.mTargetFps);
	settings.SetBool("autoDetectFrameRate",true);
	if (!settings.SaveFile(SettingsPath()))
		throw std::runtime_error("Cannot save detected target frame rate: " + SettingsPath());
}

void App::ReadFromRegistry()
{
	App::readFromRegistry = true;
	App::regKey.clear();

	// Settings live in settings.json next to the executable (self-contained,
	// no registry / user-profile dependency). 缺失/损坏 → 全默认（沿袭
	// XML 时代静默默认）；键缺失 → 成员保持构造默认，故逐键 Has 后再赋值。
	JsonDoc aDoc;
	if (!aDoc.LoadFile(SettingsPath().c_str()))
		return;
	App::autoDetectFrameRate=aDoc.GetBool("autoDetectFrameRate",true);
    App::landscapeUI=aDoc.GetBool("landscapeUI",false);
    App::unlockAllLevels=aDoc.GetBool("unlockAllLevels",false);
	bool settingsChanged=!aDoc.Has("autoDetectFrameRate");
	if (settingsChanged) aDoc.SetBool("autoDetectFrameRate",true);

	if (aDoc.GetType("targetFps") == JsonDoc::Type::Number)
	{
		const auto targetFps = aDoc.GetFloat("targetFps", FrameTiming::DefaultTargetFps);
		App::frameTiming = FrameTiming::FromSetting(targetFps);
		if (targetFps < FrameTiming::MinimumTargetFps)
		{
			aDoc.SetInt("targetFps", FrameTiming::MinimumTargetFps);
			settingsChanged=true;
		}
	}
#if defined(__ANDROID__)
    if (aDoc.GetBool("hdr", false)) {
        aDoc.SetBool("hdr", false);
        settingsChanged = true;
    }
#endif
	if (aDoc.Has("musicVolume"))
        App::musicVolume = static_cast<float>(std::clamp(aDoc.GetInt("musicVolume", 0), 0LL, 100LL)) / 100.0f;
	if (aDoc.Has("sfxVolume"))
        App::sfxVolume = std::clamp(aDoc.GetInt("sfxVolume", 0), 0LL, 100LL) / 100.0 * 0.65;
	if (aDoc.Has("muted"))
		App::muteCount = (int)aDoc.GetInt("muted", 0);
	if (aDoc.Has("screenMode"))
		App::isWindowed = LowerScaleText(aDoc.GetString("screenMode", "")) == "windowed";
	#ifdef _WIN32
    App::windowClientWidth = int(std::clamp(aDoc.GetInt("windowWidth", 0), 0LL, 32768LL));
    App::windowClientHeight = int(std::clamp(aDoc.GetInt("windowHeight", 0), 0LL, 32768LL));
#endif
    if (aDoc.Has("preferredX"))
		App::preferredX = (int)aDoc.GetInt("preferredX", 0);
	if (aDoc.Has("preferredY"))
		App::preferredY = (int)aDoc.GetInt("preferredY", 0);
	if (aDoc.Has("customCursors"))
		App::EnableCustomCursors(aDoc.GetInt("customCursors", 0) != 0);
	if (aDoc.Has("waitForVSync"))
		App::waitForVSync = aDoc.GetInt("waitForVSync", 0) != 0;
	if (settingsChanged && !aDoc.SaveFile(SettingsPath()))
		throw std::runtime_error("Cannot normalize frame rate settings: " + SettingsPath());
}

bool App::WriteBytesToFile(const std::string& theFileName, const void *theData, unsigned int theDataLen)
{
	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return true;

		App::RequireDemoCommand(DEMO_FILE_WRITE);

		bool success = App::demoBuffer.ReadNumBits(1, false) != 0;
		if (!success)
			return false;

		return true;
	}	

	MkDir(GetFileDir(theFileName));
	std::string nativePath = theFileName;
#ifndef _WIN32
	std::replace(nativePath.begin(), nativePath.end(), '\\', '/');
#endif
	const bool success = WriteSaveFile(nativePath, theData, theDataLen);
	if (App::recordingDemoBuffer)
	{
		App::WriteDemoTimingBlock();
		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_FILE_WRITE, 5);
		App::demoBuffer.WriteNumBits(success, 1);
	}
	return success;
}

bool App::WriteBufferToFile(const std::string& theFileName, const Buffer* theBuffer)
{
	return App::WriteBytesToFile(theFileName,theBuffer->GetDataPtr(),theBuffer->GetDataLen());
}


bool App::ReadBufferFromFile(const std::string& theFileName, Buffer* theBuffer, bool dontWriteToDemo)
{
	if ((App::playingDemoBuffer) && (!dontWriteToDemo))
	{
		if (App::manualShutdown)
			return false;

		App::RequireDemoCommand(DEMO_FILE_READ);

		bool success = App::demoBuffer.ReadNumBits(1, false) != 0;
		if (!success)
			return false;

		unsigned int aLen = App::demoBuffer.ReadLong();
				
		theBuffer->Clear();
		for (int i = 0; i < (int) aLen; i++)
			theBuffer->WriteByte(App::demoBuffer.ReadByte());

		return true;		
	}
	else
	{
		std::unique_ptr<PFILE, decltype(&p_fclose)> aFile(p_fopen(theFileName.c_str(), "rb"), &p_fclose);
		PFILE* aFP = aFile.get();

		if (aFP == NULL)
		{
			if ((App::recordingDemoBuffer) && (!dontWriteToDemo))
			{
				App::WriteDemoTimingBlock();
				App::demoBuffer.WriteNumBits(0, 1);
				App::demoBuffer.WriteNumBits(DEMO_FILE_READ, 5);
				App::demoBuffer.WriteNumBits(0, 1); // failure
			}

			return false;
		}
		
		if (p_fseek(aFP, 0, SEEK_END) != 0)
			throw BufferReadError{};
		int aFileSize = p_ftell(aFP);
		if (aFileSize < 0 || aFileSize > std::numeric_limits<int>::max() / 8 ||
			p_fseek(aFP, 0, SEEK_SET) != 0)
			throw BufferReadError{};
		
		ByteVector aData(static_cast<size_t>(aFileSize));

		if (aFileSize != 0 && p_fread(aData.data(), 1, aFileSize, aFP) != static_cast<size_t>(aFileSize))
			throw BufferReadError{};
		aFile.reset();

		theBuffer->Clear();
		theBuffer->SetData(std::move(aData));

		if ((App::recordingDemoBuffer) && (!dontWriteToDemo))
		{
			App::WriteDemoTimingBlock();
			App::demoBuffer.WriteNumBits(0, 1);
			App::demoBuffer.WriteNumBits(DEMO_FILE_READ, 5);
			App::demoBuffer.WriteNumBits(1, 1); // success
			App::demoBuffer.WriteLong(aFileSize);
			App::demoBuffer.WriteBytes(theBuffer->GetDataPtr(), aFileSize);
		}

		return true;
	}
}

bool App::FileExists(const std::string& theFileName)
{
	if (App::playingDemoBuffer)
	{
		if (App::manualShutdown)
			return true;

		App::RequireDemoCommand(DEMO_FILE_EXISTS);

		bool success = App::demoBuffer.ReadNumBits(1, false) != 0;
		return success;
	}
	else
	{
		PFILE* aFP = p_fopen(theFileName.c_str(), "rb");

		if (App::recordingDemoBuffer)
		{
			App::WriteDemoTimingBlock();
			App::demoBuffer.WriteNumBits(0, 1);
			App::demoBuffer.WriteNumBits(DEMO_FILE_EXISTS, 5);
			App::demoBuffer.WriteNumBits((aFP != NULL) ? 1 : 0, 1);
		}

		if (aFP == NULL)		
			return false;		
		
		p_fclose(aFP);
		return true;
	}
}

bool App::EraseFile(const std::string& theFileName)
{
	if (App::playingDemoBuffer)
		return true;

#ifdef _WIN32
	return DeleteFileA(theFileName.c_str()) != 0;
#else
	std::string path = theFileName;
	std::replace(path.begin(), path.end(), '\\', '/');
	return unlink(path.c_str()) == 0;
#endif
}

void App::ReleaseCursorClip()
{
#ifdef _WIN32
	if (!App::cursorClipActive)
		return;

	// ClipCursor is process-global desktop state. Clear it only while the OS
	// still exposes the exact rectangle installed by this application; if a
	// different owner replaced it (or the query fails), drop only our claim.
	RECT anActualClip;
	if (GetClipCursor(&anActualClip) && EqualRect(&anActualClip, &App::cursorClipRect))
		ClipCursor(nullptr);
	App::cursorClipActive = false;
	SetRectEmpty(&App::cursorClipRect);
#else
	App::cursorClipActive = false; // Linux implicit button grabs belong to NativeWindow.
	App::cursorClipRect = {};
#endif
}

void App::UpdateCursorClip()
{
#ifdef _WIN32
	const bool aCanClip = !App::isWindowed && !App::useExternalHWND && App::window != NULL &&
		!App::shuttingDown && !App::sehOccurred && !App::minimized && !App::physMinimized &&
		!App::isDisabled && App::active && GetForegroundWindow() == App::window &&
		App::ddInterface != nullptr;
	if (!aCanClip)
	{
		App::ReleaseCursorClip();
		return;
	}

	RECT aClientRect;
	if (!GetClientRect(App::window, &aClientRect))
	{
		App::ReleaseCursorClip();
		return;
	}
	const Rect& aGameRect = App::ddInterface->mVisibleGameRect;
	RECT aVisible = {
		std::max((LONG)aGameRect.mX, aClientRect.left),
		std::max((LONG)aGameRect.mY, aClientRect.top),
		std::min((LONG)(aGameRect.mX + aGameRect.mWidth), aClientRect.right),
		std::min((LONG)(aGameRect.mY + aGameRect.mHeight), aClientRect.bottom)
	};
	if (aVisible.left >= aVisible.right || aVisible.top >= aVisible.bottom)
	{
		App::ReleaseCursorClip();
		return;
	}

	POINT aTopLeft = { aVisible.left, aVisible.top };
	POINT aBottomRight = { aVisible.right, aVisible.bottom };
	if (!ClientToScreen(App::window, &aTopLeft) || !ClientToScreen(App::window, &aBottomRight))
	{
		App::ReleaseCursorClip();
		return;
	}
	RECT aScreenClip = { aTopLeft.x, aTopLeft.y, aBottomRight.x, aBottomRight.y };

	HMONITOR aMonitor = MonitorFromWindow(App::window, MONITOR_DEFAULTTONEAREST);
	MONITORINFO aMonitorInfo;
	ZeroMemory(&aMonitorInfo, sizeof(aMonitorInfo));
	aMonitorInfo.cbSize = sizeof(aMonitorInfo);
	if (GetMonitorInfo(aMonitor, &aMonitorInfo))
	{
		aScreenClip.left = std::max(aScreenClip.left, aMonitorInfo.rcMonitor.left);
		aScreenClip.top = std::max(aScreenClip.top, aMonitorInfo.rcMonitor.top);
		aScreenClip.right = std::min(aScreenClip.right, aMonitorInfo.rcMonitor.right);
		aScreenClip.bottom = std::min(aScreenClip.bottom, aMonitorInfo.rcMonitor.bottom);
	}
	if (aScreenClip.left >= aScreenClip.right || aScreenClip.top >= aScreenClip.bottom)
	{
		App::ReleaseCursorClip();
		return;
	}
	RECT anActualClip;
	if (GetClipCursor(&anActualClip) && EqualRect(&anActualClip, &aScreenClip))
	{
		App::cursorClipActive = true;
		App::cursorClipRect = aScreenClip;
		return;
	}
	if (ClipCursor(&aScreenClip))
	{
		App::cursorClipActive = true;
		App::cursorClipRect = aScreenClip;
	}
#endif
}

void App::SEHOccured()
{
	App::ReleaseCursorClip();
	App::SetMusicVolume(0);
#ifdef _WIN32
	::ShowWindow(App::window, SW_HIDE);
#endif
	App::sehOccurred = true;
	App::EnforceCursor();
}

std::string App::GetGameSEHInfo()
{
	int aSecLoaded = (RuntimeTick() - App::timeLoaded) / 1000;

	char aTimeStr[16];
	sprintf(aTimeStr, "%02d:%02d:%02d", (aSecLoaded/60/60), (aSecLoaded/60)%60, aSecLoaded%60);
	
	char aThreadIdStr[16];
#ifdef _WIN32
	snprintf(aThreadIdStr, sizeof(aThreadIdStr), "%X", App::primaryThreadId);
#else
	snprintf(aThreadIdStr, sizeof(aThreadIdStr), "%zX", std::hash<NativeThreadId>{}(App::primaryThreadId));
#endif

	std::string anInfoString = 
		"Product: " + App::prodName + "\r\n" +
		"Version: " + App::productVersion + "\r\n";

	anInfoString +=
		"Time Loaded: " + std::string(aTimeStr) + "\r\n"
		"Fullscreen: " + (App::isWindowed ? std::string("No") : std::string("Yes")) + "\r\n"
		"Primary ThreadId: " + aThreadIdStr + "\r\n";	

	anInfoString += "Times Played: 0\r\nBuild Num: " + std::to_string(BuildNumber()) +
        "\r\nBuild Date: " + BuildDate() + "\r\n";
    return anInfoString;
}


void App::Shutdown()
{
	App::WriteDemoBuffer();  // 显式关闭路径最先落盘（atexit 链尾实测不可靠）；幂等可重复调用
	App::ReleaseCursorClip();
	if ((App::primaryThreadId != NativeThreadId{}) && (CurrentNativeThreadIdentity() != App::primaryThreadId))
	{
		App::loadingFailed = true;
	}
	else if (!App::shuttingDown)
	{
		App::exitToTop = true;
		App::shuttingDown = true;

		if (App::playingDemoBuffer)
		{
			//if the music/sfx volume is 0, then it means that in playback
			//someone pressed the "S" key to mute sounds (or that the 
			//sound volume was set to 0 in the first place). Out of politeness,
			//return the system sound volume to what it last was in the game.
			App::SetMusicVolume(App::demoMusicVolume);
			App::SetSfxVolume(App::demoSfxVolume);
		}

		if (App::musicInterface)
			App::musicInterface->StopAllMusic();
		
		if (App::window != NULL)
		{
#ifdef _WIN32
			ShowWindow(App::window, SW_HIDE);
#endif
		}

		if (App::readFromRegistry)
			Profiles::WriteToRegistry();

		if (App::ddInterface && App::ddInterface->mRenderInterface)
			App::ddInterface->mRenderInterface->Flush();
#ifdef _WIN32
        CloseWindowsHdr(App::nativeHdrState);
#endif

		//ImageLib::CloseJPEG2000();
	}
}

void App::DoExit(int theCode)
{
	App::ReleaseCursorClip();
	exit(theCode);
}

void App::UpdateFrames()
{
	if (gUpdateIntervalNs > static_cast<unsigned long long>(INT64_MAX - App::applicationTimeNs))
		throw std::overflow_error("application clock exceeds nanosecond range");
	App::applicationTimeNs += static_cast<std::int64_t>(gUpdateIntervalNs);
	App::updateCount++;
	App::SampleNativeMousePosition();

	if (!App::minimized)
	{
		App::widgetManager->UpdateFrame();
	}

	{
		App::musicInterface->Update();
	}
	{
		App::CleanSharedImages();
	}
}

void App::DoUpdateFramesF(float theFrac)
{
#if defined(PVZ_TEST_SCHEDULER)
    if (SchedulerProbe::active) return;
#endif
	if ((App::vSyncUpdates) && (!App::minimized))
		App::widgetManager->UpdateFrameF(theFrac);
}

bool App::DoUpdateFrames()
{
#if defined(PVZ_TEST_SCHEDULER)
    if (SchedulerProbe::active) return SchedulerProbe::Update();
#endif
	App::RethrowLoadingThreadError();

	// Linux keeps the inherited scheduling policy throughout loading.
	// Only Windows has a legacy priority restoration at this transition.
	if (gScreenSaverActive)
		return false;

	if (App::playingDemoBuffer)
	{
		if ((App::loadingThreadCompleted) && (!App::loaded) && (App::demoLoadingComplete))
		{			
			App::loaded = true;
#ifdef _WIN32
			::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_NORMAL);
#endif
			App::yieldMainThread = false;
			Lawn::LoadingThreadCompleted();
		}

		// Allow one update for a queued call-site command; overdue commands fail
		// explicitly on the next inspection instead of pinning this tick forever.
		if ((App::loaded == App::demoLoadingComplete) &&
		    (App::updateCount != App::lastDemoUpdateCnt || DemoTools::HasPendingCallsite()))
		{
			Lawn::UpdateFrames();
			return true;
		}

		return false;
	}
	else
	{
		if ((App::loadingThreadCompleted) && (!App::loaded))
		{
#ifdef _WIN32
			::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_NORMAL);
#endif
			App::loaded = true;
			App::yieldMainThread = false;
			Lawn::LoadingThreadCompleted();

			if (App::recordingDemoBuffer)
			{
				App::WriteDemoTimingBlock();
				App::demoBuffer.WriteNumBits(0, 1);
				App::demoBuffer.WriteNumBits(DEMO_LOADING_COMPLETE, 5);
			}
		}
				
		Lawn::UpdateFrames();
		return true;
	}
}

void App::Redraw(Rect* theClipRect)
{

    // Native frame ownership is not a DirectDraw lost-surface state. WSI
    // deferral is handled by GpuContext; real failures propagate to WinMain.
    if (App::isDrawing || App::redrawInProgress || App::switchingScreenMode || App::shuttingDown || gScreenSaverActive)
        return;
    if (!App::ddInterface)
        throw std::logic_error("Redraw without a native display");
    App::redrawInProgress = true;
    struct Reset { bool& value; ~Reset() { value = false; } } reset{App::redrawInProgress};
    App::ddInterface->Redraw(theClipRect);
}

///////////////////////////// FPS Stuff

static void CalculateFPS()
{
	gFrameCount++;

	_Font* aFont=UI::GetDebugFont();
	auto& render=*App::ddInterface->mRenderInterface;
	if (gFPSImage==NULL)
		gFPSImage=render.CreateRenderImage(192,aFont->mHeight+4);

	if (gFPSTimer.GetDuration() >= 1000 || gForceDisplay)
	{
		gFPSTimer.Stop();
		if (!gForceDisplay)
			gFPSDisplay = (int)(static_cast<double>(gFrameCount)*1000/gFPSTimer.GetDuration() + 0.5f);
		else
		{
			gForceDisplay = false;
			gFPSDisplay = 0;
		}

		gFPSTimer.Start();
		gFrameCount = 0;

		GpuImageDrawScope drawing(render,gFPSImage);
		Graphics aDrawG(gFPSImage);
		aDrawG.mFont = aFont;
		SexyString aFPS = StrFormat(("FPS: %d"), gFPSDisplay);
		aDrawG.mColor = Color(0x000000);
		aDrawG.FillRect(0,0,gFPSImage->mWidth,gFPSImage->mHeight);
		aDrawG.mColor = Color(0xFFFFFF);
		aDrawG.DrawString(aFPS,2,aFont->mAscent);
	}
}

///////////////////////////// FPS Stuff to draw mouse coords
static void FPSDrawCoords(int theX, int theY)
{
	_Font* aFont=UI::GetDebugFont();
	auto& render=*App::ddInterface->mRenderInterface;
	if (gFPSImage==NULL)
		gFPSImage=render.CreateRenderImage(192,aFont->mHeight+4);

	GpuImageDrawScope drawing(render,gFPSImage);
	Graphics aDrawG(gFPSImage);
	aDrawG.mFont = aFont;
	SexyString aFPS = StrFormat(("%d,%d"),theX,theY);
	aDrawG.mColor = Color(0x000000);
	aDrawG.FillRect(0,0,gFPSImage->mWidth,gFPSImage->mHeight);
	aDrawG.mColor = Color(0xFFFFFF);
	aDrawG.DrawString(aFPS,2,aFont->mAscent);
}

///////////////////////////// Demo TimeLeft Stuff
static void CalculateDemoTimeLeft()
{
	_Font* aFont=UI::GetDebugFont();
	auto& render=*App::ddInterface->mRenderInterface;
	static DWORD aLastTick = 0;

	if (gDemoTimeLeftImage==NULL)
		gDemoTimeLeftImage=render.CreateRenderImage(192,aFont->mHeight+4);

	DWORD aTick = RuntimeTick();
	if (aTick - aLastTick < 1000/App::updateMultiplier)
		return;

	aLastTick = aTick;

	const auto aNumUpdatesLeft = FrameCounterMath::BeforeEnd(App::demoLength, App::updateCount);
	GpuImageDrawScope drawing(render,gDemoTimeLeftImage);
	Graphics aDrawG(gDemoTimeLeftImage);
	aDrawG.mFont = aFont;

	const std::uint64_t aTotalSeconds = static_cast<std::uint64_t>(aNumUpdatesLeft) * App::frameTime / 1000;
	const auto aSeconds = aTotalSeconds%60;
	const auto aMinutes = (aTotalSeconds/60)%60;
	const auto anHours = (aTotalSeconds/3600);

	SexyString aFPS = StrFormat(("%02llu:%02llu:%02llu"), static_cast<unsigned long long>(anHours), static_cast<unsigned long long>(aMinutes), static_cast<unsigned long long>(aSeconds));
	aDrawG.mColor = Color(0x000000);
	aDrawG.FillRect(0,0,gDemoTimeLeftImage->mWidth,gDemoTimeLeftImage->mHeight);
	aDrawG.mColor = Color(0xFFFFFF);
	aDrawG.DrawString(aFPS,2,aFont->mAscent);
}

static void UpdateScreenSaverInfo(DWORD theTick)
{
#ifdef _WIN32
	if (App::isScreenSaver || !App::isPhysWindowed)
		return;

	// Get screen saver timeout		
	static DWORD aPeriodicTick = 0;
	static DWORD aScreenSaverTimeout = 60000;
	static BOOL aScreenSaverEnabled = TRUE;

	if (theTick-aPeriodicTick > 10000)
	{
		aPeriodicTick = theTick;

		int aTimeout = 0;

		SystemParametersInfo(SPI_GETSCREENSAVETIMEOUT,0,&aTimeout,0);
		SystemParametersInfo(SPI_GETSCREENSAVEACTIVE,0,&aScreenSaverEnabled,0);
		aTimeout-=2;

		if (aTimeout < 1)
			aTimeout = 1;

		aScreenSaverTimeout = aTimeout*1000;

		if (!aScreenSaverEnabled)
			gScreenSaverActive = false;

	}

	// Get more accurate last user input time
	if (gGetLastInputInfoFunc)
	{
		LASTINPUTINFO anInfo;
		anInfo.cbSize = sizeof(anInfo);
		if (gGetLastInputInfoFunc(&anInfo))
		{
			// anInfo.dwTime is on the GetTickCount clock, while theTick
			// (SexyGetTickCount) is QPC-derived. Translating before comparing
			// keeps the screensaver idle test on one clock; subtracting the
			// raw values made the game look idle for the whole clock offset
			// and spuriously froze it in a 100% CPU busy loop.
			DWORD aNowGetTick = GetTickCount();
			DWORD aLastInput = anInfo.dwTime;
			if (aLastInput > aNowGetTick)
				aLastInput = aNowGetTick;

			DWORD aQpcLastInput = theTick - (aNowGetTick - aLastInput);
			App::lastUserInputTick = std::max(App::lastUserInputTick, aQpcLastInput);
		}
	}

	if (!aScreenSaverEnabled)
		return;

	DWORD anIdleTime = theTick - App::lastUserInputTick;
	if (gScreenSaverActive)
	{
		BOOL aBool = FALSE;
		if (SystemParametersInfo(SPI_GETSCREENSAVERRUNNING, 0, &aBool, 0))
		{
			if (aBool) // screen saver not off yet
				return;
		}

		if (anIdleTime < aScreenSaverTimeout)
		{
			gScreenSaverActive = false;
			App::widgetManager->MarkAllDirty();
		}
	}
	else if (anIdleTime > aScreenSaverTimeout)
	{
		gScreenSaverActive = true;
	}
#else
	(void)theTick;
	// Session idle/inhibit policy belongs to the compositor; no Win32 query.
#endif
}

bool App::DrawDirtyStuff()
{
#if defined(PVZ_TEST_SCHEDULER)
    if (SchedulerProbe::active) return SchedulerProbe::Draw();
#endif
	MTAutoDisallowRand aDisallowRand;
    // Each scheduled draw gets one screen admission attempt. Once deferred,
    // no later FPS/overlay primitive may start a partial replacement frame.
    auto* render = App::ddInterface->mRenderInterface;
    render->mScreenDrawDeferred = false;


	if (App::showFPS)
	{
		switch(App::showFPSMode)
		{
			case FPS_ShowFPS: CalculateFPS(); break;
			case FPS_ShowCoords:
				if (App::widgetManager!=NULL)
					FPSDrawCoords(App::widgetManager->mLastMouseX, App::widgetManager->mLastMouseY);
				break;
		}

		if (App::playingDemoBuffer)
			CalculateDemoTimeLeft();
	}

	DWORD aStartTime = SexyGetTickCount();

	// Update user input and screen saver info
	static DWORD aPeriodicTick = 0;
	if (aStartTime-aPeriodicTick > 1000)
	{
		aPeriodicTick = aStartTime;
		UpdateScreenSaverInfo(aStartTime);
	}

	if (gScreenSaverActive)
	{
		App::hasPendingDraw = false;
		App::lastDrawWasEmpty = true;
		return false;
	}

	App::isDrawing = true;
    bool drewScreen = App::widgetManager->DrawScreen();
	App::isDrawing = false;
    if (render->mScreenDrawDeferred)
    {
        // WidgetManager preflights before consuming dirty flags. Keep those
        // flags for the next scheduled draw and do not count an absent frame.
        App::hasPendingDraw = false;
        App::lastDrawWasEmpty = true;
        return false;
    }


	if ((drewScreen || (aStartTime - App::lastDrawTick >= 1000) || (App::customCursorDirty)) &&
		((int) (aStartTime - App::nextDrawTick) >= 0))
	{
		App::lastDrawWasEmpty = false;

		App::drawCount++;


		if (App::showFPS)
		{
			Graphics g(App::ddInterface->mScreenImage);
			g.DrawImage(gFPSImage,App::width-gFPSImage->mWidth-10,App::height-gFPSImage->mHeight-10);
		
			if (App::playingDemoBuffer)
				g.DrawImage(gDemoTimeLeftImage,App::width-gDemoTimeLeftImage->mWidth-10,App::height-gFPSImage->mHeight-gDemoTimeLeftImage->mHeight-15);
		}

		DWORD aPreScreenBltTime = SexyGetTickCount();
		App::lastDrawTick = aPreScreenBltTime;

		App::Redraw(NULL);

		// Capture presentation time; Process also samples before scheduling.
		App::UpdateFTimeAcc();

		DWORD aEndTime = SexyGetTickCount();


		if ((App::loadingThreadStarted) && (!App::loadingThreadCompleted))
		{
			int aTotalTime = aEndTime - aStartTime;

			App::nextDrawTick += 35 + std::max(aTotalTime, 15);

			if ((int) (aEndTime - App::nextDrawTick) >= 0)
				App::nextDrawTick = aEndTime;

		}
		else
			App::nextDrawTick = aEndTime;

		App::hasPendingDraw = false;
		App::customCursorDirty = false;

		return true;
	}
	else
	{		
		App::hasPendingDraw = false;
		App::lastDrawWasEmpty = true;
		return false;
	}
}

void App::LogScreenSaverError(const std::string &theError)
{
	static bool firstTime = true;
	char aBuf[512];

	const char *aFlag = firstTime?"w":"a+";
	firstTime = false;

	FILE *aFile = fopen(GetLogFilePath("ScrError.txt").c_str(),aFlag);
	if (aFile != NULL)
	{
		const auto now = std::time(nullptr);
		std::strftime(aBuf, sizeof(aBuf), "%H:%M:%S", std::localtime(&now));
		fprintf(aFile,"%s %s %u\n",theError.c_str(),aBuf,RuntimeTick());
		fclose(aFile);
	}
}

void App::BeginPopup()
{
	App::ReleaseCursorClip();
	if (!App::isPhysWindowed)
	{
		App::noDefer = true;
	}
}

void App::EndPopup()
{
	if (!App::isPhysWindowed)
		App::noDefer = false;

	App::ClearUpdateBacklog();
	App::ClearKeysDown();

	if (App::widgetManager->mDownButtons)
	{
		App::widgetManager->DoMouseUps();
#ifdef _WIN32
		ReleaseCapture();
#endif
	}
	App::UpdateCursorClip();
}

int App::MsgBox(const std::string& theText, const std::string& theTitle, int theFlags)
{
//	if (App::ddInterface && App::ddInterface->mDD)
//		App::ddInterface->mDD->FlipToGDISurface();
	if (App::isScreenSaver)
	{
		App::LogScreenSaverError(theText);
		return IDOK;
	}

	App::BeginPopup();
#ifdef _WIN32
	int aResult = MessageBoxA(App::window, theText.c_str(), theTitle.c_str(), theFlags);
#else
	(void)theFlags;
	fprintf(stderr, "%s: %s\n", theTitle.c_str(), theText.c_str());
	ShowNativeErrorDialog(theText.c_str(), theTitle.c_str());
	int aResult = IDOK;
#endif
	App::EndPopup();

	return aResult;
}

int App::MsgBox(const std::wstring& theText, const std::wstring& theTitle, int theFlags)
{
//	if (App::ddInterface && App::ddInterface->mDD)
//		App::ddInterface->mDD->FlipToGDISurface();
	if (App::isScreenSaver)
	{
		App::LogScreenSaverError(WStringToString(theText));
		return IDOK;
	}

	App::BeginPopup();
#ifdef _WIN32
	int aResult = MessageBoxW(App::window, theText.c_str(), theTitle.c_str(), theFlags);
#else
	(void)theFlags;
	fprintf(stderr, "%s: %s\n", WStringToString(theTitle).c_str(), WStringToString(theText).c_str());
	ShowNativeErrorDialog(WStringToString(theText).c_str(), WStringToString(theTitle).c_str());
	int aResult = IDOK;
#endif
	App::EndPopup();

	return aResult;
}

void App::Popup(const std::string& theString)
{
	if (App::isScreenSaver)
	{
		App::LogScreenSaverError(theString);
		return;
	}

	App::BeginPopup();
	if (!App::shuttingDown)
#ifdef _WIN32
		::MessageBoxA(App::window, theString.c_str(), SexyStringToString((("FATAL ERROR"))).c_str(), MB_APPLMODAL | MB_ICONSTOP);
#else
	{
		fprintf(stderr, "FATAL ERROR: %s\n", theString.c_str());
		ShowNativeErrorDialog(theString.c_str(), "pvz_perf - Fatal error");
	}
#endif
	App::EndPopup();
}

void App::Popup(const std::wstring& theString)
{
	if (App::isScreenSaver)
	{
		App::LogScreenSaverError(WStringToString(theString));
		return;
	}

	App::BeginPopup();
	if (!App::shuttingDown)
#ifdef _WIN32
		::MessageBoxW(App::window, theString.c_str(), SexyStringToWString((("FATAL ERROR"))).c_str(), MB_APPLMODAL | MB_ICONSTOP);
#else
	{
		fprintf(stderr, "FATAL ERROR: %s\n", WStringToString(theString).c_str());
		ShowNativeErrorDialog(WStringToString(theString).c_str(), "pvz_perf - Fatal error");
	}
#endif
	App::EndPopup();
}

void App::SafeDeleteWidget(Widget* theWidget)
{
	WidgetSafeDeleteInfo aWidgetSafeDeleteInfo;
	aWidgetSafeDeleteInfo.mUpdateAppDepth = App::updateAppDepth;
	aWidgetSafeDeleteInfo.mWidget = theWidget;
	App::safeDeleteList.push_back(aWidgetSafeDeleteInfo);
}

void App::HandleNotifyGameMessage(int theType)
{
#ifdef _WIN32
	if (theType==0) // bring to front message
	{
		WINDOWPLACEMENT aWindowPlacement;
		aWindowPlacement.length = sizeof(WINDOWPLACEMENT);
		GetWindowPlacement(App::window, &aWindowPlacement);

		if (aWindowPlacement.showCmd == SW_SHOWMINIMIZED)
			ShowWindow(App::window, SW_RESTORE);

		::SetForegroundWindow(App::window);
	}
#else
	(void)theType;
#endif
}

void App::RehupFocus()
{
	bool wantHasFocus = App::active && !App::minimized;

	if (wantHasFocus != App::hasFocus)
	{					
		App::hasFocus = wantHasFocus;

		if (App::hasFocus)
		{
			if (App::muteOnLostFocus)
				App::Unmute(true);
	
			App::widgetManager->GotFocus();
		}
		else
		{
			if (App::muteOnLostFocus)
				App::Mute(true);
	
			App::widgetManager->LostFocus();
			UI::LostFocus();

#ifdef _WIN32
			ReleaseCapture();
#endif
			App::widgetManager->DoMouseUps();
		}
	}
	App::UpdateCursorClip();
}

void App::ClearKeysDown()
{
	if (App::widgetManager != NULL) // fix stuck alt-key problem
	{
		for (int aKeyNum = 0; aKeyNum < 0xFF; aKeyNum++)
			App::widgetManager->mKeyDown[aKeyNum] = false;
	}
	App::ctrlDown = false;
	App::altDown = false;
}

void App::WriteDemoTimingBlock()
{
	// Demo writing functions can only be called from the main thread and after App::Load
	DBG_ASSERTE(CurrentNativeThreadIdentity() == App::primaryThreadId);

	while (App::updateCount - App::lastDemoUpdateCnt > 15)
	{
		App::demoBuffer.WriteNumBits(15, 4);
		App::lastDemoUpdateCnt += 15;

		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_IDLE, 5);
		App::demoCmdOrder++;
	}
	
	App::demoBuffer.WriteNumBits(App::updateCount - App::lastDemoUpdateCnt, 4);
	App::lastDemoUpdateCnt = App::updateCount;
	App::demoCmdOrder++;
}

bool App::PrepareDemoCommand(bool required)
{
    if (App::demoNeedsCommand)
    {
        DemoTools::ReplayBits bits;
        const auto delta = bits.Read(4);
        const bool shortCommand = bits.Read(1) != 0;
        const int command = static_cast<int>(bits.Read(shortCommand ? 1 : 5));
        DemoTools::ValidatePayload(command, shortCommand, bits);

        App::lastDemoUpdateCnt += delta;
        App::demoIsShortCmd = shortCommand;
        App::demoCmdNum = command;
        App::demoBuffer.mReadBitPos = bits.pos;
        App::demoNeedsCommand = false;
        ++App::demoCmdOrder;
    }

    // Positions wrap at 32 bits. A future tick across UINT_MAX is not overdue.
    const auto elapsed = App::updateCount - App::lastDemoUpdateCnt;
    if (elapsed != 0 && elapsed < 0x80000000U)
        DemoTools::ReplayError("unconsumed command passed its recorded tick");
    if (required && elapsed != 0)
        DemoTools::ReplayError("caller requested a future command");
    return elapsed == 0;
}

void App::RequireDemoCommand(int expected)
{
    App::PrepareDemoCommand(true);
    if (App::demoIsShortCmd || App::demoCmdNum != expected)
        DemoTools::ReplayError("wrong caller; expected command " + std::to_string(expected));
    App::demoNeedsCommand = true;
}

void App::ProcessDemo()
{
	if (App::playingDemoBuffer)
	{
		while (!App::shuttingDown)
		{
			if (App::demoNeedsCommand && App::demoBuffer.AtEnd())
				DemoTools::ReplayError("stream ended without a close command");
			if (App::PrepareDemoCommand(false))
			{
				// Keep one parsed header; its owner may run after a modal wait.
				if (DemoTools::HasPendingCallsite())
					return;
				App::demoNeedsCommand = true;
				
				if (App::demoIsShortCmd)
				{
					switch (App::demoCmdNum)
					{
					case 0:
						{
							int aDeltaX = App::demoBuffer.ReadNumBits(6, true);
							int aDeltaY = App::demoBuffer.ReadNumBits(6, true);
							App::lastDemoMouseX += aDeltaX;
							App::lastDemoMouseY += aDeltaY;

							App::widgetManager->MouseMove(App::lastDemoMouseX, App::lastDemoMouseY);
						}
						break;
					case 1:
						{
							bool down = App::demoBuffer.ReadNumBits(1, false) != 0;
							int aBtnCount = App::demoBuffer.ReadNumBits(3, true);
		
							if (down)
								App::widgetManager->MouseDown(App::lastDemoMouseX, App::lastDemoMouseY, aBtnCount);
							else
								App::widgetManager->MouseUp(App::lastDemoMouseX, App::lastDemoMouseY, aBtnCount);
						}
						break;
					}
				}
				else
				{				
					switch (App::demoCmdNum)
					{
					case DEMO_MOUSE_POSITION:
						{
							App::lastDemoMouseX = App::demoBuffer.ReadNumBits(12, false);
							App::lastDemoMouseY = App::demoBuffer.ReadNumBits(12, false);

							App::widgetManager->MouseMove(App::lastDemoMouseX, App::lastDemoMouseY);
						}
						break;
					case DEMO_ACTIVATE_APP:
						{
							App::active = App::demoBuffer.ReadNumBits(1, false) != 0;

							App::RehupFocus();
							
							if ((App::active) && (!App::isWindowed))
								App::widgetManager->MarkAllDirty();

						}
						break;
					case DEMO_SIZE:
						{
							bool isMinimized = App::demoBuffer.ReadBoolean();

							if ((!App::shuttingDown) && (isMinimized != App::minimized))
							{
								App::minimized = isMinimized;

								// We don't want any sounds (or music) playing while its minimized
								if (App::minimized)
									App::Mute(true);
								else
								{
									App::Unmute(true);
									App::widgetManager->MarkAllDirty();
								}
							}

							App::RehupFocus();
						}
						break;
					case DEMO_MOUSE_WHEEL:
						{
							int aScroll = App::demoBuffer.ReadNumBits(8, true);
							App::widgetManager->MouseWheel(aScroll);
						}
						break;
					case DEMO_KEY_DOWN:
						{
							KeyCode aKeyCode = (KeyCode) App::demoBuffer.ReadNumBits(8, false);
							App::widgetManager->KeyDown(aKeyCode);
						}
						break;
					case DEMO_KEY_UP:
						{
							KeyCode aKeyCode = (KeyCode) App::demoBuffer.ReadNumBits(8, false);
							App::widgetManager->KeyUp(aKeyCode);
						}
						break;
					case DEMO_KEY_CHAR:
						{
							int sizeMult = (int)App::demoBuffer.ReadNumBits(1, false) + 1; // will be 1 for single, 2 for double
							SexyChar aChar = (SexyChar) App::demoBuffer.ReadNumBits(8*sizeMult, false);
							App::widgetManager->KeyChar(aChar);
						}
						break;
					case DEMO_CLOSE:
						Lawn::Shutdown();
						break;
					case DEMO_MOUSE_ENTER:
						App::mouseIn = true;
						App::EnforceCursor();
						break;
					case DEMO_MOUSE_EXIT:
						App::widgetManager->MouseExit(App::lastDemoMouseX, App::lastDemoMouseY);
						App::mouseIn = false;
						App::EnforceCursor();
						break;
					case DEMO_LOADING_COMPLETE:
						App::demoLoadingComplete = true;
						break;
					case DEMO_VIDEO_DATA:
						App::isWindowed = App::demoBuffer.ReadBoolean();
						App::syncRefreshRate = App::demoBuffer.ReadByte();
						break;
					case DEMO_IDLE:
						break;
					default:
						DemoTools::ReplayError("invalid input command");
					}
				}
			}
			else
				break; // Cached header belongs to a future tick.
		}
	}
}

void App::ShowMemoryUsage()
{
    if (App::DeferImageDiagnostics(2)) return;
    ImageDiagnosticActivity active(App::imageDiagnosticsActive);
    const auto records = App::CaptureImageDiagnostics(false);
    if (!records) { App::pendingImageDiagnostics |= 2; return; }
    const auto text = std::string("Renderer: Vulkan (native GPU)\r\n\r\n") +
        DescribeImageDiagnostics(*records);
    App::MsgBox(text, "Image storage diagnostics", MB_OK);
    App::lastTime = SexyGetTickCount();
}

bool App::IsAltKeyUsed(WPARAM wParam)
{
	int aChar = tolower(wParam);
	switch (aChar)
	{
		case 13: // alt-enter
		case 'r': 
			return true;		
		default: 
			return false;
	}
}

void App::DispatchKeyDown(int theKey)
{
#ifdef __linux__
	// Ctrl+Alt+D is a desktop shortcut on several Linux desktops. Consume the
	// replacement chord and only toggle once until D is physically released.
	if (theKey == 'D' && App::widgetManager->mKeyDown[KEYCODE_CONTROL] &&
		App::widgetManager->mKeyDown[KEYCODE_SHIFT] && !App::widgetManager->mKeyDown[KEYCODE_MENU])
	{
		if (!App::widgetManager->mKeyDown['D'])
			App::debugKeysEnabled = !App::debugKeysEnabled;
		App::widgetManager->mKeyDown['D'] = true;
		return;
	}
#else
	if (theKey == 'D' && App::widgetManager->mKeyDown[KEYCODE_CONTROL] &&
		App::widgetManager->mKeyDown[KEYCODE_MENU])
		App::debugKeysEnabled = !App::debugKeysEnabled;
#endif
	if (!App::debugKeysEnabled || !App::DebugKeyDown(theKey))
		App::widgetManager->KeyDown(static_cast<KeyCode>(theKey));
}

bool App::DebugKeyDown(int theKey)
{
	if ((theKey == 'R') && (App::widgetManager->mKeyDown[KEYCODE_MENU]))
	{	
#if !defined(RELEASEFINAL) && !defined(SEXY_DISABLE_MODVAL)
		if (ReparseModValues())
		{
		}
		else
		{
			for (int aKeyNum = 0; aKeyNum < 0xFF; aKeyNum++) // prevent alt from getting stuck
				App::widgetManager->mKeyDown[aKeyNum] = false;
		}
#endif
	}
	else if (theKey == KEYCODE_F3)
	{
		if(App::widgetManager->mKeyDown[KEYCODE_SHIFT])
		{
			App::showFPS = true;
			if (++App::showFPSMode >= Num_FPS_Types)
				App::showFPSMode = 0;
		}
		else
			App::showFPS = !App::showFPS;

		App::widgetManager->MarkAllDirty();

		if (App::showFPS)
		{
			gFPSTimer.Start();
			gFrameCount = 0;
			gFPSDisplay = 0;
			gForceDisplay = true;
		}
	}
	else if (theKey == KEYCODE_F8)
	{
		// Retain the diagnostic shortcut; there is no software/DX mode to toggle.
		App::ShowMemoryUsage();

		return true;
	}
	else if (theKey == KEYCODE_F10)
	{
#ifndef RELEASEFINAL
		if (App::widgetManager->mKeyDown[KEYCODE_CONTROL])
		{
			if (App::updateMultiplier==0.25)
				App::updateMultiplier = 1.0;
			else
				App::updateMultiplier = 0.25;
		}
		else if(App::widgetManager->mKeyDown[KEYCODE_SHIFT])
		{
			App::stepMode = 0;
			App::ClearUpdateBacklog();
		}
		else
			App::stepMode = 1;
#endif

		return true;
	}
	else if (theKey == KEYCODE_F11)
	{
		if (App::widgetManager->mKeyDown[KEYCODE_SHIFT])
			App::DumpProgramInfo();
		else
			App::TakeScreenshot();

		return true;
	}
	else
		return false;

	return false;
}


void App::LoadingThreadProcStub()
{
	EnableDenormalFlushForCurrentThread();
	try
	{
		Lawn::LoadingThreadProc();
	}
	catch (...)
	{
		// Publish the original exception before completion; never let it escape
		// std::thread, or mark a failed load as a successful resource barrier.
		App::loadingThreadError = std::current_exception();
		App::loadingFailed.store(true, std::memory_order_release);
	}

	// Release publishes every resource initialized by LoadingThreadProc before
	// the main thread observes completion.
	App::loadingThreadCompleted.store(true, std::memory_order_release);
}

void App::RethrowLoadingThreadError()
{
	if (App::loadingThreadCompleted.load(std::memory_order_acquire) && App::loadingThreadError)
		std::rethrow_exception(App::loadingThreadError);
}

void App::StartLoadingThread()
{	
	if (!App::loadingThreadStarted.exchange(true, std::memory_order_acq_rel))
	{
		// Decode and upload need equal scheduling priority on a single core.
		// Raising only the main thread can starve the normal-priority loader.
		try
		{
            HostStartLoading(App::LoadingThreadProcStub);
		}
		catch (...)
		{
			App::loadingFailed.store(true, std::memory_order_release);
			App::loadingThreadCompleted.store(true, std::memory_order_release);
			throw;
		}
	}
}

void App::RequestScreenMode(bool wantWindowed)
{
	if (App::switchingScreenMode)
		return;

	bool anEffectiveWindowed = wantWindowed;
	if (App::forceWindowed)
		anEffectiveWindowed = true;
	else if (App::forceFullscreen)
		anEffectiveWindowed = false;


	// Normalize input before either source enters the transaction. This is a
	// state cancellation, not a synthetic MouseUp: Alt+Enter while dragging must
	// not depress the widget that happened to own capture.
#ifdef _WIN32
	if (GetCapture() == App::window)
		ReleaseCapture();
#endif
	if (App::widgetManager != nullptr)
		App::widgetManager->CancelMouseDownState();
	App::ClearKeysDown();

    UI::SwitchScreenMode(anEffectiveWindowed,false);
	if (App::shuttingDown)
		return;

#ifdef _WIN32
    if (App::window)
        SetFocus(App::window);
#endif
	if (App::soundManager != NULL)
		App::soundManager->SetCooperativeWindow(App::window);

	Profiles::WriteToRegistry();
	App::ClearUpdateBacklog(false);
	App::UpdateCursorClip();
}

void App::ApplyScreenMode(bool wantWindowed)
{
	App::RequestScreenMode(wantWindowed);
}

void App::ApplyScreenMode()
{
	UI::SwitchScreenMode(App::isWindowed, true);
}

void App::SetAlphaDisabled(bool isDisabled)
{
	if (App::alphaDisabled != isDisabled)
	{
		App::alphaDisabled = isDisabled;
		App::ddInterface->mVideoOnlyDraw = App::alphaDisabled;
		App::widgetManager->mImage = App::ddInterface->mScreenImage;
		App::widgetManager->MarkAllDirty();
	}
}

void App::ProcessSafeDeleteList()
{
	MTAutoDisallowRand aDisallowRand;

	std::size_t aKeep = 0;
	for (std::size_t i = 0; i < App::safeDeleteList.size(); ++i)
	{
		// Widget destruction can append more entries and move the array.
		const auto anEntry = App::safeDeleteList[i];
		if (App::updateAppDepth <= anEntry.mUpdateAppDepth &&
			anEntry.mWidget->mDeferredDeleteHolds == 0)
		{
			delete anEntry.mWidget;
		}
		else
			App::safeDeleteList[aKeep++] = anEntry;
	}
	App::safeDeleteList.resize(aKeep);
}

void App::UpdateFTimeAcc()
{
	const auto aCurTime = std::chrono::time_point_cast<std::chrono::nanoseconds>(
		FrameDeadline::Clock::now());
	if (App::lastTimeCheck != FrameDeadline::TimePoint{})
	{
		const auto aDeltaTimeNs = static_cast<unsigned long long>(
			std::max<std::int64_t>(0,
				std::chrono::duration_cast<std::chrono::nanoseconds>(
					aCurTime - App::lastTimeCheck).count()));
		if (App::updateFTimeAccNs > UINT64_MAX - aDeltaTimeNs)
			throw std::overflow_error("wall-clock backlog exceeds nanosecond range");
		App::updateFTimeAccNs += aDeltaTimeNs;
		const double aDeltaTime = double(aDeltaTimeNs) / 1'000'000.0;

		if (App::relaxUpdateBacklogCount > 0)
			App::relaxUpdateBacklogCount = std::max(App::relaxUpdateBacklogCount - aDeltaTime, 0.0);
	}

	App::lastTimeCheck = aCurTime;
}

bool App::Process(bool allowSleep)
{
	if (App::loadingFailed)
	{
		App::WaitForLoadingThread();
		App::RethrowLoadingThreadError();
		Lawn::Shutdown();
	}
	
	unsigned long long aFrameIntervalNs;
	double anUpdatesPerUpdateF;

	if (App::vSyncUpdates)
	{
		aFrameIntervalNs = static_cast<unsigned long long>(std::max(
			1.0, std::round(1'000'000'000.0 / App::syncRefreshRate / App::updateMultiplier)));
		anUpdatesPerUpdateF = 1'000'000'000.0 / (App::frameTiming.mIntervalNs * App::syncRefreshRate);
	}
	else
	{
		aFrameIntervalNs = static_cast<unsigned long long>(std::max(
			1.0, std::round(double(App::frameTiming.mIntervalNs) / App::updateMultiplier)));
		anUpdatesPerUpdateF = 1.0;
	}
	// Do we need to fast forward?
	if (App::playingDemoBuffer)
	{
		if (App::updateCount < App::fastForwardToUpdateNum || App::fastForwardToMarker)
		{
            const auto pendingAdvanceNs = static_cast<unsigned long long>(std::min(
                double(UINT64_MAX), std::round(anUpdatesPerUpdateF * double(gUpdateIntervalNs))));
			if (!App::demoMute && !App::fastForwardStep)
			{
				App::demoMute = true;
				App::Mute(true);
			}

			static DWORD aTick = RuntimeTick();
			while (App::updateCount < App::fastForwardToUpdateNum || App::fastForwardToMarker)
			{
				App::ClearUpdateBacklog();
				const auto aLastUpdateCount = App::updateCount;
								
				// Actual updating code below
				//////////////////////////////////////////////////////////////////////////
				
				bool hadRealUpdate = App::DoUpdateFrames();

				if (hadRealUpdate)
				{					
					App::pendingUpdatesAccNs = App::pendingUpdatesAccNs > UINT64_MAX - pendingAdvanceNs
						? UINT64_MAX : App::pendingUpdatesAccNs + pendingAdvanceNs;
					App::pendingUpdatesAccNs = App::pendingUpdatesAccNs >= gUpdateIntervalNs
						? App::pendingUpdatesAccNs - gUpdateIntervalNs : 0;
					App::ProcessSafeDeleteList();

					// Process any extra updates
					while (App::pendingUpdatesAccNs >= gUpdateIntervalNs)
					{						
						// These should just be IDLE commands we have to clear out
						App::ProcessDemo();

						bool hasRealUpdate = App::DoUpdateFrames();
						DBG_ASSERTE(hasRealUpdate);

						if (!hasRealUpdate)
							break;
												
						App::ProcessSafeDeleteList();
						App::pendingUpdatesAccNs -= gUpdateIntervalNs;
					}
										
					App::DoUpdateFramesF((float) anUpdatesPerUpdateF);
					App::ProcessSafeDeleteList();
				}

				//////////////////////////////////////////////////////////////////////////				

				// If the update count doesn't change, its because we are
				//  playing back a demo and need to read more
				if (aLastUpdateCount == App::updateCount)
					return true;

				DWORD aNewTick = RuntimeTick();
				if (aNewTick - aTick >= 1000 || App::fastForwardStep) // let the app draw some
				{
					App::fastForwardStep = false;
					aTick = RuntimeTick();
					App::DrawDirtyStuff();
					return true;
				}
			}
		}

		if (App::demoMute)
		{
			App::demoMute = false;
			App::soundManager->StopAllSounds();
			App::Unmute(true);
		}
	}

	// Make sure we're not paused
	if ((!App::paused) && (App::updateMultiplier > 0))
	{
		unsigned int aStartTime = SexyGetTickCount();
		
		// unsigned int aCurTime = aStartTime; // Unused
		int aCumSleepTime = 0;
		
		// Sample actual elapsed time independently of presentation pacing.
		
		App::UpdateFTimeAcc();

		bool didUpdate = false;
		
		if (App::updateAppState == UPDATESTATE_PROCESS_1)
		{
			if (!App::shuttingDown)
			{
				bool doUpdate = false;
				
				doUpdate = FrameWaitNs(App::updateFTimeAccNs, aFrameIntervalNs, App::framePacingPhaseNs) == 0;


				if (doUpdate)
				{
					// Do VSyncBroken test.  This test fails if we're in fullscreen and
					// "don't vsync" has been forced in Advanced settings up Display Properties
					if ((!App::playingDemoBuffer) && (App::updateMultiplier == 1.0))
					{
						App::vSyncBrokenTestUpdates++;
						if (App::vSyncBrokenTestUpdates >= App::frameTiming.mTargetFps)
						{
							// It has to be running 33% fast to be "broken" (25% = 1/0.800)
							if (aStartTime - App::vSyncBrokenTestStartTick <= 800)
							{
								// The test has to fail 3 times in a row before we decide that
								//  vsync is broken overall
								App::vSyncBrokenCount++;
								if (App::vSyncBrokenCount >= 3)
									App::vSyncBroken = true;
							}
							else
								App::vSyncBrokenCount = 0;

							App::vSyncBrokenTestStartTick = aStartTime;
							App::vSyncBrokenTestUpdates = 0;
						}
					}
					
					// Wall time controls presentation; unconsumed simulation time
					// survives the batch. Overshoot shortens the next interval.
					const auto advanceNs = SimulationTimeFromWallTime(App::updateFTimeAccNs, App::updateMultiplier);
					if (App::pendingUpdatesAccNs > UINT64_MAX - advanceNs)
						throw std::overflow_error("simulation backlog exceeds nanosecond range");
					App::pendingUpdatesAccNs += advanceNs;
					App::framePacingPhaseNs = (App::framePacingPhaseNs % aFrameIntervalNs +
						App::updateFTimeAccNs % aFrameIntervalNs) % aFrameIntervalNs;
					App::updateFTimeAccNs = 0;
					const auto stepNs = TakeSimulationStep(App::pendingUpdatesAccNs,
						App::frameTiming.mIntervalNs, App::simulationPhaseNs);
					if (stepNs) ApplySimulationStep(stepNs);
					bool hadRealUpdate = stepNs == 0 || App::DoUpdateFrames();
					if (hadRealUpdate)
						App::updateAppState = UPDATESTATE_PROCESS_2;
					else
					{
						// A refused update must yield to the native message stage.
						// Otherwise screensaver idle mode pins PROCESS_1 forever:
						// neither input nor DrawDirtyStuff's idle recheck can run.
						App::updateAppState = UPDATESTATE_PROCESS_DONE;
						App::ClearUpdateBacklog(false);
						if (gScreenSaverActive)
						{
							UpdateScreenSaverInfo(SexyGetTickCount());
							if (allowSleep) HostSleepFor(10);
						}
						App::ProcessSafeDeleteList();
						return true;
					}

					App::hasPendingDraw = true;
					didUpdate = true;
				}
			}
		}
		else if (App::updateAppState == UPDATESTATE_PROCESS_2)
		{
			App::updateAppState = UPDATESTATE_PROCESS_DONE;
			
			App::ProcessSafeDeleteList();

			// The update consumes the full sampled wall interval. No catch-up substeps.

			//aNumCalls++;
			App::DoUpdateFramesF((float) anUpdatesPerUpdateF);
			App::ProcessSafeDeleteList();
		
			// Always present after a batch: an over-budget high-FPS target
			// must not keep scheduling updates and starve rendering.
			if (App::hasPendingDraw)
				App::DrawDirtyStuff();
			App::nonDrawCount = 0;

			didUpdate = true;
		}
		
		if (!didUpdate)
		{
			App::updateAppState = UPDATESTATE_PROCESS_DONE;

			App::nonDrawCount = 0;

			if (App::hasPendingDraw)
			{
				App::DrawDirtyStuff();
			}
			else
			{
				// Let us take into account the time it took to draw dirty stuff
				const auto aTimeToNextFrameNs = FrameWaitNs(
					App::updateFTimeAccNs, aFrameIntervalNs, App::framePacingPhaseNs);
				if (aTimeToNextFrameNs > 0)
				{
					if (!allowSleep)
						return false;
					const auto aDeadline = App::lastTimeCheck +
						std::chrono::nanoseconds(aTimeToNextFrameNs);
					const auto aSleepStart = FrameDeadline::Clock::now();
                    HostSleepUntil(aDeadline);
					aCumSleepTime += static_cast<int>(
						std::chrono::duration_cast<std::chrono::milliseconds>(
							FrameDeadline::Clock::now() - aSleepStart).count());
				}
			}
		}

		if (App::yieldMainThread)
		{
			// This is to make sure that the title screen doesn't take up any more than 
			// 1/3 of the processor time

			unsigned int anEndTime = SexyGetTickCount();
			int anElapsedTime = (anEndTime - aStartTime) - aCumSleepTime;
			int aLoadingYieldSleepTime = std::min(250, (anElapsedTime * 2) - aCumSleepTime);

			if (aLoadingYieldSleepTime >= 0)
			{
				if (!allowSleep)
					return false;

				HostSleepFor(aLoadingYieldSleepTime);
			}
		}
	}

	App::ProcessSafeDeleteList();
	return true;
}

void App::DoMainLoop()
{
    while (!App::shuttingDown && !App::loadingFailed)
    {
        App::exitToTop = false;
        HostUpdate();
        HostYield();
    }
}

bool App::UpdateAppStep(bool* updated)
{
#if defined(PVZ_TEST_DIALOG_PUMP)
    if (fixtureNestedPump) return fixtureNestedPump(updated);
#endif
	App::RethrowLoadingThreadError();
	if (App::updateAppDepth == 0) App::ProcessPendingImageDiagnostics();
	if (updated != NULL)
		*updated = false;

	if (App::exitToTop)
		return false;

	if (App::updateAppState == UPDATESTATE_PROCESS_DONE)
		App::updateAppState = UPDATESTATE_MESSAGES;

	struct UpdateDepth
	{
		int& depth;
		explicit UpdateDepth(int& value) noexcept : depth(value) { ++depth; }
		~UpdateDepth() { --depth; }
	} updateDepth(App::updateAppDepth);

	// We update in two stages to avoid doing a Process if our loop termination
	//  condition has already been met by processing windows messages		
	if (App::updateAppState == UPDATESTATE_MESSAGES)
	{
		App::PumpWindowEvents();

		{
			App::ProcessDemo();
		}

		// Drain the native burst in order before advancing the game. Consecutive
		// motion is coalesced; button and key transitions are never dropped.
		{
			while (!App::shuttingDown && !App::deferredMessages.empty())
			{
				App::ProcessDeferredMessages(true);
			}
		}

		// The 100Hz SetTimer stream is gone; do mouse enter/exit bookkeeping once
		// per frame instead.
		{
			if (!App::shuttingDown)
#ifdef _WIN32
				App::ProcessTimerMessage(App::window);
#else
				App::SampleNativeMousePosition();
#endif
		}

		// 鼠标移动抽稀：每帧排水点统一执行一次最新坐标的 MouseMove（对齐
		// 原版 30fps 节流的吸收效果；悬停/拖动延迟一帧=10ms@100fps，可接受）

		App::updateAppState = UPDATESTATE_PROCESS_1;

	}
	else
	{
		// Process changes state by itself
		if (App::stepMode)
		{
			if (App::stepMode==2)
			{
				HostSleepFor(App::frameTime);
				App::updateAppState = UPDATESTATE_PROCESS_DONE; // skip actual update until next step
			}
			else
			{
				App::stepMode = 2;
				App::DoUpdateFrames();
				App::DoUpdateFramesF(1.0f);
				App::DrawDirtyStuff();
			}
		}
		else
		{
			const auto anOldUpdateCnt = App::updateCount;
			App::Process();
			if (updated != NULL)
				*updated = App::updateCount != anOldUpdateCnt;
		}
	}

	return true;
}

bool App::UpdateApp()
{
	bool updated;
	for (;;)
	{
		if (!App::UpdateAppStep(&updated))
			return false;
		if (updated)
			return true;
	}
}

int App::InitDDInterface()
{
    const int result = App::ddInterface->Init(App::window, App::isWindowed);
    if (result != DDInterface::RESULT_OK) return result;
    App::widgetManager->Resize(App::screenBounds,App::ddInterface->mVisibleGameRect);
    App::DemoSyncRefreshRate();
    return result;
}

void App::InitializeNativePresentation()
{
    if(App::isWindowed)App::ResizeWindowClient(App::ddInterface->mRenderInterface->mRenderer->sceneWidth,
        App::ddInterface->mRenderInterface->mRenderer->sceneHeight);
    App::UpdateWindowGeometry();
}


void App::Start()
{
	if (App::shuttingDown || App::loadingFailed)
		return;

	if (App::autoStartLoadingThread)
		App::StartLoadingThread();

    {
        if (!App::isWindowed) {
            App::SetWindowFullscreen(true);
            App::UpdateWindowGeometry();
        }
    }
    // Without scale warm-up, presenting may defer until the first scene.
    App::ddInterface->mRenderInterface->PresentRetainedFrame();
    {
        App::nativeWindowShown=true;
#ifdef _WIN32
        ShowWindow(App::window,SW_SHOW);
        SetForegroundWindow(App::window);
        SetFocus(App::window);
#else
		App::nativeWindow->Show();
#endif
    }
	// Hidden smoke windows do not activate or take the user's focus.
	App::UpdateCursorClip();

#ifdef _WIN32
	timeBeginPeriod(1);
#endif

	DWORD aStartTime = SexyGetTickCount();		

	App::running = true;
	App::lastTime = aStartTime;
	App::lastUserInputTick = aStartTime;
	App::lastTimerTime = aStartTime;
	// Initialization can perform one framework draw before App::Start().  Never let
	// that pre-run idle check carry a stale screen-saver state into the game.
	gScreenSaverActive = false;

	App::DoMainLoop();
	if (App::loadingFailed)
	{
		App::WaitForLoadingThread();
		App::RethrowLoadingThreadError();
	}

	App::running = false;

	App::WaitForLoadingThread();
	App::RethrowLoadingThreadError();
	App::ProcessSafeDeleteList();


#ifdef _WIN32
	timeEndPeriod(1);
#endif


	Profiles::WriteToRegistry();
}

void App::ShowResourceError(bool doExit)
{
	const auto& error=App::resourceManager->mError;
	App::Popup(StrFormat("Resource loading failed.\nError code: %u\nPlan record: %u\nValue: %u\nByte offset: %zu",
		static_cast<unsigned>(error.reason),error.record,error.value,error.offset));
	if (doExit)
		App::DoExit(1);
}

void App::DoParseCmdLine()
{
#ifdef _WIN32
	char* aCmdLine = GetCommandLineA();
	char* aCmdLinePtr = aCmdLine;
	if (aCmdLinePtr[0] == '"')
	{
		aCmdLinePtr = strchr(aCmdLinePtr + 1, '"');
		if (aCmdLinePtr != NULL)
			aCmdLinePtr++;
	}
	
	if (aCmdLinePtr != NULL)
	{
		aCmdLinePtr = strchr(aCmdLinePtr, ' ');
		if (aCmdLinePtr != NULL)
			App::ParseCmdLine(aCmdLinePtr+1);
	}

#endif
	App::cmdLineParsed = true; // Linux main passes argv before Init.
}

void App::ParseCmdLine(const std::string& theCmdLine)
{
	// Command line example:  -play -demofile="game demo.dmo"
	// Results in Lawn::HandleCmdLineParam("-play", ""); Lawn::HandleCmdLineParam("-demofile", "game demo.dmo");
	std::string aCurParamName;
	std::string aCurParamValue;

	//int aSpacePos = 0; // Unused
	bool inQuote = false;
	bool onValue = false;

	for (size_t i = 0; i < theCmdLine.length(); i++)
	{
		char c = theCmdLine[i];
		bool atEnd = false;
		
		if (c == '"')
		{
			inQuote = !inQuote;

			if (!inQuote)
				atEnd = true;
		}
		else if ((c == ' ') && (!inQuote))
			atEnd = true;
		else if (c == '=')
			onValue = true;
		else if (onValue)
			aCurParamValue += c;
		else
			aCurParamName += c;
		
		if (i == theCmdLine.length() - 1)
			atEnd = true;
		
		if (atEnd && !aCurParamName.empty())
		{
			Lawn::HandleCmdLineParam(aCurParamName, aCurParamValue);
			aCurParamName = "";
			aCurParamValue = "";
			onValue = false;
		}	
	}
}

static int GetMaxDemoFileNum(const std::string& theDemoPrefix, int theMaxToKeep, bool doErase)
{
#ifdef _WIN32
	WIN32_FIND_DATAA aData;
	HANDLE aHandle = FindFirstFileA((theDemoPrefix + "*.dmo").c_str(), &aData);
	if (aHandle==INVALID_HANDLE_VALUE)
		return 0;

	typedef std::set<int> IntSet;
	IntSet aSet;

	do {
		int aNum = 0;
		if (sscanf(aData.cFileName,(theDemoPrefix + "%d.dmo").c_str(), &aNum)==1)
			aSet.insert(aNum);

	} while(FindNextFileA(aHandle,&aData));
	FindClose(aHandle);

	IntSet::iterator anItr = aSet.begin();
	if ((int)aSet.size()>theMaxToKeep-1 && doErase)
		DeleteFile(StrFormat((theDemoPrefix + "%d.dmo").c_str(),*anItr).c_str());

	if (aSet.empty())
		return 0;

	anItr = aSet.end();
	--anItr;
	return (*anItr);
#else
	std::set<int> numbers;
	const std::filesystem::path prefix(theDemoPrefix);
	const auto directory = prefix.has_parent_path() ? prefix.parent_path() :
		std::filesystem::path(GetAppDataFolder());
	const auto base = prefix.filename().string();
	for (const auto& entry : std::filesystem::directory_iterator(directory))
	{
		if (!entry.is_regular_file()) continue;
		const auto name = entry.path().filename().string();
		if (!name.starts_with(base) || !name.ends_with(".dmo")) continue;
		int number = 0;
		if (StringToInt(name.substr(base.size(), name.size() - base.size() - 4), &number))
			numbers.insert(number);
	}
	if (doErase && !numbers.empty() && static_cast<int>(numbers.size()) > theMaxToKeep - 1)
		std::filesystem::remove(directory / (base + std::to_string(*numbers.begin()) + ".dmo"));
	return numbers.empty() ? 0 : *numbers.rbegin();
#endif
}

void App::HandleCmdLineParam(const std::string& theParamName, const std::string& theParamValue)
{
	if (theParamName == "-version")
    {
        const std::string version = "Product: " + App::prodName + "\r\nVersion: " + App::productVersion +
            "\r\nBuild Num: " + std::to_string(BuildNumber()) + "\r\nBuild Date: " + BuildDate();
        App::MsgBox(version, "Version Info", MB_ICONINFORMATION | MB_OK);
        App::DoExit(0);
    }
    else if (theParamName == "-play")
	{
		App::playingDemoBuffer = true;
		App::recordingDemoBuffer = false;
	}
	else if (theParamName == "-recnum")
	{
		int aNum = atoi(theParamValue.c_str());
		if (aNum<=0)
			aNum=5;

		int aDemoFileNum = GetMaxDemoFileNum(App::demoPrefix, aNum, true) + 1;
		App::demoFileName = SexyStringToString(StrFormat(StringToSexyString(App::demoPrefix + "%d.dmo").c_str(),aDemoFileNum));
		if (App::demoFileName.length() < 2 || (App::demoFileName[1] != ':' && App::demoFileName[2] != '\\'))
		{
			App::demoFileName = GetAppDataFolder() + App::demoFileName;
		}
		App::recordingDemoBuffer = true;
		App::playingDemoBuffer = false;
		App::ArmDemoFlushAtExit();
	}
	else if (theParamName == "-playnum")
	{
		int aNum = atoi(theParamValue.c_str())-1;
		if (aNum<0)
			aNum=0;

		int aDemoFileNum = GetMaxDemoFileNum(App::demoPrefix, aNum, false)-aNum;
		App::demoFileName = SexyStringToString(StrFormat(StringToSexyString(App::demoPrefix + "%d.dmo").c_str(),aDemoFileNum));
		App::recordingDemoBuffer = false;
		App::playingDemoBuffer = true;
	}
	else if (theParamName == "-record")
	{
		App::recordingDemoBuffer = true;
		App::playingDemoBuffer = false;
		App::ArmDemoFlushAtExit();  // ~SexyAppBase 不保证执行（app 对象可泄漏/快速退出），atexit 已验证可靠
	}
	else if (theParamName == "-demofile")
	{
		App::demoFileName = theParamValue;
		if (App::demoFileName.length() < 2 || (App::demoFileName[1] != ':' && App::demoFileName[2] != '\\'))
		{
			App::demoFileName = GetAppDataFolder() + App::demoFileName;
		}
	}	
	else if (theParamName == "-crash")
	{
		// Try to access NULL
		char* a = 0;
		*a = '!';		
	}
	else if (theParamName == "-nosound")
	{
		App::noSoundNeeded = true;
	}
	else if (theParamName == "-screensaver")
	{
		App::isScreenSaver = true;
	}
	else if (theParamName == "-changedir")
	{
		App::changeDirTo = theParamValue;
	}
	else
	{
		App::Popup((("Invalid command line parameter: ")) + StringToSexyString(theParamName));
		App::DoExit(0);
	}
}

MusicInterface* App::CreateMusicInterface()
{
    return HostCreateMusic(App::noSoundNeeded, App::hiddenWindow);
}


RenderResolution RenderResolution::FromPackage()
{
    constexpr auto marker = "compiled/render-height.txt";
    std::unique_ptr<PFILE, decltype(&p_fclose)> file(p_fopen(marker, "rb"), p_fclose);
    if (!file)
        return {}; // Existing 600p archives predate the resolution marker.
    char bytes[32];
    const auto count = p_fread(bytes, 1, sizeof(bytes), file.get());
    std::string_view value(bytes, count);
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first != std::string_view::npos && count < sizeof(bytes)) {
        const auto last = value.find_last_not_of(" \t\r\n");
        value = value.substr(first, last - first + 1);
        int height = 0;
        const char* end = value.data() + value.size();
        const auto parsed = std::from_chars(value.data(), end, height);
        if (parsed.ec == std::errc{} && parsed.ptr == end && (height == 600 || height == 1200 || height == 2400))
            return {height};
    }
    throw std::runtime_error("main.pak64: compiled/render-height.txt must contain 600, 1200 or 2400");
}

void App::Load()
{
	SEHCatcher::mCrashMessage =
		L"程序发生错误。诊断信息已保存到程序目录的 log\\crash.txt。";

	App::primaryThreadId = CurrentNativeThreadIdentity();
	
	if (App::shuttingDown)
		return;

#ifdef _WIN32
	if (gDSoundDLL==NULL)
	{
		MessageBox(NULL, 
						(("This application requires a compatible DirectX runtime.")),
						(("You need DirectX")), 
						MB_OK | MB_ICONERROR);
		App::DoExit(0);
	}
#endif

	App::isWindowed = true;
	Profiles::ReadFromRegistry();
	gUpdateTicks = static_cast<double>(App::frameTiming.mIntervalNs) / FrameTiming::LegacyTickNs;
	gStepsPerLegacyTick = 1.0 / gUpdateTicks;
	gUpdateIntervalNs = App::frameTiming.mIntervalNs;
	gLegacyTickPhaseNs = 0;
	App::LoadHdrConfig();

#ifdef _WIN32
	if (CheckForVista())
	{
		HMODULE aMod;
		SHGetFolderPathFunc aFunc = (SHGetFolderPathFunc)GetSHGetFolderPath("shell32.dll", &aMod);
		if (aFunc == NULL || aMod == NULL)
			// SHGetFolderPathFunc is shadowed!
			// SHGetFolderPathFunc aFunc = (SHGetFolderPathFunc)GetSHGetFolderPath("shfolder.dll", &aMod);
			aFunc = (SHGetFolderPathFunc)GetSHGetFolderPath("shfolder.dll", &aMod);

		if (aMod != NULL)
		{
			char aPath[MAX_PATH];
			aFunc(NULL, CSIDL_COMMON_APPDATA, NULL, SHGFP_TYPE_CURRENT, aPath);

			std::string aDataPath = RemoveTrailingSlash(aPath) + "\\" + App::fullCompanyName + "\\" + App::prodName;
			SetAppDataFolder(aDataPath + "\\");
			//MkDir(aDataPath);
			//AllowAllAccess(aDataPath);
			if (App::demoFileName.length() < 2 || (App::demoFileName[1] != ':' && App::demoFileName[2] != '\\'))
			{
				App::demoFileName = GetAppDataFolder() + App::demoFileName;
			}

			FreeLibrary(aMod);
		}
	}

	// Test harnesses can override the local profile root explicitly.
	const char* anAppDataOverride = std::getenv("PVZ_APPDATA_DIR");
	if (anAppDataOverride != NULL && anAppDataOverride[0] != '\0')
		SetAppDataFolder(anAppDataOverride);
	else
	{
		// Keep the remake self-contained and never mix its native GOTY saves with
		// files owned by an installed 32-bit release.
		SetAppDataFolder(AddTrailingSlash(App::changeDirTo, true) + "data\\");
	}
#else
	(void)GetAppDataFolder(); // Resolved before settings/logs, stable across chdir.
#endif
	
	if (!App::cmdLineParsed)
		App::DoParseCmdLine();
	if ((App::playingDemoBuffer || App::recordingDemoBuffer) && App::frameTiming.mTargetFps != 100)
		throw std::runtime_error("Legacy demo recording/playback requires targetFps=100");

	if (App::isScreenSaver)
		App::onlyAllowOneCopyToRun = false;


#ifdef _WIN32
	if(gHInstance==NULL)
		gHInstance = (HINSTANCE)GetModuleHandle(NULL);
#endif

	// Change directory
	{
#ifdef _WIN32
		chdir(App::changeDirTo.c_str());
#else
		if (chdir(App::changeDirTo.c_str()) != 0)
			throw std::runtime_error("Cannot select Linux resource directory: " + App::changeDirTo);
#endif
	}

	// The x64 build has exactly one packaged-resource format: the converter's
	// plain main.pak64.  Never mount the official 32-bit/XOR main.pak here.
	if (!Pak::Mount(HostResourceArchivePath()))
	{
		throw std::runtime_error("missing or invalid plain x64 resource archive: main.pak64");
	}
    App::resolution = RenderResolution::FromPackage();

	// Create a message we can use to talk to ourselves inter-process
#ifdef _WIN32
	App::notifyGameMessage = RegisterWindowMessageA("pvz_perf.Notify");

	std::string instanceName="pvz_perf.SingleInstance";
	::SetLastError(ERROR_SUCCESS);
	App::mutex = ::CreateMutexA(NULL, TRUE, instanceName.c_str());
	const DWORD aMutexError = ::GetLastError();
	if (App::mutex == NULL)
	{
		throw std::runtime_error("Unable to create pvz_perf instance mutex: "+std::to_string(aMutexError));
	}
	if (aMutexError == ERROR_ALREADY_EXISTS)
	{
		App::HandleGameAlreadyRunning();
		return;
	}
#else
	// flock lifetime follows the descriptor; a crash releases it automatically.
	if (App::onlyAllowOneCopyToRun)
	{
        const auto path = HostInstanceLockPath();
		App::instanceLockFd = open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
		if (App::instanceLockFd < 0)
			throw std::runtime_error("Cannot open instance lock: " + path);
		if (flock(App::instanceLockFd, LOCK_EX | LOCK_NB) != 0)
		{
			if (errno != EWOULDBLOCK && errno != EAGAIN)
				throw std::runtime_error("Cannot lock instance file: " + path + " (errno " + std::to_string(errno) + ")");
			App::HandleGameAlreadyRunning();
			return;
		}
	}
#endif

	App::randSeed = RuntimeTick();
	SRand(App::randSeed);

	// Set up demo recording stuff
	if (App::playingDemoBuffer)
	{
		std::string anError;
		if (!App::ReadDemoBuffer(anError))
		{
			App::playingDemoBuffer = false;
			App::Popup(anError);
			App::DoExit(0);
		}
	}

	srand(RuntimeTick());

#ifdef _WIN32
	App::RegisterWindowClasses();
#endif
		
	// Let app do something before showing window, or switching to fullscreen mode


	App::widgetManager->Resize(Rect(0, 0, App::width, App::height), Rect(0, 0, App::width, App::height));

	// Keep the requested startup mode even when the desktop work area is smaller
	// than the original 800x600 client area.  A clipped window is recoverable;
	// silently entering exclusive fullscreen changes the user's display mode.

	App::MakeWindow();
	App::DetectTargetFrameRate();
	// Device/window remain hidden while BOTH native chains are materialized and
	// warmed. This happens even when the checkbox is initially off.
	App::InitializeNativePresentation();
		if (App::playingDemoBuffer)
	{
		// Get video data
		
		App::RequireDemoCommand(DEMO_VIDEO_DATA);

		App::isWindowed = App::demoBuffer.ReadBoolean();
		App::syncRefreshRate = App::demoBuffer.ReadByte();
	}

	if (App::soundManager == NULL)
		App::soundManager = new NativeSoundManager(App::noSoundNeeded ? nullptr : App::window);

	App::SetSfxVolume(App::sfxVolume);
	
	App::musicInterface = App::CreateMusicInterface();

	App::SetMusicVolume(App::musicVolume);

	if (App::isScreenSaver)
	{
		App::SetCursor(CURSOR_NONE);
	}

	Lawn::InitializeTrial();

	App::initialized = true;
}

void App::HandleGameAlreadyRunning()
{
	if(App::onlyAllowOneCopyToRun)
	{
		// Notify the other window and then shut ourselves down
#ifdef _WIN32
		if (App::notifyGameMessage != 0)
			PostMessage(HWND_BROADCAST, App::notifyGameMessage, 0, 0);
		App::DoExit(0);
#else
        throw std::runtime_error("Another game process holds " + HostInstanceLockPath());
#endif
	}
}

void App::CopyToClipboard(const std::string& theString)
{
#ifdef _WIN32
	if (App::playingDemoBuffer)
		return;

	HGLOBAL				aGlobalHandle;
	char*				theData;	
	WCHAR*				theWData;

	if (OpenClipboard(App::window))
	{
		EmptyClipboard();

		aGlobalHandle = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, theString.length()+1);
		theData = (char*) GlobalLock(aGlobalHandle);
		strcpy(theData, theString.c_str());
		GlobalUnlock(aGlobalHandle);
		SetClipboardData(CF_TEXT, aGlobalHandle);
		SetClipboardData(CF_OEMTEXT, aGlobalHandle);		
		SetClipboardData(CF_LOCALE, aGlobalHandle);

		int aSize = MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, theString.c_str(), theString.length(), NULL, 0);
		aGlobalHandle = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (aSize + 1) * sizeof(WCHAR));
		theWData = (WCHAR*) GlobalLock(aGlobalHandle);
		MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, theString.c_str(), theString.length(), theWData, aSize);
		theWData[aSize] = '\0';
		GlobalUnlock(aGlobalHandle);
		SetClipboardData(CF_UNICODETEXT, aGlobalHandle);
		
		CloseClipboard();
	}
#else
	if (!App::playingDemoBuffer)
	{
#ifdef __APPLE__
        MacClipboard(&theString);
#elif defined(__linux__) && !defined(__ANDROID__)
        TransferClipboard(&theString);
#else
        ;  // Android：系统剪贴板接入暂缺，空操作
#endif
	}
#endif
}

std::string	App::GetClipboard()
{
#ifdef _WIN32
	HGLOBAL				aGlobalHandle;	
	std::string			aString;

	if (!App::playingDemoBuffer)
	{
		if (OpenClipboard(App::window))
		{
			aGlobalHandle = GetClipboardData(CF_TEXT);	
			if (aGlobalHandle != NULL)
			{
				char* theData = (char*) GlobalLock(aGlobalHandle);
				if (theData != NULL)
				{
					aString = theData;		
					GlobalUnlock(aGlobalHandle);
				}
			}
			
			CloseClipboard();
		}
	}

	App::DemoSyncString(&aString);

	return aString;
#else
	std::string value;
	if (!App::playingDemoBuffer)
	{
#ifdef __APPLE__
        value = MacClipboard(nullptr);
#elif defined(__linux__) && !defined(__ANDROID__)
        value = TransferClipboard(nullptr);
#else
        ;  // Android：系统剪贴板接入暂缺，空操作
#endif
	}
	App::DemoSyncString(&value);
	return value;
#endif
}

void App::SetCursor(int theCursorNum)
{
	App::cursorNum = theCursorNum;
	App::EnforceCursor();
}

void App::EnableCustomCursors(bool enabled)
{
	App::customCursorsEnabled = enabled;
	App::EnforceCursor();
}

Sexy::Image* App::GetImage(const std::string& theFileName, bool commitBits, bool lookForAlphaImage)
{
	ImageLib::Image* loaded = ImageLib::GetImage(theFileName, lookForAlphaImage);
	if (!loaded)
		return nullptr;
	Image* image = nullptr;
	try {
		image = new Image();
		image->AdoptDecodedImage(std::exchange(loaded, nullptr), commitBits);
		return image;
	} catch (...) {
		delete image;
		delete loaded;
		throw;
	}
}

Image* App::CreateColorizedImage(Image* theImage, const Color& theColor)
{
	auto* source=theImage;
	if(!source) throw GpuImageCpuAccess{};
	const GpuImageProcessing processing{0,0,source->mWidth,source->mHeight,
		theColor.mRed,theColor.mGreen,theColor.mBlue,theColor.mAlpha,GpuImageOperation::Colorize};
	return App::ddInterface->mRenderInterface->ProcessImage(source,processing);
}

Image* App::CopyImage(Image* theImage, const Rect& theRect)
{
	auto* source=theImage;
	if(!source) throw GpuImageCpuAccess{};
	const GpuImageProcessing processing{theRect.mX,theRect.mY,theRect.mWidth,theRect.mHeight,
		0,0,0,0,GpuImageOperation::Copy};
	return App::ddInterface->mRenderInterface->ProcessImage(source,processing);
}

Image* App::CopyImage(Image* theImage)
{
	return App::CopyImage(theImage, Rect(0, 0, theImage->mWidth, theImage->mHeight));
}

void App::PlayPannedSample(int theSoundNum, int thePan)
{
	if (!App::soundManager)
		return;

	SoundInstance* aSoundInstance = App::soundManager->GetSoundInstance(theSoundNum);
	if (aSoundInstance != NULL)
	{
		aSoundInstance->SetPan(thePan);
		aSoundInstance->Play(false, true);
	}
}

bool App::IsMuted()
{
	return App::muteCount > 0;
}

void App::Mute(bool autoMute)
{	
	App::muteCount++;
	if (autoMute)
		App::autoMuteCount++;

	App::SetMusicVolume(App::musicVolume);
	App::SetSfxVolume(App::sfxVolume);
}

void App::Unmute(bool autoMute)
{	
	if (App::muteCount > 0)
	{
		App::muteCount--;
		if (autoMute)
			App::autoMuteCount--;
	}

	App::SetMusicVolume(App::musicVolume);
	App::SetSfxVolume(App::sfxVolume);
}


void App::SetMusicVolume(float theVolume)
{
	App::musicVolume = theVolume;

	if (App::musicInterface != NULL)
		App::musicInterface->SetVolume((App::muteCount > 0) ? 0.0f : App::musicVolume);
}

void App::SetSfxVolume(double theVolume)
{
	App::sfxVolume = theVolume;

	if (App::soundManager != NULL)
		App::soundManager->SetVolume((App::muteCount > 0) ? 0.0 : App::sfxVolume);
}

void App::AddGpuImage(Image* image)
{
	AutoCrit anAutoCrit(App::ddInterface->mCritSect);
	App::gpuImageSet.insert(image);
}

void App::RemoveGpuImage(Image* image)
{
	AutoCrit anAutoCrit(App::ddInterface->mCritSect);
	GpuImageSet::iterator anItr = App::gpuImageSet.find(image);
	if (anItr != App::gpuImageSet.end())
		App::gpuImageSet.erase(anItr);

	App::Remove3DData(image);
}

void App::Remove3DData(Image* theMemoryImage)
{
	if (App::ddInterface)
		App::ddInterface->Remove3DData(theMemoryImage);
}

void App::DemoSyncRefreshRate()
{
	App::syncRefreshRate = App::ddInterface->mRefreshRate;

	if (App::recordingDemoBuffer)
	{
		App::WriteDemoTimingBlock();
		App::demoBuffer.WriteNumBits(0, 1);
		App::demoBuffer.WriteNumBits(DEMO_VIDEO_DATA, 5);
		App::demoBuffer.WriteBoolean(App::isWindowed);
		uchar aByte = (uchar) App::syncRefreshRate;
		App::demoBuffer.WriteByte(aByte);
	}
}


// Keep compiled scale programs available, but allocate/warm their image chains
// only while custom scaling is enabled. Disabling releases both mode chains.


static std::string LowerScaleText(const std::string& theText)
{
	std::string aResult = theText;
	for (size_t i = 0; i < aResult.size(); i++)
		aResult[i] = (char)tolower((unsigned char)aResult[i]);
	return aResult;
}

void App::LoadHdrConfig()
{
#if defined(_WIN32) && (defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_D3D12))
    JsonDoc settings;
    settings.LoadFile(SettingsPath());
    App::hdrRequested = settings.GetBool("hdr", false);
    double strength = settings.GetFloat("hdrStrength", 1.0);
    App::scaleHDREnabled = App::hdrRequested;
    if (!std::isfinite(strength) || strength < 0.0 || strength > 1.0)
        throw std::runtime_error("HDR strength must be a finite number in [0,1]");
    App::scaleHDRStrength = static_cast<float>(strength);
#endif
}

// Display brightness anchors come from the active display.
void App::ResolveHDRAutoParams()
{
#if (defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU)) || defined(PVZ_GPU_D3D9)
    App::scaleHDREnabled = false;
#elif defined(_WIN32)
    ResolveWindowsHdr(App::nativeHdrState, App::scaleHDREnabled, App::window,
        App::scaleHDREnabled ? App::TargetMonitor() : nullptr);
    []<class State>(State& state) {
        if constexpr (BuildConfig::Windows == BuildConfig::WindowsApi::Win10) {
            if (!App::scaleHDREnabled) return;
            const auto snapshot = state.observer->Snapshot();
            const auto params = snapshot.display.Params(App::scaleHDRStrength);
            App::scaleHDRPaperWhite = params.paperWhiteNits;
            App::scaleHDRMaxNits = params.peakNits;
            App::scaleHDRReinhardPaperNits = params.reinhardPaperNits;
            App::hdrDisplayRevision = snapshot.revision;
            App::hdrTopologyGeneration = App::nativeMonitorGeneration;
        }
    }(App::nativeHdrState);
#elif defined(__ANDROID__)
    // v3.3 ships Android in SDR until device HDR calibration is validated.
    App::scaleHDREnabled = false;
#else
	if (App::scaleHDREnabled) throw std::runtime_error("Linux HDR output is not implemented");
#endif
}

SharedImageRef App::LoadSharedImage(const std::string& file, unsigned variant,
	bool* isNew, const std::function<Image*()>& load)
{
	const SharedImageMap::key_type key(StringToUpper(file), variant);
	SharedImageRef result;
	std::optional<std::promise<void>> completion;
	std::shared_future<void> ready;
	std::thread::id loaderThread;
	bool inserted;
	{
		AutoCrit lock(App::ddInterface->mCritSect);
		auto [entry, fresh] = App::sharedImageMap.try_emplace(key);
		inserted = fresh;
		if (fresh)
		{
			try
			{
				completion.emplace();
				entry->second.mLoadReady = completion->get_future().share();
				entry->second.mLoaderThread = std::this_thread::get_id();
			}
			catch (...)
			{
				App::sharedImageMap.erase(entry);
				throw;
			}
		}
		result = &entry->second;
		ready = entry->second.mLoadReady;
		loaderThread = entry->second.mLoaderThread;
	}
	if (isNew != nullptr)
		*isNew = inserted;
	if (!inserted)
	{
		if (ready.valid())
		{
			if (loaderThread == std::this_thread::get_id() &&
				ready.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
				throw std::logic_error("Recursive loading of shared image: " + file);
			// Never hold the registry/render lock while waiting for this key.
			ready.get();
		}
		result.mImage=result.mSharedImage->mImage;
		return result;
	}
	Image* image = nullptr;
	try
	{
		// Decode and prepare privately. Other keys and image registration can
		// proceed; waiters keep this map node alive through counted references.
		image = load();
		{
			AutoCrit lock(App::ddInterface->mCritSect);
			result.mSharedImage->mImage = std::exchange(image, nullptr);
			result.mImage=result.mSharedImage->mImage;
			result.mSharedImage->mLoadReady = {};
			result.mSharedImage->mLoaderThread = {};
		}
		completion->set_value();
	}
	catch (...)
	{
		delete image;
		// Publish the actual failure to all existing waiters, then propagate.
		// Keep it on this node until normal zero-reference cache cleanup.
		completion->set_exception(std::current_exception());
		throw;
	}
	return result;
}

SharedImageRef App::SetSharedImage(const std::string& theFileName, unsigned theVariant, Image* theImage, bool* isNew)
{
	// Only the winning insertion adopts the input. A hit never owns/deletes it.
	return App::LoadSharedImage(theFileName, theVariant, isNew, [theImage] { return theImage; });
}

SharedImageRef App::GetPreparedSharedImage(const std::string& file, unsigned variant,
	bool* isNew, const std::function<void(Image*)>& prepare, bool lookForAlphaImage)
{
	return App::LoadSharedImage(file, variant, isNew, [&]
	{
		Image* image = App::GetImage(file, false, lookForAlphaImage);
		try {
			if (image && prepare)
				prepare(image);
			return image;
		} catch (...) {
			delete image;
			throw;
		}
	});
}

SharedImageRef App::GetSharedImage(const std::string& theFileName, unsigned theVariant, bool* isNew)
{
	return App::GetPreparedSharedImage(theFileName, theVariant, isNew, {});
}

void App::CleanSharedImages()
{
	AutoCrit anAutoCrit(App::ddInterface->mCritSect);

	// Consume this notification before scanning. A final reference released
	// during the scan must remain queued for the next cleanup pass.
	if (App::cleanupSharedImages.exchange(false))
	{
		// Delete shared images with reference counts of 0
		// This doesn't occur in ~SharedImageRef because sometimes we can not only access the image
		//  through the SharedImageRef returned by GetSharedImage, but also by calling GetSharedImage
		//  again with the same params -- so we can have instances where we do the 'final' deref on
		//  an image but immediately re-request it via GetSharedImage
		SharedImageMap::iterator aSharedImageItr = App::sharedImageMap.begin();
		while (aSharedImageItr != App::sharedImageMap.end())
		{
			SharedImage* aSharedImage = &aSharedImageItr->second;
			if (aSharedImage->mRefCount == 0)
			{
				delete (aSharedImage->mImage);
				App::sharedImageMap.erase(aSharedImageItr++);
			}
			else
				++aSharedImageItr;
		}

	}
}

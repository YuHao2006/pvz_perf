#pragma once
#include "NativeHandles.h"
#include "misc/FrameTiming.h"
#include <string>
namespace Sexy {
class MusicInterface;
// Selected by the executable's platform target, with no per-frame dispatch.
void HostSleepFor(unsigned int milliseconds);
void HostSleepUntil(FrameDeadline::TimePoint deadline);
void HostYield();
void HostUpdate();
void HostLoadingThreadCompleted();
std::string HostResourceArchivePath();
std::string HostInstanceLockPath();

void HostStartLoading(void (*entry)());
void HostFinishResourcePrewarm();
MusicInterface* HostCreateMusic(bool disabled, NativeWindowHandle window);
}

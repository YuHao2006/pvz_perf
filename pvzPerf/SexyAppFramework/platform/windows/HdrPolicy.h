#pragma once
#include "pvz/BuildConfig.h"
#include "graphics/vulkan/VulkanHdr.h"
#include <memory>

namespace Sexy {
template<bool Enabled>
struct WindowsHdrState {};

template<>
struct WindowsHdrState<true> {
    std::unique_ptr<VulkanHdrDisplayObserver> observer;
};

using NativeWindowsHdrState =
    WindowsHdrState<BuildConfig::Windows == BuildConfig::WindowsApi::Win10>;

template<class State>
inline void CloseWindowsHdr(State& state)
{
    if constexpr (BuildConfig::Windows == BuildConfig::WindowsApi::Win10)
        if (state.observer) state.observer->Close();
}

template<class State>
inline void ResetWindowsHdr(State& state)
{
    if constexpr (BuildConfig::Windows == BuildConfig::WindowsApi::Win10)
        state.observer.reset();
}

template<class State>
inline void ResolveWindowsHdr(State& state, bool& enabled, NativeWindowHandle window, NativeMonitorHandle monitor)
{
    if constexpr (BuildConfig::Windows == BuildConfig::WindowsApi::Win7) {
        enabled = false;
    } else {
        if (!enabled) return;
        if (!window) throw std::logic_error("HDR parameters require the target game window");
        if (!state.observer)
            state.observer = std::make_unique<VulkanHdrDisplayObserver>(monitor);
    }
}
}

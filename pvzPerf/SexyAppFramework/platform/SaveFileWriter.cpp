#include "SaveFileWriter.h"
#include <cerrno>

#include "../misc/ByteCrc.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <process.h>
#elif !defined(__EMSCRIPTEN__)
#include <unistd.h>
#endif

namespace Sexy {
namespace {
FILE* OpenSaveFile(const std::string& path, const char* mode)
{
    auto* file = std::fopen(path.c_str(), mode);
    if (file || errno != ENOENT) return file;

    const auto parent = std::filesystem::path(path).parent_path();
    if (parent.empty()) return nullptr;
    std::error_code error;
    std::filesystem::create_directories(parent, error);
    if (error) return nullptr;
    return std::fopen(path.c_str(), mode);
}
}

bool WriteSaveFile(const std::string& path, const void* bytes, size_t size)
{
#ifdef __EMSCRIPTEN__
    // LocalSaveStorage snapshots MEMFS on close and commits through IndexedDB.
    FILE* file = OpenSaveFile(path, "wb");
    if (!file) return false;
    const bool written = !size || std::fwrite(bytes, 1, size, file) == size;
    return std::fclose(file) == 0 && written;
#else
    static std::atomic<unsigned long> sequence{};
#ifdef _WIN32
    const auto pid = _getpid();
#else
    const auto pid = getpid();
#endif
    const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string staging = path + ".tmp-" + std::to_string(pid) + "-" +
        std::to_string(tick) + "-" + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)) +
        "-" + std::to_string(size) + "-" + std::to_string(UpdateCRC(0, static_cast<const unsigned char*>(bytes), size));
    FILE* file = OpenSaveFile(staging, "wbx");
    if (!file)
    {
        std::fprintf(stderr, "Save staging open failed: %s (errno %d)\n", staging.c_str(), errno);
        return false;
    }
    bool written = (!size || std::fwrite(bytes, 1, size, file) == size) && std::fflush(file) == 0;
#ifdef _WIN32
    written = written && _commit(_fileno(file)) == 0;
#else
    written = written && fsync(fileno(file)) == 0;
#endif
    const int writeError = written ? 0 : errno;
    const int closeResult = std::fclose(file);
    if (written && closeResult == 0)
    {
        std::error_code error;
        std::filesystem::rename(staging, path, error);
#ifdef _WIN32
        // Readers that omit FILE_SHARE_DELETE can briefly block atomic replacement.
        // Retry only the rename, keeping the flushed file and the previous save intact.
        for (DWORD delay : {2u, 5u, 10u, 20u, 40u})
        {
            if (error.value() != ERROR_SHARING_VIOLATION && error.value() != ERROR_LOCK_VIOLATION &&
                error.value() != ERROR_ACCESS_DENIED)
                break;
            Sleep(delay);
            std::filesystem::rename(staging, path, error);
        }
#endif
        if (!error) return true;
        std::fprintf(stderr, "Save replacement failed: %s (%s %d)\n",
            path.c_str(), error.category().name(), error.value());
    }
    else
    {
        std::fprintf(stderr, "Save staging write failed: %s (errno %d)\n",
            staging.c_str(), written ? errno : writeError);
    }
    std::remove(staging.c_str());
    return false;
#endif
}

#ifndef __EMSCRIPTEN__
bool WriteSaveFileOnWorker(const std::string& path, const void* bytes, size_t size)
{
#ifdef _WIN32
    // std::async can reuse a thread-pool worker. Restore its priority before returning it.
    struct RestorePriority
    {
        int previous = GetThreadPriority(GetCurrentThread());
        ~RestorePriority()
        {
            if (previous != THREAD_PRIORITY_ERROR_RETURN)
                SetThreadPriority(GetCurrentThread(), previous);
        }
    } priority;
    if (priority.previous != THREAD_PRIORITY_ERROR_RETURN && priority.previous > THREAD_PRIORITY_LOWEST)
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
#endif
    return WriteSaveFile(path, bytes, size);
}
#endif
}

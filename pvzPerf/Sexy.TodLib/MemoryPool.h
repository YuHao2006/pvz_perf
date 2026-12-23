#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>

// Each length has an independent free list. The owner must return all live
// runs with their original length before clearing or destroying the pool.
template<class T, unsigned GrowCount = 128, unsigned MaxRun = 1>
class MemoryPool
{
    static_assert(GrowCount && MaxRun);

    struct Bucket
    {
        T* free = nullptr;
        T* page = nullptr;
        unsigned used = GrowCount;
    };
    std::array<Bucket, MaxRun> mBuckets{};

    // Reserve enough whole elements for a pointer, even for byte-sized T.
    // A page starts with the previous page link. Only released runs have links.
    static constexpr std::size_t LinkSize()
    {
        return (sizeof(T*) + sizeof(T) - 1) / sizeof(T);
    }

    static constexpr std::size_t Stride(unsigned count)
    {
        return (std::max)(LinkSize(), std::size_t(count));
    }

    static constexpr std::size_t PageSize(unsigned count)
    {
        static_assert(Stride(MaxRun) <= ((std::numeric_limits<std::size_t>::max)() / sizeof(T) - LinkSize()) / GrowCount);
        return LinkSize() + GrowCount * Stride(count);
    }

    static T* ReadLink(const T* address) noexcept
    {
        T* next;
        std::memcpy(&next, address, sizeof(next));
        return next;
    }

    static void Push(Bucket& bucket, T* first) noexcept
    {
        std::memcpy(static_cast<void*>(first), &bucket.free, sizeof(bucket.free));
        bucket.free = first;
    }

    static T* Take(Bucket& bucket, unsigned count)
    {
        if (T* first = bucket.free)
        {
            bucket.free = ReadLink(first);
            return first;
        }
        if (bucket.used == GrowCount)
        {
            T* page = std::allocator<T>{}.allocate(PageSize(count));
            std::memcpy(static_cast<void*>(page), &bucket.page, sizeof(bucket.page));
            bucket.page = page;
            bucket.used = 0;
        }
        return bucket.page + LinkSize() + Stride(count) * bucket.used++;
    }

public:
    MemoryPool() = default;
    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;
    ~MemoryPool() { Clear(); }

    T* Alloc(unsigned count = 1)
    {
        if (count == 0 || count > MaxRun)
            throw std::length_error("Invalid memory pool run length");
        auto& bucket = mBuckets[count - 1];
        T* first = Take(bucket, count);
        if constexpr (requires { T::InitializeRun(first, count); })
        {
            static_assert(noexcept(T::InitializeRun(first, count)));
            T::InitializeRun(first, count);
        }
        else
        {
            try
            {
                std::uninitialized_value_construct_n(first, count);
            }
            catch (...)
            {
                Push(bucket, first);
                throw;
            }
        }
        return first;
    }

    void Free(T* first, unsigned count = 1) noexcept
    {
        if (!first)
            return;
        assert(count && count <= MaxRun);
        std::destroy_n(first, count);
        Push(mBuckets[count - 1], first);
    }

    void Clear() noexcept
    {
        for (unsigned i = 0; i < MaxRun; ++i)
        {
            auto& bucket = mBuckets[i];
            while (T* page = bucket.page)
            {
                bucket.page = ReadLink(page);
                std::allocator<T>{}.deallocate(page, PageSize(i + 1));
            }
            bucket = {};
        }
    }
};

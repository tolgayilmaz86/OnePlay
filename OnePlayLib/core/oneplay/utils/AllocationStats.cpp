/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <oneplay/Base.h>
#include <oneplay/utils/AllocationStats.h>
#include <oneplay/utils/DebugNewStackTrace.h>
#include <oneplay/utils/Profiler.h>

#include <atomic>
#include <cstdlib>
#include <new>

namespace OnePlay::Utils {

    namespace {
        constinit std::atomic<AllocationPolicy> policy{AllocationPolicy::Warn};
        constinit std::atomic<bool> profilingAllocations{false};

#ifdef ONEPLAY_ALLOCATION_STATS
        /** Counters that operator new and delete update from any thread. */
        struct AtomicCounters {
            std::atomic<std::uint64_t> allocations{0};
            std::atomic<std::uint64_t> frees{0};
            std::atomic<std::size_t> liveBytes{0};
            std::atomic<std::size_t> peakBytes{0};

            //----------------------------------------------------------------------------
            void allocate(std::size_t size) noexcept {
                allocations.fetch_add(1, std::memory_order_relaxed);
                raisePeak(liveBytes.fetch_add(size, std::memory_order_relaxed) + size);
            }

            //----------------------------------------------------------------------------
            /** Makes bytes the peak if it is higher than the peak. */
            void raisePeak(std::size_t bytes) noexcept {
                std::size_t peak = peakBytes.load(std::memory_order_relaxed);
                while (bytes > peak && !peakBytes.compare_exchange_weak(peak, bytes, std::memory_order_relaxed)) {
                }
            }

            //----------------------------------------------------------------------------
            void free(std::size_t size) noexcept {
                frees.fetch_add(1, std::memory_order_relaxed);
                liveBytes.fetch_sub(size, std::memory_order_relaxed);
            }

            //----------------------------------------------------------------------------
            [[nodiscard]] AllocationCounters read() const noexcept {
                return {allocations.load(std::memory_order_relaxed), frees.load(std::memory_order_relaxed),
                        liveBytes.load(std::memory_order_relaxed), peakBytes.load(std::memory_order_relaxed)};
            }
        };

        // Constant-initialised, so operator new can use them before any static constructor runs.
        constinit AtomicCounters totalCounters;
        constinit std::array<AtomicCounters, kAllocationTagCount> tagCounters;
        constinit std::atomic<std::uint64_t> unexpectedAllocations{0};

        // The call stack of the first unexpected allocation since printUnexpectedAllocationStack.
        // Taking it claims the flag first, so only one thread writes the trace.
        constinit std::atomic<bool> unexpectedStackTaken{false};
        constinit std::atomic<bool> unexpectedStackReady{false};
        constinit DebugNew::StackTrace unexpectedStack{};

        // The calling thread's tag and scopes.
        constinit thread_local AllocationTag threadTag = AllocationTag::Game;
        constinit thread_local int noAllocationDepth = 0;
        constinit thread_local int allowAllocationDepth = 0;
        constinit thread_local bool handlingUnexpected = false;
#endif
    }  // namespace

    //----------------------------------------------------------------------------
    AllocationStats getAllocationStats() noexcept {
        AllocationStats stats;
#ifdef ONEPLAY_ALLOCATION_STATS
        stats.total = totalCounters.read();
        for (std::size_t i = 0; i < kAllocationTagCount; ++i)
            stats.byTag[i] = tagCounters[i].read();
        stats.unexpected = unexpectedAllocations.load(std::memory_order_relaxed);
#endif
        return stats;
    }

    //----------------------------------------------------------------------------
    std::size_t beginAllocationPeak() noexcept {
#ifdef ONEPLAY_ALLOCATION_STATS
        return totalCounters.peakBytes.exchange(totalCounters.liveBytes.load(std::memory_order_relaxed),
                                                std::memory_order_relaxed);
#else
        return 0;
#endif
    }

    //----------------------------------------------------------------------------
    void endAllocationPeak(std::size_t earlierPeak) noexcept {
#ifdef ONEPLAY_ALLOCATION_STATS
        totalCounters.raisePeak(earlierPeak);
#else
        static_cast<void>(earlierPeak);
#endif
    }

    //----------------------------------------------------------------------------
    const char* getAllocationTagName(AllocationTag tag) noexcept {
        static constexpr std::array<const char*, kAllocationTagCount> kNames{"Engine", "Loading",   "Physics", "Audio",
                                                                             "UI",     "Animation", "AI",      "Game"};
        const auto index = static_cast<std::size_t>(tag);
        return index < kNames.size() ? kNames[index] : "?";
    }

    //----------------------------------------------------------------------------
    void setAllocationPolicy(AllocationPolicy newPolicy) noexcept {
        policy.store(newPolicy, std::memory_order_relaxed);
    }

    //----------------------------------------------------------------------------
    AllocationPolicy getAllocationPolicy() noexcept {
        return policy.load(std::memory_order_relaxed);
    }

    //----------------------------------------------------------------------------
    void setAllocationProfiling(bool enabled) noexcept {
        profilingAllocations.store(enabled, std::memory_order_relaxed);
    }

    namespace detail {
        //----------------------------------------------------------------------------
        bool isProfilingAllocations() noexcept {
            return profilingAllocations.load(std::memory_order_relaxed);
        }
    }  // namespace detail

    //----------------------------------------------------------------------------
    void printUnexpectedAllocationStack() noexcept {
#ifdef ONEPLAY_ALLOCATION_STATS
        if (!unexpectedStackReady.load(std::memory_order_acquire))
            return;
        print("The first of them was made from:\n");
        DebugNew::printStackTrace(unexpectedStack);
        unexpectedStackReady.store(false, std::memory_order_relaxed);
        unexpectedStackTaken.store(false, std::memory_order_release);
#endif
    }

#ifdef ONEPLAY_ALLOCATION_STATS
    namespace detail {

        //----------------------------------------------------------------------------
        AllocationTag currentAllocationTag() noexcept {
            return threadTag;
        }

        //----------------------------------------------------------------------------
        AllocationTag exchangeAllocationTag(AllocationTag tag) noexcept {
            const AllocationTag previous = threadTag;
            threadTag = tag;
            return previous;
        }

        //----------------------------------------------------------------------------
        void addNoAllocationDepth(int change) noexcept {
            noAllocationDepth += change;
        }

        //----------------------------------------------------------------------------
        void addAllowAllocationDepth(int change) noexcept {
            allowAllocationDepth += change;
        }

        //----------------------------------------------------------------------------
        AllocationTag onAllocate(std::size_t size) noexcept {
            const AllocationTag tag = threadTag;
            totalCounters.allocate(size);
            tagCounters[static_cast<std::size_t>(tag)].allocate(size);

            if (noAllocationDepth > 0 && allowAllocationDepth == 0 && !handlingUnexpected) {
                unexpectedAllocations.fetch_add(1, std::memory_order_relaxed);
                handlingUnexpected = true;
                if (bool expected = false; unexpectedStackTaken.compare_exchange_strong(expected, true)) {
                    DebugNew::captureStackTrace(unexpectedStack);
                    unexpectedStackReady.store(true, std::memory_order_release);
                }
                // With Break, the debugger shows the call stack of the allocation from here.
                if (policy.load(std::memory_order_relaxed) == AllocationPolicy::Break)
                    debugBreak();
                handlingUnexpected = false;
            }
            return tag;
        }

        //----------------------------------------------------------------------------
        void onFree(std::size_t size, AllocationTag tag) noexcept {
            totalCounters.free(size);
            tagCounters[static_cast<std::size_t>(tag)].free(size);
        }

    }  // namespace detail
#endif

}  // namespace OnePlay::Utils

#if defined(ONEPLAY_ALLOCATION_STATS) && !defined(GP_USE_MEM_LEAK_DETECTION)
// The global operator new and delete, which count. (The leak-detection build's own, in DebugNew.cpp,
// count too.) Each allocation starts with a header that keeps its size and tag for delete; the header
// keeps the memory after it aligned as operator new must.

namespace {
    struct alignas(__STDCPP_DEFAULT_NEW_ALIGNMENT__) AllocationHeader {
        std::size_t size;
        OnePlay::Utils::AllocationTag tag;
        bool profiled;  // whether Tracy was told of it, so it is told of its free too
    };

    //----------------------------------------------------------------------------
    void* countedAlloc(std::size_t size) noexcept {
        void* memory = std::malloc(size + sizeof(AllocationHeader));
        if (!memory)
            return nullptr;
        auto* header = static_cast<AllocationHeader*>(memory);
        header->size = size;
        header->tag = OnePlay::Utils::detail::onAllocate(size);
        header->profiled = false;
    #ifdef ONEPLAY_TRACY
        if (OnePlay::Utils::detail::isProfilingAllocations()) {
            TracyAlloc(header + 1, size);
            header->profiled = true;
        }
    #endif
        return header + 1;
    }

    //----------------------------------------------------------------------------
    void countedFree(void* p) noexcept {
        if (!p)
            return;
        AllocationHeader* header = static_cast<AllocationHeader*>(p) - 1;
    #ifdef ONEPLAY_TRACY
        if (header->profiled && OnePlay::Utils::detail::isProfilingAllocations())
            TracyFree(p);
    #endif
        OnePlay::Utils::detail::onFree(header->size, header->tag);
        std::free(header);
    }

    //----------------------------------------------------------------------------
    // The engine builds without exceptions: out of memory ends the program.
    void* countedAllocOrAbort(std::size_t size) noexcept {
        void* p = countedAlloc(size);
        if (!p) {
            OnePlay::print("Out of memory: an allocation of %zu bytes failed.\n", size);
            std::abort();
        }
        return p;
    }
}  // namespace

//----------------------------------------------------------------------------
void*
operator new(std::size_t size) {
    return countedAllocOrAbort(size);
}

//----------------------------------------------------------------------------
void*
operator new[](std::size_t size) {
    return countedAllocOrAbort(size);
}

//----------------------------------------------------------------------------
void*
operator new(std::size_t size, const std::nothrow_t&) noexcept {
    return countedAlloc(size);
}

//----------------------------------------------------------------------------
void*
operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return countedAlloc(size);
}

//----------------------------------------------------------------------------
void
operator delete(void* p) noexcept {
    countedFree(p);
}

//----------------------------------------------------------------------------
void
operator delete[](void* p) noexcept {
    countedFree(p);
}

//----------------------------------------------------------------------------
void
operator delete(void* p, std::size_t) noexcept {
    countedFree(p);
}

//----------------------------------------------------------------------------
void
operator delete[](void* p, std::size_t) noexcept {
    countedFree(p);
}

//----------------------------------------------------------------------------
void
operator delete(void* p, const std::nothrow_t&) noexcept {
    countedFree(p);
}

//----------------------------------------------------------------------------
void
operator delete[](void* p, const std::nothrow_t&) noexcept {
    countedFree(p);
}
#endif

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

#ifdef GP_USE_MEM_LEAK_DETECTION

    // The leak report must run once everything else has released its memory, so this file's static
    // objects are constructed before, and destroyed after, the game object and the engine's caches.
    #ifdef _MSC_VER
        // MSVC destroys the "lib" segment after the default "user" segment.
        #pragma warning(disable : 4073)  // initializers put in library initialization area
        #pragma warning(disable : 4324)  // MemoryAllocationRecord is padded to operator new's alignment
        #pragma init_seg(lib)
        #define ONEPLAY_CONSTRUCT_FIRST
    #else
        // GCC and Clang construct lower priorities first; 101 is the lowest one a program may use.
        #define ONEPLAY_CONSTRUCT_FIRST __attribute__((init_priority(101)))
    #endif

    #include <oneplay/utils/AllocationStats.h>
    #include <oneplay/utils/DebugNewStackTrace.h>

    #include <cstdarg>
    #include <cstdint>
    #include <cstdio>
    #include <exception>
    #include <mutex>
    #include <new>
    #include <thread>

bool g_trackStackTrace = true;

// The caller's memory starts right after this record, and operator new must return memory aligned
// for any type (16 bytes on x86-64). Aligning the record rounds its size up to that alignment.
struct alignas(__STDCPP_DEFAULT_NEW_ALIGNMENT__) MemoryAllocationRecord {
    std::uintptr_t address;  // address returned to the caller after allocation
    std::size_t size;        // size of the allocation request
    MemoryAllocationRecord* next;
    MemoryAllocationRecord* prev;
    bool trackStackTrace;                     // whether pc holds the allocation's call stack
    OnePlay::Utils::AllocationTag tag;        // what AllocationStats counts it under
    OnePlay::Utils::DebugNew::StackTrace pc;  // call stack, filled by the platform's captureStackTrace
};

MemoryAllocationRecord* g_memoryAllocations = 0;
int g_memoryAllocationCount = 0;

//----------------------------------------------------------------------------
static std::mutex&
getMemoryAllocationMutex() {
    static std::mutex m;
    return m;
}

// Prints the leak report at program exit.
struct LeakReporter {
    // Create the mutex first, so it is destroyed after this reporter.
    LeakReporter() {
        std::ignore = getMemoryAllocationMutex();
    }

    ~LeakReporter() {
        printMemoryLeaks();
    }
};

static LeakReporter g_leakReporter ONEPLAY_CONSTRUCT_FIRST;

void*
debugAlloc(std::size_t size);
void
debugFree(void* p);

// The allocation profile: call stacks and how often each allocated. A fixed, zero-initialised
// table with open addressing, so recording an allocation never allocates.
struct AllocationProfileEntry {
    OnePlay::Utils::DebugNew::StackTrace trace;
    std::size_t count;
};

static constexpr std::size_t kAllocationProfileSlots = 4096;
static AllocationProfileEntry g_allocationProfile[kAllocationProfileSlots];
static bool g_allocationProfiling = false;
static std::size_t g_allocationProfileDropped = 0;  // allocations not counted: the table was full

//----------------------------------------------------------------------------
// Counts one allocation made from the current call stack. Called with the allocation mutex held.
// Not static: backtrace_symbols() names only exported functions, and stack traces skip this frame
// by name.
void
recordAllocationProfile() {
    OnePlay::Utils::DebugNew::StackTrace trace;
    OnePlay::Utils::DebugNew::captureStackTrace(trace);

    // FNV-1a over the program counters.
    std::uint64_t hash = 14695981039346656037ull;
    for (const std::uintptr_t pc : trace) {
        hash = (hash ^ pc) * 1099511628211ull;
    }

    for (std::size_t probe = 0; probe < kAllocationProfileSlots; ++probe) {
        AllocationProfileEntry& entry = g_allocationProfile[(hash + probe) % kAllocationProfileSlots];
        if (entry.count == 0) {
            entry.trace = trace;
            entry.count = 1;
            return;
        }
        if (entry.trace == trace) {
            ++entry.count;
            return;
        }
    }
    ++g_allocationProfileDropped;
}

//----------------------------------------------------------------------------
void*
operator new(std::size_t size) {
    return debugAlloc(size);
}

//----------------------------------------------------------------------------
void*
operator new[](std::size_t size) {
    return debugAlloc(size);
}

//----------------------------------------------------------------------------
void*
operator new(std::size_t size, const std::nothrow_t&) noexcept {
    return debugAlloc(size);
}

//----------------------------------------------------------------------------
void*
operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return debugAlloc(size);
}

//----------------------------------------------------------------------------
void
operator delete(void* p) noexcept {
    debugFree(p);
}

//----------------------------------------------------------------------------
void
operator delete[](void* p) noexcept {
    debugFree(p);
}

//----------------------------------------------------------------------------
// C++14 sized deallocation: the compiler calls these when it knows the object's size.
void
operator delete(void* p, std::size_t) noexcept {
    debugFree(p);
}

//----------------------------------------------------------------------------
void
operator delete[](void* p, std::size_t) noexcept {
    debugFree(p);
}

//----------------------------------------------------------------------------
void
operator delete(void* p, const std::nothrow_t&) noexcept {
    debugFree(p);
}

//----------------------------------------------------------------------------
void
operator delete[](void* p, const std::nothrow_t&) noexcept {
    debugFree(p);
}

//----------------------------------------------------------------------------
void*
debugAlloc(std::size_t size) {
    // Allocate memory + size for a MemoryAlloctionRecord
    unsigned char* mem = (unsigned char*)malloc(size + sizeof(MemoryAllocationRecord));

    MemoryAllocationRecord* rec = (MemoryAllocationRecord*)mem;

    // Move memory pointer past record
    mem += sizeof(MemoryAllocationRecord);

    std::lock_guard<std::mutex> lock(getMemoryAllocationMutex());
    rec->address = reinterpret_cast<std::uintptr_t>(mem);
    rec->size = size;
    rec->next = g_memoryAllocations;
    rec->prev = 0;

    // Capture the call stack if the user has turned stack tracking on.
    rec->trackStackTrace = g_trackStackTrace;
    if (rec->trackStackTrace)
        OnePlay::Utils::DebugNew::captureStackTrace(rec->pc);
    if (g_allocationProfiling)
        recordAllocationProfile();

    if (g_memoryAllocations)
        g_memoryAllocations->prev = rec;
    g_memoryAllocations = rec;
    ++g_memoryAllocationCount;
    rec->tag = OnePlay::Utils::detail::onAllocate(size);

    return mem;
}

//----------------------------------------------------------------------------
void
debugFree(void* p) {
    if (p == 0)
        return;

    // Backup passed in pointer to access memory allocation record
    void* mem = ((unsigned char*)p) - sizeof(MemoryAllocationRecord);

    MemoryAllocationRecord* rec = (MemoryAllocationRecord*)mem;

    // Sanity check: ensure that address in record matches passed in address
    if (rec->address != reinterpret_cast<std::uintptr_t>(p)) {
        OnePlay::print(
            "[memory] CORRUPTION: Attempting to free memory address with invalid memory "
            "allocation record.\n");
        return;
    }

    // Link this item out
    std::lock_guard<std::mutex> lock(getMemoryAllocationMutex());
    if (g_memoryAllocations == rec)
        g_memoryAllocations = rec->next;
    if (rec->prev)
        rec->prev->next = rec->next;
    if (rec->next)
        rec->next->prev = rec->prev;
    --g_memoryAllocationCount;
    OnePlay::Utils::detail::onFree(rec->size, rec->tag);

    // Free the address from the original alloc location (before mem allocation record)
    free(mem);
}

//----------------------------------------------------------------------------
extern void
printMemoryLeaks() {
    // Dump general heap memory leaks
    if (g_memoryAllocationCount == 0) {
        OnePlay::print("[memory] All HEAP allocations successfully cleaned up (no leaks detected).\n");
    } else {
        OnePlay::print("[memory] WARNING: %d HEAP allocations still active in memory.\n", g_memoryAllocationCount);
        MemoryAllocationRecord* rec = g_memoryAllocations;
        while (rec) {
            if (rec->trackStackTrace) {
                OnePlay::print("[memory] LEAK: HEAP allocation leak at address %#llx of size %zu:\n",
                               static_cast<unsigned long long>(rec->address), rec->size);
                OnePlay::Utils::DebugNew::printStackTrace(rec->pc);
            } else {
                OnePlay::print(
                    "[memory] LEAK: HEAP allocation leak at address %#llx of size %zu (no call stack: it was "
                    "made while setTrackStackTrace was off).\n",
                    static_cast<unsigned long long>(rec->address), rec->size);
            }
            rec = rec->next;
        }
    }
}

//----------------------------------------------------------------------------
void
setTrackStackTrace(bool trackStackTrace) {
    g_trackStackTrace = trackStackTrace;
}

//----------------------------------------------------------------------------
void
toggleTrackStackTrace() {
    g_trackStackTrace = !g_trackStackTrace;
}

//----------------------------------------------------------------------------
void
startAllocationProfile() {
    std::lock_guard<std::mutex> lock(getMemoryAllocationMutex());
    for (AllocationProfileEntry& entry : g_allocationProfile) {
        entry.count = 0;
    }
    g_allocationProfileDropped = 0;
    g_allocationProfiling = true;
}

//----------------------------------------------------------------------------
void
stopAllocationProfile() {
    std::lock_guard<std::mutex> lock(getMemoryAllocationMutex());
    g_allocationProfiling = false;
}

//----------------------------------------------------------------------------
void
printAllocationProfile(std::size_t count) {
    // Called while not profiling, so the allocations made here are not counted.
    std::vector<const AllocationProfileEntry*> entries;
    for (const AllocationProfileEntry& entry : g_allocationProfile) {
        if (entry.count > 0)
            entries.push_back(&entry);
    }
    std::sort(entries.begin(), entries.end(), [](const AllocationProfileEntry* a, const AllocationProfileEntry* b) {
        return a->count > b->count;
    });

    const std::size_t shown = std::min(count, entries.size());
    for (std::size_t i = 0; i < shown; ++i) {
        OnePlay::print("[memory] %zu allocations from:\n", entries[i]->count);
        OnePlay::Utils::DebugNew::printStackTrace(entries[i]->trace);
    }
    if (g_allocationProfileDropped > 0) {
        OnePlay::print("[memory] %zu allocations not counted: the profile table was full.\n",
                       g_allocationProfileDropped);
    }
}

#endif

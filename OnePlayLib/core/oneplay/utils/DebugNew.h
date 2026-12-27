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
#pragma once

#include <oneplay/Base.h>

#include <cstddef>

/**
 * The leak-detection build (ONEPLAY_MEM_LEAK_DETECTION, which defines GP_USE_MEM_LEAK_DETECTION):
 * DebugNew.cpp replaces the global operator new and delete to track every allocation, and reports
 * the ones still live when the program ends, each with the call stack that made it.
 *
 * No macro redefines `new`: placement new, class-specific operators such as Bullet's, and the
 * standard library work as usual.
 */
#ifdef GP_USE_MEM_LEAK_DETECTION

/**
 * Prints all heap leaks with OnePlay::print.
 */
extern void
printMemoryLeaks();

/**
 * Sets whether each allocation records its call stack, for the leak report. On by default; turn it
 * off to load faster, at the cost of reports without locations.
 *
 * @param trackStackTrace Whether to track the stack trace on memory allocations.
 */
void
setTrackStackTrace(bool trackStackTrace);

/**
 * Toggles stack trace tracking on memory allocations.
 */
void
toggleTrackStackTrace();

/**
 * Starts counting allocations by call stack, to find where a steady state (such as a running
 * game's frames) allocates. Counting uses a fixed table, so the profiler itself never allocates.
 * Starting again clears the previous counts.
 */
void
startAllocationProfile();

/**
 * Stops counting allocations by call stack.
 */
void
stopAllocationProfile();

/**
 * Prints the call stacks that allocated most often while the profile ran.
 *
 * @param count How many call stacks to print, busiest first.
 */
void
printAllocationProfile(std::size_t count);
#endif

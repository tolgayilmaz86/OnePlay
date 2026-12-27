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
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Scheduler.h>

#include <algorithm>

namespace OnePlay::Framework {

    //----------------------------------------------------------------------------
    std::uint64_t Scheduler::dueTag(float timeOffset) noexcept {
        const double due = Game::getGameTime() + static_cast<double>(std::max(timeOffset, 0.0f));
        return static_cast<std::uint64_t>(due * 1000.0);
    }

    //----------------------------------------------------------------------------
    void Scheduler::clear() noexcept {
        _timers.disconnectAll();
    }

    //----------------------------------------------------------------------------
    void Scheduler::fire(double frameTime) noexcept {
        // The timers are in the order they are due; each is disconnected as it fires.
        using Visit = TimerSignal::Visit;
        const auto now = static_cast<std::uint64_t>(frameTime * 1000.0);
        _timers.emitIf(
            [now](std::uint64_t due) noexcept {
                return due <= now ? Visit::Call : Visit::Stop;
            },
            false, true, frameTime);
    }

}  // namespace OnePlay::Framework

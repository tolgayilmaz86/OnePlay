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
#include <oneplay/animations/AnimationController.h>
#include <oneplay/framework/Game.h>
#include <oneplay/math/Curve.h>
#include <oneplay/math/Transform.h>

using namespace OnePlay::Math;

namespace OnePlay::Animations {

    //----------------------------------------------------------------------------
    void AnimationController::stopAllAnimations() noexcept {
        for (auto& clip : _runningClips) {
            assert(clip);
            clip->stop();
        }
    }

    //----------------------------------------------------------------------------
    void AnimationController::finalize() noexcept {
        _runningClips.clear();
        _spareNodes.clear();
        _state = STOPPED;
    }

    //----------------------------------------------------------------------------
    void AnimationController::resume() noexcept {
        if (_runningClips.empty())
            _state = IDLE;
        else
            _state = RUNNING;
    }

    //----------------------------------------------------------------------------
    void AnimationController::schedule(AnimationClip* clip) noexcept {
        if (_runningClips.empty()) {
            _state = RUNNING;
        }

        assert(clip);
        if (_spareNodes.empty()) {
            _runningClips.push_back(clip->shared_from_this());
        } else {
            _runningClips.splice(_runningClips.end(), _spareNodes, _spareNodes.begin());
            _runningClips.back() = clip->shared_from_this();
        }
    }

    //----------------------------------------------------------------------------
    std::list<AnimationClipPtr>::iterator AnimationController::release(
        // NOLINTNEXTLINE(performance-unnecessary-value-param): an iterator
        std::list<AnimationClipPtr>::iterator clip) noexcept {
        const auto next = std::next(clip);
        clip->reset();
        _spareNodes.splice(_spareNodes.end(), _runningClips, clip);
        return next;
    }

    //----------------------------------------------------------------------------
    void AnimationController::update(float elapsedTime) noexcept {
        if (_state != RUNNING)
            return;

        Transform::suspendTransformChanged();

        // Loop through running clips and call update() on them.
        auto clipIter = _runningClips.begin();
        while (clipIter != _runningClips.end()) {
            AnimationClipPtr clip = *clipIter;
            assert(clip);

            if (!clip->_animation) {
                clipIter = release(clipIter);  // its animation was released
            } else if (clip->isClipStateBitSet(AnimationClip::_kClipIsRestartedBit)) {
                // If the _kClipIsRestartedBit is set, we should end the clip and
                // move it from where it is in the running clips list to the back.
                clip->finish();
                clip->setClipStateBit(AnimationClip::_kClipIsPlayingBit);
                const auto next = std::next(clipIter);
                if (next == _runningClips.end())
                    continue;  // already the last: update it now
                _runningClips.splice(_runningClips.end(), _runningClips, clipIter);
                clipIter = next;
            } else if (clip->update(elapsedTime)) {
                clipIter = release(clipIter);
            } else {
                clipIter++;
            }
        }

        Transform::resumeTransformChanged();

        if (_runningClips.empty())
            _state = IDLE;
    }

}  // namespace OnePlay::Animations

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
#include <oneplay/core/TypeId.h>
#include <oneplay/input/Gamepad.h>
#include <oneplay/input/Keyboard.h>
#include <oneplay/input/Mouse.h>
#include <oneplay/input/Touch.h>
#include <oneplay/utils/AllocationStats.h>

namespace OnePlay::Framework {

    /**
     * A part of the engine that the game runs every frame, such as the physics controller or the
     * form system. Optional modules add theirs with Game::addModule when they are registered (see
     * registerEngineModules), and Game::getModule finds one.
     *
     * Game calls the modules in the order they were added. A frame runs every module's update, then
     * the game's update, then every module's lateUpdate.
     */
    class Module {
    public:
        /**
         * Destroys the module. Game destroys its modules after finalizing them.
         */
        virtual ~Module() = default;

        /** Returns the identifier Game::getModule looks the module up by. */
        [[nodiscard]] Core::TypeId getModuleTypeId() const noexcept {
            return _typeId;
        }

        /** Called once as the game starts, after every module has been added. */
        virtual void initialize() noexcept {}

        /** Called once as the game shuts down, in the reverse order of adding. */
        virtual void finalize() noexcept {}

        /** Called when the game pauses. */
        virtual void pause() noexcept {}

        /**
         * Called by Game::purgeUnused: forget the cached assets that no one holds any more.
         */
        virtual void purgeUnused() noexcept {}

        /** Called when the game resumes. */
        virtual void resume() noexcept {}

        /** Called every frame before the game's update. elapsedTime is in milliseconds. */
        virtual void update(float elapsedTime) noexcept {}

        /** Called every frame after the game's update. elapsedTime is in milliseconds. */
        virtual void lateUpdate(float elapsedTime) noexcept {}

        /** What the allocations of the module's update and lateUpdate are counted under. */
        [[nodiscard]] virtual Utils::AllocationTag getAllocationTag() const noexcept {
            return Utils::AllocationTag::Engine;
        }

        /** Whether update and lateUpdate also run while the game is paused, with an elapsed time of 0. */
        [[nodiscard]] virtual bool runsWhilePaused() const noexcept {
            return false;
        }

        /**
         * Input events reach the modules before the game. A module that returns true consumes the
         * event, and the game does not see it.
         */
        [[nodiscard]] virtual bool touchEvent(Input::Touch::TouchEvent evt, int x, int y,
                                              unsigned int contactIndex) noexcept {
            return false;
        }

        /** @see touchEvent */
        [[nodiscard]] virtual bool keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept {
            return false;
        }

        /** @see touchEvent */
        [[nodiscard]] virtual bool mouseEvent(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
            return false;
        }

        /** Called when the game's window or canvas changes size. */
        virtual void resizeEvent(unsigned int width, unsigned int height) noexcept {}

        /**
         * Called when a physical gamepad's buttons change.
         *
         * @return true if the module consumed the event; the modules after it then do not get it.
         */
        [[nodiscard]] virtual bool gamepadButtonEvent(Input::Gamepad& gamepad) noexcept {
            return false;
        }

        /**
         * Called when one of a physical gamepad's triggers changes.
         *
         * @return true if the module consumed the event; the modules after it then do not get it.
         */
        [[nodiscard]] virtual bool gamepadTriggerEvent(Input::Gamepad& gamepad, unsigned int index) noexcept {
            return false;
        }

        /**
         * Called when one of a physical gamepad's joysticks moves.
         *
         * @return true if the module consumed the event; the modules after it then do not get it.
         */
        [[nodiscard]] virtual bool gamepadJoystickEvent(Input::Gamepad& gamepad, unsigned int index) noexcept {
            return false;
        }

    protected:
        /**
         * @param typeId Core::typeId<T>() of the module's class, so Game::getModule<T> can find it.
         */
        explicit Module(Core::TypeId typeId) noexcept : _typeId(typeId) {}

    private:
        Core::TypeId _typeId;
    };

}  // namespace OnePlay::Framework

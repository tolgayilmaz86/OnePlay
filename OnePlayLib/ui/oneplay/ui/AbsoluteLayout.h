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
#include <oneplay/core/Factory.h>
#include <oneplay/ui/Layout.h>

namespace OnePlay::UI {

    /**
     * Defines a Layout for forms and containers that requires the user
     * to specify absolute positions for all contained controls.
     */
    class AbsoluteLayout : public Layout {
        friend class Form;
        friend class Container;

    public:
        /**
         * Constructor.
         *
         * @param key Only AbsoluteLayout's own factories can make it.
         */
        explicit AbsoluteLayout(Core::FactoryKey<AbsoluteLayout> /*key*/) noexcept {}

        /**
         * Create an AbsoluteLayout.
         *
         * @return An AbsoluteLayout object.
         */
        [[nodiscard]] static std::shared_ptr<AbsoluteLayout> create() noexcept;

        /**
         * Get the type of this Layout.
         *
         * @return Layout::LAYOUT_ABSOLUTE
         */
        [[nodiscard]] Layout::Type getType() const noexcept override;

    protected:
        /**
         * Update the controls contained by the specified container.
         *
         * An AbsoluteLayout does nothing to modify the layout of controls.
         * It simply calls update() on any control that is dirty.
         *
         * @param container The container to update.
         */
        void update(const Container* container) noexcept override;

    private:
        /*
         * Constructor.
         */
        AbsoluteLayout(const AbsoluteLayout& copy) = delete;
    };

}  // namespace OnePlay::UI

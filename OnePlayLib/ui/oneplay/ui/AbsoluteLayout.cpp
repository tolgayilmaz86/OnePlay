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
#include <oneplay/ui/AbsoluteLayout.h>
#include <oneplay/ui/Container.h>
#include <oneplay/ui/Control.h>

namespace OnePlay::UI {

    static std::weak_ptr<AbsoluteLayout> g_instance;

    //----------------------------------------------------------------------------
    std::shared_ptr<AbsoluteLayout> AbsoluteLayout::create() noexcept {
        auto instance = g_instance.lock();
        if (!instance) {
            instance = std::make_shared<AbsoluteLayout>(Core::FactoryKey<AbsoluteLayout>{});
            g_instance = instance;
        }

        return instance;
    }

    //----------------------------------------------------------------------------
    Layout::Type AbsoluteLayout::getType() const noexcept {
        return Layout::LAYOUT_ABSOLUTE;
    }

    //----------------------------------------------------------------------------
    void AbsoluteLayout::update(const Container* container) noexcept {
        // Nothing to do for absolute layout
    }

}  // namespace OnePlay::UI

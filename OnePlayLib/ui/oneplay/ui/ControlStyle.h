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
#include <oneplay/math/Vector4.h>
#include <oneplay/ui/Font.h>

namespace OnePlay::UI {

    /**
     * How a control draws in one of its states, as one value: its text's font, size, color,
     * alignment and direction, and the control's opacity.
     *
     * Read it with Control::getStyle, change what you need, and give it back with
     * Control::setStyle for the states it is for:
     *
     *     UI::ControlStyle style = button->getStyle(Control::NORMAL);
     *     style.textColor = Vector4(1, 0, 0, 1);
     *     style.fontSize = 24;
     *     button->setStyle(style, Control::NORMAL | Control::HOVER);
     */
    struct ControlStyle {
        /** The font of the text; null for the theme's. */
        FontPtr font;
        /** The size of the text, in pixels; 0 for the font's own size. */
        unsigned int fontSize{0};
        /** The color of the text. */
        Math::Vector4 textColor{Math::Vector4::one()};
        /** Where the text is placed in the control. */
        Font::Justify textAlignment{Font::ALIGN_TOP_LEFT};
        /** Whether the text runs from right to left. */
        bool textRightToLeft{false};
        /** The opacity of the whole control, from 0 (invisible) to 1. */
        float opacity{1.0f};
    };

}  // namespace OnePlay::UI

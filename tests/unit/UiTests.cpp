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

// Fonts, forms and themes that cannot be loaded, each of which fails before anything reaches the GPU,
// and the layout of right-to-left text, which draws nothing. No window is needed.

#include <oneplay/Base.h>
#include <oneplay/core/Factory.h>
#include <oneplay/ui/Font.h>
#include <oneplay/ui/Form.h>
#include <oneplay/ui/FormManager.h>
#include <oneplay/ui/Theme.h>

#include <cstdint>
#include <memory>
#include <string>

#include "TestFiles.h"
#include "TestSupport.h"

using OnePlay::Core::ErrorCode;
using OnePlay::UI::Font;
using OnePlay::UI::Form;
using OnePlay::UI::Theme;

namespace OnePlay::UI {

    /** Makes a font that can lay out text but not draw it: it has glyphs, and no texture. */
    struct FontTestAccess {
        //----------------------------------------------------------------------------
        /** Returns a font of size 10 whose printable ASCII characters are each 10 wide. */
        static FontPtr makeFont() noexcept {
            const FontPtr font = Core::StandaloneCreatableWithKey<Font>::create();
            font->_size = 10;
            font->_glyphCount = 95;
            font->_glyphs = std::make_unique<Font::Glyph[]>(font->_glyphCount);
            for (unsigned int i = 0; i < font->_glyphCount; ++i)
                font->_glyphs[i] = {.code = ' ' + i, .width = 10, .bearingX = 0, .advance = 10, .uvs = {}};
            return font;
        }
    };

}  // namespace OnePlay::UI

namespace {

    constexpr std::uint32_t kTypeFont = 128;

    //----------------------------------------------------------------------------
    /** Whether right-to-left text, laid out from (0, 0) in an area of the given width, has a character at a point. */
    bool hasCharacterAt(const std::string& text, float areaWidth, bool wrap, float x, float y) noexcept {
        OnePlay::Math::Vector2 found;
        const int index = OnePlay::UI::FontTestAccess::makeFont()->getIndexAtLocation(
            text, OnePlay::Graphics::Rectangle(0, 0, areaWidth, 1000), 0, OnePlay::Math::Vector2(x, y), &found,
            Font::ALIGN_TOP_LEFT, wrap, true);
        return index >= 0;
    }

    //----------------------------------------------------------------------------
    /** Returns a font of one size whose glyph count is the given one, and no glyphs. */
    std::string makeFont(std::uint32_t glyphCount) noexcept {
        TestFiles::Bytes font;
        font.str("arial").u32(0);  // family, plain style
        font.u32(1);               // one size
        font.u32(16).str("");      // size 16, no character set
        font.u32(glyphCount);
        return font.data;
    }

}  // namespace

TEST(Font, AFileThatCannotBeLoadedSaysWhyAndACorruptOneAllocatesNothing) {
    EXPECT_EQ(errorOf(Font::create("no/such/font.gpb")), ErrorCode::FileNotFound);

    const std::string path =
        TestFiles::write("font.gpb", TestFiles::makeBundle({{"arial", kTypeFont, makeFont(0x7FFFFFFF)}}));
    EXPECT_EQ(errorOf(Font::create(path)), ErrorCode::InvalidData);
    EXPECT_EQ(errorOf(Font::create(path, "other")), ErrorCode::NotFound);
}

TEST(Form, AFormOrThemeThatCannotBeLoadedSaysWhy) {
    EXPECT_EQ(errorOf(Form::create("no/such/file.form.yaml")), ErrorCode::FileNotFound);
    EXPECT_EQ(errorOf(Form::create(TestFiles::write("not-a-form.form.yaml", "theme: {}\n"))), ErrorCode::InvalidData);

    EXPECT_EQ(errorOf(Theme::create("no/such/file.theme.yaml")), ErrorCode::FileNotFound);
    EXPECT_EQ(errorOf(Theme::create(TestFiles::write("no-texture.theme.yaml", "theme:\n  texture: no/such.png\n"))),
              ErrorCode::FileNotFound);
}

TEST(FormManager, WithoutFormsFindsNothingAndTakesNoInputWithoutTheUiModuleThereIsNone) {
    OnePlay::UI::FormManager forms;
    EXPECT_EQ(forms.getForm("menu"), nullptr);
    EXPECT_EQ(forms.getFocusControl(), nullptr);
    EXPECT_EQ(forms.getActiveControl(0), nullptr);
    EXPECT_EQ(forms.getActiveControl(1000), nullptr);
    EXPECT_FALSE(forms.keyEvent(OnePlay::Input::Keyboard::KEY_PRESS, OnePlay::Input::Keyboard::KEY_TAB));

    // No game runs here, so no UI module: the forms' own functions find no manager.
    EXPECT_EQ(OnePlay::UI::FormManager::find(), nullptr);
    EXPECT_EQ(Form::getFocusControl(), nullptr);
    EXPECT_EQ(Form::getForm("menu"), nullptr);
}

// Each character of the font below is 10 by 10, so the rows of text are at y 0, 10, 20. The long words
// make the text longer than a std::string holds inside itself, so that AddressSanitizer sees a read
// outside it.

TEST(FontRightToLeft, TheWordAfterOneWiderThanTheAreaIsOnTheNextRow) {
    // The wide word goes to the second row, and is cut off there.
    EXPECT_TRUE(hasCharacterAt(std::string(40, 'a') + " b", 100, true, 5, 25));
}

TEST(FontRightToLeft, ALineAfterOneThatStartsWithSpacesIsOnItsOwnRow) {
    for (const bool wrap : {false, true}) {
        SCOPED_TRACE(wrap);
        EXPECT_TRUE(hasCharacterAt("  " + std::string(40, 'a') + "\nb", 1000, wrap, 5, 15));
    }
}

TEST(FontRightToLeft, AnIndentedLineKeepsItsCharacters) {
    for (const bool wrap : {false, true}) {
        SCOPED_TRACE(wrap);
        EXPECT_TRUE(hasCharacterAt(std::string(40, 'a') + "\n    b", 1000, wrap, 45, 15));
    }
}

TEST(FontRightToLeft, ALineOfSpacesTakesARow) {
    for (const bool wrap : {false, true}) {
        SCOPED_TRACE(wrap);
        EXPECT_TRUE(hasCharacterAt(std::string(40, 'a') + "\n   \nbc", 1000, wrap, 45, 25));
    }
}

TEST(FontRightToLeft, TextAfterALeadingLineBreakStartsOnTheSecondRow) {
    for (const bool wrap : {false, true}) {
        SCOPED_TRACE(wrap);
        EXPECT_FALSE(hasCharacterAt("\n" + std::string(40, 'a'), 1000, wrap, 5, 5));
        EXPECT_TRUE(hasCharacterAt("\n" + std::string(40, 'a'), 1000, wrap, 395, 15));
    }
}

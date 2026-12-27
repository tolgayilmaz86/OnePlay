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

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace OnePlay::Core {

    /**
     * Text of at most Capacity characters, kept inside the object: copying or storing one never
     * allocates. Longer text is cut off; wasTruncated() says so.
     *
     * @tparam Capacity The most characters it holds.
     */
    template <std::size_t Capacity>
    class InlineString {
    public:
        /** Makes an empty string. */
        constexpr InlineString() noexcept = default;

        /**
         * Copies text, cut off after Capacity characters.
         *
         * @param text The text.
         */
        constexpr InlineString(std::string_view text) noexcept  // NOLINT(google-explicit-constructor)
            : _size(std::min(text.size(), Capacity))
            , _truncated(text.size() > Capacity) {
            // NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage): _size bounds the copy
            std::copy_n(text.data(), _size, _chars.data());
            _chars[_size] = '\0';
        }

        /** Returns the text. */
        [[nodiscard]] constexpr std::string_view view() const noexcept {
            return {_chars.data(), _size};
        }

        /** Returns the text; it lives as long as this object. */
        [[nodiscard]] constexpr operator std::string_view() const noexcept {  // NOLINT(google-explicit-constructor)
            return view();
        }

        /** Returns the text as a C string. */
        [[nodiscard]] constexpr const char* c_str() const noexcept {
            return _chars.data();
        }

        /** Returns how many characters it holds. */
        [[nodiscard]] constexpr std::size_t size() const noexcept {
            return _size;
        }

        /** Returns whether it holds no characters. */
        [[nodiscard]] constexpr bool empty() const noexcept {
            return _size == 0;
        }

        /** Returns whether the text it was made from was longer than Capacity. */
        [[nodiscard]] constexpr bool wasTruncated() const noexcept {
            return _truncated;
        }

        /** Returns whether it holds the given text. */
        [[nodiscard]] constexpr bool operator==(std::string_view text) const noexcept {
            return view() == text;
        }

    private:
        std::array<char, Capacity + 1> _chars{};
        std::size_t _size{0};
        bool _truncated{false};
    };

}  // namespace OnePlay::Core

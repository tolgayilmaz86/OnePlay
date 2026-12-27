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

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/**
 * A reader for the part of YAML that the engine's data files use.
 *
 * Supported:
 * - block mappings and block sequences, nested by indentation with spaces;
 * - `- key: value` sequence items, and a sequence at the same indentation as its key;
 * - flow collections on one line, which may nest: `[1, 2]`, `{a: 1, b: [1, 2]}`;
 * - plain, 'single-quoted' and "double-quoted" scalars (escapes \" \\ \n \t);
 * - `#` comments at the start of a line or after a space;
 * - an optional `---` first line, and CRLF line endings.
 *
 * Anything else, such as anchors, aliases, tags, block scalars (| and >), tabs in indentation,
 * flow collections over several lines and duplicate keys, is reported as an error with its line
 * number. Every scalar is kept as text; the reader does not guess numbers or booleans.
 */
namespace OnePlay::Utils::Yaml {

    /**
     * One value in a YAML document: a scalar, a mapping or a sequence.
     */
    struct Node {
        enum class Kind : uint8_t {
            Scalar,
            Mapping,
            Sequence,
        };

        Kind kind{Kind::Scalar};

        /** The text of a scalar. */
        std::string scalar{};

        /** The keys of a mapping, in file order. keys[i] belongs to children[i]. */
        std::vector<std::string> keys{};

        /** The values of a mapping, or the items of a sequence, in file order. */
        std::vector<Node> children{};

        /** The 1-based line the value starts on, for error messages. */
        int line{0};

        /**
         * Tells whether this is a scalar.
         *
         * @return True for a scalar, false for a mapping or sequence.
         */
        [[nodiscard]] bool isScalar() const noexcept {
            return kind == Kind::Scalar;
        }

        /**
         * Tells whether this is a mapping.
         *
         * @return True for a mapping, false for a scalar or sequence.
         */
        [[nodiscard]] bool isMapping() const noexcept {
            return kind == Kind::Mapping;
        }

        /**
         * Tells whether this is a sequence.
         *
         * @return True for a sequence, false for a scalar or mapping.
         */
        [[nodiscard]] bool isSequence() const noexcept {
            return kind == Kind::Sequence;
        }
    };

    /**
     * Parses a YAML document.
     *
     * @param text The whole document.
     * @param fileName The file the text came from; used only in error messages.
     *
     * @return The document's top-level value (an empty mapping for an empty document), or nothing if
     *         the text uses a feature the reader does not support or is not valid YAML. The reason is
     *         logged as an error, with the file name and line number.
     */
    [[nodiscard]] std::optional<Node> parse(std::string_view text, std::string_view fileName) noexcept;

}  // namespace OnePlay::Utils::Yaml

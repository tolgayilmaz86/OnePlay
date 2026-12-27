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
#include <oneplay/utils/YamlReader.h>

#include <algorithm>
#include <format>

namespace {
    LOG_DECLARE_MODULE(Yaml);
}

namespace OnePlay::Utils::Yaml {

    namespace {

        /**
         * A line that holds content: its indentation, and its text without the indentation, the
         * comment and trailing spaces.
         */
        struct Line {
            int number{0};
            int indent{0};
            std::string text{};
        };

        /**
         * Reads one document. The first error stops the parse; later calls see failed() and return.
         */
        /**
         * The deepest nesting of mappings, sequences and flow collections a document may have. The
         * parser recurses once per level, and a browser build has a 1 MB stack; the engine's own
         * files nest a few levels deep.
         */
        constexpr int kMaxNestingDepth = 64;

        class Parser {
        public:
            explicit Parser(std::string_view fileName) noexcept : _fileName(fileName) {}

            [[nodiscard]] std::optional<Node> parseDocument(std::string_view text) noexcept;

        private:
            void splitLines(std::string_view text) noexcept;
            [[nodiscard]] Node parseBlock(int indent) noexcept;
            [[nodiscard]] Node parseMapping(int indent) noexcept;
            [[nodiscard]] Node parseSequence(int indent) noexcept;
            [[nodiscard]] Node parseEntryValue(std::string_view inlineValue, int keyIndent, int lineNumber) noexcept;
            [[nodiscard]] Node parseInlineValue(std::string_view text, int lineNumber) noexcept;
            [[nodiscard]] Node parseFlow(std::string_view text, size_t& position, int lineNumber) noexcept;
            [[nodiscard]] Node parseFlowScalar(std::string_view text, size_t& position, std::string_view stopCharacters,
                                               int lineNumber) noexcept;
            [[nodiscard]] std::string parseQuoted(std::string_view text, size_t& position, int lineNumber) noexcept;
            [[nodiscard]] std::string parsePlainScalar(std::string_view text, int lineNumber) noexcept;
            [[nodiscard]] bool splitKey(std::string_view text, std::string& key, std::string_view& value,
                                        int lineNumber) noexcept;
            void addEntry(Node& mapping, std::string key, Node value, int lineNumber) noexcept;
            [[nodiscard]] bool atLine(int indent) const noexcept;
            void fail(int lineNumber, std::string_view message) noexcept;

            [[nodiscard]] bool failed() const noexcept {
                return _failed;
            }

            /** Counts one more level of nesting for its lifetime; false if that is one too many. */
            class NestingLevel {
            public:
                explicit NestingLevel(Parser& parser) noexcept : _parser(parser) {
                    ++_parser._depth;
                }

                ~NestingLevel() {
                    --_parser._depth;
                }

                NestingLevel(const NestingLevel&) = delete;
                NestingLevel& operator=(const NestingLevel&) = delete;

                [[nodiscard]] bool tooDeep() const noexcept {
                    return _parser._depth > kMaxNestingDepth;
                }

            private:
                Parser& _parser;
            };

            std::string_view _fileName;
            std::vector<Line> _lines{};
            size_t _next{0};
            int _depth{0};
            bool _failed{false};
        };

    }  // namespace

    //----------------------------------------------------------------------------
    std::optional<Node> parse(std::string_view text, std::string_view fileName) noexcept {
        Parser parser(fileName);
        return parser.parseDocument(text);
    }

    namespace {

        //----------------------------------------------------------------------------
        bool isSpace(char c) noexcept {
            return c == ' ' || c == '\t';
        }

        //----------------------------------------------------------------------------
        std::string_view trim(std::string_view text) noexcept {
            while (!text.empty() && isSpace(text.front()))
                text.remove_prefix(1);
            while (!text.empty() && (isSpace(text.back()) || text.back() == '\r'))
                text.remove_suffix(1);
            return text;
        }

        //----------------------------------------------------------------------------
        /**
         * Tells whether a line holds a sequence item: a dash on its own, or a dash and a space.
         */
        bool isSequenceItem(std::string_view text) noexcept {
            return text == "-" || (text.size() >= 2 && text[0] == '-' && text[1] == ' ');
        }

        //----------------------------------------------------------------------------
        /**
         * Finds the colon that ends the key of `key: value`: the first colon followed by a space or the
         * end of the line, outside quotes and brackets. Returns npos if the text is not `key: value`.
         */
        size_t findKeySeparator(std::string_view text) noexcept {
            int depth = 0;
            char quote = 0;
            for (size_t i = 0; i < text.size(); ++i) {
                const char c = text[i];
                if (quote != 0) {
                    if (c == '\\' && quote == '"')
                        ++i;
                    else if (c == quote)
                        quote = 0;
                } else if (c == '"' || c == '\'')
                    quote = c;
                else if (c == '[' || c == '{')
                    ++depth;
                else if (c == ']' || c == '}')
                    --depth;
                else if (c == ':' && depth == 0 && (i + 1 == text.size() || isSpace(text[i + 1])))
                    return i;
            }
            return std::string_view::npos;
        }

        //----------------------------------------------------------------------------
        /**
         * Returns the line without its comment. A `#` starts a comment at the start of the line or after
         * a space, and never inside quotes, so `file.material#id` and `"#ff0000ff"` stay intact.
         */
        std::string_view stripComment(std::string_view text) noexcept {
            char quote = 0;
            for (size_t i = 0; i < text.size(); ++i) {
                const char c = text[i];
                if (quote != 0) {
                    if (c == '\\' && quote == '"')
                        ++i;
                    else if (c == quote)
                        quote = 0;
                } else if (c == '"' || c == '\'') {
                    quote = c;
                } else if (c == '#' && (i == 0 || isSpace(text[i - 1]))) {
                    return text.substr(0, i);
                }
            }
            return text;
        }

        //----------------------------------------------------------------------------
        std::optional<Node> Parser::parseDocument(std::string_view text) noexcept {
            splitLines(text);
            if (failed())
                return std::nullopt;

            if (_lines.empty()) {
                Node empty;
                empty.kind = Node::Kind::Mapping;
                return empty;
            }

            Node root = parseBlock(_lines.front().indent);
            if (!failed() && _next < _lines.size())
                fail(_lines[_next].number, "this line is indented less than the first line of the file");

            if (failed())
                return std::nullopt;
            return root;
        }

        //----------------------------------------------------------------------------
        void Parser::splitLines(std::string_view text) noexcept {
            int number = 0;
            while (!text.empty() || number == 0) {
                const size_t end = text.find('\n');
                std::string_view raw = text.substr(0, end);
                text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
                ++number;

                size_t indent = 0;
                while (indent < raw.size() && raw[indent] == ' ')
                    ++indent;
                const std::string_view content = trim(stripComment(raw.substr(indent)));
                if (content.empty())
                    continue;

                if (raw[indent] == '\t') {
                    fail(number, "indent with spaces; tabs are not allowed in YAML indentation");
                    return;
                }
                if (_lines.empty() && content == "---")
                    continue;
                if (content == "---" || content == "...") {
                    fail(number, "only one document per file is supported");
                    return;
                }

                _lines.push_back({number, static_cast<int>(indent), std::string(content)});
            }
        }

        //----------------------------------------------------------------------------
        /**
         * Parses the mapping or sequence whose lines start at the given indentation.
         */
        Node Parser::parseBlock(int indent) noexcept {
            const NestingLevel level(*this);
            if (level.tooDeep()) {
                fail(_lines[_next].number, "the document nests too deeply");
                return {};
            }

            if (isSequenceItem(_lines[_next].text))
                return parseSequence(indent);
            return parseMapping(indent);
        }

        //----------------------------------------------------------------------------
        Node Parser::parseMapping(int indent) noexcept {
            Node mapping;
            mapping.kind = Node::Kind::Mapping;
            mapping.line = _lines[_next].number;

            while (!failed() && atLine(indent)) {
                const Line& line = _lines[_next];
                if (isSequenceItem(line.text)) {
                    fail(line.number, "a list item cannot follow a key of the same mapping");
                    break;
                }

                std::string key;
                std::string_view inlineValue;
                if (!splitKey(line.text, key, inlineValue, line.number))
                    break;

                const int lineNumber = line.number;
                const std::string valueText(inlineValue);  // line may move when the value is parsed
                ++_next;
                Node value = parseEntryValue(valueText, indent, lineNumber);
                addEntry(mapping, std::move(key), std::move(value), lineNumber);
            }

            if (!failed() && _next < _lines.size() && _lines[_next].indent > indent)
                fail(_lines[_next].number, "this line is indented more than the key above it");
            return mapping;
        }

        //----------------------------------------------------------------------------
        /**
         * Parses the value of `key: value`. The value is on the key's line, or it is the block below the
         * key: indented more, or a sequence at the key's own indentation.
         */
        Node Parser::parseEntryValue(std::string_view inlineValue, int keyIndent, int lineNumber) noexcept {
            if (!inlineValue.empty())
                return parseInlineValue(inlineValue, lineNumber);

            if (_next < _lines.size()) {
                const Line& below = _lines[_next];
                if (below.indent > keyIndent)
                    return parseBlock(below.indent);
                if (below.indent == keyIndent && isSequenceItem(below.text))
                    return parseSequence(keyIndent);
            }

            Node empty;
            empty.line = lineNumber;
            return empty;
        }

        //----------------------------------------------------------------------------
        Node Parser::parseSequence(int indent) noexcept {
            Node sequence;
            sequence.kind = Node::Kind::Sequence;
            sequence.line = _lines[_next].number;

            while (!failed() && atLine(indent) && isSequenceItem(_lines[_next].text)) {
                Line& line = _lines[_next];
                const int lineNumber = line.number;

                // Skip "-" and the spaces after it. What follows is the item, starting at a deeper column.
                size_t start = 1;
                while (start < line.text.size() && line.text[start] == ' ')
                    ++start;
                if (start >= line.text.size()) {
                    ++_next;
                    sequence.children.push_back(parseEntryValue({}, indent, lineNumber));
                    continue;
                }

                std::string rest = line.text.substr(start);
                if (isSequenceItem(rest) || findKeySeparator(rest) != std::string_view::npos) {
                    // "- key: value" or "- - item": the item is a block whose first line starts here.
                    line.indent += static_cast<int>(start);
                    line.text = std::move(rest);
                    sequence.children.push_back(parseBlock(line.indent));
                    continue;
                }

                ++_next;
                sequence.children.push_back(parseInlineValue(rest, lineNumber));
            }

            return sequence;
        }

        //----------------------------------------------------------------------------
        /**
         * Parses a value written on one line: a flow collection or a scalar.
         */
        Node Parser::parseInlineValue(std::string_view text, int lineNumber) noexcept {
            if (text.front() == '[' || text.front() == '{') {
                size_t position = 0;
                Node value = parseFlow(text, position, lineNumber);
                if (!failed() && !trim(text.substr(position)).empty())
                    fail(lineNumber, "unexpected text after the closing bracket");
                return value;
            }

            Node scalar;
            scalar.line = lineNumber;
            if (text.front() == '"' || text.front() == '\'') {
                size_t position = 0;
                scalar.scalar = parseQuoted(text, position, lineNumber);
                if (!failed() && !trim(text.substr(position)).empty())
                    fail(lineNumber, "unexpected text after the closing quote");
                return scalar;
            }

            scalar.scalar = parsePlainScalar(text, lineNumber);
            return scalar;
        }

        //----------------------------------------------------------------------------
        /**
         * Parses a flow collection that starts at text[position], and moves position past its end.
         */
        Node Parser::parseFlow(std::string_view text, size_t& position, int lineNumber) noexcept {
            const NestingLevel level(*this);
            if (level.tooDeep()) {
                fail(lineNumber, "the document nests too deeply");
                position = text.size();
                return {};
            }

            const bool isMapping = text[position] == '{';
            const char close = isMapping ? '}' : ']';
            ++position;

            Node collection;
            collection.kind = isMapping ? Node::Kind::Mapping : Node::Kind::Sequence;
            collection.line = lineNumber;

            auto skipSpaces = [&] {
                while (position < text.size() && isSpace(text[position]))
                    ++position;
            };

            skipSpaces();
            if (position < text.size() && text[position] == close) {
                ++position;
                return collection;
            }

            while (!failed()) {
                skipSpaces();
                if (position >= text.size()) {
                    fail(lineNumber, "a [ ] or { } list must close on the line it starts on");
                    break;
                }

                if (isMapping) {
                    Node keyNode = parseFlowScalar(text, position, ":,}", lineNumber);
                    if (failed())
                        break;
                    if (position >= text.size() || text[position] != ':') {
                        fail(lineNumber, "expected 'key: value' inside { }");
                        break;
                    }
                    ++position;
                    skipSpaces();
                    Node value = parseFlowScalar(text, position, ",}", lineNumber);
                    addEntry(collection, std::move(keyNode.scalar), std::move(value), lineNumber);
                } else {
                    collection.children.push_back(parseFlowScalar(text, position, ",]", lineNumber));
                }
                if (failed())
                    break;

                skipSpaces();
                if (position < text.size() && text[position] == ',') {
                    ++position;
                    continue;
                }
                if (position < text.size() && text[position] == close) {
                    ++position;
                    break;
                }
                fail(lineNumber, isMapping ? "expected ',' or '}'" : "expected ',' or ']'");
            }

            return collection;
        }

        //----------------------------------------------------------------------------
        /**
         * Parses one value inside a flow collection: a nested collection, a quoted scalar, or plain text
         * up to one of the stop characters.
         */
        Node Parser::parseFlowScalar(std::string_view text, size_t& position, std::string_view stopCharacters,
                                     int lineNumber) noexcept {
            if (position < text.size() && (text[position] == '[' || text[position] == '{'))
                return parseFlow(text, position, lineNumber);

            Node scalar;
            scalar.line = lineNumber;
            if (position < text.size() && (text[position] == '"' || text[position] == '\'')) {
                scalar.scalar = parseQuoted(text, position, lineNumber);
                return scalar;
            }

            const size_t end = std::min(text.find_first_of(stopCharacters, position), text.size());
            scalar.scalar = parsePlainScalar(trim(text.substr(position, end - position)), lineNumber);
            position = end;
            return scalar;
        }

        //----------------------------------------------------------------------------
        /**
         * Parses a quoted scalar that starts at text[position], and moves position past the closing
         * quote. In '...' a quote is written '', and in "..." the escapes \" \\ \n and \t work.
         */
        std::string Parser::parseQuoted(std::string_view text, size_t& position, int lineNumber) noexcept {
            const char quote = text[position++];
            std::string result;
            while (position < text.size()) {
                const char c = text[position++];
                if (c == quote) {
                    if (quote == '\'' && position < text.size() && text[position] == '\'') {
                        result += '\'';
                        ++position;
                        continue;
                    }
                    return result;
                }
                if (c == '\\' && quote == '"' && position < text.size()) {
                    const char escaped = text[position++];
                    switch (escaped) {
                        case 'n': result += '\n'; break;
                        case 't': result += '\t'; break;
                        case '"':
                        case '\\':
                        case '/': result += escaped; break;
                        default:
                            fail(lineNumber, "unsupported escape in \"...\"; use \\\" \\\\ \\n or \\t");
                            return result;
                    }
                    continue;
                }
                result += c;
            }

            fail(lineNumber, "a quoted value must close on the line it starts on");
            return result;
        }

        //----------------------------------------------------------------------------
        /**
         * Checks plain (unquoted) text and returns it. Text that starts with a character YAML reserves
         * for a feature this reader does not support is an error, so the file stays valid YAML.
         */
        std::string Parser::parsePlainScalar(std::string_view text, int lineNumber) noexcept {
            if (text.empty())
                return {};

            switch (text.front()) {
                case '&':
                case '*': fail(lineNumber, "anchors (&) and aliases (*) are not supported"); return {};
                case '!': fail(lineNumber, "tags (!) are not supported"); return {};
                case '|':
                case '>':
                    fail(lineNumber, "block scalars (| and >) are not supported; write the text on one line");
                    return {};
                case '@':
                case '`':
                case '%':
                case '?': fail(lineNumber, "a value that starts with @ ` % or ? must be quoted"); return {};
                default: break;
            }
            return std::string(text);
        }

        //----------------------------------------------------------------------------
        /**
         * Splits `key: value` into its key, unquoted if it was quoted, and the text of its value.
         */
        bool Parser::splitKey(std::string_view text, std::string& key, std::string_view& value,
                              int lineNumber) noexcept {
            const size_t separator = findKeySeparator(text);
            if (separator == std::string_view::npos) {
                fail(lineNumber, "expected 'key: value'; a line inside a mapping needs a colon and a space");
                return false;
            }

            const std::string_view keyText = trim(text.substr(0, separator));
            if (!keyText.empty() && (keyText.front() == '"' || keyText.front() == '\'')) {
                size_t position = 0;
                key = parseQuoted(keyText, position, lineNumber);
                if (!failed() && position != keyText.size())
                    fail(lineNumber, "unexpected text after the quoted key");
            } else {
                key = parsePlainScalar(keyText, lineNumber);
            }

            value = trim(text.substr(separator + 1));
            return !failed();
        }

        //----------------------------------------------------------------------------
        void Parser::addEntry(Node& mapping, std::string key, Node value, int lineNumber) noexcept {
            if (std::ranges::find(mapping.keys, key) != mapping.keys.end()) {
                fail(lineNumber, std::format("the key '{}' appears twice in the same mapping", key));
                return;
            }
            mapping.keys.push_back(std::move(key));
            mapping.children.push_back(std::move(value));
        }

        //----------------------------------------------------------------------------
        /**
         * Tells whether the next line exists and starts at exactly this indentation.
         */
        bool Parser::atLine(int indent) const noexcept {
            return _next < _lines.size() && _lines[_next].indent == indent;
        }

        //----------------------------------------------------------------------------
        void Parser::fail(int lineNumber, std::string_view message) noexcept {
            if (_failed)
                return;
            _failed = true;
            Log::Error("{}:{}: {}", _fileName, lineNumber, message);
        }

    }  // namespace

}  // namespace OnePlay::Utils::Yaml

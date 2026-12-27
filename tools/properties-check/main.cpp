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

/**
 * Checks the YAML reader behind Properties::create.
 *
 *     properties-check --self-test
 *         Parses short YAML examples, good and bad, and checks the result of each.
 *
 *     properties-check FILE.yaml...
 *         Loads each FILE.yaml and the older-format FILE beside it through Properties::create,
 *         and checks that both give the same tree after inheritance and variables. Use it before
 *         deleting a file that tools/convert_to_yaml.py converted.
 *
 * Exits with 0 when every check passes, and 1 otherwise.
 */

#include <oneplay/Base.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/utils/YamlReader.h>

#include <cstdio>
#include <memory>
#include <regex>
#include <string>
#include <vector>

using OnePlay::Scenes::Properties;
namespace Yaml = OnePlay::Utils::Yaml;

namespace {

    int runSelfTest() noexcept;
    int compareFiles(const std::vector<std::string>& yamlFiles) noexcept;

}  // namespace

//----------------------------------------------------------------------------
int
main(int argc, char** argv) {
    std::vector<std::string> arguments(argv + 1, argv + argc);
    if (arguments.empty()) {
        std::fputs("usage: properties-check --self-test | FILE.yaml...\n", stderr);
        return 1;
    }
    if (arguments.front() == "--self-test")
        return runSelfTest();
    return compareFiles(arguments);
}

namespace {

    //----------------------------------------------------------------------------
    /**
     * Writes a numeric list the same way whatever its spacing, so "600,600" and "600, 600" match.
     */
    std::string normalizeValue(const std::string& value) noexcept {
        static const std::regex numberList(R"(\s*[-+.\deE]+(\s*,\s*[-+.\deE]+)+\s*)");
        if (!std::regex_match(value, numberList))
            return value;
        std::string result;
        for (char c : value) {
            if (c == ' ' || c == '\t')
                continue;
            result += c;
            if (c == ',')
                result += ' ';
        }
        return result;
    }

    //----------------------------------------------------------------------------
    /**
     * Writes a namespace and everything below it as indented text, one entry per line. Property
     * values are read through getString, so variables are already resolved.
     */
    void dump(Properties* properties, int depth, std::string& out) noexcept {
        const std::string indent(static_cast<size_t>(depth) * 2, ' ');
        out += indent + "[" + properties->getNamespace() + " " + properties->getId() + "]\n";

        properties->rewind();
        while (const auto* property = properties->getNextProperty()) {
            const std::string name = property->name;
            out += indent + "  " + name + " = " + normalizeValue(std::string(properties->getString(name))) + "\n";
        }

        properties->rewind();
        while (Properties* child = properties->getNextNamespace())
            dump(child, depth + 1, out);
        properties->rewind();
    }

    //----------------------------------------------------------------------------
    /**
     * Prints the first line where two dumps differ, with its line number.
     */
    void printFirstDifference(const std::string& expected, const std::string& actual) noexcept {
        size_t start = 0;
        int line = 1;
        while (true) {
            const size_t expectedEnd = expected.find('\n', start);
            const size_t actualEnd = actual.find('\n', start);
            const std::string expectedLine = expected.substr(start, expectedEnd - start);
            const std::string actualLine = actual.substr(start, actualEnd - start);
            if (expectedLine != actualLine || expectedEnd == std::string::npos) {
                std::fprintf(stderr, "    line %d of the dump\n    old:  %s\n    yaml: %s\n", line,
                             expectedLine.c_str(), actualLine.c_str());
                return;
            }
            start = expectedEnd + 1;
            ++line;
        }
    }

    //----------------------------------------------------------------------------
    int compareFiles(const std::vector<std::string>& yamlFiles) noexcept {
        int failures = 0;
        for (const std::string& yamlFile : yamlFiles) {
            const std::string suffix = ".yaml";
            if (!yamlFile.ends_with(suffix)) {
                std::fprintf(stderr, "skip %s: the name must end in .yaml\n", yamlFile.c_str());
                ++failures;
                continue;
            }
            const std::string oldFile = yamlFile.substr(0, yamlFile.size() - suffix.size());

            const OnePlay::Core::Result<std::unique_ptr<Properties>> oldTree = Properties::create(oldFile);
            const OnePlay::Core::Result<std::unique_ptr<Properties>> yamlTree = Properties::create(yamlFile);
            if (!oldTree || !yamlTree) {
                std::fprintf(stderr, "FAIL %s: could not load %s\n", yamlFile.c_str(),
                             oldTree ? "the YAML file" : "the old file");
                ++failures;
                continue;
            }

            std::string expected;
            std::string actual;
            dump(oldTree->get(), 0, expected);
            dump(yamlTree->get(), 0, actual);
            if (expected == actual) {
                std::printf("ok   %s\n", yamlFile.c_str());
                continue;
            }
            std::fprintf(stderr, "FAIL %s: the trees differ\n", yamlFile.c_str());
            printFirstDifference(expected, actual);
            ++failures;
        }

        std::printf("%zu files, %d failed\n", yamlFiles.size(), failures);
        return failures == 0 ? 0 : 1;
    }

    //----------------------------------------------------------------------------
    /**
     * Writes a parsed YAML value in a short form: scalars as-is, mappings as {k: v}, lists as [a].
     */
    std::string describe(const Yaml::Node& node) noexcept {
        if (node.isScalar())
            return node.scalar;

        std::string text = node.isMapping() ? "{" : "[";
        for (size_t i = 0; i < node.children.size(); ++i) {
            if (i > 0)
                text += ", ";
            if (node.isMapping())
                text += node.keys[i] + ": ";
            text += describe(node.children[i]);
        }
        return text + (node.isMapping() ? "}" : "]");
    }

    struct ParseCase {
        const char* name;
        const char* yaml;
        const char* expected;  // describe() of the result, or nullptr when parsing must fail
    };

    //----------------------------------------------------------------------------
    int runSelfTest() noexcept {
        static const ParseCase cases[] = {
            {"empty document", "", "{}"},
            {"scalars", "a: 1\nb: text with spaces\n", "{a: 1, b: text with spaces}"},
            {"nested mapping", "form:\n  id: x\n  size: [1, 2]\n", "{form: {id: x, size: [1, 2]}}"},
            {"list of mappings", "label:\n  - id: a\n    text: A\n  - {id: b}\n",
             "{label: [{id: a, text: A}, {id: b}]}"},
            {"list at the key's indentation", "items:\n- 1\n- 2\n", "{items: [1, 2]}"},
            {"children items", "children:\n  - label: {id: a}\n  - button:\n      id: b\n",
             "{children: [{label: {id: a}}, {button: {id: b}}]}"},
            {"nested flow", "a: {b: [1, 2], c: {d: e}}\n", "{a: {b: [1, 2], c: {d: e}}}"},
            {"comments", "# top\na: 1 # after\nb: x#y\n", "{a: 1, b: x#y}"},
            {"quotes", "a: \"#ff0000ff\"\nb: 'it''s'\nc: \"say \\\"hi\\\"\"\n",
             "{a: #ff0000ff, b: it's, c: say \"hi\"}"},
            {"url fragment", "path: res/a.material.yaml#car\n", "{path: res/a.material.yaml#car}"},
            {"variables", "${font}: arial.gpb\nf: ${font}\n", "{${font}: arial.gpb, f: ${font}}"},
            {"CRLF and document start", "---\r\na: 1\r\nb: 2\r\n", "{a: 1, b: 2}"},
            {"empty value and empty mapping", "a:\nb: {}\n", "{a: , b: {}}"},
            {"tab indentation", "a:\n\tb: 1\n", nullptr},
            {"anchor", "a: &x 1\n", nullptr},
            {"alias", "a: *x\n", nullptr},
            {"tag", "a: !int 1\n", nullptr},
            {"block scalar", "a: |\n  text\n", nullptr},
            {"unquoted @", "a: @alias\n", nullptr},
            {"duplicate key", "a: 1\na: 2\n", nullptr},
            {"multi-line flow", "a: [1,\n  2]\n", nullptr},
            {"missing colon", "a: 1\nb\n", nullptr},
            {"bad indentation", "a: 1\n    b: 2\n", nullptr},
            {"unclosed quote", "a: \"abc\n", nullptr},
        };

        int failures = 0;
        for (const ParseCase& test : cases) {
            const std::optional<Yaml::Node> result = Yaml::parse(test.yaml, test.name);
            const bool passed = test.expected == nullptr ? !result.has_value()
                                                         : result.has_value() && describe(*result) == test.expected;
            if (passed)
                continue;

            ++failures;
            std::fprintf(stderr, "FAIL %s\n    expected: %s\n    got:      %s\n", test.name,
                         test.expected ? test.expected : "a parse error",
                         result ? describe(*result).c_str() : "a parse error");
        }

        std::printf(
            "%zu parser checks, %d failed (the errors logged above for bad input are "
            "expected)\n",
            std::size(cases), failures);
        return failures == 0 ? 0 : 1;
    }

}  // namespace

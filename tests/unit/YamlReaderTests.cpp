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

#include <optional>
#include <string>

#include "TestSupport.h"

namespace Yaml = OnePlay::Utils::Yaml;

TEST(YamlReader, ABlockMappingKeepsItsKeysInFileOrder) {
    const std::optional<Yaml::Node> root = Yaml::parse("b: 1\na: two\n", "test.yaml");
    ASSERT_TRUE(root.has_value());
    ASSERT_TRUE(root->isMapping());
    EXPECT_EQ(root->keys, (std::vector<std::string>{"b", "a"}));
    ASSERT_EQ(root->children.size(), 2U);
    EXPECT_EQ(root->children[0].scalar, "1");
    EXPECT_EQ(root->children[1].scalar, "two");
}

TEST(YamlReader, ReadsNestedMappingsAndBlockSequences) {
    const char* text =
        "scene:\n"
        "  nodes:\n"
        "    - id: box\n"
        "      model: box.gpb\n"
        "    - id: light\n";
    const std::optional<Yaml::Node> root = Yaml::parse(text, "test.yaml");
    ASSERT_TRUE(root.has_value());
    const Yaml::Node& nodes = root->children.at(0).children.at(0);
    ASSERT_TRUE(nodes.isSequence());
    ASSERT_EQ(nodes.children.size(), 2U);
    EXPECT_EQ(nodes.children[0].keys, (std::vector<std::string>{"id", "model"}));
    EXPECT_EQ(nodes.children[1].children.at(0).scalar, "light");
}

TEST(YamlReader, FlowCollectionsMayNestOnOneLine) {
    const std::optional<Yaml::Node> root = Yaml::parse("a: {b: [1, 2], c: x}\n", "test.yaml");
    ASSERT_TRUE(root.has_value());
    const Yaml::Node& a = root->children.at(0);
    ASSERT_TRUE(a.isMapping());
    const Yaml::Node& b = a.children.at(0);
    ASSERT_TRUE(b.isSequence());
    EXPECT_EQ(b.children.size(), 2U);
    EXPECT_EQ(b.children[1].scalar, "2");
}

TEST(YamlReader, QuotedScalarsKeepTheirSpacesAndEscapesCommentsAreDropped) {
    const std::optional<Yaml::Node> root = Yaml::parse("a: \"x #y\\n\"  # comment\nb: 'it''s'\n", "test.yaml");
    ASSERT_TRUE(root.has_value());
    EXPECT_EQ(root->children.at(0).scalar, "x #y\n");
    EXPECT_EQ(root->children.at(1).scalar, "it's");
}

TEST(YamlReader, AnEmptyDocumentIsAnEmptyMapping) {
    const std::optional<Yaml::Node> root = Yaml::parse("", "test.yaml");
    ASSERT_TRUE(root.has_value());
    EXPECT_TRUE(root->isMapping());
    EXPECT_TRUE(root->children.empty());
}

TEST(YamlReader, UnsupportedOrMalformedYamlIsAnErrorNotAGuess) {
    EXPECT_FALSE(Yaml::parse("a: 1\na: 2\n", "duplicate.yaml").has_value());
    EXPECT_FALSE(Yaml::parse("a: &anchor 1\n", "anchor.yaml").has_value());
    EXPECT_FALSE(Yaml::parse("a: [1, 2\n", "unclosed.yaml").has_value());
    EXPECT_FALSE(Yaml::parse("  a: 1\nb: 2\n", "dedent.yaml").has_value());
}

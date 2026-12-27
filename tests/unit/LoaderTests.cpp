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

// Loaders that read files: properties, images and YAML. Each test writes the file it reads into
// the system's temporary folder, and checks that bad data is refused rather than trusted.

#include <oneplay/Base.h>
#include <oneplay/framework/Game.h>
#include <oneplay/graphics/Image.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/renderer/Texture.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/utils/YamlReader.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <png.h>

#include "TestSupport.h"

using namespace OnePlay;
using OnePlay::Core::ErrorCode;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace {

    //----------------------------------------------------------------------------
    /** Writes bytes to a file in the temporary folder and returns its path. */
    std::string writeTempFile(const std::string& name, const std::string& bytes) noexcept {
        const std::filesystem::path path = std::filesystem::temp_directory_path() / ("oneplay-tests-" + name);
        std::ofstream(path, std::ios::binary) << bytes;
        return path.generic_string();
    }

    /** A game without a window or a loop: enough for Game::getInstance() and its config. */
    class TestGame final : public OnePlay::Framework::Game {};

}  // namespace

TEST(Properties, VectorsParseWithSpacesAndNotWithMissingOrExtraNumbers) {
    Vector3 v(9.0f, 9.0f, 9.0f);
    EXPECT_TRUE(Properties::parseVector3("1, 2.5 ,-3", &v));
    EXPECT_EQ(v, Vector3(1.0f, 2.5f, -3.0f));

    Vector3 unchanged(9.0f, 9.0f, 9.0f);
    EXPECT_FALSE(Properties::parseVector3("1, 2", &unchanged));
    EXPECT_FALSE(Properties::parseVector3("1, 2, 3, 4", &unchanged));
    EXPECT_FALSE(Properties::parseVector3("1, 2, 3x", &unchanged));
    EXPECT_FALSE(Properties::parseVector3("1; 2; 3", &unchanged));
    EXPECT_EQ(unchanged, Vector3(9.0f, 9.0f, 9.0f));
}

TEST(Properties, ColorsParseFromRrggbbAndRrggbbaaOnly) {
    Vector4 color;
    EXPECT_TRUE(Properties::parseColor("#ff000080", &color));
    EXPECT_FLOAT_EQ(color.x, 1.0f);
    EXPECT_FLOAT_EQ(color.w, 128.0f / 255.0f);

    Vector3 rgb;
    EXPECT_TRUE(Properties::parseColor("#00ff00", &rgb));
    EXPECT_FLOAT_EQ(rgb.y, 1.0f);
    EXPECT_FALSE(Properties::parseColor("#00fg00", &rgb));
    EXPECT_FALSE(Properties::parseColor("00ff00", &rgb));
}

TEST(Properties, GetReadsAPropertyAsItsTypeAndNothingWhenItIsMissingOrMalformed) {
    const std::string path = writeTempFile("typed.yaml",
                                           "emitter:\n"
                                           "  good: 1, 2, 3\n"
                                           "  bad: 1, oops, 3\n"
                                           "  count: 12\n"
                                           "  notCount: 12 apples\n"
                                           "  on: true\n"
                                           "  maybe: yes\n"
                                           "  rgb: \"#ff8000\"\n"
                                           "  rgba: \"#ff800080\"\n"
                                           "  numbers: 0.5, 0.25, 1\n");
    const OnePlay::Core::Result<std::unique_ptr<Properties>> properties = Properties::create(path);
    ASSERT_TRUE(properties.has_value());
    Properties* emitter = (*properties)->getNamespace().empty() ? (*properties)->getNextNamespace() : properties->get();
    ASSERT_NE(emitter, nullptr);

    EXPECT_EQ(emitter->get<Vector3>("good"), Vector3(1.0f, 2.0f, 3.0f));
    EXPECT_FALSE(emitter->get<Vector3>("missing").has_value());
    EXPECT_FALSE(emitter->get<Vector3>("bad").has_value());
    EXPECT_EQ(emitter->get<Vector3>("bad").value_or(Vector3::one()), Vector3::one());

    EXPECT_EQ(emitter->get<int>("count"), 12);
    EXPECT_FALSE(emitter->get<int>("notCount").has_value());  // getInt reads 12 from it
    EXPECT_EQ(emitter->get<bool>("on"), true);
    EXPECT_FALSE(emitter->get<bool>("maybe").has_value());

    EXPECT_EQ(emitter->get<ColorRgb>("rgb"), Vector3(1.0f, 128.0f / 255.0f, 0.0f));
    const std::optional<Vector4> rgba = emitter->get<Color>("rgba");
    ASSERT_TRUE(rgba.has_value());
    EXPECT_FLOAT_EQ(rgba->w, 128.0f / 255.0f);
    EXPECT_EQ(emitter->get<Color>("rgb").value_or(Vector4()).w, 1.0f);  // no alpha given
    EXPECT_EQ(emitter->get<Color>("numbers"), Vector4(0.5f, 0.25f, 1.0f, 1.0f));
    EXPECT_FALSE(emitter->get<FilePath>("good").has_value());  // not a file that exists
}

TEST(Properties, AFileThatCannotBeLoadedSaysWhy) {
    EXPECT_EQ(errorOf(Properties::create("")), ErrorCode::InvalidArgument);
    EXPECT_EQ(errorOf(Properties::create("no/such/file.yaml")), ErrorCode::FileNotFound);
    EXPECT_EQ(errorOf(Properties::create(writeTempFile("broken.yaml", "a: [1, 2\n"))), ErrorCode::InvalidData);

    // After '#' comes a path of namespace ids.
    const std::string path =
        writeTempFile("namespaces.yaml", "material:\n  id: box\n  technique:\n    id: main\n    pass: {}\n");
    EXPECT_EQ(errorOf(Properties::create(path + "#box/other")), ErrorCode::NotFound);
    const OnePlay::Core::Result<std::unique_ptr<Properties>> technique = Properties::create(path + "#box/main");
    ASSERT_TRUE(technique.has_value());
    EXPECT_EQ((*technique)->getId(), "main");
}

TEST(Properties, APathAfterTheFileNameFindsEveryNamespaceOfALevelNotOnlyTheFirst) {
    const std::string path = writeTempFile("siblings.yaml",
                                           "material:\n"
                                           "  id: box\n"
                                           "  technique:\n"
                                           "    - {id: main, quality: high}\n"
                                           "    - {id: shadow, quality: low}\n");
    const OnePlay::Core::Result<std::unique_ptr<Properties>> second = Properties::create(path + "#box/shadow");
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ((*second)->getString("quality"), "low");
}

TEST(Properties, NamespacesThatInheritReadTheVariablesOfTheNamespacesTheyAreIn) {
    // Inheriting copies namespaces. The copies used to look for variables in the originals, which were freed.
    const std::string path = writeTempFile("inherited.yaml",
                                           "root:\n"
                                           "  base:\n"
                                           "    id: base\n"
                                           "    fromBase: {id: fromBase, inner: {id: innerOfBase}}\n"
                                           "    shared: {id: shared}\n"
                                           "  derived:\n"
                                           "    id: derived\n"
                                           "    extends: base\n"
                                           "    shared: {id: shared, inner: {id: innerOfShared}}\n"
                                           "    own: {id: own, inner: {id: innerOfOwn}}\n");
    const OnePlay::Core::Result<std::unique_ptr<Properties>> properties = Properties::create(path);
    ASSERT_TRUE(properties.has_value());
    Properties* derived = (*properties)->getNamespace("derived");
    ASSERT_NE(derived, nullptr);
    derived->setVariable("colour", "red");

    for (const char* id : {"innerOfBase", "innerOfShared", "innerOfOwn"}) {
        const Properties* inner = derived->getNamespace(id);
        ASSERT_NE(inner, nullptr) << id;
        EXPECT_EQ(inner->getVariable("colour"), "red") << id;
    }
}

TEST(Properties, ANamespaceThatCannotInheritFromTheOneItNamesKeepsWhatItHas) {
    // Each used to overflow the stack or read freed memory.
    const std::pair<const char*, const char*> files[] = {
        {"itself", "root:\n  a: {id: a, extends: a, own: 1}\n"},
        {"each other", "root:\n  a: {id: a, extends: b, own: 1}\n  b: {id: b, extends: a}\n"},
        {"its own child", "root:\n  a: {id: a, extends: c, own: 1, child: {id: c, inner: {id: d}}}\n"},
        {"one it is in",
         "root:\n"
         "  a: {id: a, extends: b, own: 1}\n"
         "  outer: {id: outer, extends: base, child: {id: b, extends: outer}}\n"
         "  base: {id: base}\n"},
    };
    for (const auto& [parent, yaml] : files) {
        SCOPED_TRACE(parent);
        const OnePlay::Core::Result<std::unique_ptr<Properties>> properties =
            Properties::create(writeTempFile("extends.yaml", yaml));
        ASSERT_TRUE(properties.has_value());
        const Properties* a = (*properties)->getNamespace("a");
        ASSERT_NE(a, nullptr);
        EXPECT_EQ(a->getString("own"), "1");
    }
}

TEST(Properties, AnOldFormatFileThatEndsInAWordIsReadToItsEnd) {
    // The reader used to step back from the end of the file for ever.
    const OnePlay::Core::Result<std::unique_ptr<Properties>> properties =
        Properties::create(writeTempFile("cut-off.material", "material box\n{\n  size = 2\n  technique"));
    ASSERT_TRUE(properties.has_value());
    const Properties* box = (*properties)->getNamespace("box");
    ASSERT_NE(box, nullptr);
    EXPECT_EQ(box->getString("size"), "2");
    EXPECT_TRUE(box->exists("technique"));
}

TEST(Properties, AnOldFormatFileThatNestsTooDeeplyIsReadOnlySoFarInsteadOfOverflowingTheStack) {
    std::string open;
    for (int i = 0; i < 100000; ++i)
        open += "a\n{\n";
    EXPECT_TRUE(Properties::create(writeTempFile("deep.material", open)).has_value());

    // A line that closes a namespace and opens one is read again by the namespace it opens.
    EXPECT_TRUE(Properties::create(writeTempFile("reopened.material", "a\n{\n} a {\n")).has_value());
}

TEST(GameConfig, WithoutAConfigFileItIsEmptyRatherThanMissing) {
    // The tests run where there is no game.config.yaml. Code such as the shader loader reads
    // settings from the config without checking it for null.
    const TestGame game;
    Properties* config = game.getConfig();
    ASSERT_NE(config, nullptr);
    EXPECT_EQ(config->getNamespace("graphics", {.byName = true}), nullptr);
}

TEST(Image, APngLoadsWithItsRowsBottomUpAsOpenGlExpects) {
    // A 1 by 2 RGBA image: a red pixel over a blue one.
    const unsigned char pixels[] = {255, 0, 0, 255, 0, 0, 255, 255};
    png_image png{};
    png.version = PNG_IMAGE_VERSION;
    png.width = 1;
    png.height = 2;
    png.format = PNG_FORMAT_RGBA;
    const std::string path = (std::filesystem::temp_directory_path() / "oneplay-tests-image.png").generic_string();
    ASSERT_NE(png_image_write_to_file(&png, path.c_str(), 0, pixels, 0, nullptr), 0);

    const OnePlay::Core::Result<std::shared_ptr<Image>> image = Image::create(path);
    ASSERT_TRUE(image.has_value());
    EXPECT_EQ((*image)->getWidth(), 1U);
    EXPECT_EQ((*image)->getHeight(), 2U);
    EXPECT_EQ((*image)->getFormat(), Image::RGBA);
    const unsigned char* data = (*image)->getData();
    EXPECT_EQ(data[2], 255);  // the first row in memory is the bottom one: blue
    EXPECT_EQ(data[4], 255);  // then the top one: red
}

TEST(Image, APngWithoutTransparencyLoadsAsRgb) {
    const unsigned char pixels[] = {10, 20, 30};
    png_image png{};
    png.version = PNG_IMAGE_VERSION;
    png.width = 1;
    png.height = 1;
    png.format = PNG_FORMAT_RGB;
    const std::string path = (std::filesystem::temp_directory_path() / "oneplay-tests-rgb.png").generic_string();
    ASSERT_NE(png_image_write_to_file(&png, path.c_str(), 0, pixels, 0, nullptr), 0);

    const OnePlay::Core::Result<std::shared_ptr<Image>> image = Image::create(path);
    ASSERT_TRUE(image.has_value());
    EXPECT_EQ((*image)->getFormat(), Image::RGB);
    EXPECT_EQ((*image)->getData()[1], 20);
}

TEST(Image, ACorruptOrTruncatedPngIsRefusedAndTheProgramGoesOn) {
    EXPECT_EQ(errorOf(Image::create(writeTempFile("garbage.png", "this is not a PNG"))), ErrorCode::InvalidData);
    EXPECT_EQ(errorOf(Image::create("no/such/image.png")), ErrorCode::FileNotFound);

    // A real PNG, cut in half.
    const unsigned char pixels[16 * 16 * 3] = {};
    png_image png{};
    png.version = PNG_IMAGE_VERSION;
    png.width = 16;
    png.height = 16;
    png.format = PNG_FORMAT_RGB;
    png_alloc_size_t size = 0;
    ASSERT_NE(png_image_write_get_memory_size(png, size, 0, pixels, 0, nullptr), 0);
    std::vector<unsigned char> bytes(size);
    ASSERT_NE(png_image_write_to_memory(&png, bytes.data(), &size, 0, pixels, 0, nullptr), 0);
    const std::string truncated(reinterpret_cast<const char*>(bytes.data()), size / 2);
    EXPECT_EQ(errorOf(Image::create(writeTempFile("truncated.png", truncated))), ErrorCode::InvalidData);
}

TEST(Texture, AFileThatIsMissingCorruptOrOfAnUnknownKindIsAnErrorTheCallerHandles) {
    // Each fails before any GL call, so no window is needed.
    EXPECT_EQ(errorOf(Texture::create("no/such/texture.png")), ErrorCode::FileNotFound);
    EXPECT_EQ(errorOf(Texture::create(writeTempFile("texture.bmp", "BM"))), ErrorCode::UnsupportedFormat);
    EXPECT_EQ(errorOf(Texture::create(writeTempFile("magic.dds", "PNG not a DDS"))), ErrorCode::InvalidData);
    EXPECT_EQ(errorOf(Texture::create(writeTempFile("short.dds", "DDS and too short a header"))),
              ErrorCode::ReadFailed);
    EXPECT_EQ(errorOf(Texture::Sampler::create("no/such/texture.png")), ErrorCode::FileNotFound);
}

TEST(SceneLoader, AFileThatCannotBeLoadedSaysWhy) {
    EXPECT_EQ(errorOf(Scene::load("no/such/file.scene.yaml")), ErrorCode::FileNotFound);
    EXPECT_EQ(errorOf(Scene::load(writeTempFile("not-a-scene.scene.yaml", "material: {}\n"))), ErrorCode::InvalidData);
    EXPECT_EQ(errorOf(Scene::load(writeTempFile("no-bundle.scene.yaml", "scene:\n  path: no/such/main.gpb\n"))),
              ErrorCode::FileNotFound);
}

TEST(SceneLoader, ASceneWhosePartsCannotBeAppliedStillLoadsAndLogsWhatItSkipped) {
    // The node's file is missing and its animation names no target; each used to end the program.
    const std::string path = writeTempFile("partial.scene.yaml",
                                           "scene:\n"
                                           "  node:\n"
                                           "    - {id: ghost, url: no/such/file.gpb#ghost}\n"
                                           "  animations:\n"
                                           "    animation:\n"
                                           "      id: spin\n"
                                           "      url: no/such/spin.animation.yaml\n");
    const OnePlay::Core::Result<ScenePtr> scene = Scene::load(path);
    ASSERT_TRUE(scene.has_value());
    EXPECT_EQ((*scene)->findNode("ghost"), nullptr);
}

TEST(YamlReader, YamlThatNestsTooDeeplyIsRefusedInsteadOfOverflowingTheStack) {
    const std::string deepFlow = "a: " + std::string(10000, '[') + std::string(10000, ']') + "\n";
    EXPECT_FALSE(OnePlay::Utils::Yaml::parse(deepFlow, "deep-flow.yaml").has_value());

    std::string deepBlock;
    for (int level = 0; level < 200; ++level)
        deepBlock += std::string(static_cast<std::size_t>(level) * 2, ' ') + "k:\n";
    deepBlock += std::string(400, ' ') + "k: v\n";
    EXPECT_FALSE(OnePlay::Utils::Yaml::parse(deepBlock, "deep-block.yaml").has_value());

    // The engine's own files nest a few levels deep, well within the limit.
    EXPECT_TRUE(OnePlay::Utils::Yaml::parse("a: [[1, 2], {b: [3]}]\n", "shallow.yaml").has_value());
}

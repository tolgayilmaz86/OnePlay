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

// Tile sets that cannot be loaded. They fail before anything reaches the GPU, so no window is needed.

#include <oneplay/Base.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/sprites/TileSet.h>
#include <oneplay/utils/Logger.h>

#include <memory>
#include <string>

#include "TestFiles.h"
#include "TestSupport.h"

using OnePlay::Scenes::Properties;
using OnePlay::Sprites::TileSet;
using OnePlay::Utils::Logger;

TEST(TileSet, OneWhoseImageIsMissingIsRefusedWhateverElseItSets) {
    const OnePlay::Core::Result<std::unique_ptr<Properties>> properties =
        Properties::create(TestFiles::write("no-image.yaml",
                                            "tileset:\n"
                                            "  path: no/such.png\n"
                                            "  rows: 1\n"
                                            "  columns: 1\n"
                                            "  tileWidth: 8\n"
                                            "  tileHeight: 8\n"
                                            "  color: 1, 1, 1, 1\n"
                                            "  opacity: 0.5\n"));
    ASSERT_TRUE(properties.has_value());
    EXPECT_EQ(TileSet::create((*properties)->getNextNamespace()), nullptr);
}

TEST(TileSet, OneWithTooManyTilesIsRefusedForThat) {
    // 65536 by 65536 tiles overflow 32 bits to none, and the tile below was written outside them. The
    // image is missing too, so the error tells which of the two the tile set was refused for.
    static std::string error;
    Logger::set(Logger::Level::Error, [](Logger::Level, const char* message) {
        error += message;
    });
    for (const char* size : {"  rows: 65536\n  columns: 65536\n", "  rows: 2147483647\n  columns: 1\n"}) {
        SCOPED_TRACE(size);
        error.clear();
        const OnePlay::Core::Result<std::unique_ptr<Properties>> properties =
            Properties::create(TestFiles::write("too-many-tiles.yaml", std::string("tileset:\n"
                                                                                   "  path: no/such.png\n") +
                                                                           size +
                                                                           "  tileWidth: 8\n"
                                                                           "  tileHeight: 8\n"
                                                                           "  tile: {cell: '0, 1', source: '1, 1'}\n"));
        EXPECT_TRUE(properties.has_value());
        if (properties)
            EXPECT_EQ(TileSet::create((*properties)->getNextNamespace()), nullptr);
        EXPECT_NE(error.find("tiles"), std::string::npos) << error;
    }
    Logger::set(Logger::Level::Error, nullptr);
}

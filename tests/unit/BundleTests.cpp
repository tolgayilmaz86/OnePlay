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

// Bundles (.gpb files), built byte by byte in the tests. The corrupt ones are refused with an error
// before anything reaches the GPU, so no window is needed.

#include <oneplay/Base.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/scenes/Bundle.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "TestFiles.h"
#include "TestSupport.h"

using OnePlay::Core::ErrorCode;
using OnePlay::Core::Result;
using OnePlay::Graphics::Mesh;
using OnePlay::Scenes::Bundle;
using OnePlay::Scenes::BundlePtr;
using OnePlay::Scenes::NodePtr;
using TestFiles::Bytes;
using TestFiles::makeBundle;

namespace {

    constexpr std::uint32_t kTypeNode = 2;
    constexpr std::uint32_t kTypeMesh = 34;

    //----------------------------------------------------------------------------
    /** Returns a node with no children and nothing attached, in the bundle's node layout. */
    std::string makeNode(std::uint32_t childCount = 0) noexcept {
        Bytes node;
        node.u32(1);  // Node::NODE
        for (int i = 0; i < 16; ++i)
            node.f32(i % 5 == 0 ? 1.0f : 0.0f);  // the identity matrix
        node.str("");                            // no parent
        node.u32(childCount);
        node.u8(0);    // no camera
        node.u8(0);    // no light
        node.str("");  // no model
        return node.data;
    }

    //----------------------------------------------------------------------------
    /** Returns a mesh of three positions and one part with the given 16-bit indices. */
    std::string makeMesh(std::uint32_t vertexByteCount, const std::vector<std::uint16_t>& indices) noexcept {
        Bytes mesh;
        mesh.u32(1).u32(1).u32(3);  // one element: a position of three floats
        mesh.u32(vertexByteCount);
        for (int i = 0; i < 9; ++i)
            mesh.f32(static_cast<float>(i));
        for (int i = 0; i < 10; ++i)
            mesh.f32(0.0f);  // bounding box and sphere
        mesh.u32(1);         // one part
        mesh.u32(static_cast<std::uint32_t>(Mesh::TRIANGLES));
        mesh.u32(static_cast<std::uint32_t>(Mesh::INDEX16));
        mesh.u32(static_cast<std::uint32_t>(indices.size() * 2));
        for (std::uint16_t index : indices)
            mesh.data.append(reinterpret_cast<const char*>(&index), 2);
        return mesh.data;
    }

}  // namespace

TEST(Bundle, AFileThatIsNotAReadableBundleIsRefusedAndSaysWhy) {
    EXPECT_EQ(errorOf(Bundle::create("no/such/bundle.gpb")), ErrorCode::FileNotFound);
    EXPECT_EQ(errorOf(Bundle::create(TestFiles::write("not-a-bundle.gpb", "PK not a bundle"))), ErrorCode::InvalidData);

    std::string newer = makeBundle({});
    newer[9] = 2;  // major version 2
    EXPECT_EQ(errorOf(Bundle::create(TestFiles::write("newer.gpb", newer))), ErrorCode::UnsupportedFormat);
}

TEST(Bundle, ABundleThatClaimsMoreObjectsThanItHoldsIsRefusedBeforeAllocatingThem) {
    std::string bytes = makeBundle({});
    const std::uint32_t huge = 0x7FFFFFFF;
    bytes.replace(11, 4, reinterpret_cast<const char*>(&huge), 4);
    EXPECT_EQ(errorOf(Bundle::create(TestFiles::write("huge-table.gpb", bytes))), ErrorCode::InvalidData);
}

TEST(Bundle, ANodeLoadsAndAMissingOneIsNotFound) {
    const Result<BundlePtr> bundle =
        Bundle::create(TestFiles::write("node.gpb", makeBundle({{"root", kTypeNode, makeNode()}})));
    ASSERT_TRUE(bundle.has_value());

    const Result<NodePtr> node = (*bundle)->loadNode("root");
    ASSERT_TRUE(node.has_value());
    EXPECT_EQ((*node)->getId(), "root");

    EXPECT_EQ(errorOf((*bundle)->loadNode("other")), ErrorCode::NotFound);
}

TEST(Bundle, ANodeWithMoreChildrenThanTheBundleHoldsIsInvalidDataNotALongLoop) {
    const Result<BundlePtr> bundle =
        Bundle::create(TestFiles::write("children.gpb", makeBundle({{"root", kTypeNode, makeNode(0xFFFFFFFF)}})));
    ASSERT_TRUE(bundle.has_value());
    EXPECT_EQ(errorOf((*bundle)->loadNode("root")), ErrorCode::InvalidData);
}

TEST(Bundle, AMeshWhoseSizesOrIndicesDoNotFitItsDataIsInvalidData) {
    // More vertex bytes than the file holds: refused before allocating them.
    const Result<BundlePtr> tooLong = Bundle::create(
        TestFiles::write("mesh-long.gpb", makeBundle({{"mesh", kTypeMesh, makeMesh(0x7FFFFFF8, {0, 1, 2})}})));
    ASSERT_TRUE(tooLong.has_value());
    EXPECT_EQ(errorOf((*tooLong)->loadMesh("mesh")), ErrorCode::InvalidData);

    // Vertex bytes that are not a whole number of vertices.
    const Result<BundlePtr> ragged =
        Bundle::create(TestFiles::write("mesh-ragged.gpb", makeBundle({{"mesh", kTypeMesh, makeMesh(35, {0, 1, 2})}})));
    ASSERT_TRUE(ragged.has_value());
    EXPECT_EQ(errorOf((*ragged)->loadMesh("mesh")), ErrorCode::InvalidData);

    // An index past the three vertices, which the GPU or the physics module would read past.
    const Result<BundlePtr> outOfRange =
        Bundle::create(TestFiles::write("mesh-index.gpb", makeBundle({{"mesh", kTypeMesh, makeMesh(36, {0, 1, 3})}})));
    ASSERT_TRUE(outOfRange.has_value());
    EXPECT_EQ(errorOf((*outOfRange)->loadMesh("mesh")), ErrorCode::InvalidData);

    EXPECT_EQ(errorOf((*outOfRange)->loadMesh("other")), ErrorCode::NotFound);
}

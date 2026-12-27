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

// Scoped enums and flag sets: Core::Flags, and the GL value of each renderer enum.

#include <oneplay/Base.h>
#include <oneplay/core/Flags.h>
#include <oneplay/framework/Game.h>
#include <oneplay/renderer/GlEnums.h>

#include <cstdint>

#include "TestSupport.h"

using namespace OnePlay;
using namespace OnePlay::Graphics;
using namespace OnePlay::Renderer;
using Framework::Game;

TEST(Flags, CombineTestAndClearFlagsOfOneEnum) {
    Game::ClearFlags flags = Game::CLEAR_COLOR | Game::CLEAR_DEPTH;
    EXPECT_TRUE(flags.has(Game::CLEAR_COLOR));
    EXPECT_TRUE(flags.has(Game::CLEAR_DEPTH));
    EXPECT_FALSE(flags.has(Game::CLEAR_STENCIL));
    EXPECT_EQ(flags, Game::CLEAR_COLOR_DEPTH);
    EXPECT_TRUE(flags.has(Game::CLEAR_COLOR_DEPTH));
    EXPECT_FALSE(flags.has(Game::CLEAR_COLOR_DEPTH_STENCIL));
    EXPECT_TRUE(flags.hasAny(Game::CLEAR_DEPTH_STENCIL));

    flags.clear(Game::CLEAR_COLOR);
    EXPECT_EQ(flags, Game::CLEAR_DEPTH);
    flags |= Game::CLEAR_STENCIL;
    EXPECT_EQ(flags.bits(), 2 | 4);
    EXPECT_EQ(Game::ClearFlags::fromBits(7), Game::CLEAR_COLOR_DEPTH_STENCIL);
    EXPECT_TRUE(Game::ClearFlags().none());
    EXPECT_FALSE(static_cast<bool>(Game::ClearFlags()));
}

TEST(GlEnums, RendererEnumsMapToTheirGlValues) {
    EXPECT_EQ(toGl(Texture::NEAREST), GLenum{GL_NEAREST});
    EXPECT_EQ(toGl(Texture::LINEAR_MIPMAP_LINEAR), GLenum{GL_LINEAR_MIPMAP_LINEAR});
    EXPECT_EQ(toGl(Texture::CLAMP), GLenum{GL_CLAMP_TO_EDGE});
    EXPECT_EQ(toGl(Texture::TEXTURE_CUBE), GLenum{GL_TEXTURE_CUBE_MAP});
    EXPECT_EQ(toGl(RenderState::BLEND_ONE_MINUS_SRC_ALPHA), GLenum{GL_ONE_MINUS_SRC_ALPHA});
    EXPECT_EQ(toGl(RenderState::DEPTH_LEQUAL), GLenum{GL_LEQUAL});
    EXPECT_EQ(toGl(RenderState::CULL_FACE_SIDE_FRONT_AND_BACK), GLenum{GL_FRONT_AND_BACK});
    EXPECT_EQ(toGl(RenderState::FRONT_FACE_CW), GLenum{GL_CW});
    EXPECT_EQ(toGl(RenderState::STENCIL_NOTEQUAL), GLenum{GL_NOTEQUAL});
    EXPECT_EQ(toGl(RenderState::STENCIL_OP_DECR_WRAP), GLenum{GL_DECR_WRAP});
    EXPECT_EQ(toGl(Mesh::INDEX32), GLenum{GL_UNSIGNED_INT});
    EXPECT_EQ(toGl(Mesh::LINE_STRIP), GLenum{GL_LINE_STRIP});
}

TEST(GlEnums, BundlesGlValuesMapBackToMeshEnumsAndUnknownOnesDoNot) {
    for (Mesh::PrimitiveType type :
         {Mesh::TRIANGLES, Mesh::TRIANGLE_STRIP, Mesh::LINES, Mesh::LINE_STRIP, Mesh::POINTS})
        EXPECT_EQ(primitiveTypeFromGl(toGl(type)), type);
    for (Mesh::IndexFormat format : {Mesh::INDEX8, Mesh::INDEX16, Mesh::INDEX32})
        EXPECT_EQ(indexFormatFromGl(toGl(format)), format);
    EXPECT_FALSE(primitiveTypeFromGl(GL_TRIANGLE_FAN).has_value());
    EXPECT_FALSE(indexFormatFromGl(GL_FLOAT).has_value());
}

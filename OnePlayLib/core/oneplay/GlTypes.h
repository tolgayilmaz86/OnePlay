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

#include <cstdint>

// The OpenGL names and values the engine's headers keep, as plain integers: a game that includes
// the engine's headers does not include OpenGL's. The engine's .cpp files include oneplay/GL.h,
// which checks that these are OpenGL's own types.

namespace OnePlay {
    // Graphics (GLSL)
    inline constexpr auto kVertexAttributePositionName = "a_position";
    inline constexpr auto kVertexAttributeNormalName = "a_normal";
    inline constexpr auto kVertexAttributeColorName = "a_color";
    inline constexpr auto kVertexAttributeTangentName = "a_tangent";
    inline constexpr auto kVertexAttributeBinormalName = "a_binormal";
    inline constexpr auto kVertexAttributeBlendWeightsName = "a_blendWeights";
    inline constexpr auto kVertexAttributeBlendIndicesName = "a_blendIndices";
    inline constexpr auto kVertexAttributeTexCoordPrefixName = "a_texCoord";

    /** The location of a vertex attribute in a shader program (GLint). */
    using VertexAttribute = std::int32_t;
    /** OpenGL name of a vertex buffer (GLuint). */
    using GlVertexBufferName = std::uint32_t;
    /** OpenGL name of an index buffer (GLuint). */
    using GlIndexBufferName = std::uint32_t;
    /** OpenGL name of a texture (GLuint). */
    using GlTextureName = std::uint32_t;
    /** OpenGL name of a frame buffer (GLuint). */
    using GlFrameBufferName = std::uint32_t;
    /** OpenGL name of a render buffer (GLuint). */
    using GlRenderBufferName = std::uint32_t;
    /** OpenGL name of a shader program (GLuint). */
    using GlProgramName = std::uint32_t;
    /** OpenGL name of a vertex array object (GLuint). */
    using GlVertexArrayName = std::uint32_t;
    /** An OpenGL enumerated value, such as a uniform's type (GLenum). */
    using GlEnum = std::uint32_t;
}  // namespace OnePlay

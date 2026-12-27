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

// Internal to the engine, like GL.h.
//
// The GL value of each engine enum. The engine's enums are its own, not GL constants, so public
// headers need not include GL; the renderer turns them into GL values here, when it calls GL.
// Each mapping is a switch over every enumerator without a default, so an enumerator added
// later without a GL value is a compiler warning (C4062, -Wswitch), which the build makes an error.

#include <oneplay/Base.h>
#include <oneplay/GL.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/renderer/FrameBuffer.h>
#include <oneplay/renderer/RenderState.h>
#include <oneplay/renderer/Texture.h>

#include <optional>

namespace OnePlay::Renderer {

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(Texture::Filter filter) noexcept {
        switch (filter) {
            case Texture::NEAREST: return GL_NEAREST;
            case Texture::LINEAR: return GL_LINEAR;
            case Texture::NEAREST_MIPMAP_NEAREST: return GL_NEAREST_MIPMAP_NEAREST;
            case Texture::LINEAR_MIPMAP_NEAREST: return GL_LINEAR_MIPMAP_NEAREST;
            case Texture::NEAREST_MIPMAP_LINEAR: return GL_NEAREST_MIPMAP_LINEAR;
            case Texture::LINEAR_MIPMAP_LINEAR: return GL_LINEAR_MIPMAP_LINEAR;
        }
        return GL_LINEAR;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(Texture::Wrap wrap) noexcept {
        switch (wrap) {
            case Texture::REPEAT: return GL_REPEAT;
            case Texture::CLAMP: return GL_CLAMP_TO_EDGE;
        }
        return GL_REPEAT;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(Texture::Type type) noexcept {
        switch (type) {
            case Texture::TEXTURE_2D: return GL_TEXTURE_2D;
            case Texture::TEXTURE_CUBE: return GL_TEXTURE_CUBE_MAP;
        }
        return GL_TEXTURE_2D;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(FrameBuffer::Target target) noexcept {
        switch (target) {
            case FrameBuffer::Target::DrawAndRead: return GL_FRAMEBUFFER;
            case FrameBuffer::Target::Draw: return GL_DRAW_FRAMEBUFFER;
            case FrameBuffer::Target::Read: return GL_READ_FRAMEBUFFER;
        }
        return GL_FRAMEBUFFER;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(RenderState::Blend blend) noexcept {
        switch (blend) {
            case RenderState::BLEND_ZERO: return GL_ZERO;
            case RenderState::BLEND_ONE: return GL_ONE;
            case RenderState::BLEND_SRC_COLOR: return GL_SRC_COLOR;
            case RenderState::BLEND_ONE_MINUS_SRC_COLOR: return GL_ONE_MINUS_SRC_COLOR;
            case RenderState::BLEND_DST_COLOR: return GL_DST_COLOR;
            case RenderState::BLEND_ONE_MINUS_DST_COLOR: return GL_ONE_MINUS_DST_COLOR;
            case RenderState::BLEND_SRC_ALPHA: return GL_SRC_ALPHA;
            case RenderState::BLEND_ONE_MINUS_SRC_ALPHA: return GL_ONE_MINUS_SRC_ALPHA;
            case RenderState::BLEND_DST_ALPHA: return GL_DST_ALPHA;
            case RenderState::BLEND_ONE_MINUS_DST_ALPHA: return GL_ONE_MINUS_DST_ALPHA;
            case RenderState::BLEND_CONSTANT_ALPHA: return GL_CONSTANT_ALPHA;
            case RenderState::BLEND_ONE_MINUS_CONSTANT_ALPHA: return GL_ONE_MINUS_CONSTANT_ALPHA;
            case RenderState::BLEND_SRC_ALPHA_SATURATE: return GL_SRC_ALPHA_SATURATE;
        }
        return GL_ONE;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(RenderState::DepthFunction function) noexcept {
        switch (function) {
            case RenderState::DEPTH_NEVER: return GL_NEVER;
            case RenderState::DEPTH_LESS: return GL_LESS;
            case RenderState::DEPTH_EQUAL: return GL_EQUAL;
            case RenderState::DEPTH_LEQUAL: return GL_LEQUAL;
            case RenderState::DEPTH_GREATER: return GL_GREATER;
            case RenderState::DEPTH_NOTEQUAL: return GL_NOTEQUAL;
            case RenderState::DEPTH_GEQUAL: return GL_GEQUAL;
            case RenderState::DEPTH_ALWAYS: return GL_ALWAYS;
        }
        return GL_LESS;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(RenderState::CullFaceSide side) noexcept {
        switch (side) {
            case RenderState::CULL_FACE_SIDE_BACK: return GL_BACK;
            case RenderState::CULL_FACE_SIDE_FRONT: return GL_FRONT;
            case RenderState::CULL_FACE_SIDE_FRONT_AND_BACK: return GL_FRONT_AND_BACK;
        }
        return GL_BACK;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(RenderState::FrontFace face) noexcept {
        switch (face) {
            case RenderState::FRONT_FACE_CW: return GL_CW;
            case RenderState::FRONT_FACE_CCW: return GL_CCW;
        }
        return GL_CCW;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(RenderState::StencilFunction function) noexcept {
        switch (function) {
            case RenderState::STENCIL_NEVER: return GL_NEVER;
            case RenderState::STENCIL_ALWAYS: return GL_ALWAYS;
            case RenderState::STENCIL_LESS: return GL_LESS;
            case RenderState::STENCIL_LEQUAL: return GL_LEQUAL;
            case RenderState::STENCIL_EQUAL: return GL_EQUAL;
            case RenderState::STENCIL_GREATER: return GL_GREATER;
            case RenderState::STENCIL_GEQUAL: return GL_GEQUAL;
            case RenderState::STENCIL_NOTEQUAL: return GL_NOTEQUAL;
        }
        return GL_ALWAYS;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(RenderState::StencilOperation operation) noexcept {
        switch (operation) {
            case RenderState::STENCIL_OP_KEEP: return GL_KEEP;
            case RenderState::STENCIL_OP_ZERO: return GL_ZERO;
            case RenderState::STENCIL_OP_REPLACE: return GL_REPLACE;
            case RenderState::STENCIL_OP_INCR: return GL_INCR;
            case RenderState::STENCIL_OP_DECR: return GL_DECR;
            case RenderState::STENCIL_OP_INVERT: return GL_INVERT;
            case RenderState::STENCIL_OP_INCR_WRAP: return GL_INCR_WRAP;
            case RenderState::STENCIL_OP_DECR_WRAP: return GL_DECR_WRAP;
        }
        return GL_KEEP;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(Graphics::Mesh::IndexFormat format) noexcept {
        switch (format) {
            case Graphics::Mesh::INDEX8: return GL_UNSIGNED_BYTE;
            case Graphics::Mesh::INDEX16: return GL_UNSIGNED_SHORT;
            case Graphics::Mesh::INDEX32: return GL_UNSIGNED_INT;
        }
        return GL_UNSIGNED_SHORT;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr GLenum toGl(Graphics::Mesh::PrimitiveType type) noexcept {
        switch (type) {
            case Graphics::Mesh::TRIANGLES: return GL_TRIANGLES;
            case Graphics::Mesh::TRIANGLE_STRIP: return GL_TRIANGLE_STRIP;
            case Graphics::Mesh::LINES: return GL_LINES;
            case Graphics::Mesh::LINE_STRIP: return GL_LINE_STRIP;
            case Graphics::Mesh::POINTS: return GL_POINTS;
        }
        return GL_TRIANGLES;
    }

    //----------------------------------------------------------------------------
    /** Returns the primitive type with the given GL value, as bundle files store it, if there is one. */
    [[nodiscard]] constexpr std::optional<Graphics::Mesh::PrimitiveType> primitiveTypeFromGl(GLenum type) noexcept {
        switch (type) {
            case GL_TRIANGLES: return Graphics::Mesh::TRIANGLES;
            case GL_TRIANGLE_STRIP: return Graphics::Mesh::TRIANGLE_STRIP;
            case GL_LINES: return Graphics::Mesh::LINES;
            case GL_LINE_STRIP: return Graphics::Mesh::LINE_STRIP;
            case GL_POINTS: return Graphics::Mesh::POINTS;
            default: return std::nullopt;
        }
    }

    //----------------------------------------------------------------------------
    /** Returns the index format with the given GL value, as bundle files store it, if there is one. */
    [[nodiscard]] constexpr std::optional<Graphics::Mesh::IndexFormat> indexFormatFromGl(GLenum format) noexcept {
        switch (format) {
            case GL_UNSIGNED_BYTE: return Graphics::Mesh::INDEX8;
            case GL_UNSIGNED_SHORT: return Graphics::Mesh::INDEX16;
            case GL_UNSIGNED_INT: return Graphics::Mesh::INDEX32;
            default: return std::nullopt;
        }
    }

}  // namespace OnePlay::Renderer

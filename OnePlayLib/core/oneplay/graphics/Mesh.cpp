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
#include <oneplay/GL.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/utils/MemoryUsage.h>

namespace {
    LOG_DECLARE_MODULE(Mesh);
}

using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Utils;

namespace OnePlay::Graphics {
    //----------------------------------------------------------------------------
    Mesh::Mesh(const VertexFormat& vertexFormat) noexcept : _vertexFormat(vertexFormat) {}

    //----------------------------------------------------------------------------
    Mesh::~Mesh() {
        _parts.clear();

        if (_vertexBuffer) {
            glDeleteBuffers(1, &_vertexBuffer);
            _vertexBuffer = 0;
            trackBufferMemory(-static_cast<std::ptrdiff_t>(std::size_t{_vertexFormat.getVertexSize()} * _vertexCount));
        }
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Mesh> Mesh::createMesh(const VertexFormat& vertexFormat, unsigned int vertexCount,
                                           bool dynamic) noexcept {
        GLuint vbo;
        GL_ASSERT(glGenBuffers(1, &vbo));
        GL_ASSERT(glBindBuffer(GL_ARRAY_BUFFER, vbo));
        // In size_t, so a large mesh does not overflow unsigned int before the size is widened.
        const std::size_t bytes = std::size_t{vertexFormat.getVertexSize()} * vertexCount;
        GL_ASSERT(glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr,
                               dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW));

        trackBufferMemory(static_cast<std::ptrdiff_t>(bytes));

        auto mesh = std::make_shared<Mesh>(vertexFormat);
        mesh->_vertexCount = vertexCount;
        mesh->_vertexBuffer = vbo;
        mesh->_dynamic = dynamic;

        return mesh;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Mesh> Mesh::createQuad(float x, float y, float width, float height, float s1, float t1, float s2,
                                           float t2) noexcept {
        float x2 = x + width;
        float y2 = y + height;

        float vertices[] = {
            x, y2, 0, 0, 0, 1, s1, t2, x, y, 0, 0, 0, 1, s1, t1, x2, y2, 0, 0, 0, 1, s2, t2, x2, y, 0, 0, 0, 1, s2, t1,
        };

        VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::Usage::POSITION, 3),
                                            VertexFormat::Element(VertexFormat::Usage::NORMAL, 3),
                                            VertexFormat::Element(VertexFormat::Usage::TEXCOORD0, 2)};
        auto mesh = Mesh::createMesh(VertexFormat(elements), 4, false);
        if (mesh == nullptr) {
            Log::Error("Failed to create mesh.");
            return nullptr;
        }

        mesh->_primitiveType = TRIANGLE_STRIP;
        mesh->setVertexData(vertices);

        return mesh;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Mesh> Mesh::createQuadFullscreen() noexcept {
        float x = -1.0f;
        float y = -1.0f;
        float x2 = 1.0f;
        float y2 = 1.0f;

        float vertices[] = {x, y2, 0, 1, x, y, 0, 0, x2, y2, 1, 1, x2, y, 1, 0};

        VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::Usage::POSITION, 2),
                                            VertexFormat::Element(VertexFormat::Usage::TEXCOORD0, 2)};
        auto mesh = Mesh::createMesh(VertexFormat(elements), 4, false);
        if (mesh == nullptr) {
            Log::Error("Failed to create mesh.");
            return nullptr;
        }

        mesh->_primitiveType = TRIANGLE_STRIP;
        mesh->setVertexData(vertices);

        return mesh;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Mesh> Mesh::createQuad(const Vector3& p1, const Vector3& p2, const Vector3& p3,
                                           const Vector3& p4) noexcept {
        // Calculate the normal vector of the plane.
        Vector3 v1, v2, n;
        Vector3::subtract(p2, p1, &v1);
        Vector3::subtract(p3, p2, &v2);
        Vector3::cross(v1, v2, &n);
        n.normalize();

        float vertices[] = {p1.x, p1.y, p1.z, n.x, n.y, n.z, 0, 1, p2.x, p2.y, p2.z, n.x, n.y, n.z, 0, 0,
                            p3.x, p3.y, p3.z, n.x, n.y, n.z, 1, 1, p4.x, p4.y, p4.z, n.x, n.y, n.z, 1, 0};

        VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::Usage::POSITION, 3),
                                            VertexFormat::Element(VertexFormat::Usage::NORMAL, 3),
                                            VertexFormat::Element(VertexFormat::Usage::TEXCOORD0, 2)};

        auto mesh = Mesh::createMesh(VertexFormat(elements), 4, false);
        if (mesh == nullptr) {
            Log::Error("Failed to create mesh.");
            return nullptr;
        }

        mesh->_primitiveType = TRIANGLE_STRIP;
        mesh->setVertexData(vertices);

        return mesh;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Mesh> Mesh::createLines(std::span<const Vector3> points) noexcept {
        assert(!points.empty());
        const auto pointCount = static_cast<unsigned int>(points.size());

        VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::Usage::POSITION, 3)};

        auto mesh = Mesh::createMesh(VertexFormat(elements), pointCount, false);
        if (mesh == nullptr) {
            Log::Error("Failed to create mesh.");
            return nullptr;
        }

        mesh->_primitiveType = LINE_STRIP;
        // Each Vector3 is 3 contiguous floats, which matches the POSITION element.
        mesh->setVertexData(points);

        return mesh;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Mesh> Mesh::createBoundingBox(const BoundingBox& box) noexcept {
        Vector3 corners[8];
        box.getCorners(corners);

        float vertices[] = {corners[7].x, corners[7].y, corners[7].z, corners[6].x, corners[6].y, corners[6].z,
                            corners[1].x, corners[1].y, corners[1].z, corners[0].x, corners[0].y, corners[0].z,
                            corners[7].x, corners[7].y, corners[7].z, corners[4].x, corners[4].y, corners[4].z,
                            corners[3].x, corners[3].y, corners[3].z, corners[0].x, corners[0].y, corners[0].z,
                            corners[0].x, corners[0].y, corners[0].z, corners[1].x, corners[1].y, corners[1].z,
                            corners[2].x, corners[2].y, corners[2].z, corners[3].x, corners[3].y, corners[3].z,
                            corners[4].x, corners[4].y, corners[4].z, corners[5].x, corners[5].y, corners[5].z,
                            corners[2].x, corners[2].y, corners[2].z, corners[1].x, corners[1].y, corners[1].z,
                            corners[6].x, corners[6].y, corners[6].z, corners[5].x, corners[5].y, corners[5].z};

        VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::Usage::POSITION, 3)};
        auto mesh = Mesh::createMesh(VertexFormat(elements), 18, false);
        if (mesh == nullptr) {
            Log::Error("Failed to create mesh.");
            return nullptr;
        }

        mesh->_primitiveType = LINE_STRIP;
        mesh->setVertexData(vertices);

        return mesh;
    }

    //----------------------------------------------------------------------------
    void Mesh::setVertexBytes(const void* data, std::size_t bytes, unsigned int vertexStart) noexcept {
        const std::size_t vertexSize = _vertexFormat.getVertexSize();
        if (vertexSize == 0 || bytes % vertexSize != 0) {
            Log::Error("Vertex data of {} bytes is not a whole number of {}-byte vertices.", bytes, vertexSize);
            assert(false);
            return;
        }
        const std::size_t vertexCount = bytes / vertexSize;
        if (vertexStart > _vertexCount || vertexCount > _vertexCount - vertexStart) {
            Log::Error("{} vertices from vertex {} do not fit in a mesh of {} vertices.", vertexCount, vertexStart,
                       _vertexCount);
            assert(false);
            return;
        }

        GL_ASSERT(glBindBuffer(GL_ARRAY_BUFFER, _vertexBuffer));
        if (vertexStart == 0 && vertexCount == _vertexCount) {
            GL_ASSERT(glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(bytes), data,
                                   _dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW));
        } else {
            GL_ASSERT(glBufferSubData(GL_ARRAY_BUFFER, static_cast<GLintptr>(vertexStart * vertexSize),
                                      static_cast<GLsizeiptr>(bytes), data));
        }
    }

    //----------------------------------------------------------------------------
    MeshPart* Mesh::addPart(PrimitiveType primitiveType, IndexFormat indexFormat, unsigned int indexCount,
                            bool dynamic) noexcept {
        auto part = MeshPart::create(_parts.size(), primitiveType, indexFormat, indexCount, dynamic);
        if (part) {
            _partCount++;
            return _parts.emplace_back(std::move(part)).get();
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    MeshPart* Mesh::addPart(PrimitiveType primitiveType, IndexFormat indexFormat, const void* indices,
                            unsigned int indexCount, bool dynamic) noexcept {
        MeshPart* part = addPart(primitiveType, indexFormat, indexCount, dynamic);
        if (part)
            part->setIndexBytes(indices, 0, indexCount);
        return part;
    }

}  // namespace OnePlay::Graphics

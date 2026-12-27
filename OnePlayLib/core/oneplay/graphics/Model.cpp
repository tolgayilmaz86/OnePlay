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
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/graphics/Model.h>
#include <oneplay/renderer/GlEnums.h>
#include <oneplay/renderer/Pass.h>
#include <oneplay/renderer/Technique.h>
#include <oneplay/scenes/Joint.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(Model);
}

using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Graphics {
    //----------------------------------------------------------------------------
    Model::Model(std::shared_ptr<Mesh> mesh) noexcept : Drawable(), _mesh(mesh) {
        assert(_mesh);
        _partCount = _mesh->getPartCount();
    }

    //----------------------------------------------------------------------------
    ModelPtr Model::create(std::shared_ptr<Mesh> mesh) noexcept {
        assert(mesh);
        return std::make_shared<Model>(mesh);
    }

    //----------------------------------------------------------------------------
    unsigned int Model::getMeshPartCount() const noexcept {
        assert(_mesh);
        return _mesh->getPartCount();
    }

    //----------------------------------------------------------------------------
    Material* Model::getMaterial(int partIndex) const noexcept {
        assert(partIndex == -1 || partIndex >= 0);

        Material* m = nullptr;

        if (partIndex < 0)
            return _material.get();
        if (partIndex >= (int)_partCount)
            return nullptr;

        // Look up explicitly specified part material.
        if (_partMaterials) {
            m = _partMaterials[partIndex].get();
        }
        if (m == nullptr) {
            // Return the shared material.
            m = _material.get();
        }

        return m;
    }

    //----------------------------------------------------------------------------
    void Model::setMaterial(MaterialPtr material, int partIndex) noexcept {
        assert(partIndex == -1 || (partIndex >= 0 && partIndex < (int)getMeshPartCount()));

        MaterialPtr oldMaterial;

        if (partIndex == -1) {
            oldMaterial = _material;

            // Set new shared material.
            _material = material;
        } else if (partIndex >= 0 && partIndex < (int)getMeshPartCount()) {
            // Ensure mesh part count is up-to-date.
            validatePartCount();

            // Release existing part material and part binding.
            if (_partMaterials) {
                oldMaterial = _partMaterials[partIndex];
            } else {
                // Allocate part arrays for the first time.
                if (!_partMaterials) {
                    _partMaterials = std::make_unique<MaterialPtr[]>(_partCount);
                }
            }

            // Set new part material.
            _partMaterials[partIndex] = material;
        }

        // Release existing material and binding.
        if (oldMaterial) {
            for (size_t i = 0, tCount = oldMaterial->getTechniqueCount(); i < tCount; ++i) {
                Technique* t = oldMaterial->getTechniqueByIndex(i);
                assert(t);
                for (size_t j = 0, pCount = t->getPassCount(); j < pCount; ++j) {
                    assert(t->getPassByIndex(j));
                    t->getPassByIndex(j)->setVertexAttributeBinding(nullptr);
                }
            }
        }

        if (material) {
            // Hookup vertex attribute bindings for all passes in the new material.
            for (size_t i = 0, tCount = material->getTechniqueCount(); i < tCount; ++i) {
                Technique* t = material->getTechniqueByIndex(i);
                assert(t);
                for (size_t j = 0, pCount = t->getPassCount(); j < pCount; ++j) {
                    Pass* p = t->getPassByIndex(j);
                    assert(p);
                    VertexAttributeBindingPtr b = VertexAttributeBinding::create(_mesh, p->getEffect());
                    p->setVertexAttributeBinding(b);
                }
            }
            // Apply node binding for the new material.
            if (_node) {
                setMaterialNodeBinding(material.get());
            }
        }
    }

    //----------------------------------------------------------------------------
    Material* Model::setMaterial(const std::string& vshPath, const std::string& fshPath, const std::string& defines,
                                 int partIndex) noexcept {
        // Try to create a Material with the given parameters.
        const Core::Result<MaterialPtr> material = Material::create(vshPath, fshPath, defines);
        if (!material) {
            Log::Error("Failed to create material for model.");
            return nullptr;
        }

        // Assign the material to us.
        setMaterial(*material, partIndex);

        return material->get();
    }

    //----------------------------------------------------------------------------
    Material* Model::setMaterial(const std::string& materialPath, int partIndex) noexcept {
        // Try to create a Material from the specified material file.
        const Core::Result<MaterialPtr> material = Material::create(materialPath);
        if (!material) {
            Log::Error("Failed to create material for model.");
            return nullptr;
        }

        // Assign the material to us
        setMaterial(*material, partIndex);

        return material->get();
    }

    //----------------------------------------------------------------------------
    bool Model::hasMaterial(unsigned int partIndex) const noexcept {
        return (partIndex < _partCount && _partMaterials && _partMaterials[partIndex]);
    }

    //----------------------------------------------------------------------------
    void Model::setSkin(std::unique_ptr<MeshSkin> skin) noexcept {
        _skin = std::move(skin);
        if (_skin)
            _skin->_model = this;
    }

    //----------------------------------------------------------------------------
    void Model::setNode(Node* node) noexcept {
        Drawable::setNode(node);

        // Re-bind node related material parameters
        if (node) {
            if (_material) {
                setMaterialNodeBinding(_material.get());
            }
            if (_partMaterials) {
                for (size_t i = 0; i < _partCount; ++i) {
                    if (_partMaterials[i]) {
                        setMaterialNodeBinding(_partMaterials[i].get());
                    }
                }
            }
        }
    }

    //----------------------------------------------------------------------------
    static bool drawWireframe(Mesh* mesh) noexcept {
        switch (mesh->getPrimitiveType()) {
            case Mesh::TRIANGLES: {
                unsigned int vertexCount = mesh->getVertexCount();
                for (size_t i = 0; i < vertexCount; i += 3) {
                    GL_ASSERT(glDrawArrays(GL_LINE_LOOP, i, 3));
                }
            }
                return true;

            case Mesh::TRIANGLE_STRIP: {
                unsigned int vertexCount = mesh->getVertexCount();
                for (size_t i = 2; i < vertexCount; ++i) {
                    GL_ASSERT(glDrawArrays(GL_LINE_LOOP, i - 2, 3));
                }
            }
                return true;

            default:
                // not supported
                return false;
        }
    }

    //----------------------------------------------------------------------------
    static bool drawWireframe(MeshPart* part) noexcept {
        unsigned int indexCount = part->getIndexCount();
        unsigned int indexSize = 0;
        switch (part->getIndexFormat()) {
            case Mesh::INDEX8: indexSize = 1; break;
            case Mesh::INDEX16: indexSize = 2; break;
            case Mesh::INDEX32: indexSize = 4; break;
            default:
                Log::Error("Unsupported index format ({}).", static_cast<int>(part->getIndexFormat()));
                return false;
        }

        switch (part->getPrimitiveType()) {
            case Mesh::TRIANGLES: {
                for (size_t i = 0; i < indexCount; i += 3) {
                    GL_ASSERT(glDrawElements(GL_LINE_LOOP, 3, toGl(part->getIndexFormat()),
                                             ((const GLvoid*)(i * indexSize))));
                }
            }
                return true;

            case Mesh::TRIANGLE_STRIP: {
                for (size_t i = 2; i < indexCount; ++i) {
                    GL_ASSERT(glDrawElements(GL_LINE_LOOP, 3, toGl(part->getIndexFormat()),
                                             ((const GLvoid*)((i - 2) * indexSize))));
                }
            }
                return true;

            default:
                // not supported
                return false;
        }
    }

    //----------------------------------------------------------------------------
    std::optional<BoundingSphere> Model::getWorldBoundingSphere() const noexcept {
        if (!_mesh)
            return std::nullopt;

        BoundingSphere sphere = _mesh->getBoundingSphere();
        if (!_node)
            return sphere;

        // If the root joint of the mesh skin is parented by any nodes, multiply the world matrix of
        // the root joint's parent by this node's world matrix. This allows a much smaller bounding
        // volume than would otherwise be possible for skinned meshes, since joint parent nodes that
        // are not in the matrix palette do not transform vertices on the GPU: they are applied to
        // the bounding volume here instead. (Joints nested directly in the model's node hierarchy
        // are not expected.)
        const Node* jointParent = nullptr;
        if (_skin) {
            assert(_skin->getRootJoint());
            jointParent = _skin->getRootJoint()->getParent();
        }
        if (jointParent) {
            Matrix boundsMatrix;
            Matrix::multiply(_node->getWorldMatrix(), jointParent->getWorldMatrix(), &boundsMatrix);
            sphere.transform(boundsMatrix);
        } else {
            sphere.transform(_node->getWorldMatrix());
        }
        return sphere;
    }

    //----------------------------------------------------------------------------
    unsigned int Model::draw(bool wireframe) noexcept {
        assert(_mesh);

        unsigned int partCount = _mesh->getPartCount();
        if (partCount == 0) {
            // No mesh parts (index buffers).
            if (_material) {
                Technique* technique = _material->getTechnique();
                assert(technique);
                unsigned int passCount = technique->getPassCount();
                for (size_t i = 0; i < passCount; ++i) {
                    Pass* pass = technique->getPassByIndex(i);
                    assert(pass);
                    pass->bind();
                    GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
                    if (!wireframe || !drawWireframe(_mesh.get())) {
                        GL_ASSERT(glDrawArrays(toGl(_mesh->getPrimitiveType()), 0, _mesh->getVertexCount()));
                    }
                    pass->unbind();
                }
            }
        } else {
            for (size_t i = 0; i < partCount; ++i) {
                MeshPart* part = _mesh->getPart(i);
                assert(part);

                // Get the material for this mesh part.
                Material* material = getMaterial(i);
                if (material) {
                    Technique* technique = material->getTechnique();
                    assert(technique);
                    unsigned int passCount = technique->getPassCount();
                    for (size_t j = 0; j < passCount; ++j) {
                        Pass* pass = technique->getPassByIndex(j);
                        assert(pass);
                        pass->bind();
                        GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, part->_indexBuffer));
                        if (!wireframe || !drawWireframe(part)) {
                            GL_ASSERT(glDrawElements(toGl(part->getPrimitiveType()), part->getIndexCount(),
                                                     toGl(part->getIndexFormat()), 0));
                        }
                        pass->unbind();
                    }
                }
            }
        }
        return partCount;
    }

    //----------------------------------------------------------------------------
    void Model::setMaterialNodeBinding(Material* material) noexcept {
        assert(material);

        if (_node) {
            material->setNodeBinding(getNode());
        }
    }

    //----------------------------------------------------------------------------
    DrawablePtr Model::cloneDrawable(NodeCloneContext& context) const noexcept {
        auto model = std::make_shared<Model>(_mesh);

        if (getSkin()) {
            model->setSkin(getSkin()->clone(context));
        }
        if (getMaterial()) {
            MaterialPtr materialClone = getMaterial()->clone(context);
            if (!materialClone) {
                Log::Error("Failed to clone material for model.");
                return model;
            }
            model->setMaterial(materialClone);
        }
        if (_partMaterials) {
            assert(_partCount == model->_partCount);
            for (size_t i = 0; i < _partCount; ++i) {
                if (_partMaterials[i]) {
                    MaterialPtr materialClone = _partMaterials[i]->clone(context);
                    model->setMaterial(materialClone, i);
                }
            }
        }
        return model;
    }

    //----------------------------------------------------------------------------
    void Model::validatePartCount() noexcept {
        assert(_mesh);
        unsigned int partCount = _mesh->getPartCount();

        if (_partCount != partCount) {
            // Allocate new arrays and copy old items to them.
            if (_partMaterials) {
                auto oldArray = std::move(_partMaterials);
                _partMaterials = std::make_unique<MaterialPtr[]>(partCount);
                for (size_t i = 0; i < _partCount; ++i) {
                    _partMaterials[i] = oldArray[i];
                }
            }
            // Update local part count.
            _partCount = _mesh->getPartCount();
        }
    }

}  // namespace OnePlay::Graphics

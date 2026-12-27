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
#include <oneplay/renderer/GlEnums.h>
#include <oneplay/renderer/Pass.h>
#include <oneplay/renderer/RenderState.h>
#include <oneplay/renderer/Technique.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Scene.h>

#include <charconv>
#include <ranges>

namespace {
    LOG_DECLARE_MODULE(RenderState);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

// Render state override bits
static constexpr int kRsBlend = 1;
static constexpr int kRsBlendFunc = 2;
static constexpr int kRsCullFace = 4;
static constexpr int kRsDepthTest = 8;
static constexpr int kRsDepthWrite = 16;
static constexpr int kRsDepthFunc = 32;
static constexpr int kRsCullFaceSide = 64;
static constexpr int kRsStencilTest = 128;
static constexpr int kRsStencilWrite = 256;
static constexpr int kRsStencilFunc = 512;
static constexpr int kRsStencilOp = 1024;
static constexpr int kRsFrontFace = 2048;

namespace OnePlay::Renderer {

    RenderState::StateBlock::Ptr RenderState::StateBlock::_defaultState;

    //----------------------------------------------------------------------------
    std::vector<RenderState::AutoBindingResolver*>& RenderState::customAutoBindingResolvers() noexcept {
        static std::vector<AutoBindingResolver*> resolvers;
        return resolvers;
    }

    //----------------------------------------------------------------------------
    void RenderState::initialize() noexcept {
        if (!StateBlock::_defaultState)
            StateBlock::_defaultState = StateBlock::create();
    }

    //----------------------------------------------------------------------------
    void RenderState::finalize() noexcept {
        StateBlock::_defaultState.reset();
    }

    //----------------------------------------------------------------------------
    MaterialParameter* RenderState::getParameter(std::string_view name) const noexcept {
        // Search for an existing parameter with this name.
        auto param = std::ranges::find_if(_parameters, [name](const auto& existing) {
            return existing->getName() == name;
        });

        if (param != _parameters.end())
            return param->get();

        // Create a new parameter and store it in our list.
        auto newParam = MaterialParameter::create(std::string(name));
        _parameters.push_back(newParam);
        return newParam.get();
    }

    //----------------------------------------------------------------------------
    MaterialParameter* RenderState::getParameterByIndex(unsigned int index) noexcept {
        return _parameters[index].get();
    }

    //----------------------------------------------------------------------------
    void RenderState::removeParameter(const std::string& name) noexcept {
        auto it = std::ranges::find_if(_parameters, [&name](const auto& param) {
            return param->_name == name;
        });
        if (it != _parameters.end()) {
            _parameters.erase(it);
        }
    }

    //----------------------------------------------------------------------------
    const char* autoBindingToString(RenderState::AutoBinding autoBinding) noexcept {
        // NOTE: As new AutoBinding values are added, this switch statement must be updatd.
        switch (autoBinding) {
            case RenderState::NONE: return nullptr;

            case RenderState::VIEW_MATRIX: return "VIEW_MATRIX";

            case RenderState::PROJECTION_MATRIX: return "PROJECTION_MATRIX";

            case RenderState::WORLD_VIEW_MATRIX: return "WORLD_VIEW_MATRIX";

            case RenderState::VIEW_PROJECTION_MATRIX: return "VIEW_PROJECTION_MATRIX";

            case RenderState::WORLD_VIEW_PROJECTION_MATRIX: return "WORLD_VIEW_PROJECTION_MATRIX";

            case RenderState::INVERSE_TRANSPOSE_WORLD_MATRIX: return "INVERSE_TRANSPOSE_WORLD_MATRIX";

            case RenderState::INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX: return "INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX";

            case RenderState::CAMERA_WORLD_POSITION: return "CAMERA_WORLD_POSITION";

            case RenderState::CAMERA_VIEW_POSITION: return "CAMERA_VIEW_POSITION";

            case RenderState::MATRIX_PALETTE: return "MATRIX_PALETTE";

            case RenderState::SCENE_AMBIENT_COLOR: return "SCENE_AMBIENT_COLOR";

            default: return "";
        }
    }

    //----------------------------------------------------------------------------
    void RenderState::setParameterAutoBinding(const std::string& name, AutoBinding autoBinding) noexcept {
        setParameterAutoBinding(name, autoBindingToString(autoBinding));
    }

    //----------------------------------------------------------------------------
    void RenderState::setParameterAutoBinding(const std::string& name, const std::string& autoBinding) noexcept {
        if (autoBinding.empty()) {
            // Remove an existing auto-binding
            std::map<std::string, std::string>::iterator itr = _autoBindings.find(name);
            if (itr != _autoBindings.end())
                _autoBindings.erase(itr);
        } else {
            // Add/update an auto-binding
            _autoBindings[name] = autoBinding;
        }

        // If we already have a node binding set, pass it to our handler now
        if (_nodeBinding)
            applyAutoBinding(name, autoBinding);
    }

    //----------------------------------------------------------------------------
    void RenderState::setStateBlock(const StateBlock::Ptr& state) noexcept {
        _state = state;
    }

    //----------------------------------------------------------------------------
    RenderState::StateBlock* RenderState::getStateBlock() const noexcept {
        if (!_state)
            _state = StateBlock::create();

        return _state.get();
    }

    //----------------------------------------------------------------------------
    void RenderState::setNodeBinding(Node* node) noexcept {
        if (_nodeBinding != node) {
            _nodeBinding = node;

            if (_nodeBinding) {  // Apply all existing auto-bindings using this node.
                for (const auto& [key, value] : _autoBindings)
                    applyAutoBinding(key, value);
            }
        }
    }

    //----------------------------------------------------------------------------
    void RenderState::applyAutoBinding(const std::string& uniformName, const std::string& autoBinding) noexcept {
        assert(_nodeBinding);

        MaterialParameter* param = getParameter(uniformName);
        assert(param);

        // Use a map to associate autoBinding strings with their corresponding bindValue calls
        static const std::unordered_map<std::string, std::function<void(MaterialParameter*, RenderState*)>>
            autoBindingMap = {{"WORLD_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetWorldMatrix);
                               }},
                              {"VIEW_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetViewMatrix);
                               }},
                              {"PROJECTION_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetProjectionMatrix);
                               }},
                              {"WORLD_VIEW_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetWorldViewMatrix);
                               }},
                              {"VIEW_PROJECTION_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetViewProjectionMatrix);
                               }},
                              {"WORLD_VIEW_PROJECTION_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetWorldViewProjectionMatrix);
                               }},
                              {"INVERSE_TRANSPOSE_WORLD_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetInverseTransposeWorldMatrix);
                               }},
                              {"INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetInverseTransposeWorldViewMatrix);
                               }},
                              {"CAMERA_WORLD_POSITION",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetCameraWorldPosition);
                               }},
                              {"CAMERA_VIEW_POSITION",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetCameraViewPosition);
                               }},
                              {"MATRIX_PALETTE",
                               [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetMatrixPalette);
                               }},
                              {"SCENE_AMBIENT_COLOR", [](MaterialParameter* target, RenderState* rs) {
                                   target->bindValue(rs, &RenderState::autoBindingGetAmbientColor);
                               }}};

        bool bound = false;

        // First attempt to resolve the binding using custom registered resolvers.
        for (AutoBindingResolver* resolver : customAutoBindingResolvers()) {
            if (resolver->resolveAutoBinding(autoBinding, _nodeBinding, param)) {
                // Handled by custom auto binding resolver
                bound = true;
                break;
            }
        }

        // Perform built-in resolution
        if (!bound) {
            bound = true;

            if (auto it = autoBindingMap.find(autoBinding); it != autoBindingMap.end())
                it->second(param, this);
            else {
                bound = false;
                Log::Warning("Unsupported auto binding type ({}).", autoBinding);
            }
        }

        // Mark parameter as an auto binding
        if (bound) {
            if (MaterialParameter::MethodBinding* binding = param->getMethodBinding())
                binding->_autoBinding = true;
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetWorldMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getWorldMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetViewMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getViewMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetProjectionMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getProjectionMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetWorldViewMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getWorldViewMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetViewProjectionMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getViewProjectionMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetWorldViewProjectionMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getWorldViewProjectionMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetInverseTransposeWorldMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getInverseTransposeWorldMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& RenderState::autoBindingGetInverseTransposeWorldViewMatrix() const noexcept {
        return _nodeBinding ? _nodeBinding->getInverseTransposeWorldViewMatrix() : Matrix::identity();
    }

    //----------------------------------------------------------------------------
    Vector3 RenderState::autoBindingGetCameraWorldPosition() const noexcept {
        return _nodeBinding ? _nodeBinding->getActiveCameraTranslationWorld() : Vector3::zero();
    }

    //----------------------------------------------------------------------------
    Vector3 RenderState::autoBindingGetCameraViewPosition() const noexcept {
        return _nodeBinding ? _nodeBinding->getActiveCameraTranslationView() : Vector3::zero();
    }

    //----------------------------------------------------------------------------
    std::span<const Vector4> RenderState::autoBindingGetMatrixPalette() const noexcept {
        Model* model = _nodeBinding->getDrawableAs<Model>();
        if (model) {
            MeshSkin* skin = model->getSkin();
            if (skin)
                return skin->getMatrixPalette();
        }
        return {};
    }

    //----------------------------------------------------------------------------
    const Vector3& RenderState::autoBindingGetAmbientColor() const noexcept {
        Scene* scene = _nodeBinding ? _nodeBinding->getScene() : nullptr;
        return scene ? scene->getAmbientColor() : Vector3::zero();
    }

    //----------------------------------------------------------------------------
    void RenderState::bind(Pass* pass) noexcept {
        assert(pass);

        // Get the combined modified state bits for our RenderState hierarchy.
        long stateOverrideBits = _state ? _state->_bits : 0;
        RenderState* rs = _parent;
        while (rs) {
            if (rs->_state)
                stateOverrideBits |= rs->_state->_bits;
            rs = rs->_parent;
        }

        // Restore renderer state to its default, except for explicitly specified states
        StateBlock::restore(stateOverrideBits);

        // Apply parameter bindings and renderer state for the entire hierarchy, top-down.
        rs = nullptr;
        Effect* effect = pass->getEffect();
        while ((rs = getTopmost(rs))) {
            for (size_t i = 0, count = rs->_parameters.size(); i < count; ++i) {
                assert(rs->_parameters[i]);
                rs->_parameters[i]->bind(effect);
            }

            if (rs->_state)
                rs->_state->bindNoRestore();
        }
    }

    //----------------------------------------------------------------------------
    RenderState* RenderState::getTopmost(RenderState* below) noexcept {
        RenderState* rs = this;
        // Nothing below ourself.
        if (rs == below)
            return nullptr;

        while (rs) {
            // Stop traversing up here.
            if (rs->_parent == below || rs->_parent == nullptr)
                return rs;
            rs = rs->_parent;
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    void RenderState::cloneInto(RenderState* renderState, NodeCloneContext& context) const noexcept {
        assert(renderState);

        // Clone parameters
        for (const auto& [parameter, binder] : _autoBindings)
            renderState->setParameterAutoBinding(parameter, binder);

        for (auto& param : _parameters | std::views::filter([](const auto& param) {
                               // If this parameter is a method binding auto binding, don't clone
                               // it - it will get setup automatically via the cloned auto bindings instead.
                               const MaterialParameter::MethodBinding* binding = param->getMethodBinding();
                               return !(binding && binding->_autoBinding);
                           })) {
            assert(param);
            auto paramCopy = MaterialParameter::create(param->getName());
            param->cloneInto(paramCopy.get());
            renderState->_parameters.push_back(paramCopy);
        }

        // Clone our state block
        if (_state) {
            _state->cloneInto(renderState->getStateBlock());
        }

        // Notes:
        // 1. _nodeBinding should not be set here, it should be set by the caller.
        // 2. _parent should not be set here, since it's set in the constructor of Technique and Pass.
    }

    //----------------------------------------------------------------------------
    RenderState::StateBlock::Ptr RenderState::StateBlock::create() noexcept {
        return std::make_shared<RenderState::StateBlock>(Core::FactoryKey<StateBlock>{});
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::bind() noexcept {
        // When the public bind() is called with no RenderState object passed in,
        // we assume we are being called to bind the state of a single StateBlock,
        // irrespective of whether it belongs to a hierarchy of RenderStates.
        // Therefore, we call restore() here with only this StateBlock's override
        // bits to restore state before applying the new state.
        StateBlock::restore(_bits);

        bindNoRestore();
    }

    //----------------------------------------------------------------------------
    /** Enables or disables an OpenGL capability, and records it in current, if it differs from current. */
    static void setCapability(GLenum capability, bool enabled, bool& current) noexcept {
        if (enabled == current)
            return;
        if (enabled)
            GL_ASSERT(glEnable(capability));
        else
            GL_ASSERT(glDisable(capability));
        current = enabled;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::bindNoRestore() noexcept {
        assert(_defaultState);
        StateBlock& current = *_defaultState;

        // Update any state that differs from _defaultState and flip _defaultState bits
        if (_bits & kRsBlend)
            setCapability(GL_BLEND, _blendEnabled, current._blendEnabled);
        if ((_bits & kRsBlendFunc) && (_blendSrc != current._blendSrc || _blendDst != current._blendDst)) {
            GL_ASSERT(glBlendFunc(toGl(_blendSrc), toGl(_blendDst)));
            current._blendSrc = _blendSrc;
            current._blendDst = _blendDst;
        }
        if (_bits & kRsCullFace)
            setCapability(GL_CULL_FACE, _cullFaceEnabled, current._cullFaceEnabled);
        if ((_bits & kRsCullFaceSide) && _cullFaceSide != current._cullFaceSide) {
            GL_ASSERT(glCullFace(toGl(_cullFaceSide)));
            current._cullFaceSide = _cullFaceSide;
        }
        if ((_bits & kRsFrontFace) && _frontFace != current._frontFace) {
            GL_ASSERT(glFrontFace(toGl(_frontFace)));
            current._frontFace = _frontFace;
        }
        if (_bits & kRsDepthTest)
            setCapability(GL_DEPTH_TEST, _depthTestEnabled, current._depthTestEnabled);
        if ((_bits & kRsDepthWrite) && _depthWriteEnabled != current._depthWriteEnabled) {
            GL_ASSERT(glDepthMask(_depthWriteEnabled ? GL_TRUE : GL_FALSE));
            current._depthWriteEnabled = _depthWriteEnabled;
        }
        if ((_bits & kRsDepthFunc) && _depthFunction != current._depthFunction) {
            GL_ASSERT(glDepthFunc(toGl(_depthFunction)));
            current._depthFunction = _depthFunction;
        }
        if (_bits & kRsStencilTest)
            setCapability(GL_STENCIL_TEST, _stencilTestEnabled, current._stencilTestEnabled);
        if ((_bits & kRsStencilWrite) && _stencilWrite != current._stencilWrite) {
            GL_ASSERT(glStencilMask(_stencilWrite));
            current._stencilWrite = _stencilWrite;
        }
        const auto stencilFunction = std::tie(_stencilFunction, _stencilFunctionRef, _stencilFunctionMask);
        if ((_bits & kRsStencilFunc) &&
            stencilFunction !=
                std::tie(current._stencilFunction, current._stencilFunctionRef, current._stencilFunctionMask)) {
            GL_ASSERT(glStencilFunc(toGl(_stencilFunction), _stencilFunctionRef, _stencilFunctionMask));
            std::tie(current._stencilFunction, current._stencilFunctionRef, current._stencilFunctionMask) =
                stencilFunction;
        }
        const auto stencilOp = std::tie(_stencilOpSfail, _stencilOpDpfail, _stencilOpDppass);
        if ((_bits & kRsStencilOp) &&
            stencilOp != std::tie(current._stencilOpSfail, current._stencilOpDpfail, current._stencilOpDppass)) {
            GL_ASSERT(glStencilOp(toGl(_stencilOpSfail), toGl(_stencilOpDpfail), toGl(_stencilOpDppass)));
            std::tie(current._stencilOpSfail, current._stencilOpDpfail, current._stencilOpDppass) = stencilOp;
        }

        current._bits |= _bits;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::restore(long stateOverrideBits) noexcept {
        assert(_defaultState);
        StateBlock& current = *_defaultState;

        // Restore any state that is not overridden and is not default.
        const long restore = current._bits & ~stateOverrideBits;
        if (restore == 0)
            return;
        current._bits &= ~restore;

        if (restore & kRsBlend) {
            GL_ASSERT(glDisable(GL_BLEND));
            current._blendEnabled = false;
        }
        if (restore & kRsBlendFunc) {
            GL_ASSERT(glBlendFunc(GL_ONE, GL_ZERO));
            current._blendSrc = RenderState::BLEND_ONE;
            current._blendDst = RenderState::BLEND_ZERO;
        }
        if (restore & kRsCullFace) {
            GL_ASSERT(glDisable(GL_CULL_FACE));
            current._cullFaceEnabled = false;
        }
        if (restore & kRsCullFaceSide) {
            GL_ASSERT(glCullFace(GL_BACK));
            current._cullFaceSide = RenderState::CULL_FACE_SIDE_BACK;
        }
        if (restore & kRsFrontFace) {
            GL_ASSERT(glFrontFace(GL_CCW));
            current._frontFace = RenderState::FRONT_FACE_CCW;
        }
        if (restore & kRsDepthTest) {
            GL_ASSERT(glDisable(GL_DEPTH_TEST));
            current._depthTestEnabled = false;
        }
        if (restore & kRsDepthWrite) {
            GL_ASSERT(glDepthMask(GL_TRUE));
            current._depthWriteEnabled = true;
        }
        if (restore & kRsDepthFunc) {
            GL_ASSERT(glDepthFunc(GL_LESS));
            current._depthFunction = RenderState::DEPTH_LESS;
        }
        if (restore & kRsStencilTest) {
            GL_ASSERT(glDisable(GL_STENCIL_TEST));
            current._stencilTestEnabled = false;
        }
        if (restore & kRsStencilWrite) {
            GL_ASSERT(glStencilMask(_kRsAllOnes));
            current._stencilWrite = _kRsAllOnes;
        }
        if (restore & kRsStencilFunc) {
            GL_ASSERT(glStencilFunc(GL_ALWAYS, 0, _kRsAllOnes));
            current._stencilFunction = RenderState::STENCIL_ALWAYS;
            current._stencilFunctionRef = 0;
            current._stencilFunctionMask = _kRsAllOnes;
        }
        if (restore & kRsStencilOp) {
            GL_ASSERT(glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP));
            current._stencilOpSfail = RenderState::STENCIL_OP_KEEP;
            current._stencilOpDpfail = RenderState::STENCIL_OP_KEEP;
            current._stencilOpDppass = RenderState::STENCIL_OP_KEEP;
        }
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::enableDepthWrite() noexcept {
        assert(_defaultState);

        // Internal method used by Game::clear() to restore depth writing before a
        // clear operation. This is necessary if the last code to draw before the
        // next frame leaves depth writing disabled.
        if (!_defaultState->_depthWriteEnabled) {
            GL_ASSERT(glDepthMask(GL_TRUE));
            _defaultState->_bits &= ~kRsDepthWrite;
            _defaultState->_depthWriteEnabled = true;
        }
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::cloneInto(StateBlock* state) noexcept {
        assert(state);

        state->_cullFaceEnabled = _cullFaceEnabled;
        state->_depthTestEnabled = _depthTestEnabled;
        state->_depthWriteEnabled = _depthWriteEnabled;
        state->_depthFunction = _depthFunction;
        state->_blendEnabled = _blendEnabled;
        state->_blendSrc = _blendSrc;
        state->_blendDst = _blendDst;
        state->_cullFaceSide = _cullFaceSide;
        state->_frontFace = _frontFace;
        state->_stencilTestEnabled = _stencilTestEnabled;
        state->_stencilWrite = _stencilWrite;
        state->_stencilFunction = _stencilFunction;
        state->_stencilFunctionRef = _stencilFunctionRef;
        state->_stencilFunctionMask = _stencilFunctionMask;
        state->_stencilOpSfail = _stencilOpSfail;
        state->_stencilOpDpfail = _stencilOpDpfail;
        state->_stencilOpDppass = _stencilOpDppass;
        state->_bits = _bits;
    }

    //----------------------------------------------------------------------------
    static bool parseBoolean(const std::string& value) noexcept {
        if (value.length() == 4) {
            return (tolower(value[0]) == 't' && tolower(value[1]) == 'r' && tolower(value[2]) == 'u' &&
                    tolower(value[3]) == 'e');
        }

        return false;
    }

    //----------------------------------------------------------------------------
    /** Parses a whole number, or logs an error and returns 0. std::from_chars ignores the locale. */
    template <typename Number>
    [[nodiscard]] static Number parseNumber(const std::string& value) noexcept {
        Number number{};
        const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
        if (error != std::errc() || end != value.data() + value.size()) {
            Log::Error("Render state value '{}' is not a whole number; using 0.", value);
            return 0;
        }
        return number;
    }

    //----------------------------------------------------------------------------
    static int parseInt(const std::string& value) noexcept {
        return parseNumber<int>(value);
    }

    //----------------------------------------------------------------------------
    static unsigned int parseUInt(const std::string& value) noexcept {
        return parseNumber<unsigned int>(value);
    }

    //----------------------------------------------------------------------------
    static RenderState::Blend parseBlend(const std::string& value) noexcept {
        // Convert the string to uppercase for comparison.
        std::string upper(value);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);
        if (upper == "ZERO")
            return RenderState::BLEND_ZERO;
        if (upper == "ONE")
            return RenderState::BLEND_ONE;
        if (upper == "SRC_COLOR")
            return RenderState::BLEND_SRC_COLOR;
        if (upper == "ONE_MINUS_SRC_COLOR")
            return RenderState::BLEND_ONE_MINUS_SRC_COLOR;
        if (upper == "DST_COLOR")
            return RenderState::BLEND_DST_COLOR;
        if (upper == "ONE_MINUS_DST_COLOR")
            return RenderState::BLEND_ONE_MINUS_DST_COLOR;
        if (upper == "SRC_ALPHA")
            return RenderState::BLEND_SRC_ALPHA;
        if (upper == "ONE_MINUS_SRC_ALPHA")
            return RenderState::BLEND_ONE_MINUS_SRC_ALPHA;
        if (upper == "DST_ALPHA")
            return RenderState::BLEND_DST_ALPHA;
        if (upper == "ONE_MINUS_DST_ALPHA")
            return RenderState::BLEND_ONE_MINUS_DST_ALPHA;
        if (upper == "CONSTANT_ALPHA")
            return RenderState::BLEND_CONSTANT_ALPHA;
        if (upper == "ONE_MINUS_CONSTANT_ALPHA")
            return RenderState::BLEND_ONE_MINUS_CONSTANT_ALPHA;
        if (upper == "SRC_ALPHA_SATURATE")
            return RenderState::BLEND_SRC_ALPHA_SATURATE;
        Log::Error("Unsupported blend value ({}); using BLEND_ONE.", value);
        return RenderState::BLEND_ONE;
    }

    //----------------------------------------------------------------------------
    static RenderState::DepthFunction parseDepthFunc(const std::string& value) noexcept {
        // Convert string to uppercase for comparison
        std::string upper(value);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);
        if (upper == "NEVER")
            return RenderState::DEPTH_NEVER;
        if (upper == "LESS")
            return RenderState::DEPTH_LESS;
        if (upper == "EQUAL")
            return RenderState::DEPTH_EQUAL;
        if (upper == "LEQUAL")
            return RenderState::DEPTH_LEQUAL;
        if (upper == "GREATER")
            return RenderState::DEPTH_GREATER;
        if (upper == "NOTEQUAL")
            return RenderState::DEPTH_NOTEQUAL;
        if (upper == "GEQUAL")
            return RenderState::DEPTH_GEQUAL;
        if (upper == "ALWAYS")
            return RenderState::DEPTH_ALWAYS;
        Log::Error("Unsupported depth function value ({}); using DEPTH_LESS.", value);
        return RenderState::DEPTH_LESS;
    }

    //----------------------------------------------------------------------------
    static RenderState::CullFaceSide parseCullFaceSide(const std::string& value) noexcept {
        // Convert string to uppercase for comparison
        std::string upper(value);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);
        if (upper == "BACK")
            return RenderState::CULL_FACE_SIDE_BACK;
        if (upper == "FRONT")
            return RenderState::CULL_FACE_SIDE_FRONT;
        if (upper == "FRONT_AND_BACK")
            return RenderState::CULL_FACE_SIDE_FRONT_AND_BACK;
        Log::Error("Unsupported cull face side value ({}); using BACK.", value);
        return RenderState::CULL_FACE_SIDE_BACK;
    }

    //----------------------------------------------------------------------------
    static RenderState::FrontFace parseFrontFace(const std::string& value) noexcept {
        // Convert string to uppercase for comparison
        std::string upper(value);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);
        if (upper == "CCW")
            return RenderState::FRONT_FACE_CCW;
        if (upper == "CW")
            return RenderState::FRONT_FACE_CW;
        Log::Error("Unsupported front face side value ({}); using CCW.", value);
        return RenderState::FRONT_FACE_CCW;
    }

    //----------------------------------------------------------------------------
    static RenderState::StencilFunction parseStencilFunc(const std::string& value) noexcept {
        // Convert string to uppercase for comparison
        std::string upper(value);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);
        if (upper == "NEVER")
            return RenderState::STENCIL_NEVER;
        if (upper == "LESS")
            return RenderState::STENCIL_LESS;
        if (upper == "EQUAL")
            return RenderState::STENCIL_EQUAL;
        if (upper == "LEQUAL")
            return RenderState::STENCIL_LEQUAL;
        if (upper == "GREATER")
            return RenderState::STENCIL_GREATER;
        if (upper == "NOTEQUAL")
            return RenderState::STENCIL_NOTEQUAL;
        if (upper == "GEQUAL")
            return RenderState::STENCIL_GEQUAL;
        if (upper == "ALWAYS")
            return RenderState::STENCIL_ALWAYS;
        Log::Error("Unsupported stencil function value ({}); using STENCIL_ALWAYS.", value);
        return RenderState::STENCIL_ALWAYS;
    }

    //----------------------------------------------------------------------------
    static RenderState::StencilOperation parseStencilOp(const std::string& value) noexcept {
        // Convert string to uppercase for comparison
        std::string upper(value);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);
        if (upper == "KEEP")
            return RenderState::STENCIL_OP_KEEP;
        if (upper == "ZERO")
            return RenderState::STENCIL_OP_ZERO;
        if (upper == "REPLACE")
            return RenderState::STENCIL_OP_REPLACE;
        if (upper == "INCR")
            return RenderState::STENCIL_OP_INCR;
        if (upper == "DECR")
            return RenderState::STENCIL_OP_DECR;
        if (upper == "INVERT")
            return RenderState::STENCIL_OP_INVERT;
        if (upper == "INCR_WRAP")
            return RenderState::STENCIL_OP_INCR_WRAP;
        if (upper == "DECR_WRAP")
            return RenderState::STENCIL_OP_DECR_WRAP;
        Log::Error("Unsupported stencil operation value ({}); using STENCIL_OP_KEEP.", value);
        return RenderState::STENCIL_OP_KEEP;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setState(const std::string& name, const std::string& value) noexcept {
        if (name == "blend") {
            setBlend(parseBoolean(value));
        } else if (name == "blendSrc" || name == "srcBlend")  // Leaving srcBlend for backward compat.
        {
            setBlendSrc(parseBlend(value));
        } else if (name == "blendDst" || name == "dstBlend")  // Leaving dstBlend for backward compat.
        {
            setBlendDst(parseBlend(value));
        } else if (name == "cullFace") {
            setCullFace(parseBoolean(value));
        } else if (name == "cullFaceSide") {
            setCullFaceSide(parseCullFaceSide(value));
        } else if (name == "frontFace") {
            setFrontFace(parseFrontFace(value));
        } else if (name == "depthTest") {
            setDepthTest(parseBoolean(value));
        } else if (name == "depthWrite") {
            setDepthWrite(parseBoolean(value));
        } else if (name == "depthFunc") {
            setDepthFunction(parseDepthFunc(value));
        } else if (name == "stencilTest") {
            setStencilTest(parseBoolean(value));
        } else if (name == "stencilWrite") {
            setStencilWrite(parseUInt(value));
        } else if (name == "stencilFunc") {
            setStencilFunction(parseStencilFunc(value), _stencilFunctionRef, _stencilFunctionMask);
        } else if (name == "stencilFuncRef") {
            setStencilFunction(_stencilFunction, parseInt(value), _stencilFunctionMask);
        } else if (name == "stencilFuncMask") {
            setStencilFunction(_stencilFunction, _stencilFunctionRef, parseUInt(value));
        } else if (name == "stencilOpSfail") {
            setStencilOperation(parseStencilOp(value), _stencilOpDpfail, _stencilOpDppass);
        } else if (name == "stencilOpDpfail") {
            setStencilOperation(_stencilOpSfail, parseStencilOp(value), _stencilOpDppass);
        } else if (name == "stencilOpDppass") {
            setStencilOperation(_stencilOpSfail, _stencilOpDpfail, parseStencilOp(value));
        } else {
            Log::Error("Unsupported render state string '{}'.", name);
        }
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setBlend(bool enabled) noexcept {
        _blendEnabled = enabled;
        if (!enabled)
            _bits &= ~kRsBlend;
        else
            _bits |= kRsBlend;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setBlendSrc(Blend blend) noexcept {
        _blendSrc = blend;
        if (_blendSrc == BLEND_ONE && _blendDst == BLEND_ZERO)
            // Default blend func
            _bits &= ~kRsBlendFunc;
        else
            _bits |= kRsBlendFunc;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setBlendDst(Blend blend) noexcept {
        _blendDst = blend;
        if (_blendSrc == BLEND_ONE && _blendDst == BLEND_ZERO)
            // Default blend func
            _bits &= ~kRsBlendFunc;
        else
            _bits |= kRsBlendFunc;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setCullFace(bool enabled) noexcept {
        _cullFaceEnabled = enabled;
        if (!enabled)
            _bits &= ~kRsCullFace;
        else
            _bits |= kRsCullFace;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setCullFaceSide(CullFaceSide side) noexcept {
        _cullFaceSide = side;
        if (_cullFaceSide == CULL_FACE_SIDE_BACK)
            // Default cull side
            _bits &= ~kRsCullFaceSide;
        else
            _bits |= kRsCullFaceSide;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setFrontFace(FrontFace winding) noexcept {
        _frontFace = winding;
        if (_frontFace == FRONT_FACE_CCW)
            // Default front face
            _bits &= ~kRsFrontFace;
        else
            _bits |= kRsFrontFace;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setDepthTest(bool enabled) noexcept {
        _depthTestEnabled = enabled;
        if (!enabled)
            _bits &= ~kRsDepthTest;
        else
            _bits |= kRsDepthTest;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setDepthWrite(bool enabled) noexcept {
        _depthWriteEnabled = enabled;
        if (enabled)
            _bits &= ~kRsDepthWrite;
        else
            _bits |= kRsDepthWrite;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setDepthFunction(DepthFunction func) noexcept {
        _depthFunction = func;
        if (_depthFunction == DEPTH_LESS)
            // Default depth function
            _bits &= ~kRsDepthFunc;
        else
            _bits |= kRsDepthFunc;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setStencilTest(bool enabled) noexcept {
        _stencilTestEnabled = enabled;
        if (!enabled)
            _bits &= ~kRsStencilTest;
        else
            _bits |= kRsStencilTest;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setStencilWrite(unsigned int mask) noexcept {
        _stencilWrite = mask;
        if (mask == _kRsAllOnes)
            // Default stencil write
            _bits &= ~kRsStencilWrite;
        else
            _bits |= kRsStencilWrite;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setStencilFunction(StencilFunction func, int ref, unsigned int mask) noexcept {
        _stencilFunction = func;
        _stencilFunctionRef = ref;
        _stencilFunctionMask = mask;
        if (func == STENCIL_ALWAYS && ref == 0 && mask == _kRsAllOnes)
            // Default stencil function
            _bits &= ~kRsStencilFunc;
        else
            _bits |= kRsStencilFunc;
    }

    //----------------------------------------------------------------------------
    void RenderState::StateBlock::setStencilOperation(StencilOperation sfail, StencilOperation dpfail,
                                                      StencilOperation dppass) noexcept {
        _stencilOpSfail = sfail;
        _stencilOpDpfail = dpfail;
        _stencilOpDppass = dppass;
        if (sfail == STENCIL_OP_KEEP && dpfail == STENCIL_OP_KEEP && dppass == STENCIL_OP_KEEP)
            // Default stencil operation
            _bits &= ~kRsStencilOp;
        else
            _bits |= kRsStencilOp;
    }

    //----------------------------------------------------------------------------
    RenderState::AutoBindingResolver::AutoBindingResolver() noexcept {
        customAutoBindingResolvers().push_back(this);
    }

    //----------------------------------------------------------------------------
    RenderState::AutoBindingResolver::~AutoBindingResolver() {
        std::vector<AutoBindingResolver*>& resolvers = customAutoBindingResolvers();
        auto itr = std::find(resolvers.begin(), resolvers.end(), this);
        if (itr != resolvers.end())
            resolvers.erase(itr);
    }

}  // namespace OnePlay::Renderer

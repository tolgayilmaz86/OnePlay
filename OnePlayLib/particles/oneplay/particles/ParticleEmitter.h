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

#include <oneplay/Base.h>
#include <oneplay/core/Factory.h>
#include <oneplay/graphics/BlendMode.h>
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/IParticleAppearance.h>
#include <oneplay/graphics/IParticleEmission.h>
#include <oneplay/graphics/IParticlePhysics.h>
#include <oneplay/graphics/IParticleSprite.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/graphics/SpriteBatch.h>
#include <oneplay/math/Transform.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/renderer/Texture.h>
#include <oneplay/scenes/Properties.h>

#include <memory>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Particles {

    class ParticleEmitter;

    /** Shared pointer type for ParticleEmitter. */
    using ParticleEmitterPtr = std::shared_ptr<ParticleEmitter>;

    /**
     * Defines a particle emitter that can be made to simulate and render a particle system.
     *
     * This class implements the following segregated interfaces for clients that only need
     * specific functionality (Interface Segregation Principle):
     * - IParticleEmission: Start/stop emission, particle counts
     * - IParticlePhysics: Position, velocity, acceleration, rotation
     * - IParticleAppearance: Size, color, lifetime
     * - IParticleSprite: Texture, animation, blend mode
     *
     * Once created, the emitter can be set on a node in order to follow an object or be placed
     * within a scene.
     *
     * A ParticleEmitter has a texture and a maximum number of particles that can be alive at
     * once, both of which are set when the ParticleEmitter is created and cannot be changed
     * from then on.  Particles are rendered as camera-facing billboards using the emitter's
     * texture.  The ParticleEmitter's texture properties determine whether the texture
     * is treated as a single image, a texture atlas or an animated sprite.
     *
     * A ParticleEmitter also has a number of properties that determine values assigned to
     * individual particles it emits.  Scalar properties such as particle begin- and end-size
     * are assigned within a minimum and maximum value; vector properties are assigned within
     * the domain defined by a base vector and a variance vector as follows: The variance vector
     * is multiplied by a random scalar between 1 and -1, and the base vector is added to this
     * result.  This allows a ParticleEmitter to be created which emits particles with properties
     * that are randomized, yet fit within a well-defined range.  To make a property deterministic,
     * simply set the minimum to the same value as the maximum for that property or set its
     * variance to the zero vector.
     *
     * <h2>Scalar properties:</h2>
     *
     * Begin-Size: \n
     * The size of a newly emitted particle.
     *
     * End-Size: \n
     * The size of a particle at the end of its lifetime.  A particle's size will
     * interpolate linearly between its begin-size and end-size over its lifetime.
     *
     * Energy: \n
     * The length of time a particle will remain alive for.
     *
     * RotationSpeedPerParticle: \n
     * The speed and direction a particle will spin.  Since particles are
     * rendered as billboards, no axis of rotation can be specified per particle.
     * Each particles rotates around their center points, around the z-axis in
     * screen space.
     *
     * RotationSpeed:\n
     * The speed a particle will spin around its RotationAxis in world space.
     * (See RotationAxis under "Vector properties" below.)
     *
     *
     * <h2>Vector properties:</h2>
     *
     * Initial Position: \n
     * The position of a new particle at the moment it is emitted, relative
     * to the node its ParticleEmitter is set on.  This property is unique
     * in that the initial positions of new particles can be restricted to
     * fit within an ellipsoidal domain; see setEllipsoid().
     *
     * Initial Velocity: \n
     * The velocity of a new particle at the moment it is emitted.  This
     * property is measured in world coordinates per second and modifies
     * a particle's current position each time ParticleEmitter::update()
     * is called.
     *
     * Acceleration:\n
     * The particle's change in velocity, measured in world coordinates per second.
     * This property modifies a particle's current position each time
     * ParticleEmitter::update() is called.
     *
     * Color: \n
     * The color of a particle at the end of its lifetime.  A particle's color
     * will interpolate linearly between its begin-color and end-color over its lifetime.
     *
     * RotationAxis: \n
     * An axis in world space around which all particles will spin, allowing for tornado and
     * spiral effects.
     *
     * The vector properties Initial Position, Initial Velocity and Acceleration can be set to
     * orbit around the origin of a node a ParticleEmitter is set on by that node's rotation matrix.
     * This allows the rotation of a node, and not just its position, to affect these properties of
     * newly emitted particles.  An example of where this would be useful would be a water-fountain
     * emitter attached to the nozzle of a hose.  The initial position and initial velocity would be
     * set to orbit around the node's origin so that the water would always spray out in the direction
     * the nozzle was facing.  However, acceleration would not be set to orbit the node's origin in
     * order for gravity to continue to act in the same direction on water particles, no matter
     * what direction they were originally aimed.
     *
     * <h2>Rendering properties:</h2>
     *
     * Particles are rendered as screen-facing billboards -- that is, the ParticleEmitter's texture
     * is used to render particles as images that always face the camera.  For the simplest case,
     * where the entire texture is used for every particle, the default texture settings can be used.
     * However, a ParticleEmitter can also be configured to select one of several frames at random
     * for each particle, or to render each particle as a sprite that animates through the frames
     * over the course of its lifetime.
     *
     * Frame Count: \n
     * The number of individual images / frames contained in the texture.
     *
     * Texture Coordinates: \n
     * The coordinates within the texture used to render a specific frame.
     * Using a texture that places the frames together, without padding,
     * in left-to-right top-to-bottom order is recommended, as there is a utility
     * method for generating the texture coordinates for such a texture atlas /
     * sprite-map.  See setSpriteFrameCoords().
     *
     * Sprite Animating: \n
     * Set this to enable sprite animation.
     *
     * Sprite Looped: \n
     * If sprites are set to loop, each frame will last for the emitter's frameDuration.
     * If sprites are set not to loop, the animation will be timed so that the last frame
     * finishes just as a particle dies.  This setting has no effect if the sprite is not
     * animating.
     *
     * Sprite Random Offset: \n
     * New particles are created with one of the sprite frames in the emitter's texture.
     * If a maximum offset is set, a random frame from 0 to maxOffset will be selected.
     * If sprite animation is disabled and this offset is set to Frame Count, each
     * particle will use one of the sprite frames for its entire lifetime.
     *
     * Blend Mode: \n
     * Sets the blend mode used by this particle emitter.  The given blend factors will
     * be set before rendering the particle system and then will be reset to their original
     * values.  Accepts the same symbolic constants as glBlendFunc().
     */
    class ParticleEmitter final
        : public Graphics::Drawable
        , public Graphics::IParticleEmission
        , public Graphics::IParticlePhysics
        , public Graphics::IParticleAppearance
        , public Graphics::IParticleSprite {
        friend class Scenes::Node;

    public:
        /** This drawable's type: getType() returns it, and drawableCast checks it. */
        static constexpr Type kType = Type::PARTICLE_EMITTER;

        /**
         * Returns the type of this drawable.
         */
        [[nodiscard]] Type getType() const noexcept override {
            return kType;
        }

        /**
         * Creates a particle emitter from a .particle file.
         *
         * @param url The URL of the file, with an optional "#<namespace-id>" to pick one of its
         *        particle namespaces.
         * @return The emitter; nullptr if the file could not be loaded.
         */
        [[nodiscard]] static ParticleEmitterPtr create(const std::string& url) noexcept;

        /**
         * Creates a particle emitter from a "particle" namespace.
         *
         * @param properties The namespace.
         * @return The emitter; nullptr if the namespace is not a valid particle namespace.
         */
        [[nodiscard]] static ParticleEmitterPtr create(Scenes::Properties* properties) noexcept;

        /**
         * Creates a particle emitter with default settings, which the set functions then change.
         *
         * @param texturePath The path of the particles' texture.
         * @param blendMode How the particles blend with what is behind them.
         * @param particleCountMax The most particles alive at once.
         * @return The emitter; nullptr if the texture could not be loaded.
         */
        [[nodiscard]] static ParticleEmitterPtr create(const std::string& texturePath, Graphics::BlendMode blendMode,
                                                       unsigned int particleCountMax) noexcept;

        /**
         * Constructor.
         *
         * @param key Only ParticleEmitter's own factories can make it.
         */
        ParticleEmitter(Core::FactoryKey<ParticleEmitter> key, unsigned int particleCountMax) noexcept;

        /**
         * Destroys the emitter and its particles.
         */
        ~ParticleEmitter() override = default;

        // ========================================================================
        // IParticleEmission interface implementation
        // ========================================================================
        /** @copydoc IParticleEmission::start */
        void start() noexcept override;

        /** @copydoc IParticleEmission::stop */
        void stop() noexcept override {
            _started = false;
        }

        /** @copydoc IParticleEmission::isStarted */
        [[nodiscard]] bool isStarted() const noexcept override {
            return _started;
        }

        /** @copydoc IParticleEmission::isActive */
        [[nodiscard]] bool isActive() const noexcept override;

        /** @copydoc IParticleEmission::emitOnce */
        void emitOnce(unsigned int particleCount) noexcept override;

        /** @copydoc IParticleEmission::getParticlesCount */
        [[nodiscard]] unsigned int getParticlesCount() const noexcept override {
            return _particleCount;
        }

        /** @copydoc IParticleEmission::setEmissionRate */
        void setEmissionRate(unsigned int rate) noexcept override;

        /** @copydoc IParticleEmission::getEmissionRate */
        [[nodiscard]] unsigned int getEmissionRate() const noexcept override {
            return _emissionRate;
        }

        /** @copydoc IParticleEmission::setParticleCountMax */
        void setParticleCountMax(unsigned int max) noexcept override {
            _particleCountMax = max;
        }

        /** @copydoc IParticleEmission::getParticleCountMax */
        [[nodiscard]] unsigned int getParticleCountMax() const noexcept override {
            return _particleCountMax;
        }

        // ========================================================================
        // IParticlePhysics interface implementation
        // ========================================================================
        /** @copydoc IParticlePhysics::setPosition */
        void setPosition(const Math::Vector3& position, const Math::Vector3& positionVariance) noexcept override;

        /** @copydoc IParticlePhysics::getPosition */
        [[nodiscard]] const Math::Vector3& getPosition() const noexcept override {
            return _position;
        }

        /** @copydoc IParticlePhysics::getPositionVariance */
        [[nodiscard]] const Math::Vector3& getPositionVariance() const noexcept override {
            return _positionVar;
        }

        /** @copydoc IParticlePhysics::setEllipsoid */
        void setEllipsoid(bool ellipsoid) noexcept override {
            _ellipsoid = ellipsoid;
        }

        /** @copydoc IParticlePhysics::isEllipsoid */
        [[nodiscard]] bool isEllipsoid() const noexcept override {
            return _ellipsoid;
        }

        /** @copydoc IParticlePhysics::setVelocity */
        void setVelocity(const Math::Vector3& velocity, const Math::Vector3& velocityVariance) noexcept override;

        /** @copydoc IParticlePhysics::getVelocity */
        [[nodiscard]] const Math::Vector3& getVelocity() const noexcept override {
            return _velocity;
        }

        /** @copydoc IParticlePhysics::getVelocityVariance */
        [[nodiscard]] const Math::Vector3& getVelocityVariance() const noexcept override {
            return _velocityVar;
        }

        /** @copydoc IParticlePhysics::setAcceleration */
        void setAcceleration(const Math::Vector3& acceleration,
                             const Math::Vector3& accelerationVariance) noexcept override;

        /** @copydoc IParticlePhysics::getAcceleration */
        [[nodiscard]] const Math::Vector3& getAcceleration() const noexcept override {
            return _acceleration;
        }

        /** @copydoc IParticlePhysics::getAccelerationVariance */
        [[nodiscard]] const Math::Vector3& getAccelerationVariance() const noexcept override {
            return _accelerationVar;
        }

        /** @copydoc IParticlePhysics::setRotationPerParticle */
        void setRotationPerParticle(float speedMin, float speedMax) noexcept override;

        /** @copydoc IParticlePhysics::getRotationPerParticleSpeedMin */
        [[nodiscard]] float getRotationPerParticleSpeedMin() const noexcept override;

        /** @copydoc IParticlePhysics::getRotationPerParticleSpeedMax */
        [[nodiscard]] float getRotationPerParticleSpeedMax() const noexcept override;

        /** @copydoc IParticlePhysics::setRotation */
        void setRotation(float speedMin, float speedMax, const Math::Vector3& axis,
                         const Math::Vector3& axisVariance) noexcept override;

        /** @copydoc IParticlePhysics::getRotationSpeedMin */
        [[nodiscard]] float getRotationSpeedMin() const noexcept override {
            return _rotationSpeedMin;
        }

        /** @copydoc IParticlePhysics::getRotationSpeedMax */
        [[nodiscard]] float getRotationSpeedMax() const noexcept override {
            return _rotationSpeedMax;
        }

        /** @copydoc IParticlePhysics::getRotationAxis */
        [[nodiscard]] const Math::Vector3& getRotationAxis() const noexcept override {
            return _rotationAxis;
        }

        /** @copydoc IParticlePhysics::getRotationAxisVariance */
        [[nodiscard]] const Math::Vector3& getRotationAxisVariance() const noexcept override {
            return _rotationAxisVar;
        }

        /** @copydoc IParticlePhysics::setOrbit */
        void setOrbit(Graphics::Orbits orbit) noexcept override;

        /** @copydoc IParticlePhysics::getOrbitPosition */
        [[nodiscard]] bool getOrbitPosition() const noexcept override {
            return _orbitPosition;
        }

        /** @copydoc IParticlePhysics::getOrbitVelocity */
        [[nodiscard]] bool getOrbitVelocity() const noexcept override {
            return _orbitVelocity;
        }

        /** @copydoc IParticlePhysics::getOrbitAcceleration */
        [[nodiscard]] bool getOrbitAcceleration() const noexcept override {
            return _orbitAcceleration;
        }

        // ========================================================================
        // IParticleAppearance interface implementation
        // ========================================================================
        /** @copydoc IParticleAppearance::setSize */
        void setSize(float startMin, float startMax, float endMin, float endMax) noexcept override;

        /** @copydoc IParticleAppearance::getSizeStartMin */
        [[nodiscard]] float getSizeStartMin() const noexcept override {
            return _sizeStartMin;
        }

        /** @copydoc IParticleAppearance::getSizeStartMax */
        [[nodiscard]] float getSizeStartMax() const noexcept override {
            return _sizeStartMax;
        }

        /** @copydoc IParticleAppearance::getSizeEndMin */
        [[nodiscard]] float getSizeEndMin() const noexcept override {
            return _sizeEndMin;
        }

        /** @copydoc IParticleAppearance::getSizeEndMax */
        [[nodiscard]] float getSizeEndMax() const noexcept override {
            return _sizeEndMax;
        }

        /** @copydoc IParticleAppearance::setColor */
        void setColor(const Math::Vector4& start, const Math::Vector4& startVariance, const Math::Vector4& end,
                      const Math::Vector4& endVariance) noexcept override;

        /** @copydoc IParticleAppearance::getColorStart */
        [[nodiscard]] const Math::Vector4& getColorStart() const noexcept override {
            return _colorStart;
        }

        /** @copydoc IParticleAppearance::getColorStartVariance */
        [[nodiscard]] const Math::Vector4& getColorStartVariance() const noexcept override {
            return _colorStartVar;
        }

        /** @copydoc IParticleAppearance::getColorEnd */
        [[nodiscard]] const Math::Vector4& getColorEnd() const noexcept override {
            return _colorEnd;
        }

        /** @copydoc IParticleAppearance::getColorEndVariance */
        [[nodiscard]] const Math::Vector4& getColorEndVariance() const noexcept override {
            return _colorEndVar;
        }

        /** @copydoc IParticleAppearance::setEnergy */
        void setEnergy(long energyMin, long energyMax) noexcept override;

        /** @copydoc IParticleAppearance::getEnergyMin */
        [[nodiscard]] long getEnergyMin() const noexcept override {
            return _energyMin;
        }

        /** @copydoc IParticleAppearance::getEnergyMax */
        [[nodiscard]] long getEnergyMax() const noexcept override {
            return _energyMax;
        }

        // ========================================================================
        // IParticleSprite interface implementation
        // ========================================================================
        /** @copydoc IParticleSprite::setTexture(const std::string&, Graphics::BlendMode) */
        void setTexture(const std::string& texturePath, Graphics::BlendMode blendMode) noexcept override;

        /** @copydoc IParticleSprite::setTexture(const Renderer::TexturePtr&, Graphics::BlendMode) */
        void setTexture(const Renderer::TexturePtr& texture, Graphics::BlendMode blendMode) noexcept override;

        /** @copydoc IParticleSprite::getTexture */
        [[nodiscard]] Renderer::Texture* getTexture() const noexcept override;

        /** @copydoc IParticleSprite::setBlendMode */
        void setBlendMode(Graphics::BlendMode blendMode) noexcept override;

        /** @copydoc IParticleSprite::getBlendMode */
        [[nodiscard]] Graphics::BlendMode getBlendMode() const noexcept override {
            return _spriteBlendMode;
        }

        /** @copydoc IParticleSprite::setSpriteAnimated */
        void setSpriteAnimated(bool animated) noexcept override {
            _spriteAnimated = animated;
        }

        /** @copydoc IParticleSprite::isSpriteAnimated */
        [[nodiscard]] bool isSpriteAnimated() const noexcept override {
            return _spriteAnimated;
        }

        /** @copydoc IParticleSprite::setSpriteLooped */
        void setSpriteLooped(bool looped) noexcept override {
            _spriteLooped = looped;
        }

        /** @copydoc IParticleSprite::isSpriteLooped */
        [[nodiscard]] bool isSpriteLooped() const noexcept override {
            return _spriteLooped;
        }

        /** @copydoc IParticleSprite::setSpriteFrameRandomOffset */
        void setSpriteFrameRandomOffset(int maxOffset) noexcept override;

        /** @copydoc IParticleSprite::getSpriteFrameRandomOffset */
        [[nodiscard]] int getSpriteFrameRandomOffset() const noexcept override {
            return _spriteFrameRandomOffset;
        }

        /** @copydoc IParticleSprite::setSpriteFrameDuration */
        void setSpriteFrameDuration(long duration) noexcept override;

        /** @copydoc IParticleSprite::getSpriteFrameDuration */
        [[nodiscard]] long getSpriteFrameDuration() const noexcept override {
            return _spriteFrameDuration;
        }

        /** @copydoc IParticleSprite::getSpriteWidth */
        [[nodiscard]] unsigned int getSpriteWidth() const noexcept override;

        /** @copydoc IParticleSprite::getSpriteHeight */
        [[nodiscard]] unsigned int getSpriteHeight() const noexcept override;

        /** @copydoc IParticleSprite::setSpriteTexCoords */
        void setSpriteTexCoords(unsigned int frameCount, float* texCoords) noexcept override;

        /** @copydoc IParticleSprite::setSpriteFrameCoords(unsigned int, Graphics::Rectangle*) */
        void setSpriteFrameCoords(unsigned int frameCount, Graphics::Rectangle* frameCoords) noexcept override;

        /** @copydoc IParticleSprite::setSpriteFrameCoords(unsigned int, int, int) */
        void setSpriteFrameCoords(unsigned int frameCount, int width, int height) noexcept override;

        /** @copydoc IParticleSprite::getSpriteFrameCount */
        [[nodiscard]] unsigned int getSpriteFrameCount() const noexcept override {
            return _spriteFrameCount;
        }

        // ========================================================================
        // Drawable interface and update
        // ========================================================================
        /**
         * Updates the emitter: emits new particles at the emission rate, and moves, ages and
         * animates the live ones. The particles module calls it once a frame for each emitter.
         *
         * @param elapsedTime The time since the last update, in milliseconds.
         */
        void update(float elapsedTime) noexcept;

        /**
         * Draws the live particles.
         *
         * @see Drawable::draw
         */
        unsigned int draw(bool wireframe = false) noexcept override;

        /**
         * Clones this particle emitter and returns a new instance as shared_ptr.
         *
         * @param context The clone context for tracking cloned objects.
         * @return The newly created particle emitter as shared_ptr.
         */
        [[nodiscard]] Graphics::DrawablePtr cloneDrawable(Scenes::NodeCloneContext& context) const noexcept override;

    private:
        [[nodiscard]] static ParticleEmitterPtr create(const Renderer::TexturePtr& texture,
                                                       Graphics::BlendMode blendMode,
                                                       unsigned int particleCountMax) noexcept;

        ParticleEmitter& operator=(const ParticleEmitter&) = delete;

        // Value generation helpers
        [[nodiscard]] float generateScalar(float min, float max) noexcept;
        [[nodiscard]] long generateScalar(long min, long max) noexcept;
        void generateVectorInRect(const Math::Vector3& base, const Math::Vector3& variance,
                                  Math::Vector3* dst) noexcept;
        void generateVectorInEllipsoid(const Math::Vector3& center, const Math::Vector3& scale,
                                       Math::Vector3* dst) noexcept;
        void generateVector(const Math::Vector3& base, const Math::Vector3& variance, Math::Vector3* dst,
                            bool ellipsoid) noexcept;
        void generateColor(const Math::Vector4& base, const Math::Vector4& variance, Math::Vector4* dst) noexcept;

    private:
        class Particle {
        public:
            Math::Vector4 _colorStart{Math::Vector4::one()};
            Math::Vector4 _colorEnd{Math::Vector4::one()};
            Math::Vector4 _color{Math::Vector4::one()};
            Math::Vector3 _position{Math::Vector3::zero()};
            Math::Vector3 _velocity{Math::Vector3::zero()};
            Math::Vector3 _acceleration{Math::Vector3::zero()};
            Math::Vector3 _rotationAxis{Math::Vector3::zero()};
            long _energyStart{1000L};
            long _energy{1000L};
            float _sizeStart{1.0f};
            float _sizeEnd{1.0f};
            float _size{1.0f};
            float _rotationPerParticleSpeed{0.0f};
            float _rotationSpeed{0.0f};
            float _angle{0.0f};
            float _timeOnCurrentFrame{0.0f};
            unsigned int _frame{0};
        };

        static constexpr auto _kParticleCountMax = 100;
        static constexpr auto _kParticleUpdateRateMax = 8;
        static constexpr auto _kParticleEmissionRate = 10;
        static constexpr auto _kParticleEmissionRateTimeInterval = 1000.0f / (float)_kParticleEmissionRate;

        // Emission state
        unsigned int _particleCountMax{0};
        unsigned int _particleCount{0};
        std::unique_ptr<Particle[]> _particles;
        unsigned int _emissionRate{_kParticleEmissionRate};
        bool _started{false};
        float _timePerEmission{_kParticleEmissionRateTimeInterval};
        float _emitTime{0};
        double _lastUpdated{0};
        double _timeSinceUpdate{
            0.0};  // Milliseconds not yet simulated: updates run at most every _kParticleUpdateRateMax.

        // Physics properties
        bool _ellipsoid{false};
        Math::Vector3 _position{Math::Vector3::zero()};
        Math::Vector3 _positionVar{Math::Vector3::zero()};
        Math::Vector3 _velocity{Math::Vector3::zero()};
        Math::Vector3 _velocityVar{Math::Vector3::one()};
        Math::Vector3 _acceleration{Math::Vector3::zero()};
        Math::Vector3 _accelerationVar{Math::Vector3::zero()};
        float _rotationPerParticleSpeedMin{0.0f};
        float _rotationPerParticleSpeedMax{0.0f};
        float _rotationSpeedMin{0.0f};
        float _rotationSpeedMax{0.0f};
        Math::Vector3 _rotationAxis{Math::Vector3::zero()};
        Math::Vector3 _rotationAxisVar{Math::Vector3::zero()};
        Math::Matrix _rotation{Math::Matrix::identity()};
        bool _orbitPosition{false};
        bool _orbitVelocity{false};
        bool _orbitAcceleration{false};

        // Appearance properties
        float _sizeStartMin{1.0f};
        float _sizeStartMax{1.0f};
        float _sizeEndMin{1.0f};
        float _sizeEndMax{1.0f};
        float _energyMin{1000L};
        float _energyMax{1000L};
        Math::Vector4 _colorStart{Math::Vector4::zero()};
        Math::Vector4 _colorStartVar{Math::Vector4::zero()};
        Math::Vector4 _colorEnd{Math::Vector4::one()};
        Math::Vector4 _colorEndVar{Math::Vector4::zero()};

        // Sprite properties
        std::unique_ptr<Graphics::SpriteBatch> _spriteBatch;
        Graphics::BlendMode _spriteBlendMode{Graphics::BlendMode::ALPHA};
        float _spriteTextureWidth{0};
        float _spriteTextureHeight{0};
        float _spriteTextureWidthRatio{0};
        float _spriteTextureHeightRatio{0};
        std::unique_ptr<float[]> _spriteTextureCoords;
        bool _spriteAnimated{false};
        bool _spriteLooped{false};
        unsigned int _spriteFrameCount{1};
        unsigned int _spriteFrameRandomOffset{0};
        long _spriteFrameDuration{0L};
        float _spriteFrameDurationSecs{0.0f};
        float _spritePercentPerFrame{0.0f};
    };

}  // namespace OnePlay::Particles

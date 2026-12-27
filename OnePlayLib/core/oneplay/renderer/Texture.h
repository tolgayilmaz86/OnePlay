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
#include <oneplay/GlTypes.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Result.h>
#include <oneplay/framework/Stream.h>

#include <memory>

namespace OnePlay::Graphics {
    class Image;
}  // namespace OnePlay::Graphics

namespace OnePlay::Renderer {

    class Texture;

    /** Shared pointer type for Texture. */
    using TexturePtr = std::shared_ptr<Texture>;

    /** Weak pointer type for Texture. */
    using TextureWeakPtr = std::weak_ptr<Texture>;

    /**
     * Defines a standard texture.
     */
    class Texture : public std::enable_shared_from_this<Texture> {
        friend class Sampler;

    public:
        /**
         * Defines the set of supported texture formats.
         */
        enum class Format : std::uint8_t {
            UNKNOWN = 0,
            RGB,
            RGB888 = RGB,
            RGB565,
            RGBA,
            RGBA8888 = RGBA,
            RGBA4444,
            RGBA5551,
            ALPHA,
            DEPTH,
        };
        using enum Format;

        /**
         * Defines the set of supported texture filters.
         */
        enum class Filter : std::uint8_t {
            NEAREST,
            LINEAR,
            NEAREST_MIPMAP_NEAREST,
            LINEAR_MIPMAP_NEAREST,
            NEAREST_MIPMAP_LINEAR,
            LINEAR_MIPMAP_LINEAR
        };
        using enum Filter;

        /**
         * Defines the set of supported texture wrapping modes.
         */
        enum class Wrap : std::uint8_t { REPEAT, CLAMP };
        using enum Wrap;

        /**
         * Defines the type of Texture in use.
         */
        enum class Type : std::uint8_t { TEXTURE_2D, TEXTURE_CUBE };
        using enum Type;

        /**
         * Defines a face of a Texture of Type: cube.
         */
        enum class CubeFace : std::uint8_t { POSITIVE_X, NEGATIVE_X, POSITIVE_Y, NEGATIVE_Y, POSITIVE_Z, NEGATIVE_Z };
        using enum CubeFace;

        class Sampler;

        /** Shared pointer type for Sampler. */
        using SamplerPtr = std::shared_ptr<Sampler>;

        /**
         * Defines a texture sampler.
         *
         * A texture sampler is basically an instance of a texture that can be
         * used to sample a texture from a material. In addition to the texture
         * itself, a sampler stores per-instance texture state information, such
         * as wrap and filter modes.
         */
        class Sampler : public std::enable_shared_from_this<Sampler> {
            friend class Texture;

        public:
            /**
             * Constructor.
             *
             * @param key Only Sampler's own factories can make it.
             */
            Sampler(Core::FactoryKey<Sampler> key, const TexturePtr& texture) noexcept;

            /**
             * Destructor.
             */
            virtual ~Sampler();

            /**
             * Creates a sampler for the specified texture.
             *
             * @param texture The texture.
             *
             * @return The new sampler.
             */
            [[nodiscard]] static SamplerPtr create(const TexturePtr& texture) noexcept;

            /**
             * Creates a sampler for the specified texture.
             *
             * @param path Path to the texture to create a sampler for.
             * @param generateMipmaps True to force a full mipmap chain to be generated for the texture,
             * false otherwise.
             *
             * @return The new sampler, or the error Texture::create returned for the path.
             */
            [[nodiscard]] static Core::Result<SamplerPtr> create(const std::string& path,
                                                                 bool generateMipmaps = false) noexcept;

            /**
             * Sets the wrap mode for this sampler.
             *
             * @param wrapS The horizontal wrap mode.
             * @param wrapT The vertical wrap mode.
             * @param wrapR The depth wrap mode.
             */
            void setWrapMode(Wrap wrapS, Wrap wrapT, Wrap wrapR = REPEAT) noexcept;

            /**
             * Sets the texture filter modes for this sampler.
             *
             * @param minificationFilter The texture minification filter.
             * @param magnificationFilter The texture magnification filter.
             */
            void setFilterMode(Filter minificationFilter, Filter magnificationFilter) noexcept;

            /**
             * Gets the texture for this sampler.
             *
             * @return The texture for this sampler.
             */
            Texture* getTexture() const noexcept {
                return _texture.get();
            }

            /**
             * Gets the texture shared_ptr for this sampler.
             *
             * @return The texture shared_ptr for this sampler.
             */
            const TexturePtr& getTexturePtr() const noexcept {
                return _texture;
            }

            /**
             * Binds the texture of this sampler to the renderer and applies the sampler state.
             */
            void bind() noexcept;

        private:
            /**
             * Hidden copy assignment operator.
             */
            Sampler& operator=(const Sampler&) = delete;

            TexturePtr _texture;
            Wrap _wrapS;
            Wrap _wrapT;
            Wrap _wrapR;
            Filter _minFilter;
            Filter _magFilter;
        };

        /**
         * Constructor.
         *
         * @param key Only Texture's own factories can make it.
         */
        explicit Texture(Core::FactoryKey<Texture> /*key*/) noexcept {}

        /**
         * Forgets the cached textures that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Destructor.
         */
        virtual ~Texture();

        /**
         * Creates a texture from the given image resource.
         *
         * Note that for textures that include mipmap data in the source data (such as most compressed
         * textures), the generateMipmaps flags should NOT be set to true.
         *
         * @param path The image resource path.
         * @param generateMipmaps true to auto-generate a full mipmap chain, false otherwise.
         *
         * @return The texture, which may be one already loaded from the same path; or
         *         FileNotFound, ReadFailed, InvalidData (a corrupt file) or UnsupportedFormat (a
         *         file other than .png, .pvr or .dds, or a variant of those the engine does not
         *         read). The details are logged.
         */
        [[nodiscard]] static Core::Result<TexturePtr> create(const std::string& path,
                                                             bool generateMipmaps = false) noexcept;

        /**
         * Creates a texture from the given image.
         *
         * @param image The image containing the texture data.
         * @param generateMipmaps True to generate a full mipmap chain, false otherwise.
         *
         * @return The new texture, or nullptr if the image is not of a supported texture format.
         */
        [[nodiscard]] static TexturePtr create(Graphics::Image* image, bool generateMipmaps = false) noexcept;

        /**
         * Creates a texture from the given texture data.
         *
         * The data in the texture is expected to be tightly packed (no padding at the end of rows).
         *
         * @param format Format of the texture data.
         * @param width Width of the texture data. If type is TEX_CUBE, then this is the cube face width.
         * @param height Height of the texture data. If type is TEX_CUBE, then this is the cube face height.
         * @param data Raw texture data (expected to be tightly packed). If the type parameter is set
         *   to TEXTURE_CUBE, then data is expected to be each face stored back contiguously within the
         *   array.
         * @param generateMipmaps True to generate a full mipmap chain, false otherwise.
         * @param type What type of Texture should be created.
         *
         * @return The new texture.
         */
        [[nodiscard]] static TexturePtr create(Format format, unsigned int width, unsigned int height,
                                               const unsigned char* data, bool generateMipmaps = false,
                                               Type type = TEXTURE_2D) noexcept;

        /**
         * Creates a texture object to wrap the specified pre-created native texture handle.
         *
         * The specified GlTextureName must represent a valid texture that has been created
         * on the underlying renderer and it should not be referenced by any other Texture
         * object. When the returned Texture object is destroyed, the passed in GlTextureName
         * will also be destroyed.
         *
         * @param handle Native texture handle.
         * @param width The width of the texture represented by 'handle'.
         * @param height The height of the texture represented by 'handle'.
         * @param format Optionally, the format of the texture represented by 'handle'.
         *      If the format cannot be represented by any of the Texture::Format values,
         *      use a value of UNKNOWN.
         *
         * @return The new texture.
         */
        [[nodiscard]] static TexturePtr create(GlTextureName handle, int width, int height,
                                               Format format = UNKNOWN) noexcept;

        /**
         * Set texture data to replace current texture image.
         *
         * @param data Raw texture data (expected to be tightly packed). If the type parameter is set
         *   to TEXTURE_CUBE, then data is expected to be each face stored back contiguously within the
         *   array.
         */
        void setData(const unsigned char* data) noexcept;

        /**
         * Returns the path that the texture was originally loaded from (if applicable).
         *
         * @return The texture path, or an empty string if the texture was not loaded from file.
         */
        const std::string& getPath() const noexcept {
            return _path;
        }

        /**
         * Gets the format of the texture.
         *
         * @return The texture format.
         */
        Format getFormat() const noexcept {
            return _format;
        }

        /**
         * Gets the texture type.
         *
         * @return The texture type.
         */
        Texture::Type getType() const noexcept {
            return _type;
        }

        /**
         * Gets the texture width.
         *
         * @return The texture width.
         */
        unsigned int getWidth() const noexcept {
            return _width;
        }

        /**
         * Gets the texture height.
         *
         * @return The texture height.
         */
        unsigned int getHeight() const noexcept {
            return _height;
        }

        /**
         * Generates a full mipmap chain for this texture if it isn't already mipmapped.
         */
        void generateMipmaps() noexcept;

        /**
         * Determines if this texture currently contains a full mipmap chain.
         *
         * @return True if this texture is currently mipmapped, false otherwise.
         */
        [[nodiscard]] bool isMipmapped() const noexcept {
            return _mipmapped;
        }

        /**
         * Determines if this texture is a compressed texture.
         */
        [[nodiscard]] bool isCompressed() const noexcept {
            return _compressed;
        }

        /**
         * Returns the texture handle.
         *
         * @return The texture handle.
         */
        GlTextureName getHandle() const noexcept {
            return _handle;
        }

    private:
        /**
         * Copy constructor.
         */
        Texture(const Texture& copy) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Texture& operator=(const Texture&) = delete;

        [[nodiscard]] static Core::Result<TexturePtr> createCompressedPVRTC(const std::string& path) noexcept;

        [[nodiscard]] static Core::Result<TexturePtr> createCompressedDDS(const std::string& path) noexcept;

        // The GL types in plain integers (GLubyte, GLsizei, GLenum), which GL.h checks.
        [[nodiscard]] static Core::Result<std::unique_ptr<std::uint8_t[]>> readCompressedPVRTC(
            const std::string& path, Framework::Stream* stream, std::int32_t* width, std::int32_t* height,
            GlEnum* format, unsigned int* mipMapCount, unsigned int* faceCount, GlEnum faces[6]) noexcept;

        [[nodiscard]] static Core::Result<std::unique_ptr<std::uint8_t[]>> readCompressedPVRTCLegacy(
            const std::string& path, Framework::Stream* stream, std::int32_t* width, std::int32_t* height,
            GlEnum* format, unsigned int* mipMapCount, unsigned int* faceCount, GlEnum faces[6]) noexcept;

        [[nodiscard]] static std::int32_t getFormatInternal(Format format) noexcept;
        [[nodiscard]] static GlEnum getFormatTexel(Format format) noexcept;
        [[nodiscard]] static size_t getFormatBPP(Format format) noexcept;

        std::string _path{};
        GlTextureName _handle{0};
        /**
         * Sets how much GPU memory this texture holds, and records the change (see MemoryUsage).
         */
        void setGpuBytes(std::size_t bytes) noexcept;

        Format _format{UNKNOWN};
        std::size_t _gpuBytes{0};  // GPU memory held by this texture, as recorded by setGpuBytes
        Type _type{TEXTURE_2D};
        unsigned int _width{0};
        unsigned int _height{0};
        bool _mipmapped{false};
        bool _cached{false};
        bool _compressed{false};
        Wrap _wrapS{Texture::REPEAT};
        Wrap _wrapT{Texture::REPEAT};
        Wrap _wrapR{Texture::REPEAT};
        Filter _minFilter{Texture::NEAREST_MIPMAP_LINEAR};
        Filter _magFilter{Texture::LINEAR};

        std::int32_t _internalFormat{0};  // GLint
        GlEnum _texelType{0};
        size_t _bpp{0};
    };

    /** Convenience typedef for Texture::SamplerPtr */
    using SamplerPtr = Texture::SamplerPtr;

}  // namespace OnePlay::Renderer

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
#include <oneplay/core/Result.h>

#include <memory>

namespace OnePlay::Graphics {

    /**
     * Defines an image buffer of RGB or RGBA color data.
     *
     * Currently only supports loading from .png image files.
     */
    class Image {
    public:
        /**
         * Defines the set of supported color formats.
         */
        enum class Format : std::uint8_t { RGB, RGBA };
        using enum Format;

        /**
         * Creates an image from the image file at the given path.
         *
         * @param path The path to the image file.
         * @return The image; or FileNotFound, ReadFailed, InvalidData (not a PNG, or a corrupt
         *         one) or UnsupportedFormat (wider or taller than 16384 pixels). The details are
         *         logged.
         */
        [[nodiscard]] static Core::Result<std::shared_ptr<Image>> create(const std::string& path) noexcept;

        /**
         * Creates an image from the data provided
         *
         * @param width The width of the image data.
         * @param height The height of the image data.
         * @param format The format of the image data.
         * @param data The image data. If nullptr, the data will be allocated.
         * @return The newly created image.
         */
        [[nodiscard]] static std::shared_ptr<Image> create(unsigned int width, unsigned int height, Format format,
                                                           unsigned char* data = nullptr) noexcept;

        /**
         * Constructor.
         *
         * @param key Only Image's own factories can make it.
         */
        explicit Image(Core::FactoryKey<Image> /*key*/) noexcept {}

        /**
         * Destructor.
         */
        ~Image() = default;

        /**
         * Gets the image's raw pixel data.
         *
         * @return The image's pixel data.
         */
        [[nodiscard]] unsigned char* getData() const noexcept {
            return _data.get();
        }

        /**
         * Gets the image's format.
         *
         * @return The image's format.
         */
        [[nodiscard]] constexpr Image::Format getFormat() const noexcept {
            return _format;
        }

        /**
         * Gets the height of the image.
         *
         * @return The height of the image.
         */
        [[nodiscard]] constexpr unsigned int getHeight() const noexcept {
            return _height;
        }

        /**
         * Gets the width of the image.
         *
         * @return The width of the image.
         */
        [[nodiscard]] constexpr unsigned int getWidth() const noexcept {
            return _width;
        }

    private:
        /**
         * Hidden copy assignment operator.
         */
        Image& operator=(const Image&) = delete;

        std::unique_ptr<unsigned char[]> _data;
        Format _format{RGB};
        unsigned int _width{0};
        unsigned int _height{0};
    };

}  // namespace OnePlay::Graphics

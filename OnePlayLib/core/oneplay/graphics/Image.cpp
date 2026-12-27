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
#include <oneplay/framework/FileSystem.h>
#include <oneplay/graphics/Image.h>
#include <oneplay/utils/AllocationStats.h>

#include <vector>

#include <png.h>

namespace {
    LOG_DECLARE_MODULE(Image);
}

using namespace OnePlay::Core;
using namespace OnePlay::Framework;

namespace OnePlay::Graphics {

    /** The widest or tallest image the engine loads, the texture size limit of most GPUs. */
    static constexpr png_uint_32 kMaxImageDimension = 16384;

    //----------------------------------------------------------------------------
    Result<std::shared_ptr<Image>> Image::create(const std::string& path) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        // Read the whole file. libpng's simplified API reads from memory and keeps its error
        // handling (setjmp and longjmp) inside libpng, where no C++ destructor can be skipped.
        std::unique_ptr<Stream> stream(FileSystem::open(path));
        if (stream.get() == nullptr || !stream->canRead()) {
            Log::Error("Failed to open image file '{}'.", path);
            return fail(ErrorCode::FileNotFound);
        }
        const std::size_t fileSize = stream->length();
        if (fileSize == 0 || !stream->hasBytesFor(fileSize)) {
            Log::Error("Failed to read image file '{}': it is empty or its length is unknown.", path);
            return fail(ErrorCode::ReadFailed);
        }
        std::vector<unsigned char> file(fileSize);
        if (stream->read(file.data(), 1, fileSize) != fileSize) {
            Log::Error("Failed to read image file '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }

        png_image png{};
        png.version = PNG_IMAGE_VERSION;
        if (!png_image_begin_read_from_memory(&png, file.data(), file.size())) {
            Log::Error("Failed to load '{}', which is not a valid PNG: {}.", path, png.message);
            return fail(ErrorCode::InvalidData);
        }
        if (png.width == 0 || png.height == 0 || png.width > kMaxImageDimension || png.height > kMaxImageDimension) {
            Log::Error("Failed to load '{}': its size, {} by {}, is not supported.", path, png.width, png.height);
            png_image_free(&png);
            return fail(ErrorCode::UnsupportedFormat);
        }

        // RGBA if the image has transparency (an alpha channel or a transparent color), else RGB.
        // Grey and palette images are converted, and 16-bit channels reduced to 8 bits.
        const bool hasAlpha = (png.format & PNG_FORMAT_FLAG_ALPHA) != 0;
        png.format = hasAlpha ? PNG_FORMAT_RGBA : PNG_FORMAT_RGB;

        auto image = std::make_shared<Image>(Core::FactoryKey<Image>{});
        image->_width = png.width;
        image->_height = png.height;
        image->_format = hasAlpha ? Image::RGBA : Image::RGB;
        image->_data = std::make_unique_for_overwrite<unsigned char[]>(PNG_IMAGE_SIZE(png));

        // A negative row stride stores the rows bottom-up, as OpenGL expects them.
        const auto rowStride = -static_cast<png_int_32>(PNG_IMAGE_ROW_STRIDE(png));
        if (!png_image_finish_read(&png, nullptr, image->_data.get(), rowStride, nullptr)) {
            Log::Error("Failed to load PNG file '{}': {}.", path, png.message);
            png_image_free(&png);
            return fail(ErrorCode::InvalidData);
        }

        return image;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Image> Image::create(unsigned int width, unsigned int height, Image::Format format,
                                         unsigned char* data) noexcept {
        assert(width > 0 && height > 0);
        assert(format >= RGB && format <= RGBA);

        unsigned int pixelSize = 0;
        switch (format) {
            case Image::RGB: pixelSize = 3; break;
            case Image::RGBA: pixelSize = 4; break;
        }

        auto image = std::make_shared<Image>(Core::FactoryKey<Image>{});

        unsigned int dataSize = width * height * pixelSize;

        image->_width = width;
        image->_height = height;
        image->_format = format;
        image->_data = std::make_unique_for_overwrite<unsigned char[]>(dataSize);
        if (data)
            memcpy(image->_data.get(), data, dataSize);

        return image;
    }

}  // namespace OnePlay::Graphics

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
#include <oneplay/framework/FileSystem.h>
#include <oneplay/graphics/Image.h>
#include <oneplay/renderer/GlEnums.h>
#include <oneplay/renderer/Texture.h>
#include <oneplay/utils/AllocationStats.h>
#include <oneplay/utils/MemoryUsage.h>

#include <filesystem>

namespace {
    LOG_DECLARE_MODULE(Texture);
}

using namespace OnePlay::Core;
using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Utils;

// PVRTC (GL_IMG_texture_compression_pvrtc) : Imagination based gpus
#ifndef GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG
    #define GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG 0x8C01
#endif
#ifndef GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG
    #define GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG 0x8C03
#endif
#ifndef GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG
    #define GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG 0x8C00
#endif
#ifndef GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG
    #define GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG 0x8C02
#endif

// S3TC/DXT (GL_EXT_texture_compression_s3tc) : Most desktop/console gpus
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
    #define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#endif
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT3_EXT
    #define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#endif
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT5_EXT
    #define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif

// ATC (GL_AMD_compressed_ATC_texture) : Qualcomm/Adreno based gpus
#ifndef ATC_RGB_AMD
    #define ATC_RGB_AMD 0x8C92
#endif
#ifndef ATC_RGBA_EXPLICIT_ALPHA_AMD
    #define ATC_RGBA_EXPLICIT_ALPHA_AMD 0x8C93
#endif
#ifndef ATC_RGBA_INTERPOLATED_ALPHA_AMD
    #define ATC_RGBA_INTERPOLATED_ALPHA_AMD 0x87EE
#endif

// ETC1 (OES_compressed_ETC1_RGB8_texture) : All OpenGL ES chipsets
#ifndef ETC1_RGB8
    #define ETC1_RGB8 0x8D64
#endif

namespace OnePlay::Renderer {

    // Texture cache using weak_ptr to allow textures to be freed when no longer used
    static std::vector<TextureWeakPtr> g_textureCache;
    // The texture on the active texture unit, which the functions that bind another one put back.
    static GlTextureName g_currentTextureId = 0;
    static Texture::Type g_currentTextureType = Texture::TEXTURE_2D;

    //----------------------------------------------------------------------------
    void Texture::purgeUnused() noexcept {
        std::erase_if(g_textureCache, [](const TextureWeakPtr& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    Texture::~Texture() {
        if (_handle) {
            GL_ASSERT(glDeleteTextures(1, &_handle));
            if (g_currentTextureId == _handle)
                g_currentTextureId = 0;  // GL unbinds a deleted texture
            _handle = 0;
        }
        setGpuBytes(0);

        // Remove expired weak_ptrs from the cache
        if (_cached) {
            std::erase_if(g_textureCache, [](const TextureWeakPtr& wp) {
                return wp.expired();
            });
        }
    }

    //----------------------------------------------------------------------------
    Result<TexturePtr> Texture::create(const std::string& path, bool generateMipmaps) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        // Search texture cache first and clean up expired entries
        for (auto it = g_textureCache.begin(); it != g_textureCache.end();) {
            if (auto t = it->lock()) {
                if (t->_path == path) {
                    // If 'generateMipmaps' is true, call Texture::generateMipamps() to force the
                    // texture to generate its mipmap chain if it hasn't already done so.
                    if (generateMipmaps) {
                        t->generateMipmaps();
                    }

                    // Found a match - return the existing shared_ptr
                    return t;
                }
                ++it;
            } else {
                // Remove expired entry
                it = g_textureCache.erase(it);
            }
        }

        // Filter loading based on file extension.
        std::filesystem::path filePath(FileSystem::resolvePath(path));
        std::string ext = filePath.extension().string();

        std::transform(ext.begin(), ext.end(), ext.begin(), [](auto c) {
            return std::tolower(c);
        });

        Result<TexturePtr> texture = fail(ErrorCode::UnsupportedFormat);
        if (ext == ".png") {
            const Result<std::shared_ptr<Image>> image = Image::create(path);
            if (!image)
                texture = fail(image.error());
            else if (TexturePtr created = create(image->get(), generateMipmaps))
                texture = std::move(created);
        } else if (ext == ".pvr") {
            // PowerVR Compressed Texture RGBA.
            texture = createCompressedPVRTC(path);
        } else if (ext == ".dds") {
            // DDS file format (DXT/S3TC) compressed textures
            texture = createCompressedDDS(path);
        } else {
            Log::Error("Texture '{}' is not a .png, .pvr or .dds file.", path);
        }

        if (!texture) {
            Log::Error("Failed to load texture from file '{}'.", path);
            return texture;
        }

        (*texture)->_path = path;
        (*texture)->_cached = true;
        g_textureCache.push_back(*texture);
        return texture;
    }

    //----------------------------------------------------------------------------
    TexturePtr Texture::create(Image* image, bool generateMipmaps) noexcept {
        assert(image);

        switch (image->getFormat()) {
            case Image::RGB:
                return create(Texture::RGB, image->getWidth(), image->getHeight(), image->getData(), generateMipmaps);
            case Image::RGBA:
                return create(Texture::RGBA, image->getWidth(), image->getHeight(), image->getData(), generateMipmaps);
            default: Log::Error("Unsupported image format ({}).", static_cast<int>(image->getFormat())); return nullptr;
        }
    }

    //----------------------------------------------------------------------------
    GLint Texture::getFormatInternal(Format format) noexcept {
        switch (format) {
            case Texture::RGB888:
            case Texture::RGB565: return GL_RGB;
            case Texture::RGBA8888:
            case Texture::RGBA4444:
            case Texture::RGBA5551: return GL_RGBA;
            case Texture::ALPHA: return GL_ALPHA;
            case Texture::DEPTH:
#if !defined(OPENGL_ES) || defined(GL_ES_VERSION_3_0)
                return GL_DEPTH_COMPONENT32F;
#else
                return GL_DEPTH_COMPONENT;
#endif
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    GLenum Texture::getFormatTexel(Format format) noexcept {
        switch (format) {
            case Texture::RGB888:
            case Texture::RGBA8888:
            case Texture::ALPHA: return GL_UNSIGNED_BYTE;
            case Texture::RGB565: return GL_UNSIGNED_SHORT_5_6_5;
            case Texture::RGBA4444: return GL_UNSIGNED_SHORT_4_4_4_4;
            case Texture::RGBA5551: return GL_UNSIGNED_SHORT_5_5_5_1;
            case Texture::DEPTH:
#if !defined(OPENGL_ES) || defined(GL_ES_VERSION_3_0)
                return GL_FLOAT;
#else
                return GL_UNSIGNED_INT;
#endif
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    size_t Texture::getFormatBPP(Format format) noexcept {
        switch (format) {
            case Texture::RGB565:
            case Texture::RGBA4444:
            case Texture::RGBA5551: return 2;
            case Texture::RGB888: return 3;
            case Texture::RGBA8888: return 4;
            case Texture::ALPHA: return 1;
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    TexturePtr Texture::create(Format format, unsigned int width, unsigned int height, const unsigned char* data,
                               bool generateMipmaps, Texture::Type type) noexcept {
        assert(type == Texture::TEXTURE_2D || type == Texture::TEXTURE_CUBE);

        GLenum target = toGl(type);

        GLint internalFormat = getFormatInternal(format);
        assert(internalFormat != 0);

        GLenum texelType = getFormatTexel(format);
        assert(texelType != 0);

        // A cube texture is six faces in one block of data, so its format must give the face size.
        size_t bpp = getFormatBPP(format);
        if (type == Texture::TEXTURE_CUBE && bpp == 0) {
            Log::Error("A cube texture needs a format with a known size per pixel, not {}.", static_cast<int>(format));
            return nullptr;
        }

        // Create the texture.
        GLuint textureId;
        GL_ASSERT(glGenTextures(1, &textureId));
        GL_ASSERT(glBindTexture(target, textureId));
        GL_ASSERT(glPixelStorei(GL_UNPACK_ALIGNMENT, 1));

        // Load the texture
        if (type == Texture::TEXTURE_2D) {
            GLenum f = (format == Texture::DEPTH) ? GL_DEPTH_COMPONENT : internalFormat;
            GL_ASSERT(glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, f, texelType, data));
        } else {
            // Get texture size
            unsigned int textureSize = width * height;
            textureSize *= bpp;
            // Texture Cube
            for (size_t i = 0; i < 6; i++) {
                const unsigned char* texturePtr = (data == nullptr) ? nullptr : &data[i * textureSize];
                GL_ASSERT(glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, internalFormat, width, height, 0,
                                       internalFormat, texelType, texturePtr));
            }
        }

        // Set initial minification filter based on whether or not mipmaping was enabled.
        Filter minFilter;
        if (format == Texture::DEPTH) {
            minFilter = NEAREST;
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST));
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_NEAREST));
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_COMPARE_MODE, GL_NONE));
        } else {
            minFilter = generateMipmaps ? NEAREST_MIPMAP_LINEAR : LINEAR;
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_MIN_FILTER, toGl(minFilter)));
        }

        auto texture = std::make_shared<Texture>(Core::FactoryKey<Texture>{});
        texture->_handle = textureId;
        texture->_format = format;
        texture->_type = type;
        texture->_width = width;
        texture->_height = height;
        texture->_minFilter = minFilter;
        texture->_internalFormat = internalFormat;
        texture->_texelType = texelType;
        texture->_bpp = bpp;
        texture->setGpuBytes(static_cast<std::size_t>(width) * height * bpp * (type == TEXTURE_CUBE ? 6 : 1));
        if (generateMipmaps)
            texture->generateMipmaps();

        // Restore the texture id
        GL_ASSERT(glBindTexture(toGl(g_currentTextureType), g_currentTextureId));

        return texture;
    }

    //----------------------------------------------------------------------------
    TexturePtr Texture::create(GlTextureName handle, int width, int height, Format format) noexcept {
        assert(handle);

        auto texture = std::make_shared<Texture>(Core::FactoryKey<Texture>{});
        if (glIsTexture(handle)) {
            // There is no real way to query for texture type, but an error will be returned if a cube
            // texture is bound to a 2D texture... so check for that
            glBindTexture(GL_TEXTURE_CUBE_MAP, handle);
            if (glGetError() == GL_NO_ERROR) {
                texture->_type = TEXTURE_CUBE;
            } else {
                // For now, it's either or. But if 3D textures and others are added, it might be useful
                // to simply test a bunch of bindings and seeing which one doesn't error out
                texture->_type = TEXTURE_2D;
            }

            // Restore the texture id
            GL_ASSERT(glBindTexture(toGl(g_currentTextureType), g_currentTextureId));
        }
        texture->_handle = handle;
        texture->_format = format;
        texture->_width = width;
        texture->_height = height;
        texture->_internalFormat = getFormatInternal(format);
        texture->_texelType = getFormatTexel(format);
        texture->_bpp = getFormatBPP(format);

        return texture;
    }

    //----------------------------------------------------------------------------
    void Texture::setData(const unsigned char* data) noexcept {
        // Don't work with any compressed or cached textures
        assert(data);
        assert((!_compressed));
        assert((!_cached));

        GL_ASSERT(glBindTexture(toGl(_type), _handle));

        if (_type == Texture::TEXTURE_2D) {
            GL_ASSERT(glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, _internalFormat, _texelType, data));
        } else {
            // Get texture size
            unsigned int textureSize = _width * _height;
            textureSize *= _bpp;
            // Texture Cube
            for (size_t i = 0; i < 6; i++) {
                GL_ASSERT(glTexSubImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, 0, 0, _width, _height, _internalFormat,
                                          _texelType, &data[i * textureSize]));
            }
        }

        if (_mipmapped) {
            generateMipmaps();
        }

        // Restore the texture id
        GL_ASSERT(glBindTexture(toGl(g_currentTextureType), g_currentTextureId));
    }

    //----------------------------------------------------------------------------
    // Computes the size of a PVRTC data chunk for a mipmap level of the given size.
    static unsigned int computePVRTCDataSize(int width, int height, int bpp) noexcept {
        int blockSize;
        int widthBlocks;
        int heightBlocks;

        if (bpp == 4) {
            blockSize = 4 * 4;  // Pixel by pixel block size for 4bpp
            widthBlocks = std::max(width >> 2, 2);
            heightBlocks = std::max(height >> 2, 2);
        } else {
            blockSize = 8 * 4;  // Pixel by pixel block size for 2bpp
            widthBlocks = std::max(width >> 3, 2);
            heightBlocks = std::max(height >> 2, 2);
        }

        return widthBlocks * heightBlocks * ((blockSize * bpp) >> 3);
    }

    //----------------------------------------------------------------------------
    Result<TexturePtr> Texture::createCompressedPVRTC(const std::string& path) noexcept {
        std::unique_ptr<Stream> stream(FileSystem::open(path));
        if (stream.get() == nullptr || !stream->canRead()) {
            Log::Error("Failed to load file '{}'.", path);
            return fail(ErrorCode::FileNotFound);
        }

        // Read first 4 bytes to determine PVRTC format.
        unsigned int version;
        if (stream->read(&version, sizeof(unsigned int), 1) != 1) {
            Log::Error("Failed to read PVR version of '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }

        // Rewind to start of header.
        if (stream->seek(0, SEEK_SET) == false) {
            Log::Error("Failed to seek backwards to beginning of file after reading PVR version.");
            return fail(ErrorCode::ReadFailed);
        }

        // Read texture data.
        GLsizei width, height;
        GLenum format;
        unsigned int mipMapCount;
        unsigned int faceCount;
        GLenum faces[6] = {GL_TEXTURE_2D};

        // Version 3 is the modern PVR file format; anything else is the legacy one.
        Result<std::unique_ptr<GLubyte[]>> data =
            version == 0x03525650
                ? readCompressedPVRTC(path, stream.get(), &width, &height, &format, &mipMapCount, &faceCount, faces)
                : readCompressedPVRTCLegacy(path, stream.get(), &width, &height, &format, &mipMapCount, &faceCount,
                                            faces);
        if (!data) {
            Log::Error("Failed to read texture data from PVR file '{}'.", path);
            return fail(data.error());
        }
        stream->close();

        int bpp =
            (format == GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG || format == GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG) ? 2 : 4;

        // Generate our texture.
        GLenum target = faceCount > 1 ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
        GLuint textureId;
        GL_ASSERT(glGenTextures(1, &textureId));
        GL_ASSERT(glBindTexture(target, textureId));

        Filter minFilter = mipMapCount > 1 ? NEAREST_MIPMAP_LINEAR : LINEAR;
        GL_ASSERT(glTexParameteri(target, GL_TEXTURE_MIN_FILTER, toGl(minFilter)));

        auto texture = std::make_shared<Texture>(Core::FactoryKey<Texture>{});
        texture->_handle = textureId;
        texture->_type = faceCount > 1 ? TEXTURE_CUBE : TEXTURE_2D;
        texture->_width = width;
        texture->_height = height;
        texture->_mipmapped = mipMapCount > 1;
        texture->_compressed = true;
        texture->_minFilter = minFilter;

        // Load the data for each level.
        GLubyte* ptr = data->get();
        std::size_t gpuBytes = 0;
        for (size_t level = 0; level < mipMapCount; ++level) {
            unsigned int dataSize = computePVRTCDataSize(width, height, bpp);
            gpuBytes += static_cast<std::size_t>(dataSize) * faceCount;

            for (size_t face = 0; face < faceCount; ++face) {
                // Upload data to GL.
                GL_ASSERT(glCompressedTexImage2D(faces[face], level, format, width, height, 0, dataSize,
                                                 &ptr[face * dataSize]));
            }

            width = std::max(width >> 1, 1);
            height = std::max(height >> 1, 1);
            ptr += dataSize * faceCount;
        }
        texture->setGpuBytes(gpuBytes);

        // Restore the texture id
        GL_ASSERT(glBindTexture(toGl(g_currentTextureType), g_currentTextureId));

        return texture;
    }

    //----------------------------------------------------------------------------
    Result<std::unique_ptr<GLubyte[]>> Texture::readCompressedPVRTC(const std::string& path, Stream* stream,
                                                                    GLsizei* width, GLsizei* height, GLenum* format,
                                                                    unsigned int* mipMapCount, unsigned int* faceCount,
                                                                    GLenum* faces) noexcept {
        assert(stream);
        assert(width);
        assert(height);
        assert(format);
        assert(mipMapCount);
        assert(faceCount);
        assert(faces);

        struct pvrtc_file_header {
            unsigned int version;
            unsigned int flags;
            unsigned int pixelFormat[2];
            unsigned int colorSpace;
            unsigned int channelType;
            unsigned int height;
            unsigned int width;
            unsigned int depth;
            unsigned int surfaceCount;
            unsigned int faceCount;
            unsigned int mipMapCount;
            unsigned int metaDataSize;
        };

        struct pvrtc_metadata {
            char fourCC[4];
            unsigned int key;
            unsigned int dataSize;
        };

        size_t read;

        // Read header data.
        pvrtc_file_header header;
        read = stream->read(&header, sizeof(pvrtc_file_header), 1);
        if (read != 1) {
            Log::Error("Failed to read PVR header data for file '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }

        if (header.pixelFormat[1] != 0) {
            // Unsupported pixel format.
            Log::Error("Unsupported pixel format in PVR file '{}'. (MSB == {} != 0)", path, header.pixelFormat[1]);
            return fail(ErrorCode::UnsupportedFormat);
        }

        int bpp;
        switch (header.pixelFormat[0]) {
            case 0:
                *format = GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG;
                bpp = 2;
                break;
            case 1:
                *format = GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG;
                bpp = 2;
                break;
            case 2:
                *format = GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG;
                bpp = 4;
                break;
            case 3:
                *format = GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG;
                bpp = 4;
                break;
            default:
                // Unsupported format.
                Log::Error("Unsupported pixel format value ({}) in PVR file '{}'.", header.pixelFormat[0], path);
                return fail(ErrorCode::UnsupportedFormat);
        }

        *width = (GLsizei)header.width;
        *height = (GLsizei)header.height;
        *mipMapCount = header.mipMapCount;
        *faceCount = std::min(header.faceCount, 6u);

        if ((*faceCount) > 1) {
            // Look for cubemap metadata and setup faces
            unsigned int remainingMetadata = header.metaDataSize;
            pvrtc_metadata mdHeader;
            bool foundTextureCubeMeta = false;
            while (remainingMetadata > 0) {
                read = stream->read(&mdHeader, sizeof(pvrtc_metadata), 1);
                if (read != 1) {
                    Log::Error("Failed to read PVR metadata header data for file '{}'.", path);
                    return fail(ErrorCode::ReadFailed);
                }
                remainingMetadata -= sizeof(pvrtc_metadata) + mdHeader.dataSize;

                // Check that it's a known metadata type (specifically, cubemap order), otherwise skip to next metadata
                if ((mdHeader.fourCC[0] != 'P') || (mdHeader.fourCC[1] != 'V') || (mdHeader.fourCC[2] != 'R') ||
                    (mdHeader.fourCC[3] != 3) ||
                    (mdHeader.key != 2) ||     // Everything except cubemap order (cubemap order key is 2)
                    (mdHeader.dataSize != 6))  // Cubemap order datasize should be 6
                {
                    if (stream->seek(mdHeader.dataSize, SEEK_CUR) == false) {
                        Log::Error("Failed to seek to next meta data header in PVR file '{}'.", path);
                        return fail(ErrorCode::ReadFailed);
                    }
                    continue;
                }

                // Get cubemap order
                foundTextureCubeMeta = true;
                char faceOrder[6];
                read = stream->read(faceOrder, 1, sizeof(faceOrder));
                if (read != sizeof(faceOrder)) {
                    Log::Error("Failed to read cubemap face order meta data for file '{}'.", path);
                    return fail(ErrorCode::ReadFailed);
                }
                for (size_t face = 0; face < (*faceCount); ++face) {
                    faces[face] =
                        GL_TEXTURE_CUBE_MAP_POSITIVE_X +
                        (faceOrder[face] <= 'Z' ? ((faceOrder[face] - 'X') * 2) : (((faceOrder[face] - 'x') * 2) + 1));
                    if (faces[face] < GL_TEXTURE_CUBE_MAP_POSITIVE_X) {
                        // Just overwrite this face
                        faces[face] = GL_TEXTURE_CUBE_MAP_POSITIVE_X;
                    }
                }
            }
            if (!foundTextureCubeMeta) {
                // Didn't find cubemap metadata. Just assume it's "in order"
                for (size_t face = 0; face < (*faceCount); ++face) {
                    faces[face] = GL_TEXTURE_CUBE_MAP_POSITIVE_X + face;
                }
            }
        } else {
            // Skip meta-data.
            if (stream->seek(header.metaDataSize, SEEK_CUR) == false) {
                Log::Error("Failed to seek past header meta data in PVR file '{}'.", path);
                return fail(ErrorCode::ReadFailed);
            }
        }

        // Compute total size of data to be read.
        int w = *width;
        int h = *height;
        size_t dataSize = 0;
        for (size_t level = 0; level < header.mipMapCount; ++level) {
            dataSize += computePVRTCDataSize(w, h, bpp) * (*faceCount);
            w = std::max(w >> 1, 1);
            h = std::max(h >> 1, 1);
        }

        // Read data. Its size follows from the header, which may be corrupt.
        if (!stream->hasBytesFor(dataSize)) {
            Log::Error("PVR file '{}' is corrupt: its header asks for more data than the file holds.", path);
            return fail(ErrorCode::InvalidData);
        }
        auto data = std::make_unique_for_overwrite<GLubyte[]>(dataSize);
        if (stream->read(data.get(), 1, dataSize) != dataSize) {
            Log::Error("Failed to read texture data from PVR file '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }

        return data;
    }

    //----------------------------------------------------------------------------
    Result<std::unique_ptr<GLubyte[]>> Texture::readCompressedPVRTCLegacy(const std::string& path, Stream* stream,
                                                                          GLsizei* width, GLsizei* height,
                                                                          GLenum* format, unsigned int* mipMapCount,
                                                                          unsigned int* faceCount,
                                                                          GLenum* faces) noexcept {
        char PVRTCIdentifier[] = "PVR!";

        struct pvrtc_file_header_legacy {
            unsigned int size;          // size of the structure
            unsigned int height;        // height of surface to be created
            unsigned int width;         // width of input surface
            unsigned int mipmapCount;   // number of mip-map levels requested
            unsigned int formatflags;   // pixel format flags
            unsigned int dataSize;      // total size in bytes
            unsigned int bpp;           // number of bits per pixel
            unsigned int redBitMask;    // mask for red bit
            unsigned int greenBitMask;  // mask for green bits
            unsigned int blueBitMask;   // mask for blue bits
            unsigned int alphaBitMask;  // mask for alpha channel
            unsigned int pvrtcTag;      // magic number identifying pvrtc file
            unsigned int surfaceCount;  // number of surfaces present in the pvrtc
        };

        // Read the file header.
        unsigned int size = sizeof(pvrtc_file_header_legacy);
        pvrtc_file_header_legacy header;
        unsigned int read = (int)stream->read(&header, 1, size);
        if (read != size) {
            Log::Error("Failed to read file header for pvrtc file '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }

        // Proper file header identifier.
        if (PVRTCIdentifier[0] != (char)((header.pvrtcTag >> 0) & 0xff) ||
            PVRTCIdentifier[1] != (char)((header.pvrtcTag >> 8) & 0xff) ||
            PVRTCIdentifier[2] != (char)((header.pvrtcTag >> 16) & 0xff) ||
            PVRTCIdentifier[3] != (char)((header.pvrtcTag >> 24) & 0xff)) {
            Log::Error("Failed to load pvrtc file '{}': invalid header.", path);
            return fail(ErrorCode::InvalidData);
        }

        // Format flags for GLenum format.
        if (header.bpp == 4) {
            *format = header.alphaBitMask ? GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG : GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG;
        } else if (header.bpp == 2) {
            *format = header.alphaBitMask ? GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG : GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG;
        } else {
            Log::Error("Failed to load pvrtc file '{}': invalid pvrtc compressed texture format flags.", path);
            return fail(ErrorCode::UnsupportedFormat);
        }

        *width = (GLsizei)header.width;
        *height = (GLsizei)header.height;
        *mipMapCount = header.mipmapCount + 1;  // +1 because mipmapCount does not include the base level
        *faceCount = 1;

        // Flags (needed legacy documentation on format, pre-PVR Format 3.0)
        if ((header.formatflags & 0x1000) != 0) {
            // Texture cube
            *faceCount = std::min(header.surfaceCount, 6u);
            for (size_t face = 0; face < (*faceCount); ++face) {
                faces[face] = GL_TEXTURE_CUBE_MAP_POSITIVE_X + face;
            }
        } else if ((header.formatflags & 0x4000) != 0) {
            // Volume texture
            Log::Error("Failed to load pvrtc file '{}': volume texture is not supported.", path);
            return fail(ErrorCode::UnsupportedFormat);
        }

        unsigned int totalSize =
            header.dataSize;  // Docs say dataSize is the size of the whole surface, or one face of a texture
                              // cube. But this does not appear to be the case with the latest PVRTexTool
        if (!stream->hasBytesFor(totalSize)) {
            Log::Error("PVR file '{}' is corrupt: its header asks for more data than the file holds.", path);
            return fail(ErrorCode::InvalidData);
        }
        auto data = std::make_unique_for_overwrite<GLubyte[]>(totalSize);
        if (stream->read(data.get(), 1, totalSize) != totalSize) {
            Log::Error("Failed to load texture data for pvrtc file '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }

        return data;
    }

    //----------------------------------------------------------------------------
    /** Returns which byte of a pixel a color mask selects, or -1 for none. */
    static int maskByteIndex(unsigned int mask) noexcept {
        switch (mask) {
            case 0xff000000: return 3;
            case 0x00ff0000: return 2;
            case 0x0000ff00: return 1;
            case 0x000000ff: return 0;
            default: return -1;  // no or invalid mask
        }
    }

    // DDS file structures.
    struct DdsPixelFormat {
        unsigned int dwSize;
        unsigned int dwFlags;
        unsigned int dwFourCC;
        unsigned int dwRGBBitCount;
        unsigned int dwRBitMask;
        unsigned int dwGBitMask;
        unsigned int dwBBitMask;
        unsigned int dwABitMask;
    };

    struct DdsHeader {
        unsigned int dwSize;
        unsigned int dwFlags;
        unsigned int dwHeight;
        unsigned int dwWidth;
        unsigned int dwPitchOrLinearSize;
        unsigned int dwDepth;
        unsigned int dwMipMapCount;
        unsigned int dwReserved1[11];
        DdsPixelFormat ddspf;
        unsigned int dwCaps;
        unsigned int dwCaps2;
        unsigned int dwCaps3;
        unsigned int dwCaps4;
        unsigned int dwReserved2;
    };

    struct DdsMipLevel {
        std::unique_ptr<GLubyte[]> data;
        GLsizei width;
        GLsizei height;
        GLsizei size;
    };

    // How the pixels of a DDS file are stored: compressed in blocks, or as bytes in some order.
    struct DdsLayout {
        GLenum format{0};
        GLenum internalFormat{0};
        bool compressed{false};
        int bytesPerBlock{0};
        Texture::Format textureFormat{Texture::UNKNOWN};
        bool colorConvert{false};  // the bytes of a pixel are not in RGB(A) order
        int ridx{0};
        int gidx{0};
        int bidx{0};
        int aidx{0};
    };

    //----------------------------------------------------------------------------
    /** Returns the layout of a compressed DDS format, or nothing for one the engine does not read. */
    static std::optional<DdsLayout> ddsCompressedLayout(unsigned int fourCC) noexcept {
        const auto compressed = [](GLenum format, int bytesPerBlock) {
            return DdsLayout{
                .format = format, .internalFormat = format, .compressed = true, .bytesPerBlock = bytesPerBlock};
        };
        switch (fourCC) {
            case ('D' | ('X' << 8) | ('T' << 16) | ('1' << 24)): return compressed(GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 8);
            case ('D' | ('X' << 8) | ('T' << 16) | ('3' << 24)):
                return compressed(GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 16);
            case ('D' | ('X' << 8) | ('T' << 16) | ('5' << 24)):
                return compressed(GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 16);
            case ('A' | ('T' << 8) | ('C' << 16) | (' ' << 24)): return compressed(ATC_RGB_AMD, 8);
            case ('A' | ('T' << 8) | ('C' << 16) | ('A' << 24)): return compressed(ATC_RGBA_EXPLICIT_ALPHA_AMD, 16);
            case ('A' | ('T' << 8) | ('C' << 16) | ('I' << 24)): return compressed(ATC_RGBA_INTERPOLATED_ALPHA_AMD, 16);
            case ('E' | ('T' << 8) | ('C' << 16) | ('1' << 24)): return compressed(ETC1_RGB8, 8);
            default: return std::nullopt;
        }
    }

    //----------------------------------------------------------------------------
    /** Returns the layout of uncompressed DDS pixels, or nothing for one the engine does not read. */
    static std::optional<DdsLayout> ddsRgbLayout(const DdsPixelFormat& pixelFormat) noexcept {
        DdsLayout layout;
        layout.ridx = maskByteIndex(pixelFormat.dwRBitMask);
        layout.gidx = maskByteIndex(pixelFormat.dwGBitMask);
        layout.bidx = maskByteIndex(pixelFormat.dwBBitMask);
        layout.aidx = maskByteIndex(pixelFormat.dwABitMask);

        if (pixelFormat.dwRGBBitCount == 24) {
            layout.format = layout.internalFormat = GL_RGB;
            layout.textureFormat = Texture::RGB;
            layout.colorConvert = (layout.ridx != 0) || (layout.gidx != 1) || (layout.bidx != 2);
            return layout;
        }
        if (pixelFormat.dwRGBBitCount != 32)
            return std::nullopt;

        layout.format = layout.internalFormat = GL_RGBA;
        layout.textureFormat = Texture::RGBA;
        layout.aidx = 3;
        if (layout.ridx == 0 && layout.gidx == 1 && layout.bidx == 2)
            return layout;  // XBGR or ABGR
        if (layout.ridx == 2 && layout.gidx == 1 && layout.bidx == 0) {
            layout.colorConvert = true;  // XRGB or ARGB
            return layout;
        }
        return std::nullopt;
    }

    //----------------------------------------------------------------------------
    /** Lists the faces a DDS file holds: one 2D texture, or the faces of a cube map it names; returns how many. */
    static unsigned int ddsFaces(unsigned int caps2, GLenum faces[6]) noexcept {
        if ((caps2 & 0x200 /*DDSCAPS2_CUBEMAP*/) == 0) {
            faces[0] = GL_TEXTURE_2D;
            return 1;
        }
        unsigned int count = 0;
        for (size_t off = 0, flag = 0x400 /*DDSCAPS2_CUBEMAP_POSITIVEX*/; off < 6; ++off, flag <<= 1) {
            if ((caps2 & flag) != 0)
                faces[count++] = GL_TEXTURE_CUBE_MAP_POSITIVE_X + off;
        }
        return count;
    }

    //----------------------------------------------------------------------------
    /** Reads the mip levels of each face of a DDS file. */
    static Result<void> readDdsLevels(Stream& stream, const DdsHeader& header, unsigned int faceCount,
                                      const DdsLayout& layout, std::vector<DdsMipLevel>& levels,
                                      const std::string& path) noexcept {
        for (size_t face = 0; face < faceCount; ++face) {
            GLsizei width = header.dwWidth;
            GLsizei height = header.dwHeight;
            for (size_t i = 0; i < header.dwMipMapCount; ++i) {
                DdsMipLevel& level = levels[i + face * header.dwMipMapCount];

                level.width = width;
                level.height = height;
                level.size = layout.compressed
                                 ? std::max(1, (width + 3) >> 2) * std::max(1, (height + 3) >> 2) * layout.bytesPerBlock
                                 : width * height * (header.ddspf.dwRGBBitCount >> 3);
                if (level.size <= 0 || !stream.hasBytesFor(static_cast<std::size_t>(level.size))) {
                    Log::Error("DDS file '{}' is corrupt: its header asks for more data than the file holds.", path);
                    return fail(ErrorCode::InvalidData);
                }
                level.data = std::make_unique<GLubyte[]>(level.size);

                if (stream.read(level.data.get(), 1, level.size) != (unsigned int)level.size) {
                    if (layout.compressed)
                        Log::Error("Failed to load dds compressed texture bytes for texture: {}", path);
                    else
                        Log::Error("Failed to load bytes for RGB dds texture: {}", path);
                    return fail(ErrorCode::ReadFailed);
                }

                width = std::max(1, width >> 1);
                height = std::max(1, height >> 1);
            }
        }
        return {};
    }

    //----------------------------------------------------------------------------
    /** Puts the bytes of each pixel in RGB(A) order. */
    static void convertDdsColors(std::vector<DdsMipLevel>& levels, const DdsLayout& layout) noexcept {
        const GLsizei pixelSize = layout.format == GL_RGB ? 3 : 4;
        for (DdsMipLevel& level : levels) {
            for (GLsizei j = 0; j < level.size; j += pixelSize) {
                GLubyte* pixel = &level.data[j];
                const GLubyte r = pixel[layout.ridx];
                const GLubyte g = pixel[layout.gidx];
                const GLubyte b = pixel[layout.bidx];
                const GLubyte a = pixelSize == 4 ? pixel[layout.aidx] : GLubyte{0};
                pixel[0] = r;
                pixel[1] = g;
                pixel[2] = b;
                if (pixelSize == 4)
                    pixel[3] = a;
            }
        }
    }

    //----------------------------------------------------------------------------
    Result<TexturePtr> Texture::createCompressedDDS(const std::string& path) noexcept {
        // Read DDS file.
        std::unique_ptr<Stream> stream(FileSystem::open(path));
        if (stream.get() == nullptr || !stream->canRead()) {
            Log::Error("Failed to open file '{}'.", path);
            return fail(ErrorCode::FileNotFound);
        }

        // Validate DDS magic number.
        char code[4];
        if (stream->read(code, 1, 4) != 4 || strncmp(code, "DDS ", 4) != 0) {
            Log::Error("Failed to read DDS file '{}': invalid DDS magic number.", path);
            return fail(ErrorCode::InvalidData);
        }

        // Read DDS header.
        DdsHeader header;
        if (stream->read(&header, sizeof(DdsHeader), 1) != 1) {
            Log::Error("Failed to read header for DDS file '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }

        if ((header.dwFlags & 0x20000 /*DDSD_MIPMAPCOUNT*/) == 0) {
            // Mipmap count not specified (non-mipmapped texture).
            header.dwMipMapCount = 1;
        }

        // Check type of images. Default is a regular texture
        const bool cube = (header.dwCaps2 & 0x200 /*DDSCAPS2_CUBEMAP*/) != 0;
        if (!cube && (header.dwCaps2 & 0x200000 /*DDSCAPS2_VOLUME*/) != 0) {
            // Volume textures unsupported.
            Log::Error("Failed to create texture from DDS file '{}': volume textures are unsupported.", path);
            return fail(ErrorCode::UnsupportedFormat);
        }
        GLenum faces[6] = {GL_TEXTURE_2D};
        const unsigned int facecount = ddsFaces(header.dwCaps2, faces);
        const GLenum target = cube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;

        // At most one level per halving of a 32-bit size: a larger count is corrupt data.
        if (header.dwMipMapCount > 32) {
            Log::Error("DDS file '{}' is corrupt: it claims {} mipmap levels.", path, header.dwMipMapCount);
            return fail(ErrorCode::InvalidData);
        }

        std::optional<DdsLayout> layout;
        if (header.ddspf.dwFlags & 0x4 /*DDPF_FOURCC*/) {
            layout = ddsCompressedLayout(header.ddspf.dwFourCC);
            if (!layout) {
                Log::Error("Unsupported compressed texture format ({}) for DDS file '{}'.", header.ddspf.dwFourCC,
                           path);
                return fail(ErrorCode::UnsupportedFormat);
            }
        } else if (header.ddspf.dwFlags & 0x40 /*DDPF_RGB*/) {
            layout = ddsRgbLayout(header.ddspf);
            if (!layout) {
                Log::Error(
                    "Failed to create texture from uncompressed DDS file '{}': Unsupported color "
                    "format (must be one of R8G8B8, A8R8G8B8, A8B8G8R8, X8R8G8B8, X8B8G8R8.",
                    path);
                return fail(ErrorCode::UnsupportedFormat);
            }
        } else {
            Log::Error("Failed to create texture from DDS file '{}': unsupported flags ({}).", path,
                       header.ddspf.dwFlags);
            return fail(ErrorCode::UnsupportedFormat);
        }

        std::vector<DdsMipLevel> mipLevels(header.dwMipMapCount * facecount);
        if (Result<void> read = readDdsLevels(*stream, header, facecount, *layout, mipLevels, path); !read)
            return fail(read.error());
        if (layout->colorConvert)
            convertDdsColors(mipLevels, *layout);

        // Close file.
        stream->close();

        // Generate GL texture.
        GLuint textureId;
        GL_ASSERT(glGenTextures(1, &textureId));
        GL_ASSERT(glBindTexture(target, textureId));

        Filter minFilter = header.dwMipMapCount > 1 ? NEAREST_MIPMAP_LINEAR : LINEAR;
        GL_ASSERT(glTexParameteri(target, GL_TEXTURE_MIN_FILTER, toGl(minFilter)));

        // Create gameplay texture.
        auto texture = std::make_shared<Texture>(Core::FactoryKey<Texture>{});
        texture->_handle = textureId;
        texture->_type = target == GL_TEXTURE_CUBE_MAP ? TEXTURE_CUBE : TEXTURE_2D;
        texture->_width = header.dwWidth;
        texture->_height = header.dwHeight;
        texture->_compressed = layout->compressed;
        texture->_format = layout->textureFormat;
        texture->_mipmapped = header.dwMipMapCount > 1;
        texture->_minFilter = minFilter;

        // Load texture data.
        std::size_t gpuBytes = 0;
        for (size_t face = 0; face < facecount; ++face) {
            GLenum texImageTarget = faces[face];
            for (size_t i = 0; i < header.dwMipMapCount; ++i) {
                DdsMipLevel& level = mipLevels[i + face * header.dwMipMapCount];
                gpuBytes += static_cast<std::size_t>(level.size);
                if (layout->compressed) {
                    GL_ASSERT(glCompressedTexImage2D(texImageTarget, i, layout->format, level.width, level.height, 0,
                                                     level.size, level.data.get()));
                } else {
                    GL_ASSERT(glTexImage2D(texImageTarget, i, layout->internalFormat, level.width, level.height, 0,
                                           layout->format, GL_UNSIGNED_BYTE, level.data.get()));
                }
            }
        }

        texture->setGpuBytes(gpuBytes);

        // Restore the texture id
        GL_ASSERT(glBindTexture(toGl(g_currentTextureType), g_currentTextureId));

        return texture;
    }

    //----------------------------------------------------------------------------
    void Texture::setGpuBytes(std::size_t bytes) noexcept {
        trackTextureMemory(static_cast<std::ptrdiff_t>(bytes) - static_cast<std::ptrdiff_t>(_gpuBytes));
        _gpuBytes = bytes;
    }

    //----------------------------------------------------------------------------
    void Texture::generateMipmaps() noexcept {
        if (!_mipmapped) {
            GLenum target = toGl(_type);
            GL_ASSERT(glBindTexture(target, _handle));
            GL_ASSERT(glHint(GL_GENERATE_MIPMAP_HINT, GL_NICEST));
            GL_ASSERT(glGenerateMipmap(target));

            _mipmapped = true;
            setGpuBytes(_gpuBytes + _gpuBytes / 3);  // a full mipmap chain adds a third

            // Restore the texture id
            GL_ASSERT(glBindTexture(toGl(g_currentTextureType), g_currentTextureId));
        }
    }

    //----------------------------------------------------------------------------
    Texture::Sampler::Sampler(Core::FactoryKey<Sampler> /*key*/, const TexturePtr& texture) noexcept
        : _texture(texture)
        , _wrapS(Texture::REPEAT)
        , _wrapT(Texture::REPEAT)
        , _wrapR(Texture::REPEAT) {
        assert(texture);
        _minFilter = texture->_minFilter;
        _magFilter = texture->_magFilter;
    }

    //----------------------------------------------------------------------------
    Texture::Sampler::~Sampler() = default;

    //----------------------------------------------------------------------------
    Texture::SamplerPtr Texture::Sampler::create(const TexturePtr& texture) noexcept {
        assert(texture);
        assert(texture->_type == Texture::TEXTURE_2D || texture->_type == Texture::TEXTURE_CUBE);
        return std::make_shared<Sampler>(Core::FactoryKey<Sampler>{}, texture);
    }

    //----------------------------------------------------------------------------
    Result<Texture::SamplerPtr> Texture::Sampler::create(const std::string& path, bool generateMipmaps) noexcept {
        const Result<TexturePtr> texture = Texture::create(path, generateMipmaps);
        if (!texture)
            return fail(texture.error());
        return std::make_shared<Sampler>(Core::FactoryKey<Sampler>{}, *texture);
    }

    //----------------------------------------------------------------------------
    void Texture::Sampler::setWrapMode(Wrap wrapS, Wrap wrapT, Wrap wrapR) noexcept {
        _wrapS = wrapS;
        _wrapT = wrapT;
        _wrapR = wrapR;
    }

    //----------------------------------------------------------------------------
    void Texture::Sampler::setFilterMode(Filter minificationFilter, Filter magnificationFilter) noexcept {
        _minFilter = minificationFilter;
        _magFilter = magnificationFilter;
    }

    //----------------------------------------------------------------------------
    void Texture::Sampler::bind() noexcept {
        assert(_texture);

        GLenum target = toGl(_texture->_type);
        // Always bind: the texture bound last may be on another texture unit than the active one.
        GL_ASSERT(glBindTexture(target, _texture->_handle));
        g_currentTextureId = _texture->_handle;
        g_currentTextureType = _texture->_type;

        if (_texture->_minFilter != _minFilter) {
            _texture->_minFilter = _minFilter;
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_MIN_FILTER, toGl(_minFilter)));
        }

        if (_texture->_magFilter != _magFilter) {
            _texture->_magFilter = _magFilter;
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_MAG_FILTER, toGl(_magFilter)));
        }

        if (_texture->_wrapS != _wrapS) {
            _texture->_wrapS = _wrapS;
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_WRAP_S, toGl(_wrapS)));
        }

        if (_texture->_wrapT != _wrapT) {
            _texture->_wrapT = _wrapT;
            GL_ASSERT(glTexParameteri(target, GL_TEXTURE_WRAP_T, toGl(_wrapT)));
        }

#if defined(GL_TEXTURE_WRAP_R)  // OpenGL ES 3.x and up, OpenGL 1.2 and up
        if (_texture->_wrapR != _wrapR) {
            _texture->_wrapR = _wrapR;
            if (target == GL_TEXTURE_CUBE_MAP)  // We don't want to run this on something that we know will fail
                GL_ASSERT(glTexParameteri(target, GL_TEXTURE_WRAP_R, toGl(_wrapR)));
        }
#endif
    }

}  // namespace OnePlay::Renderer

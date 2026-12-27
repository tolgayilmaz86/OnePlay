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
#include <oneplay/framework/FileStream.h>
#include <oneplay/framework/FileSystem.h>
#include <oneplay/framework/Platform.h>
#include <oneplay/framework/Stream.h>
#include <oneplay/scenes/Properties.h>

#include <filesystem>
#include <fstream>

namespace {
    LOG_DECLARE_MODULE(FileSystem);
}

using namespace OnePlay::Scenes;

namespace OnePlay::Framework {

    static std::string g_resourcePath("./");
    static std::string g_assetPath("");
    static std::map<std::string, std::string> g_aliases;

    //----------------------------------------------------------------------------
    /**
     * Gets the fully resolved path.
     * If the path is relative then it will be prefixed with the resource path.
     * Aliases will be converted to a relative path.
     *
     * @param path The path to resolve.
     * @param fullPath The full resolved path. (out param)
     */
    static void getFullPath(const std::string& path, std::string& fullPath) noexcept {
        if (FileSystem::isAbsolutePath(path)) {
            fullPath.assign(path);
        } else {
            fullPath.assign(g_resourcePath);
            fullPath += FileSystem::resolvePath(path);
        }
    }

    //----------------------------------------------------------------------------
    void FileSystem::setResourcePath(const std::string& path) noexcept {
        g_resourcePath = path.empty() ? "" : path;
    }

    //----------------------------------------------------------------------------
    std::string FileSystem::getResourcePath() noexcept {
        return g_resourcePath;
    }

    //----------------------------------------------------------------------------
    void FileSystem::loadResourceAliases(const std::string& aliasFilePath) noexcept {
        const Core::Result<std::unique_ptr<Properties>> properties = Properties::create(aliasFilePath);
        if (!properties)
            return;

        Properties* aliases;
        while ((aliases = (*properties)->getNextNamespace()) != nullptr) {
            loadResourceAliases(aliases);
        }
    }

    //----------------------------------------------------------------------------
    void FileSystem::loadResourceAliases(Properties* properties) noexcept {
        assert(properties);

        while (auto property = properties->getNextProperty()) {
            g_aliases[property->name] = properties->getString();
        }
    }

    //----------------------------------------------------------------------------
    std::string FileSystem::displayFileDialog(DialogMode dialogMode, const std::string& title,
                                              const std::string& filterDescription, const std::string& filterExtensions,
                                              const std::string& initialDirectory) noexcept {
        return Platform::displayFileDialog(dialogMode, title, filterDescription, filterExtensions, initialDirectory);
    }

    //----------------------------------------------------------------------------
    std::string FileSystem::resolvePath(const std::string& path) noexcept {
        size_t len = path.size();
        if (len > 1 && path[0] == '@') {
            std::string alias(path.substr(1));
            std::map<std::string, std::string>::const_iterator itr = g_aliases.find(alias);
            if (itr == g_aliases.end())
                return path;  // no matching alias found
            return itr->second;
        }

        return path;
    }

    //----------------------------------------------------------------------------
    bool FileSystem::fileExists(const std::string& filePath) noexcept {
        std::string fullPath;
        getFullPath(filePath, fullPath);

        // The error_code overload reports a failure (such as a permission error) as "does not exist"
        // instead of throwing.
        std::error_code error;
        return std::filesystem::exists(fullPath, error);
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Stream> FileSystem::open(const std::string& path, StreamModes streamMode) noexcept {
        char modeStr[] = "rb";
        if (streamMode.has(WRITE))
            modeStr[0] = 'w';

        std::string fullPath;
        getFullPath(path, fullPath);
        return FileStream::create(fullPath, modeStr);
    }

    //----------------------------------------------------------------------------
    std::optional<std::string> FileSystem::readAll(const std::string& filePath) noexcept {
        // Open file for reading.
        std::unique_ptr<Stream> stream(open(filePath));
        if (!stream) {
            Log::Error("Failed to load file: {}", filePath);
            return std::nullopt;
        }
        size_t size = stream->length();

        // Read entire file contents.
        std::string buffer(size, '\0');
        size_t read = stream->read(buffer.data(), 1, size);
        if (read != size) {
            Log::Error(
                "Failed to read complete contents of file '{}' (amount read vs. file size: {} < "
                "{}).",
                filePath, read, size);
            return std::nullopt;
        }

        return buffer;
    }

    //----------------------------------------------------------------------------
    bool FileSystem::isAbsolutePath(const std::string& filePath) noexcept {
        if (filePath.empty())
            return false;

        namespace fs = std::filesystem;
        fs::path p(filePath);
        return p.is_absolute();
    }

    //----------------------------------------------------------------------------
    void FileSystem::setAssetPath(const std::string& path) noexcept {
        g_assetPath = path;
    }

    //----------------------------------------------------------------------------
    std::string FileSystem::getAssetPath() noexcept {
        return g_assetPath;
    }

    //----------------------------------------------------------------------------
    void FileSystem::createFileFromAsset(const std::string& path) noexcept {}

    //----------------------------------------------------------------------------
    std::string FileSystem::getDirectoryName(const std::string& path) noexcept {
        if (path.empty())
            return kEmptyString;

        namespace fs = std::filesystem;
        fs::path p(path);
        std::string dirname = p.parent_path().string();
        std::replace(dirname.begin(), dirname.end(), '\\', '/');
        dirname.append("/");

        return dirname;
    }

    //----------------------------------------------------------------------------
    std::string FileSystem::getExtension(const std::string& path) noexcept {
        namespace fs = std::filesystem;
        fs::path p(path);
        std::string ext = p.extension().string();

        if (ext.empty())
            return kEmptyString;

        // Convert to uppercase
        std::transform(ext.begin(), ext.end(), ext.begin(), [](auto c) {
            return std::toupper(c);
        });

        return ext;
    }
}  // namespace OnePlay::Framework

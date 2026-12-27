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
#include <oneplay/core/Flags.h>
#include <oneplay/framework/Stream.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace OnePlay::Scenes {
    class Properties;
}  // namespace OnePlay::Scenes

namespace OnePlay::Framework {

    /**
     * Defines a set of functions for interacting with the device file system.
     */
    class FileSystem {
    public:
        /**
         * How to open a stream; combine them into StreamModes with |.
         */
        enum class StreamMode : std::uint8_t { READ = 1, WRITE = 2 };
        using enum StreamMode;

        /** A set of stream modes. */
        using StreamModes = Core::Flags<StreamMode>;

        //----------------------------------------------------------------------------
        [[nodiscard]] friend constexpr StreamModes operator|(StreamMode a, StreamMode b) noexcept {
            return StreamModes(a) | b;
        }

        /**
         * Mode flags for displaying a dialog.
         *
         */
        enum class DialogMode : std::uint8_t { OPEN, SAVE };
        using enum DialogMode;

        /**
         * Destructor.
         */
        ~FileSystem() = default;

        /**
         * Sets the path to the root of the resources folder for the game.
         *
         * Once set, all resource/file loading will load from the given path.
         * The default resource path is "./".
         *
         * @param path The path to the root of the resources folder.
         */
        static void setResourcePath(const std::string& path) noexcept;

        /**
         * Returns the currently set resource path.
         *
         * @return The currently set resource path.
         */
        [[nodiscard]] static std::string getResourcePath() noexcept;

        /**
         * Loads a properties file containing a list of filesystem aliases.
         *
         * The specified aliases file is a valid properties file that contains one
         * or more namespaces with a list of filesystem aliases that will be used
         * to establish soft links to files when reading files through this class.
         *
         * This can be helpful for managing loading of resources that may change
         * from one platform to another (such as texture formats). An aliases
         * file per-platform can be maintained and asset loading code can refer
         * to the alias name instead of the actual hard file name.
         *
         * @param aliasFilePath Path to a properties file containing filesystem aliases.
         *
         * @see Properties
         */
        static void loadResourceAliases(const std::string& aliasFilePath) noexcept;

        /**
         * Loads a set of filesystem aliases from the given Properties object.
         *
         * The specified properties object contains a single namespace with a list
         * of filesystem aliases that will be used to establish soft links to files
         * when reading files through this class.
         *
         * This can be helpful for managing loading of resources that may change
         * from one platform to another (such as texture formats). An aliases
         * file per-platform can be maintained and asset loading code can refer
         * to the alias name instead of the actual hard file name.
         *
         * @param properties Properties object containing filesystem aliases.
         *
         * @see Properties
         */
        static void loadResourceAliases(Scenes::Properties* properties) noexcept;

        /**
         * Displays an open or save dialog using the native platform dialog system.
         *
         * @param dialogMode The mode of the dialog. (Ex. OPEN or SAVE)
         * @param title The title of the dialog. (Ex. Select File or Save File)
         * @param filterDescription The file filter description. (Ex. All Files or Image Files)
         * @param filterExtensions The extensions to filter on. (Ex. png;bmp)
         * @param initialDirectory The initial directory to start. nullptr runs from the executable directory.
         * @return The file that is opened or saved, or an empty string if canceled.
         *
         */
        [[nodiscard]] static std::string displayFileDialog(DialogMode dialogMode, const std::string& title,
                                                           const std::string& filterDescription,
                                                           const std::string& filterExtensions,
                                                           const std::string& initialDirectory) noexcept;

        /**
         * Resolves a filesystem path.
         *
         * If the specified path is a filesystem alias, the alias will be
         * resolved and the physical file will be returned.
         *
         * Note that this method does not convert a relative path to an
         * absolute filesystem path.
         *
         * @param path Path to resolve.
         *
         * @return The resolved file path.
         */
        [[nodiscard]] static std::string resolvePath(const std::string& path) noexcept;

        /**
         * Lists the files in the specified directory and adds the files to the vector. Excludes directories.
         *
         * @param dirPath Directory path relative to the path set in <code>setResourcePath(const std::string&)</code>.
         * @param files The vector to append the files to.
         *
         * @return True if successful, false if error.
         *
         */
        [[nodiscard]] static bool listFiles(const std::string& dirPath, std::vector<std::string>& files) noexcept;

        /**
         * Checks if the file at the given path exists.
         *
         * @param filePath The path to the file.
         *
         * @return <code>true</code> if the file exists; <code>false</code> otherwise.
         */
        [[nodiscard]] static bool fileExists(const std::string& filePath) noexcept;

        /**
         * Opens a byte stream for the given resource path.
         *
         * If <code>path</code> is a file path, the file at the specified location is opened relative to
         * the currently set resource path.
         *
         * @param path The path to the resource to be opened, relative to the currently set resource
         * path.
         * @param streamMode The stream mode used to open the file.
         *
         * @return A stream that can be used to read or write to the file depending on the mode.
         *         Returns nullptr if there was an error. (Request mode not supported).
         *
         */
        [[nodiscard]] static std::unique_ptr<Stream> open(const std::string& path,
                                                          StreamModes streamMode = READ) noexcept;

        /**
         * Reads the entire contents of the specified file and returns its contents.
         *
         * @param filePath The path to the file to be read.
         *
         * @return The file contents (its size() is the file size in bytes), or no value
         *      if the file could not be read.
         */
        [[nodiscard]] static std::optional<std::string> readAll(const std::string& filePath) noexcept;

        /**
         * Determines if the file path is an absolute path for the current platform.
         *
         * @param filePath The file path to test.
         *
         * @return True if the path is an absolute path or false otherwise.
         */
        [[nodiscard]] static bool isAbsolutePath(const std::string& filePath) noexcept;

        /**
         * Sets the asset root path for the game on platforms that have separate assets (currently just Android).
         *
         * Once set, all asset paths will be loaded relative to the given path.
         * The default asset path is an empty string ("").
         *
         * @param path The asset root path.
         */
        static void setAssetPath(const std::string& path) noexcept;

        /**
         * Returns the currently set asset root path.
         *
         * @return The currently set asset root path.
         */
        [[nodiscard]] static std::string getAssetPath() noexcept;

        /**
         * Creates a file on the file system from the specified asset (Android-specific).
         *
         * @param path The path to the file.
         */
        static void createFileFromAsset(const std::string& path) noexcept;

        /**
         * Returns the directory name up to and including the trailing '/'.
         *
         * This is a lexical method so it does not verify that the directory exists.
         * Back slashes will be converted to forward slashes.
         *
         * - "res/image.png" will return "res/"
         * - "image.png" will return ""
         * - "c:\foo\bar\image.png" will return "c:/foo/bar/"
         *
         * @param path The file path. May be relative or absolute, forward or back slashes. May be
         * nullptr.
         *
         * @return The directory name with the trailing '/'. Returns "" if path is nullptr or the path
         * does not contain a directory.
         */
        [[nodiscard]] static std::string getDirectoryName(const std::string& path) noexcept;

        /**
         * Returns the extension of the given file path.
         *
         * The extension returned includes all character after and including the last '.'
         * in the file path. The extension is returned as all uppercase.
         *
         * If the path does not contain an extension, an empty string is returned.
         *
         * @param path File path.
         *
         * @return The file extension, all uppercase, including the '.'.
         */
        [[nodiscard]] static std::string getExtension(const std::string& path) noexcept;

    private:
        /**
         * Constructor.
         */
        FileSystem() = default;
    };

}  // namespace OnePlay::Framework

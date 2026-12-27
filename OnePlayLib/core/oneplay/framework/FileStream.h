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
#include <oneplay/framework/Stream.h>

#include <memory>

namespace OnePlay::Framework {
    /**
     *
     */
    class FileStream : public Stream {
    public:
        friend class FileSystem;

        /**
         * @brief Creates a new FileStream object for the specified file and mode.
         * @param filePath The path to the file to open.
         * @param mode The mode in which to open the file (e.g., "r" for read, "w" for write).
         * @return A unique pointer to the created FileStream object.
         */
        [[nodiscard]] static std::unique_ptr<FileStream> create(const std::string& filePath,
                                                                const std::string& mode) noexcept;

        /**
         * @brief Constructs a FileStream object that manages the given file stream.
         * @param key Only FileStream's own factories can make it.
         * @param stream A unique pointer to a std::fstream object to be managed by the FileStream.
         */
        FileStream(Core::FactoryKey<FileStream> key, std::unique_ptr<std::fstream> stream) noexcept;

        /**
         * @brief Destroys the FileStream object and releases any associated resources.
         */
        ~FileStream() override;

        /**
         * @brief Checks if reading is possible.
         * @return true if reading is possible; otherwise, false.
         */
        [[nodiscard]] bool canRead() noexcept override;

        /**
         * @brief Checks if writing is currently permitted.
         * @return true if writing is allowed; otherwise, false.
         */
        [[nodiscard]] bool canWrite() noexcept override;

        /**
         * @brief Determines whether seeking is supported.
         * @return true if seeking is supported; otherwise, false.
         */
        [[nodiscard]] bool canSeek() noexcept override;

        /**
         * @brief Closes the resource or connection associated with the object.
         */
        void close() noexcept override;

        /**
         * @brief Reads data from a source into a buffer.
         * @param ptr Pointer to the buffer where the read data will be stored.
         * @param size Size in bytes of each element to be read.
         * @param count Number of elements to read.
         * @return The number of elements successfully read.
         */
        [[nodiscard]] size_t read(void* ptr, size_t size, size_t count) noexcept override;

        /**
         * @brief Reads a line from the input stream into the provided buffer.
         * @param str Pointer to the buffer where the read line will be stored.
         * @param num Maximum number of characters to read, including the null terminator.
         * @return Pointer to the buffer containing the read line, or nullptr if end-of-file or an error occurs.
         */
        [[nodiscard]] char* readLine(char* str, int num) noexcept override;

        /**
         * @brief Writes data from a buffer to a destination.
         * @param ptr Pointer to the buffer containing the data to write.
         * @param size Size in bytes of each element to write.
         * @param count Number of elements to write.
         * @return The number of elements successfully written.
         */
        [[nodiscard]] size_t write(const void* ptr, size_t size, size_t count) noexcept override;

        /**
         * @brief Checks whether the end of the input has been reached.
         * @return true if the end of the input has been reached; otherwise, false.
         */
        [[nodiscard]] bool eof() noexcept override;

        /**
         * @brief Returns the number of elements or characters in the object.
         * @return The length of the object, typically as the number of elements or characters.
         */
        [[nodiscard]] size_t length() noexcept override;

        /**
         * @brief Returns the current position indicator.
         * @return The current position as a long integer.
         */
        [[nodiscard]] long int position() noexcept override;

        /**
         * @brief Moves the current position in the stream to a new location, relative to a specified origin.
         * @param offset The number of bytes to move the position by, relative to the origin.
         * @param origin The reference point for the offset. Typically, this is one of SEEK_SET (beginning), SEEK_CUR
         * (current position), or SEEK_END (end).
         * @return true if the seek operation was successful; false otherwise.
         */
        [[nodiscard]] bool seek(long int offset, int origin) noexcept override;

        /**
         * @brief Resets the current position to the beginning.
         * @return true if the operation was successful; otherwise, false.
         */
        [[nodiscard]] bool rewind() noexcept override;

    private:
        std::unique_ptr<std::fstream> _stream;
        bool _canRead{false};
        bool _canWrite{false};
    };
}  // namespace OnePlay::Framework

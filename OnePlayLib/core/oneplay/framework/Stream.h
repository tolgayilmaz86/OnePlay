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

namespace OnePlay::Framework {

    /**
     * Defines a stream for reading and writing a sequence of bytes.
     *
     * Use FileSystem::open() to create a stream.
     *
     */
    class Stream {
    public:
        /**
         * Destructor. The stream should be closed when it is destroyed.
         */
        virtual ~Stream() {};

        /**
         * Returns true if this stream can perform read operations.
         *
         * @return True if the stream can read, false otherwise.
         */
        [[nodiscard]] virtual bool canRead() noexcept = 0;

        /**
         * Returns true if this stream can perform write operations.
         *
         * @return True if the stream can write, false otherwise.
         */
        [[nodiscard]] virtual bool canWrite() noexcept = 0;

        /**
         * Returns true if this stream can seek.
         *
         * @return True if the stream can seek, false otherwise.
         */
        [[nodiscard]] virtual bool canSeek() noexcept = 0;

        /**
         * Closes this stream.
         */
        virtual void close() noexcept = 0;

        /**
         * Reads an array of <code>count</code> elements, each of size <code>size</code>.
         *
         * \code
         * int numbers[3];
         * if (stream->read(numbers, sizeof(int), 3) != 3)
         *     print("Error reading from file");
         * \endcode
         *
         * @param ptr   The pointer to the memory to copy into.
         *              The available size should be at least (<code>size * count</code>) bytes.
         * @param size  The size of each element to be read, in bytes.
         * @param count The number of elements to read.
         *
         * @return The number of elements read.
         *
         * @see canRead()
         */
        [[nodiscard]] virtual size_t read(void* ptr, size_t size, size_t count) noexcept = 0;

        /**
         * Reads a line from the stream.
         *
         * A new line is denoted by by either "\n", "\r" or "\r\n".
         * The line break character is included in the string.
         * The terminating null character is added to the end of the string.
         *
         * @param str The array of chars to copy the string to.
         * @param num The maximum number of characters to be copied.
         *
         * @return On success, str is returned. On error, nullptr is returned.
         *
         * @see canRead()
         */
        [[nodiscard]] virtual char* readLine(char* str, int num) noexcept = 0;

        /**
         * Writes an array of <code>count</code> elements, each of size <code>size</code>.
         *
         * \code
         * int numbers[] = {1, 2, 3};
         * if (stream->write(numbers, sizeof(int), 3) != 3)
         *     print("Error writing to file");
         * \endcode
         *
         * @param ptr   The pointer to the array of elements to be written.
         * @param size  The size of each element to be written, in bytes.
         * @param count The number of elements to write.
         *
         * @return The number of elements written.
         *
         * @see canWrite()
         */
        [[nodiscard]] virtual size_t write(const void* ptr, size_t size, size_t count) noexcept = 0;

        /**
         * Returns true if the end of the stream has been reached.
         *
         * @return True if end of stream reached, false otherwise.
         */
        [[nodiscard]] virtual bool eof() noexcept = 0;

        /**
         * Returns the length of the stream in bytes.
         *
         * Zero is returned if the length of the stream is unknown and/or it cannot be seeked.
         *
         * Example: The length of a network stream is unknown and cannot be seeked.
         *
         * @return The length of the stream in bytes.
         */
        [[nodiscard]] virtual size_t length() noexcept = 0;

        /**
         * Returns the position of the file pointer. Zero is the start of the stream.
         *
         * @return The file indicator offset in bytes.
         */
        [[nodiscard]] virtual long int position() noexcept = 0;

        /**
         * Tells whether the stream holds at least `count` more items of `size` bytes after its
         * position.
         *
         * A file format stores lengths and counts in the file itself, so a corrupt or truncated file
         * can ask for gigabytes. Check them with this before allocating for them. A stream whose
         * length is unknown (length() is 0 and it cannot seek) passes the check; reading will fail.
         *
         * @param count The number of items.
         * @param size The size of one item in bytes.
         * @return true if the items fit in what is left of the stream.
         */
        [[nodiscard]] bool hasBytesFor(std::size_t count, std::size_t size = 1) noexcept {
            const std::size_t streamLength = length();
            if (streamLength == 0 && !canSeek())
                return true;
            const long current = position();
            if (current < 0 || static_cast<std::size_t>(current) > streamLength)
                return false;
            const std::size_t remaining = streamLength - static_cast<std::size_t>(current);
            return size == 0 || count <= remaining / size;
        }

        /**
         * Sets the position of the file pointer.
         *
         * Use canSeek() to determine if this method is supported.
         *
         * @param offset The number of bytes to offset from origin.
         * @param origin The position used as a reference for offset.
         *               The supported values are the same as fseek().
         *                - <code>SEEK_SET</code> relative to the beginning of the file.
         *                - <code>SEEK_CUR</code> relative to the current position of the file pointer.
         *                - <code>SEEK_END</code> relative to the end of file.
         *
         * @return True if successful, false otherwise.
         *
         * @see canSeek()
         */
        [[nodiscard]] virtual bool seek(long int offset, int origin) noexcept = 0;

        /**
         * Moves the file pointer to the start of the file.
         *
         * Use canSeek() to determine if this method is supported.
         *
         * @return True if successful, false otherwise.
         *
         * @see canSeek()
         */
        [[nodiscard]] virtual bool rewind() noexcept = 0;

    protected:
        /**
         * Constructs a stream. Streams are made by FileSystem::open and the derived classes.
         */
        Stream() noexcept {};

    private:
        Stream(const Stream&) = delete;             // Hidden copy constructor.
        Stream& operator=(const Stream&) = delete;  // Hidden copy assignment operator.
    };

}  // namespace OnePlay::Framework

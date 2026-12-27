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

// Helpers for tests that load files: they write the file into the system's temporary folder, and
// build binary files, such as bundles, byte by byte.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace TestFiles {

    //----------------------------------------------------------------------------
    /** Writes bytes to a file in the temporary folder and returns its path. */
    inline std::string write(const std::string& name, const std::string& bytes) noexcept {
        const std::filesystem::path path = std::filesystem::temp_directory_path() / ("oneplay-tests-" + name);
        std::ofstream(path, std::ios::binary) << bytes;
        return path.generic_string();
    }

    /** Appends values the way a bundle stores them: little-endian, strings with a 4-byte length. */
    struct Bytes {
        std::string data;

        //----------------------------------------------------------------------------
        Bytes& u8(std::uint8_t value) noexcept {
            data.push_back(static_cast<char>(value));
            return *this;
        }

        //----------------------------------------------------------------------------
        Bytes& u32(std::uint32_t value) noexcept {
            data.append(reinterpret_cast<const char*>(&value), sizeof(value));
            return *this;
        }

        //----------------------------------------------------------------------------
        Bytes& f32(float value) noexcept {
            data.append(reinterpret_cast<const char*>(&value), sizeof(value));
            return *this;
        }

        //----------------------------------------------------------------------------
        Bytes& str(std::string_view text) noexcept {
            u32(static_cast<std::uint32_t>(text.size()));
            data.append(text);
            return *this;
        }
    };

    /** An object in a bundle: its id, type and data. */
    struct BundleObject {
        std::string id;
        std::uint32_t type;
        std::string data;
    };

    //----------------------------------------------------------------------------
    /** Returns the bytes of a version 1.5 bundle holding the given objects. */
    inline std::string makeBundle(const std::vector<BundleObject>& objects) noexcept {
        Bytes header;
        header.data =
            "\xAB"
            "GPB\xBB\r\n\x1A\n";
        header.u8(1).u8(5).u32(static_cast<std::uint32_t>(objects.size()));

        std::size_t offset = header.data.size();
        for (const BundleObject& object : objects)
            offset += 4 + object.id.size() + 8;
        for (const BundleObject& object : objects) {
            header.str(object.id).u32(object.type).u32(static_cast<std::uint32_t>(offset));
            offset += object.data.size();
        }
        for (const BundleObject& object : objects)
            header.data += object.data;
        return header.data;
    }

}  // namespace TestFiles

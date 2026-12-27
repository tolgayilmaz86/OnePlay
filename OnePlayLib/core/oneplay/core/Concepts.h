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

#include <concepts>
#include <istream>
#include <ostream>
#include <type_traits>

namespace OnePlay::Core {

    /**
     * A type whose objects can be copied byte by byte with memcpy.
     */
    template <typename T>
    concept TriviallyCopyable = std::is_trivially_copyable_v<T>;

    /**
     * A type that can be read directly from raw bytes: trivially copyable and
     * default-initializable, so an array of it can be allocated and then filled.
     */
    template <typename T>
    concept TriviallyReadable = TriviallyCopyable<T> && std::default_initializable<T>;

    /**
     * A plain vertex struct that can be handed to a vertex buffer as raw bytes.
     */
    template <typename T>
    concept VertexLike = TriviallyCopyable<T> && std::is_standard_layout_v<T>;

    /**
     * A type with public x, y and z members that convert to float, such as Vector3.
     */
    template <typename T>
    concept Vector3Like = requires(const T& v) {
        { v.x } -> std::convertible_to<float>;
        { v.y } -> std::convertible_to<float>;
        { v.z } -> std::convertible_to<float>;
    };

    /**
     * A type with public x, y, z and w members that convert to float, such as Quaternion.
     */
    template <typename T>
    concept QuaternionLike = Vector3Like<T> && requires(const T& q) {
        { q.w } -> std::convertible_to<float>;
    };

    /**
     * A type that can be written to a std::ostream with operator<<.
     */
    template <typename T>
    concept OutputStreamable = requires(std::ostream& stream, const T& value) {
        { stream << value } -> std::convertible_to<std::ostream&>;
    };

    /**
     * A type that can be read from a std::istream with operator>>.
     */
    template <typename T>
    concept InputStreamable = requires(std::istream& stream, T& value) {
        { stream >> value } -> std::convertible_to<std::istream&>;
    };

}  // namespace OnePlay::Core

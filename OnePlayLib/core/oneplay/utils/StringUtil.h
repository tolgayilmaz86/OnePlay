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
#include <oneplay/core/Concepts.h>
#include <oneplay/utils/AllocationStats.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <concepts>
#include <cstddef>
#include <format>
#include <map>
#include <ranges>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace OnePlay::Utils {
    /**
     * Hashes std::string, std::string_view and C strings alike, so a map declared as
     * std::unordered_map<std::string, T, StringHash, std::equal_to<>> can be searched with a
     * std::string_view without building a std::string.
     */
    struct StringHash {
        using is_transparent = void;

        [[nodiscard]] std::size_t operator()(std::string_view text) const noexcept {
            return std::hash<std::string_view>{}(text);
        }
    };

    /**
     * Formats text into a character buffer the caller owns, without allocating.
     *
     * As with std::format, the format string is checked against the arguments at compile time.
     * The text is cut off if it does not fit, and a NUL always follows it, so buffer.data() can be
     * passed where a C string is expected. Use it instead of sprintf for text built every frame:
     *
     * @code
     *   std::array<char, 32> buffer;
     *   Utils::formatTo(buffer, "{} fps", getFrameRate());
     *   font->drawText(buffer.data(), x, y, color);
     * @endcode
     *
     * @param buffer The buffer to write into; it holds N - 1 characters and the NUL.
     * @param format The format string, as for std::format.
     * @param args The values to format.
     * @return The formatted text, which lives in buffer; ignore it if you only need buffer.data().
     */
    template <std::size_t N, typename... Args>
        requires(N > 0)
    std::string_view formatTo(std::array<char, N>& buffer, std::format_string<Args...> format,
                              Args&&... args) noexcept {
#if defined(_MSC_VER) && _ITERATOR_DEBUG_LEVEL > 0
        // MSVC's debug library allocates a checked-iterator proxy while it formats a floating-point
        // number; its release library does not. That allocation is not the caller's.
        const AllowAllocationScope debugLibrary;
#endif
        const auto result = std::format_to_n(buffer.data(), N - 1, format, std::forward<Args>(args)...);
        *result.out = '\0';
        return {buffer.data(), static_cast<std::size_t>(result.out - buffer.data())};
    }

    /**
     * Appends formatted text to a string, as std::format_to does. A string kept and cleared every frame
     * keeps its capacity, so text rebuilt every frame stops allocating once the string has grown:
     *
     * @code
     *   _status.clear();
     *   Utils::formatAppend(_status, "Trigger {}: {:.3f}\n", index, value);
     * @endcode
     *
     * @param out The string to append to.
     * @param format The format string, as for std::format.
     * @param args The values to format.
     */
    template <typename... Args>
    void formatAppend(std::string& out, std::format_string<Args...> format, Args&&... args) noexcept {
#if defined(_MSC_VER) && _ITERATOR_DEBUG_LEVEL > 0
        // See formatTo: MSVC's debug library allocates while it formats a floating-point number.
        const AllowAllocationScope debugLibrary;
#endif
        std::format_to(std::back_inserter(out), format, std::forward<Args>(args)...);
    }

    /**
     * @brief Converts any datatype into std::string.
     *        Datatype must support << operator.
     * @tparam T
     * @param value - will be converted into std::string.
     * @return Converted value as std::string.
     */
    template <Core::OutputStreamable T>
    [[nodiscard]] static inline std::string toString(T value) noexcept {
        std::stringstream ss;
        ss << value;

        return ss.str();
    }

    /**
     * @brief Converts std::string into any datatype.
     *        Datatype must support >> operator and be default-initializable.
     * @tparam T
     * @param str - std::string that will be converted into datatype T.
     * @return Variable of datatype T.
     */
    template <typename T>
        requires std::default_initializable<T> && Core::InputStreamable<T>
    static inline T parseString(const std::string& str) noexcept {
        T result;
        std::istringstream(str) >> result;

        return result;
    }

    /**
     * @brief Converts std::string to lower case.
     * @param str - std::string that needs to be converted.
     * @return Lower case input std::string.
     */
    [[nodiscard]] static inline std::string toLower(const std::string& str) noexcept {
        auto result = str;
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) -> unsigned char {
            return static_cast<unsigned char>(std::tolower(c));
        });

        return result;
    }

    /**
     * @brief Converts std::string to upper case.
     * @param str - std::string that needs to be converted.
     * @return Upper case input std::string.
     */
    [[nodiscard]] static inline std::string toUpper(const std::string& str) noexcept {
        auto result = str;
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) -> unsigned char {
            return static_cast<unsigned char>(std::toupper(c));
        });

        return result;
    }

    /**
     * @brief Converts the first character of a string to uppercase letter and lowercases all other
     * characters, if any.
     * @param str - input string to be capitalized.
     * @return A string with the first letter capitalized and all other characters lowercased. It
     * doesn't modify the input string.
     */
    [[nodiscard]] static inline std::string capitalize(const std::string& str) noexcept {
        auto result = str;
        if (!result.empty()) {
            result.front() = static_cast<char>(std::toupper(result.front()));
        }

        return result;
    }

    /**
     * @brief Converts only the first character of a string to uppercase letter, all other characters
     * stay unchanged.
     * @param str - input string to be modified.
     * @return A string with the first letter capitalized. All other characters stay unchanged. It
     * doesn't modify the input string.
     */
    [[nodiscard]] static inline std::string capitalizeFirstChar(const std::string& str) noexcept {
        auto result = toLower(str);
        if (!result.empty()) {
            result.front() = static_cast<char>(std::toupper(result.front()));
        }

        return result;
    }

    /**
     * @brief Checks if input std::string str contains specified substring.
     * @param str - std::string to be checked.
     * @param substring - searched substring.
     * @return True if substring was found in str, false otherwise.
     */
    [[nodiscard]] static inline bool contains(const std::string& str, const std::string& substring) noexcept {
        return str.find(substring) != std::string::npos;
    }

    /**
     * @brief Checks if input std::string str contains specified character.
     * @param str - std::string to be checked.
     * @param character - searched character.
     * @return True if character was found in str, false otherwise.
     */
    [[nodiscard]] static inline bool contains(const std::string& str, const char character) noexcept {
        return contains(str, std::string(1, character));
    }

    /**
     * @brief Compares two std::strings ignoring their case (lower/upper).
     * @param str1 - std::string to compare
     * @param str2 - std::string to compare
     * @return True if str1 and str2 are equal, false otherwise.
     */
    [[nodiscard]] static inline bool compareNoCase(std::string_view str1, std::string_view str2) noexcept {
        // Compares character by character, so it does not allocate: themes look images up by name
        // every frame.
        return std::ranges::equal(str1, str2, [](unsigned char a, unsigned char b) {
            return std::tolower(a) == std::tolower(b);
        });
    }

    /**
     * @brief Trims (in-place) white spaces from the left side of std::string.
     * @param str - input std::string to remove white spaces from.
     */
    static inline void trimLeft(std::string& str) noexcept {
        str.erase(str.begin(), std::find_if(str.begin(), str.end(), [](int ch) {
                      return !std::isspace(ch);
                  }));
    }

    /**
     * @brief Trims (in-place) white spaces from the right side of std::string.
     * @param str - input std::string to remove white spaces from.
     */
    static inline void trimRight(std::string& str) noexcept {
        str.erase(std::find_if(str.rbegin(), str.rend(),
                               [](int ch) {
                                   return !std::isspace(ch);
                               })
                      .base(),
                  str.end());
    }

    /**
     * @brief Trims (in-place) white spaces from the both sides of std::string.
     * @param str - input std::string to remove white spaces from.
     */
    static inline void trim(std::string& str) noexcept {
        trimLeft(str);
        trimRight(str);
    }

    /**
     * @brief Trims white spaces from the left side of std::string.
     * @param str - input std::string to remove white spaces from.
     * @return Copy of input str with trimmed white spaces.
     */
    [[nodiscard]] static inline std::string trimLeftCopy(std::string str) noexcept {
        trimLeft(str);
        return str;
    }

    /**
     * @brief Trims white spaces from the right side of std::string.
     * @param str - input std::string to remove white spaces from.
     * @return Copy of input str with trimmed white spaces.
     */
    [[nodiscard]] static inline std::string trimRightCopy(std::string str) noexcept {
        trimRight(str);
        return str;
    }

    /**
     * @brief Trims white spaces from the both sides of std::string.
     * @param str - input std::string to remove white spaces from.
     * @return Copy of input str with trimmed white spaces.
     */
    [[nodiscard]] static inline std::string trimCcopy(std::string str) noexcept {
        trim(str);
        return str;
    }

    /**
     * @brief Replaces (in-place) the first occurrence of target with replacement.
     * @param str - input std::string that will be modified.
     * @param target - substring that will be replaced with replacement.
     * @param replacement - substring that will replace target.
     * @return True if replacement was successfull, false otherwise.
     */
    [[nodiscard]] static inline bool replaceFirst(std::string& str, const std::string& target,
                                                  const std::string& replacement) noexcept {
        const size_t start_pos = str.find(target);
        if (start_pos == std::string::npos) {
            return false;
        }

        str.replace(start_pos, target.length(), replacement);
        return true;
    }

    /**
     * @brief Replaces (in-place) last occurrence of target with replacement.
     * @param str - input std::string that will be modified.
     * @param target - substring that will be replaced with replacement.
     * @param replacement - substring that will replace target.
     * @return True if replacement was successfull, false otherwise.
     */
    [[nodiscard]] static inline bool replaceLast(std::string& str, const std::string& target,
                                                 const std::string& replacement) noexcept {
        size_t start_pos = str.rfind(target);
        if (start_pos == std::string::npos) {
            return false;
        }

        str.replace(start_pos, target.length(), replacement);
        return true;
    }

    /**
     * @brief Replaces (in-place) all occurrences of target with replacement.
     * @param str - input std::string that will be modified.
     * @param target - substring that will be replaced with replacement.
     * @param replacement - substring that will replace target.
     * @return True if replacement was successfull, false otherwise.
     */
    [[nodiscard]] static inline bool replaceAll(std::string& str, const std::string& target,
                                                const std::string& replacement) noexcept {
        if (target.empty()) {
            return false;
        }

        size_t start_pos = 0;
        const bool found_substring = str.find(target, start_pos) != std::string::npos;

        while ((start_pos = str.find(target, start_pos)) != std::string::npos) {
            str.replace(start_pos, target.length(), replacement);
            start_pos += replacement.length();
        }

        return found_substring;
    }

    /**
     * @brief Checks if std::string str ends with specified suffix.
     * @param str - input std::string that will be checked.
     * @param suffix - searched suffix in str.
     * @return True if suffix was found, false otherwise.
     */
    [[nodiscard]] static inline bool endsWith(const std::string& str, const std::string& suffix) noexcept {
        const auto suffix_start = str.size() - suffix.size();
        const auto result = str.find(suffix, suffix_start);
        return (result == suffix_start) && (result != std::string::npos);
    }

    /**
     * @brief Checks if std::string str ends with specified suffix.
     * @param str - input std::string that will be checked.
     * @param suffix - searched suffix in str.
     * @return True if suffix was found, false otherwise.
     */
    [[nodiscard]] static inline bool endsWithIgnoreCase(const std::string& str, const std::string& suffix) noexcept {
        const auto suffix_start = str.size() - suffix.size();
        const auto result = toLower(str).find(toLower(suffix), suffix_start);
        return (result == suffix_start) && (result != std::string::npos);
    }

    /**
     * @brief Checks if std::string str ends with specified character.
     * @param str - input std::string that will be checked.
     * @param suffix - searched character in str.
     * @return True if ends with character, false otherwise.
     */
    [[nodiscard]] static inline bool endsWith(const std::string& str, const char suffix) noexcept {
        return !str.empty() && (str.back() == suffix);
    }

    /**
     * @brief Checks if std::string str starts with specified prefix.
     * @param str - input std::string that will be checked.
     * @param prefix - searched prefix in str.
     * @return True if prefix was found, false otherwise.
     */
    [[nodiscard]] static inline bool startsWith(const std::string& str, const std::string& prefix) noexcept {
        return str.rfind(prefix, 0) == 0;
    }

    /**
     * @brief Checks if std::string str starts with specified character.
     * @param str - input std::string that will be checked.
     * @param prefix - searched character in str.
     * @return True if starts with character, false otherwise.
     */
    [[nodiscard]] static inline bool startsWith(const std::string& str, const char prefix) noexcept {
        return !str.empty() && (str.front() == prefix);
    }

    /**
     * @brief Splits input std::string str according to input delim.
     * @param str - std::string that will be splitted.
     * @param delim - the delimiter.
     * @return std::vector<std::string> that contains all splitted tokens.
     */
    [[nodiscard]] static inline std::vector<std::string> split(const std::string& str, const char delim) noexcept {
        std::vector<std::string> tokens;
        std::stringstream ss(str);

        std::string token;
        while (std::getline(ss, token, delim)) {
            tokens.push_back(token);
        }

        // Match semantics of split(str,str)
        if (str.empty() || endsWith(str, delim)) {
            tokens.emplace_back();
        }

        return tokens;
    }

    /**
     * @brief Splits input std::string str according to input std::string delim.
     * @param str - std::string that will be split.
     * @param delim - the delimiter.
     * @return std::vector<std::string> that contains all splitted tokens.
     */
    [[nodiscard]] static inline std::vector<std::string> split(const std::string& str,
                                                               const std::string& delim) noexcept {
        size_t pos_start = 0, pos_end, delim_len = delim.length();
        std::string token;
        std::vector<std::string> tokens;

        while ((pos_end = str.find(delim, pos_start)) != std::string::npos) {
            token = str.substr(pos_start, pos_end - pos_start);
            pos_start = pos_end + delim_len;
            tokens.push_back(token);
        }

        tokens.push_back(str.substr(pos_start));
        return tokens;
    }

    /**
     * @brief Splits input string using regex as a delimiter.
     * @param src - std::string that will be split.
     * @param rgx_str - the set of delimiter characters.
     * @return vector of resulting tokens.
     */
    [[nodiscard]] static inline std::vector<std::string> regexSplit(const std::string& src,
                                                                    const std::string& rgx_str) noexcept {
        std::vector<std::string> elems;
        const std::regex rgx(rgx_str);
        std::sregex_token_iterator iter(src.begin(), src.end(), rgx, -1);
        std::sregex_token_iterator end;
        while (iter != end) {
            elems.push_back(*iter);
            ++iter;
        }
        return elems;
    }

    /**
     * @brief Splits input string using regex as a delimiter.
     * @param src - std::string that will be split.
     * @param dest - map of matched delimiter and those being splitted.
     * @param rgx_str - the set of delimiter characters.
     * @return True if the parsing is successfully done.
     */
    [[nodiscard]] static inline std::map<std::string, std::string> regexSplitMap(const std::string& src,
                                                                                 const std::string& rgx_str) noexcept {
        std::map<std::string, std::string> dest;
        std::string tstr = src + " ";
        std::regex rgx(rgx_str);
        std::sregex_token_iterator niter(tstr.begin(), tstr.end(), rgx);
        std::sregex_token_iterator viter(tstr.begin(), tstr.end(), rgx, -1);
        std::sregex_token_iterator end;
        ++viter;
        while (niter != end) {
            dest[*niter] = *viter;
            ++niter;
            ++viter;
        }

        return dest;
    }

    /**
     * @brief Splits input string using any delimiter in the given set.
     * @param str - std::string that will be split.
     * @param delims - the set of delimiter characters.
     * @return vector of resulting tokens.
     */
    [[nodiscard]] static inline std::vector<std::string> splitAny(const std::string& str,
                                                                  const std::string& delims) noexcept {
        std::string token;
        std::vector<std::string> tokens;

        size_t pos_start = 0;
        for (size_t pos_end = 0; pos_end < str.length(); ++pos_end) {
            if (contains(delims, str[pos_end])) {
                token = str.substr(pos_start, pos_end - pos_start);
                tokens.push_back(token);
                pos_start = pos_end + 1;
            }
        }

        tokens.push_back(str.substr(pos_start));
        return tokens;
    }

    /**
     * @brief Joins all elements of a container of arbitrary datatypes
     *        into one std::string with delimiter delim.
     * @tparam Container - container type.
     * @param tokens - container of tokens.
     * @param delim - the delimiter.
     * @return std::string with joined elements of container tokens with delimiter delim.
     */
    template <std::ranges::input_range Container>
        requires Core::OutputStreamable<std::ranges::range_value_t<Container>>
    static inline std::string join(const Container& tokens, const std::string& delim) noexcept {
        std::ostringstream result;
        for (auto it = tokens.begin(); it != tokens.end(); ++it) {
            if (it != tokens.begin()) {
                result << delim;
            }

            result << *it;
        }

        return result.str();
    }

    /**
     * @brief Inplace removal of all empty strings in a container of strings
     * @tparam Container - container type.
     * @param tokens - container of strings.
     */
    template <template <typename, typename...> typename Container, typename... Args>
    static inline void dropEmpty(Container<std::string, Args...>& tokens) noexcept {
        std::erase_if(tokens, [](auto& s) {
            return s.empty();
        });
    }

    /**
     * @brief Inplace removal of all empty strings in a container of strings
     * @tparam container - container type.
     * @param tokens - container of strings.
     * @return container of non-empty tokens.
     */
    template <template <typename, typename...> typename Container, typename... Args>
    [[nodiscard]] static inline Container<std::string> dropEmptyCopy(Container<std::string, Args...> tokens) noexcept {
        dropEmpty(tokens);
        return tokens;
    }

    /**
     * @brief Inplace removal of all duplicate strings in a vector<string> where order is not to be
     * maintained Taken from: C++ Primer V5
     * @tparam T - arbitrary datatype.
     * @param tokens - vector of strings.
     * @return vector of non-duplicate tokens.
     */
    template <std::totally_ordered T>
    static inline void dropDuplicate(std::vector<T>& tokens) noexcept {
        std::sort(tokens.begin(), tokens.end());
        auto end_unique = std::unique(tokens.begin(), tokens.end());
        tokens.erase(end_unique, tokens.end());
    }

    /**
     * @brief Removal of all duplicate strings in a vector<string> where order is not to be maintained
     *        Taken from: C++ Primer V5
     * @tparam T - arbitrary datatype.
     * @param tokens - vector of strings.
     * @return vector of non-duplicate tokens.
     */
    template <std::totally_ordered T>
    [[nodiscard]] static inline std::vector<T> dropDuplicateCopy(std::vector<T> tokens) noexcept {
        std::sort(tokens.begin(), tokens.end());
        auto end_unique = std::unique(tokens.begin(), tokens.end());
        tokens.erase(end_unique, tokens.end());
        return tokens;
    }

    /**
     * @brief Creates new std::string with repeated n times substring str.
     * @param str - substring that needs to be repeated.
     * @param n - number of iterations.
     * @return std::string with repeated substring str.
     */
    [[nodiscard]] static inline std::string repeat(const std::string& str, unsigned n) noexcept {
        std::string result;

        for (unsigned i = 0; i < n; ++i) {
            result += str;
        }

        return result;
    }

    /**
     * @brief Creates new std::string with repeated n times char c.
     * @param c - char that needs to be repeated.
     * @param n - number of iterations.
     * @return std::string with repeated char c.
     */
    [[nodiscard]] static inline std::string repeat(char c, unsigned n) noexcept {
        return std::string(n, c);
    }

    /**
     * @brief Checks if input std::string str matches specified reular expression regex.
     * @param str - std::string to be checked.
     * @param regex - the std::regex regular expression.
     * @return True if regex matches str, false otherwise.
     */
    [[nodiscard]] static inline bool matches(const std::string& str, const std::regex& regex) noexcept {
        return std::regex_match(str, regex);
    }

    /**
     * @brief Sort input std::vector<std::string> strs in ascending order.
     * @param strs - std::vector<std::string> to be checked.
     */
    template <std::totally_ordered T>
    static inline void sortAscending(std::vector<T>& strs) noexcept {
        std::sort(strs.begin(), strs.end());
    }

    /**
     * @brief Sorted input std::vector<std::string> strs in descending order.
     * @param strs - std::vector<std::string> to be checked.
     */
    template <std::totally_ordered T>
    static inline void sortDescending(std::vector<T>& strs) noexcept {
        std::sort(strs.begin(), strs.end(), std::greater<T>());
    }

    /**
     * @brief Reverse input container strs.
     * @param strs - container to be checked.
     */
    template <std::ranges::bidirectional_range Container>
    static inline void reverseInplace(Container& strs) noexcept {
        std::reverse(strs.begin(), strs.end());
    }

    /**
     * @brief Reverse input container strs.
     * @param strs - container to be checked.
     */
    template <std::ranges::bidirectional_range Container>
    [[nodiscard]] static inline Container reverseCopy(Container strs) noexcept {
        std::reverse(strs.begin(), strs.end());
        return strs;
    }
}  // namespace OnePlay::Utils

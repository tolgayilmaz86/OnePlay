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
#include <oneplay/framework/Stream.h>
#include <oneplay/math/Matrix.h>
#include <oneplay/math/Quaternion.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/utils/VariantUtils.h>

#include <concepts>
#include <optional>
#include <string>
#include <variant>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Utils::Yaml {
    struct Node;
}  // namespace OnePlay::Utils::Yaml

namespace OnePlay::Scenes {

    /**
     * Type-safe variant for property values.
     * Supports all property types with automatic type deduction.
     */
    using PropertyValue = std::variant<std::monostate,  // NONE/uninitialized
                                       std::string,     // STRING
                                       double,          // NUMBER (covers int, float, long, double)
                                       Math::Vector2,   // VECTOR2
                                       Math::Vector3,   // VECTOR3
                                       Math::Vector4,   // VECTOR4
                                       Math::Matrix     // MATRIX
                                       >;

    /**
     * Internal structure containing a single property.
     * Stores both raw string value and optional cached typed value.
     */
    struct Property {
        std::string name;
        std::string value;                                    // Original string value
        mutable PropertyValue cachedValue{std::monostate{}};  // Lazily cached typed value

        /**
         * Constructs a property.
         *
         * @param name The property's name.
         * @param value The property's value, as written in the file.
         */
        Property(const std::string& name, const std::string& value) noexcept : name(name), value(value) {}

        /**
         * Check if the cached value is of a specific type.
         */
        template <Utils::AlternativeOf<PropertyValue> T>
        [[nodiscard]] bool holdsType() const noexcept {
            return std::holds_alternative<T>(cachedValue);
        }

        /**
         * Get the cached value if it's the correct type.
         */
        template <Utils::AlternativeOf<PropertyValue> T>
        [[nodiscard]] const T* getIf() const noexcept {
            return std::get_if<T>(&cachedValue);
        }

        /**
         * Cache a typed value.
         */
        template <typename T>
            requires Utils::AlternativeOf<std::remove_cvref_t<T>, PropertyValue>
        void cache(T&& val) const noexcept {
            cachedValue = std::forward<T>(val);
        }

        /**
         * Clear the cached value.
         */
        void clearCache() const noexcept {
            cachedValue = std::monostate{};
        }

        /**
         * Check if a cached value exists.
         */
        [[nodiscard]] bool hasCachedValue() const noexcept {
            return !std::holds_alternative<std::monostate>(cachedValue);
        }
    };

    /** For Properties::get: "#rrggbb", read as a Vector3 color. */
    struct ColorRgb {
        using Value = Math::Vector3;
    };

    /**
     * For Properties::get: a color written as "#rrggbb", "#rrggbbaa", "r, g, b" or "r, g, b, a",
     * read as a Vector4; the alpha is 1 when it is not given.
     */
    struct Color {
        using Value = Math::Vector4;
    };

    /** For Properties::get: "x, y, z, angle" with the angle in degrees, read as a rotation. */
    struct AxisAngle {
        using Value = Math::Quaternion;
    };

    /** For Properties::get: a path to a file that exists, next to the properties file or the working folder. */
    struct FilePath {
        using Value = std::string;
    };

    /** The types Properties::get reads: values, and the tags above for text read another way. */
    template <typename T>
    concept ReadableProperty =
        std::same_as<T, bool> || std::same_as<T, int> || std::same_as<T, long> || std::same_as<T, float> ||
        std::same_as<T, std::string> || std::same_as<T, Math::Vector2> || std::same_as<T, Math::Vector3> ||
        std::same_as<T, Math::Vector4> || std::same_as<T, Math::Matrix> || std::same_as<T, ColorRgb> ||
        std::same_as<T, Color> || std::same_as<T, AxisAngle> || std::same_as<T, FilePath>;

    namespace Detail {
        template <typename T>
        struct PropertyValueOf {
            using type = T;
        };

        template <typename T>
            requires requires { typename T::Value; }
        struct PropertyValueOf<T> {
            using type = typename T::Value;
        };
    }  // namespace Detail

    /** What Properties::get<T> gives: T, or the Value of a tag such as ColorRgb. */
    template <ReadableProperty T>
    using PropertyValueOf = typename Detail::PropertyValueOf<T>::type;

    /**
     * How Properties::getNamespace searches: getNamespace("window", {.byName = true}).
     */
    struct NamespaceSearch {
        bool byName{false};    ///< Compare namespace names, such as "window", instead of their IDs.
        bool recursive{true};  ///< Search nested namespaces too, depth first.
    };

    /**
     * Defines a properties file for loading text files.
     *
     * A properties file has very simple syntax and can contain only namespaces and
     * name/value pairs (the properties of a namespace).
     *
     * A file whose name ends in .yaml or .yml is read as YAML (see Utils::Yaml for the supported
     * part). Its tree is built this way:
     * - `key: value` and `key: [1, 2, 3]` are properties; a list is joined into "1, 2, 3";
     * - `key: { ... }` is a namespace named key; `id:` and `extends:` inside it set its id and
     *   the id of the namespace it inherits from;
     * - `key:` followed by a list of mappings is one namespace named key per item, in order;
     * - `children:` is a list of `- name: { ... }` items, for child namespaces of different names
     *   whose order matters, such as the controls of a flow layout;
     * - `${name}: value` defines a variable, as in the older format.
     *
     * Any other file is read in the older gameplay3d format. tools/convert_to_yaml.py converts it.
     */
    class Properties {
        friend class Framework::Game;

    public:
        /**
         * Data types supported by the properties class.
         */
        enum class Type : std::uint8_t { NONE, STRING, NUMBER, VECTOR2, VECTOR3, VECTOR4, MATRIX };
        using enum Type;

        /**
         * Creates a Properties runtime settings from the specified URL, where the URL is of
         * the format "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>"
         * (and "#<namespace-id>/<namespace-id>/.../<namespace-id>" is optional).
         *
         * @param url The URL to create the properties from.
         *
         * @return The properties; or FileNotFound, InvalidData (a YAML file that does not parse),
         *         NotFound (no namespace at the path after '#') or InvalidArgument (an empty URL).
         *         The details are logged.
         */
        [[nodiscard]] static Core::Result<std::unique_ptr<Properties>> create(const std::string& url) noexcept;

        /**
         * Constructs empty properties.
         *
         * @param key Only Properties and Game (for a missing game config) can make it.
         */
        explicit Properties(Core::FactoryKey<Properties, Framework::Game> /*key*/) noexcept {}

        /**
         * Reads properties from a stream.
         *
         * @param key Only Properties and Game can make it.
         * @param stream The stream to read.
         */
        Properties(Core::FactoryKey<Properties, Framework::Game> key, Framework::Stream* stream) noexcept;

        /**
         * Copies properties and their namespaces.
         *
         * @param key Only Properties and Game can make it.
         * @param copy The properties to copy.
         */
        Properties(Core::FactoryKey<Properties, Framework::Game> /*key*/, const Properties& copy) noexcept
            : Properties(copy) {}

        /**
         * Reads a namespace from the stream, from its beginning.
         *
         * @param key Only Properties and Game can make it.
         * @param stream The stream to read.
         * @param name The namespace's name.
         * @param id The namespace's id.
         * @param parentID The id of the namespace it extends.
         * @param parent The namespace it is in.
         * @param nestingDepth How deep it is nested.
         */
        Properties(Core::FactoryKey<Properties, Framework::Game> key, Framework::Stream* stream,
                   const std::string& name, const std::string& id, const std::string& parentID, Properties* parent,
                   int nestingDepth) noexcept;

        /**
         * Destructor.
         */
        ~Properties();

        /**
         * Get the name of the next property.
         *
         * If a valid next property is returned, the value of the property can be
         * retrieved using any of the get methods in this class, passing nullptr for
         // the property name.
         *
         * @return The name of the next property, or nullptr if there are no properties remaining.
         */
        [[nodiscard]] Property* getNextProperty() noexcept;

        /**
         * Get the next namespace.
         */
        [[nodiscard]] Properties* getNextNamespace() noexcept;

        /**
         * Rewind the getNextProperty() and getNextNamespace() iterators
         * to the beginning of the file.
         */
        void rewind() noexcept;

        /**
         * Get a specific namespace by ID or name. This method will optionally
         * perform a depth-first search on all namespaces and inner namespaces
         * within this Property.
         *
         * @param id The ID or name of the namespace to find.
         * @param search Whether to compare names instead of IDs, and to search nested namespaces.
         *
         * @return A properties object with the given ID or name.
         */
        [[nodiscard]] Properties* getNamespace(const std::string& id, NamespaceSearch search = {}) const noexcept;

        /**
         * Get the name of this Property's namespace.
         *
         * @return The name of this Property's namespace.
         */
        const std::string& getNamespace() const noexcept {
            return _namespace;
        }

        /**
         * Get the ID of this Property's namespace. The ID should be a unique identifier,
         * but its uniqueness is not enforced.
         *
         * @return The ID of this Property's namespace.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Check if a property with the given name is specified in this Properties object.
         *
         * @param name The name of the property to query.
         *
         * @return True if the property exists, false otherwise.
         */
        [[nodiscard]] bool exists(std::string_view name) const noexcept;

        /**
         * Returns the type of a property.
         *
         * @param name The name of the property to interpret, or nullptr to return the current property's type.
         *
         * @return The type of the property.
         */
        [[nodiscard]] Type getType(std::string_view name = {}) const noexcept;

        /**
         * Get the value of the given property as a string. This can always be retrieved,
         * whatever the intended type of the property.
         *
         * @param name The name of the property to interpret, or empty to return the current property's value.
         * @param defaultValue The default value to return if the specified property does not exist.
         *
         * @return The value of the given property as a string, or defaultValue if no property with that name exists.
         *         The text lives in these properties (or is defaultValue): it is valid until they
         *         change or go, so copy it into a std::string to keep it.
         */
        [[nodiscard]] std::string_view getString(std::string_view name = {},
                                                 std::string_view defaultValue = {}) const noexcept;

        /**
         * Sets the value of the property with the specified name.
         *
         * If there is no property in this namespace with the current name,
         * one is added. Otherwise, the value of the first property with the
         * specified name is updated.
         *
         * If name is nullptr, the value current property (see getNextProperty) is
         * set, unless there is no current property, in which case false
         * is returned.
         *
         * @param name The name of the property to set.
         * @param value The property value.
         *
         * @return True if the property was set, false otherwise.
         */
        [[nodiscard]] bool setString(std::string_view name, std::string_view value) noexcept;

        /**
         * Reads a property as a T, or nothing if it is missing or cannot be read as a T:
         *
         *     const Vector3 gravity = properties->get<Vector3>("gravity").value_or(kDefaultGravity);
         *     if (auto color = properties->get<Color>("textColor"))
         *         setTextColor(*color);
         *
         * A value that is there but malformed is logged. T is one of the ReadableProperty types; any
         * other does not compile.
         *
         * @tparam T The type: bool ("true" or "false"), int, long, float, std::string, Vector2,
         * Vector3, Vector4 ("1, 2, 3"), Matrix (16 numbers), ColorRgb, Color, AxisAngle or FilePath.
         * @param name The name of the property, or empty to read the current property (see getNextProperty).
         * @return The value, or std::nullopt.
         */
        template <ReadableProperty T>
        [[nodiscard]] std::optional<PropertyValueOf<T>> get(std::string_view name) const noexcept;

        /**
         * Interpret the value of the given property as a boolean.
         *
         * @param name The name of the property to interpret, or nullptr to return the current
         * property's value.
         * @param defaultValue the default value to return if the specified property does not exist
         * within the properties file.
         *
         * @return true if the property exists and its value is "true", otherwise false.
         */
        [[nodiscard]] bool getBool(std::string_view name = {}, bool defaultValue = false) const noexcept;

        /**
         * Interpret the value of the given property as an integer.
         * If the property does not exist, zero will be returned.
         * If the property exists but could not be scanned, an error will be logged and zero will be returned.
         *
         * @param name The name of the property to interpret, or nullptr to return the current property's value.
         *
         * @return The value of the given property interpreted as an integer.
         *   Zero if the property does not exist or could not be scanned.
         */
        [[nodiscard]] int getInt(std::string_view name = {}) const noexcept;

        /**
         * Interpret the value of the given property as a floating-point number.
         * If the property does not exist, zero will be returned.
         * If the property exists but could not be scanned, an error will be logged and zero will be returned.
         *
         * @param name The name of the property to interpret, or nullptr to return the current property's value.
         *
         * @return The value of the given property interpreted as a float.
         *   Zero if the property does not exist or could not be scanned.
         */
        [[nodiscard]] float getFloat(std::string_view name = {}) const noexcept;

        /**
         * Interpret the value of the given property as a long integer.
         * If the property does not exist, zero will be returned.
         * If the property exists but could not be scanned, an error will be logged and zero will be returned.
         *
         * @param name The name of the property to interpret, or nullptr to return the current property's value.
         *
         * @return The value of the given property interpreted as a long.
         *   Zero if the property does not exist or could not be scanned.
         */
        [[nodiscard]] long getLong(std::string_view name = {}) const noexcept;

        /**
         * Returns the value of a variable that is set in this Properties object.
         *
         * Variables take on the format ${name} and are inherited from parent Property objects.
         *
         * @param name Name of the variable to get.
         * @param defaultValue Value to return if the variable is not found.
         *
         * @return The value of the specified variable, or defaultValue if not found.
         *         Returned by value for the same reason as getString.
         */
        [[nodiscard]] std::string_view getVariable(std::string_view name,
                                                   std::string_view defaultValue = {}) const noexcept;

        /**
         * Sets the value of the specified variable.
         *
         * @param name Name of the variable to set.
         * @param value The value to set.
         */
        void setVariable(const std::string& name, const std::string& value) noexcept;

        /**
         * Attempts to parse the specified string as a Vector2 value.
         *
         * On error, false is returned and the output is set to all zero values.
         *
         * @param str The string to parse.
         * @param out The value to populate if successful.
         *
         * @return True if a valid Vector2 was parsed, false otherwise.
         */
        [[nodiscard]] static bool parseVector2(const std::string& str, Math::Vector2* out) noexcept;

        /**
         * Attempts to parse the specified string as a Vector3 value.
         *
         * On error, false is returned and the output is set to all zero values.
         *
         * @param str The string to parse.
         * @param out The value to populate if successful.
         *
         * @return True if a valid Vector3 was parsed, false otherwise.
         */
        [[nodiscard]] static bool parseVector3(const std::string& str, Math::Vector3* out) noexcept;

        /**
         * Attempts to parse the specified string as a Vector4 value.
         *
         * On error, false is returned and the output is set to all zero values.
         *
         * @param str The string to parse.
         * @param out The value to populate if successful.
         *
         * @return True if a valid Vector4 was parsed, false otherwise.
         */
        [[nodiscard]] static bool parseVector4(const std::string& str, Math::Vector4* out) noexcept;

        /**
         * Attempts to parse the specified string as an axis-angle value.
         *
         * The specified string is expected to contain four comma-separated
         * values, where the first three values represents the axis and the
         * fourth value represents the angle, in degrees.
         *
         * On error, false is returned and the output is set to all zero values.
         *
         * @param str The string to parse.
         * @param out A Quaternion populated with the orientation of the axis-angle, if successful.
         *
         * @return True if a valid axis-angle was parsed, false otherwise.
         */
        [[nodiscard]] static bool parseAxisAngle(const std::string& str, Math::Quaternion* out) noexcept;

        /**
         * Atempts to parse the specified string as an RGB color value.
         *
         * @param str The string to parse.
         * @param out The value to populate if successful.
         *
         * @return True if a valid RGB color was parsed, false otherwise.
         */
        [[nodiscard]] static bool parseColor(const std::string& str, Math::Vector3* out) noexcept;

        /**
         * Atempts to parse the specified string as an RGBA color value.
         *
         * @param str The string to parse.
         * @param out The value to populate if successful.
         *
         * @return True if a valid RGBA color was parsed, false otherwise.
         */
        [[nodiscard]] static bool parseColor(const std::string& str, Math::Vector4* out) noexcept;

        /**
         * Adds a property to this namespace.
         *
         * @param name The property's name.
         * @param value The property's value.
         */
        void addProperty(const std::string& name, const std::string& value) noexcept {
            _properties.emplace_back(Property(name, value));
        }

        /**
         * Reads a nested namespace from a stream and adds it to this namespace.
         *
         * @param stream The stream, positioned after the namespace's opening line.
         * @param name The namespace's name.
         * @param id The namespace's ID; empty if it has none.
         * @param parentID The ID of the namespace it inherits from; empty if none.
         * @param parent This namespace.
         * @param nestingDepth How deep the new namespace is nested.
         */
        void addNamespace(Framework::Stream* stream, const std::string& name, const std::string& id,
                          const std::string& parentID, Properties* parent, int nestingDepth) noexcept;

    private:
        /** Returns the path of the file a property names, if the file exists; see FilePath. */
        [[nodiscard]] std::optional<std::string> findPath(std::string_view name) const noexcept;

        /**
         * Copy constructor.
         */
        Properties(const Properties& copy) noexcept;

        // Adds a copy of a namespace to this one, which becomes its parent.
        void addCopy(const Properties& ns) noexcept;

        void readProperties(Framework::Stream* stream) noexcept;

        /**
         * Reads a parsed YAML mapping into this namespace. Scalars and lists of scalars become
         * properties; mappings, lists of mappings and `children` items become child namespaces; `id`
         * and `extends` set this namespace's id and parent id.
         *
         * @param mapping The mapping to read.
         * @param fileName The file it came from; used only in error messages.
         *
         * @return False if the mapping does not have the shape a Properties tree needs. The reason
         *         is logged.
         */
        [[nodiscard]] bool readYaml(const Utils::Yaml::Node& mapping, const std::string& fileName) noexcept;

        // Reads one 'key: value' entry of a mapping; false (the error is logged) when it is invalid.
        [[nodiscard]] bool readYamlEntry(const std::string& key, const Utils::Yaml::Node& value,
                                         const std::string& fileName) noexcept;

        // Reads the '- name: {...}' items of a 'children' list as namespaces.
        [[nodiscard]] bool readYamlChildren(const Utils::Yaml::Node& children, const std::string& fileName) noexcept;

        // Reads a list: of values, as one property, or of mappings, as namespaces of the same name.
        [[nodiscard]] bool readYamlList(const std::string& key, const Utils::Yaml::Node& list,
                                        const std::string& fileName) noexcept;

        /**
         * Adds a child namespace read from YAML.
         *
         * @param name The namespace name (the YAML key).
         * @param body The namespace's mapping, or an empty scalar for an empty namespace.
         * @param fileName The file it came from; used only in error messages.
         *
         * @return False if the body is not a mapping, or readYaml fails on it.
         */
        [[nodiscard]] bool addYamlNamespace(const std::string& name, const Utils::Yaml::Node& body,
                                            const std::string& fileName) noexcept;

        void setDirectoryPath(const std::string* path) noexcept;

        void setDirectoryPath(const std::string& path) noexcept {
            _dirPath = path;
        }

        [[nodiscard]] std::unique_ptr<Properties> clone() noexcept;

        void mergeWith(Properties* overrides) noexcept;

        // Called after create(); copies info from parents into derived namespaces.
        void resolveInheritance(const std::string& id = kEmptyString) noexcept;

        // Whether this namespace, or one inside it, is inheriting now (see resolveInheritance).
        [[nodiscard]] bool isInheriting() const noexcept;

        // Whether this namespace is inside another one, at any depth.
        [[nodiscard]] bool isInside(const Properties& other) const noexcept;

        [[nodiscard]] Property* findVariableInHierarchy(std::string_view name) noexcept;

        /**
         * Find a property by name.
         * @param name The property name to find.
         * @return Pointer to the property, or nullptr if not found.
         */
        [[nodiscard]] const Property* findProperty(std::string_view name) const noexcept;

        /**
         * Find a property by name (mutable version for caching).
         * @param name The property name to find.
         * @return Pointer to the property, or nullptr if not found.
         */
        [[nodiscard]] Property* findProperty(std::string_view name) noexcept;

        /**
         * Reads the property that getString(name) reads, parsed with parse, and caches the result on
         * the property.
         *
         * @param name The property name, or empty for the current property (see getNextProperty).
         * @param parse Parses the property's text into a T.
         *
         * @return The parsed value, or nothing if there is no such property or its text does not parse.
         */
        template <typename T>
        [[nodiscard]] std::optional<T> getParsedValue(std::string_view name,
                                                      bool (*parse)(const std::string&, T*) noexcept) const noexcept;

        std::string _namespace{};
        std::string _id{};
        std::string _parentID{};
        std::list<Property> _properties;
        std::list<Property>::iterator _propertiesItr;
        std::vector<std::unique_ptr<Properties>> _namespaces;
        std::vector<std::unique_ptr<Properties>>::const_iterator _namespacesItr;
        std::vector<Property> _variables;
        std::string _dirPath{};
        bool _visited{false};
        Properties* _parent{nullptr};

    public:
        std::unordered_map<std::string, std::string> _resolvedVariableMap{};
    };

}  // namespace OnePlay::Scenes

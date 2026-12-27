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
#include <oneplay/math/Quaternion.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/utils/AllocationStats.h>
#include <oneplay/utils/YamlReader.h>

#include <cerrno>
#include <charconv>
#include <span>
#include <string_view>
#include <system_error>

namespace {
    LOG_DECLARE_MODULE(Properties);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace {

    /**
     * Keys with a fixed meaning in YAML files: a namespace's id, the namespace it inherits from, and
     * a list of child namespaces whose order matters across different names.
     */
    constexpr std::string_view kYamlIdKey = "id";
    constexpr std::string_view kYamlExtendsKey = "extends";
    constexpr std::string_view kYamlChildrenKey = "children";

    struct NamespaceInfo {
        std::string name{};
        std::string id{};
        std::string parentID{};
        bool hasOpenBrace{false};
        bool hasCloseBrace{false};
    };

    //----------------------------------------------------------------------------
    /**
     * Reads the next character from the stream. Returns EOF if the end of the stream is reached.
     */
    signed char readChar(Stream* stream) noexcept {
        if (stream->eof())
            return EOF;
        signed char c;
        if (stream->read(&c, 1, 1) != 1)
            return EOF;
        return c;
    };

    //----------------------------------------------------------------------------
    bool isCommentLine(const std::string& line) noexcept {
        return line.size() >= 2 && line.substr(0, 2) == "//";
    };

    //----------------------------------------------------------------------------
    static bool isVariable(std::string_view str, std::string_view& outName) noexcept {
        // Check if the string matches the variable pattern "${...}"
        if (str.size() > 3 && str.front() == '$' && str[1] == '{' && str.back() == '}') {
            // Extract the variable name (excluding "${" and "}")
            outName = str.substr(2, str.size() - 3);
            return true;
        }

        return false;
    };

    //----------------------------------------------------------------------------
    static std::string getVariableName(const std::string& str) noexcept {
        // Check if the string matches the variable pattern "${...}"
        if (str.size() > 3 && str.front() == '$' && str[1] == '{' && str.back() == '}') {
            // Extract the variable name (excluding "${" and "}")
            return std::string(str.substr(2, str.size() - 3));
        }

        return str;
    };

    //----------------------------------------------------------------------------
    bool containsEquals(const std::string& line) noexcept {
        return line.find('=') != std::string::npos;
    };

    //----------------------------------------------------------------------------
    std::string& trimWhiteSpace(std::string& str) noexcept {
        auto start = str.find_first_not_of(" \t\n\r");
        auto end = str.find_last_not_of(" \t\n\r");
        return str = (start == std::string::npos) ? "" : str.substr(start, end - start + 1);
    };

    //----------------------------------------------------------------------------
    std::optional<NamespaceInfo> parseNamespaceTokens(std::string& line, const std::string& trimmedLine) noexcept {
        NamespaceInfo info;
        info.hasOpenBrace = line.find('{') != std::string::npos;
        info.hasCloseBrace = line.find('}') != std::string::npos;
        const bool hasInheritance = line.find(':') != std::string::npos;

        // Create a copy of the line to work with since we need to preserve the original
        std::string workingLine = line;

        // Helper lambda to split string by delimiters and return the next token
        auto getNextToken = [](std::string& str, const std::string& delimiters) -> std::string {
            if (str.empty())
                return "";

            size_t start = str.find_first_not_of(delimiters);
            if (start == std::string::npos) {
                str.clear();
                return "";
            }

            size_t end = str.find_first_of(delimiters, start);
            std::string token = str.substr(start, end - start);

            if (end == std::string::npos) {
                str.clear();
            } else {
                str = str.substr(end);
            }

            return token;
        };

        // Parse name - split by whitespace and '{'
        std::string nameToken = getNextToken(workingLine, " \t\n{");
        if (nameToken.empty()) {
            Log::Error("Error parsing properties file: failed to determine a valid token for line '{}'.", line);
            return std::nullopt;
        }
        info.name = trimWhiteSpace(nameToken);

        // Parse ID - split by ':' and '{'
        std::string idToken = getNextToken(workingLine, ":{");
        if (!idToken.empty())
            info.id = trimWhiteSpace(idToken);

        // Parse parent ID if inheritance is specified
        if (hasInheritance) {
            std::string parentToken = getNextToken(workingLine, "{");
            if (!parentToken.empty()) {
                parentToken = parentToken.substr(parentToken.find(":") + 1);  // ensure we start with ':'
                info.parentID = trimWhiteSpace(parentToken);                  // omit leading ':' inheritance character
            }
        }

        return info;
    }

    //----------------------------------------------------------------------------
    std::optional<std::pair<std::string, std::string>> parsePropertyTokens(std::string& line) noexcept {
        // Find the first '=' character
        size_t equalsPos = line.find('=');
        if (equalsPos == std::string::npos) {
            Log::Error("Error parsing properties file: attribute without name.");
            return std::nullopt;
        }

        // Extract name (everything before '=')
        std::string name = line.substr(0, equalsPos);

        // Extract value (everything after '=')
        std::string value;
        if (equalsPos + 1 <= line.length()) {
            value = line.substr(equalsPos + 1);
        } else {
            // No value after '=' - this is an error
            Log::Error("Error parsing properties file: attribute with name ('{}') but no value.", name);
            return std::nullopt;
        }

        return std::make_pair(trimWhiteSpace(name), trimWhiteSpace(value));
    }

    //----------------------------------------------------------------------------
    /**
     * Adds `name = value` to a namespace. A name written as ${name} defines a variable instead; both
     * the old reader and the YAML reader go through here, so variables behave the same in both.
     */
    void addPropertyOrVariable(Properties* properties, const std::string& name, const std::string& value) noexcept {
        std::string_view variable;

        // first resolve value variable
        if (isVariable(value, variable)) {
            auto itr = properties->_resolvedVariableMap.find(value);
            if (itr != properties->_resolvedVariableMap.end()) {
                // Found a variable reference, replace value
                const auto& normalizedName = getVariableName(name);
                properties->setVariable(normalizedName, itr->second);

                if (isVariable(name, variable))
                    properties->_resolvedVariableMap.insert({name, itr->second});
                return;
            }
        }

        if (isVariable(name, variable)) {
            // Check if this variable assigned as another variable
            // e.g.: ${normalColor} = #ffffffff
            //       ${focusColor} = ${normalColor}
            //	In this case we want to resolve the value of ${normalColor} first
            properties->_resolvedVariableMap.insert({name, value});
            properties->setVariable(std::string(variable), value);
        } else {
            properties->addProperty(name, value);
        }
    }

    //----------------------------------------------------------------------------
    /**
     * Tells whether a file is read as YAML rather than in the older Properties text format.
     */
    bool isYamlFile(const std::string& path) noexcept {
        return path.ends_with(".yaml") || path.ends_with(".yml");
    }

    /// @brief Class responsible for parsing properties from a stream into a Properties object.
    class PropertiesParser {
    public:
        PropertiesParser(Stream* stream, Properties* properties, int nestingDepth = 0) noexcept
            : m_stream(stream)
            , m_properties(properties)
            , m_nestingDepth(nestingDepth) {}

        void parse() noexcept {
            char line[_kLineBufferSize];

            while (!m_stream->eof()) {
                skipWhiteSpace(m_stream);

                if (m_stream->eof())
                    break;

                const auto lineResult = m_stream->readLine(line, _kLineBufferSize);
                if (!lineResult) {
                    Log::Error("Error reading line from file.");
                    return;
                }

                // If we're parsing a sub-namespace and we encounter a closing brace at depth 0,
                // we should exit this parsing context
                if (m_nestingDepth > 0 && shouldExitNamespace(line)) {
                    return;
                }
                processLine(line);
            }
        }

    private:
        //-----------------------------------------------------------------------------
        void processLine(const std::string& line) noexcept {
            std::string lineStr(line);
            std::string trimmedLine = trimWhiteSpace(lineStr);

            if (handleComments(line, trimmedLine))
                return;

            if (isCommentLine(line))
                return;

            if (containsEquals(line))
                processPropertyLine(lineStr);
            else
                processNamespaceLine(lineStr, trimmedLine);
        }

        //-----------------------------------------------------------------------------
        bool handleComments(const std::string& line, const std::string& trimmedLine) noexcept {
            if (m_inComment) {
                // Check if the line starts with "*/" or the trimmed line ends with "*/"
                if ((line.size() >= 2 && line.substr(0, 2) == "*/") ||
                    (trimmedLine.size() >= 2 && trimmedLine.substr(trimmedLine.size() - 2) == "*/")) {
                    m_inComment = false;
                }
                return true;
            }

            // Check if the line starts with "/*"
            if (line.size() >= 2 && line.substr(0, 2) == "/*") {
                m_inComment = true;
                return true;
            }

            return false;
        }

        //-----------------------------------------------------------------------------
        void processPropertyLine(std::string& line) noexcept {
            const auto tokens = parsePropertyTokens(line);
            if (!tokens)
                return;

            const auto& [name, value] = *tokens;
            addPropertyOrVariable(m_properties, name, value);
        }

        //-----------------------------------------------------------------------------
        void skipWhiteSpace(Stream* stream) noexcept {
            signed char c;
            do {
                c = readChar(stream);
            } while (isspace(c) && c != EOF);

            // If we are not at the end of the file, then since we found a
            // non-whitespace character, we put the cursor back in front of it.
            if (c != EOF)
                if (stream->seek(-1, SEEK_CUR) == false)
                    Log::Error("Failed to seek backwards one character after skipping whitespace.");
        }

        //-----------------------------------------------------------------------------
        void processNamespaceLine(std::string& line, const std::string& trimmedLine) noexcept {
            const auto namespaceInfo = parseNamespaceTokens(line, trimmedLine);
            if (!namespaceInfo)
                return;

            const auto& [name, id, parentID, hasOpenBrace, hasCloseBrace] = *namespaceInfo;

            if (name[0] == '}') {
                return;  // End of namespace
            }

            const bool isInlineNamespace = hasOpenBrace && hasCloseBrace;

            if (isInlineNamespace)
                handleInlineNamespace(name, id, parentID);
            else if (hasOpenBrace)
                handleOpenNamespace(name, id, parentID);
            else
                handleDeferredNamespace(line, name, id, parentID);
        }

        //-----------------------------------------------------------------------------
        void handleInlineNamespace(const std::string& name, const std::string& id,
                                   const std::string& parentID) noexcept {
            seekBeforeClosingBrace();
            createNamespace(name, id, parentID);
            seekAfterClosingBrace();
        }

        //-----------------------------------------------------------------------------
        void handleOpenNamespace(const std::string& name, const std::string& id, const std::string& parentID) noexcept {
            createNamespace(name, id, parentID);
        }

        //-----------------------------------------------------------------------------
        void handleDeferredNamespace(std::string& line, const std::string& name, const std::string& id,
                                     const std::string& parentID) noexcept {
            skipWhiteSpace(m_stream);
            const int nextChar = readChar(m_stream);

            if (nextChar == '{') {
                createNamespace(name, id, parentID);
            } else {
                // Back up, unless the file ended, and treat as property
                if (nextChar != EOF && m_stream->seek(-1, SEEK_CUR) == false)
                    Log::Error(
                        "Failed to seek backwards a single character after testing if the next "
                        "line starts with '{{'.");

                const std::string value = id.empty() ? "" : id;
                m_properties->addProperty(name, value);
            }
        }

        bool shouldExitNamespace(const std::string& line) noexcept {
            std::string trimmedLine = line;
            trimWhiteSpace(trimmedLine);

            // Check if this line is just a closing brace
            return trimmedLine == "}";
        }

        //-----------------------------------------------------------------------------
        void createNamespace(const std::string& name, const std::string& id, const std::string& parentID) noexcept {
            // Each level is read inside the one above, on the stack.
            if (m_nestingDepth >= _kMaxNestingDepth) {
                Log::Error("Namespace '{}' is more than {} levels deep; the rest of the file is not read.", name,
                           _kMaxNestingDepth);
                std::ignore = m_stream->seek(0, SEEK_END);
                return;
            }
            m_properties->addNamespace(m_stream, name, id, parentID, m_properties, m_nestingDepth + 1);
        }

        //-----------------------------------------------------------------------------
        void seekBeforeClosingBrace() noexcept {
            if (m_stream->seek(-1, SEEK_CUR) == false) {
                Log::Error("Failed to seek back to before a '}}' character in properties file.");
                return;
            }

            while (readChar(m_stream) != '}') {
                if (m_stream->seek(-2, SEEK_CUR) == false) {
                    Log::Error("Failed to seek back to before a '}}' character in properties file.");
                    return;
                }
            }

            if (m_stream->seek(-1, SEEK_CUR) == false) {
                Log::Error("Failed to seek back to before a '}}' character in properties file.");
            }
        }

        void seekAfterClosingBrace() noexcept {
            if (m_stream->seek(1, SEEK_CUR) == false) {
                Log::Error("Failed to seek to immediately after a '}}' character in properties file.");
            }
        }

    private:
        Stream* m_stream{nullptr};
        Properties* m_properties{nullptr};
        bool m_inComment{false};
        int m_nestingDepth{0};  // tracks brace depth
        static constexpr size_t _kLineBufferSize = 2048;
        static constexpr int _kMaxNestingDepth = 64;  // as in YAML files
    };
}  // namespace

namespace OnePlay::Scenes {

    //----------------------------------------------------------------------------
    void calculateNamespacePath(const std::string& urlString, std::string& fileString,
                                std::vector<std::string>& namespacePath) noexcept {
        // If the url references a specific namespace within the file,
        // calculate the full namespace path to the final namespace.
        size_t loc = urlString.rfind("#");
        if (loc != std::string::npos) {
            fileString = urlString.substr(0, loc);
            std::string namespacePathString = urlString.substr(loc + 1);
            while ((loc = namespacePathString.find("/")) != std::string::npos) {
                namespacePath.push_back(namespacePathString.substr(0, loc));
                namespacePathString = namespacePathString.substr(loc + 1);
            }
            namespacePath.push_back(namespacePathString);
        } else {
            fileString = urlString;
        }
    }

    //----------------------------------------------------------------------------
    Properties* getPropertiesFromNamespacePath(Properties* properties,
                                               const std::vector<std::string>& namespacePath) noexcept {
        // If the url references a specific namespace within the file,
        // return the specified namespace or notify the user if it cannot be found.
        if (namespacePath.size() == 0)
            return properties;

        for (const std::string& id : namespacePath) {
            properties->rewind();
            Properties* child = properties->getNextNamespace();
            while (child && child->getId() != id)
                child = properties->getNextNamespace();
            if (!child) {
                Log::Warning("Failed to load properties object from url.");
                return nullptr;
            }
            properties = child;
        }

        return properties;
    }

    //----------------------------------------------------------------------------
    Properties::Properties(const Properties& copy) noexcept
        : _namespace(copy._namespace)
        , _id(copy._id)
        , _parentID(copy._parentID)
        , _properties(copy._properties)
        , _parent(copy._parent) {
        setDirectoryPath(copy._dirPath);
        for (const auto& ns : copy._namespaces) {
            assert(ns);
            addCopy(*ns);
        }
        rewind();
    }

    //----------------------------------------------------------------------------
    void Properties::addCopy(const Properties& ns) noexcept {
        _namespaces.emplace_back(std::make_unique<Properties>(Core::FactoryKey<Properties, Framework::Game>{}, ns));
        _namespaces.back()->_parent = this;
    }

    //----------------------------------------------------------------------------
    Properties::Properties(Core::FactoryKey<Properties, Framework::Game> /*key*/, Stream* stream) noexcept {
        // Start with nesting depth 0 for root level
        PropertiesParser parser(stream, this, 0);
        parser.parse();

        rewind();
    }

    //----------------------------------------------------------------------------
    Properties::Properties(Core::FactoryKey<Properties, Framework::Game> /*key*/, Stream* stream,
                           const std::string& name, const std::string& id, const std::string& parentID,
                           Properties* parent, int nestingDepth) noexcept
        : _namespace(name)
        , _parent(parent) {
        if (!id.empty())
            _id = id;

        if (!parentID.empty())
            _parentID = parentID;

        PropertiesParser parser(stream, this, nestingDepth);
        parser.parse();
        rewind();
    }

    //----------------------------------------------------------------------------
    Core::Result<std::unique_ptr<Properties>> Properties::create(const std::string& url) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        using Core::ErrorCode;
        using Core::fail;

        if (url.empty()) {
            Log::Error("Attempting to create a Properties object from an empty URL!");
            return fail(ErrorCode::InvalidArgument);
        }

        // Calculate the file and full namespace path from the specified url.
        std::string urlString = url;
        std::string fileString;
        std::vector<std::string> namespacePath;
        ::calculateNamespacePath(urlString, fileString, namespacePath);

        std::unique_ptr<Stream> stream(FileSystem::open(fileString));
        if (stream.get() == nullptr) {
            Log::Error("Failed to open file '{}'.", fileString);
            return fail(ErrorCode::FileNotFound);
        }

        std::unique_ptr<Properties> properties;
        if (isYamlFile(fileString)) {
            std::string text(stream->length(), '\0');
            text.resize(stream->read(text.data(), 1, text.size()));
            stream->close();

            // The parser and readYaml log what is wrong, with the line.
            const std::optional<Utils::Yaml::Node> document = Utils::Yaml::parse(text, fileString);
            if (!document)
                return fail(ErrorCode::InvalidData);

            properties = std::make_unique<Properties>(Core::FactoryKey<Properties, Framework::Game>{});
            if (!properties->readYaml(*document, fileString))
                return fail(ErrorCode::InvalidData);
        } else {
            properties = std::make_unique<Properties>(Core::FactoryKey<Properties, Framework::Game>{}, stream.get());
            stream->close();
        }

        properties->resolveInheritance();
        properties->rewind();

        // Get the specified properties object.
        Properties* p = ::getPropertiesFromNamespacePath(properties.get(), namespacePath);
        if (!p) {
            Log::Error("Failed to load properties from url '{}'.", url);
            return fail(ErrorCode::NotFound);
        }

        // A namespace inside the file is copied out of it, and the rest of the file freed.
        if (p != properties.get())
            properties = p->clone();
        properties->setDirectoryPath(FileSystem::getDirectoryName(fileString));
        return properties;
    }

    //----------------------------------------------------------------------------
    void Properties::readProperties(Stream* stream) noexcept {
        assert(stream);

        bool isSubNamespace = (_parent != nullptr);
        PropertiesParser parser(stream, this, isSubNamespace);
        parser.parse();
    }

    //----------------------------------------------------------------------------
    bool Properties::readYaml(const Utils::Yaml::Node& mapping, const std::string& fileName) noexcept {
        using Utils::Yaml::Node;

        if (!mapping.isMapping()) {
            Log::Error("{}:{}: expected 'key: value' lines here, but found a list or a single value.", fileName,
                       mapping.line);
            return false;
        }

        for (size_t i = 0; i < mapping.keys.size(); ++i) {
            if (!readYamlEntry(mapping.keys[i], mapping.children[i], fileName))
                return false;
        }

        rewind();
        return true;
    }

    //----------------------------------------------------------------------------
    bool Properties::readYamlEntry(const std::string& key, const Utils::Yaml::Node& value,
                                   const std::string& fileName) noexcept {
        if (key == kYamlIdKey || key == kYamlExtendsKey) {
            if (!value.isScalar()) {
                Log::Error("{}:{}: '{}' must be a single value.", fileName, value.line, key);
                return false;
            }
            (key == kYamlIdKey ? _id : _parentID) = value.scalar;
            return true;
        }
        if (key == kYamlChildrenKey)
            return readYamlChildren(value, fileName);
        if (value.isScalar()) {
            addPropertyOrVariable(this, key, value.scalar);
            return true;
        }
        if (value.isMapping())
            return addYamlNamespace(key, value, fileName);
        return readYamlList(key, value, fileName);
    }

    //----------------------------------------------------------------------------
    bool Properties::readYamlChildren(const Utils::Yaml::Node& children, const std::string& fileName) noexcept {
        if (!children.isSequence()) {
            Log::Error("{}:{}: 'children' must be a list of '- name: {{...}}' items.", fileName, children.line);
            return false;
        }
        for (const Utils::Yaml::Node& item : children.children) {
            if (!item.isMapping() || item.keys.size() != 1) {
                Log::Error(
                    "{}:{}: each 'children' item needs exactly one key, the namespace "
                    "name, for example '- label: {{id: title}}'.",
                    fileName, item.line);
                return false;
            }
            if (!addYamlNamespace(item.keys.front(), item.children.front(), fileName))
                return false;
        }
        return true;
    }

    //----------------------------------------------------------------------------
    bool Properties::readYamlList(const std::string& key, const Utils::Yaml::Node& list,
                                  const std::string& fileName) noexcept {
        using Utils::Yaml::Node;

        if (std::ranges::all_of(list.children, &Node::isScalar)) {
            // A list of values, such as [600, 600], is the text "600, 600" that getVector2 reads.
            std::string joined;
            for (const Node& item : list.children)
                joined += (joined.empty() ? "" : ", ") + item.scalar;
            addPropertyOrVariable(this, key, joined);
            return true;
        }
        if (std::ranges::all_of(list.children, &Node::isMapping)) {
            for (const Node& item : list.children) {
                if (!addYamlNamespace(key, item, fileName))
                    return false;
            }
            return true;
        }
        Log::Error(
            "{}:{}: the list '{}' mixes single values and mappings; a list must hold "
            "only one kind.",
            fileName, list.line, key);
        return false;
    }

    //----------------------------------------------------------------------------
    bool Properties::addYamlNamespace(const std::string& name, const Utils::Yaml::Node& body,
                                      const std::string& fileName) noexcept {
        const bool isEmpty = body.isScalar() && body.scalar.empty();
        if (!isEmpty && !body.isMapping()) {
            Log::Error("{}:{}: '{}' must hold 'key: value' lines, or {{}} when it is empty.", fileName, body.line,
                       name);
            return false;
        }

        auto child = std::make_unique<Properties>(Core::FactoryKey<Properties, Framework::Game>{});
        child->_namespace = name;
        child->_parent = this;
        if (!isEmpty && !child->readYaml(body, fileName))
            return false;

        child->rewind();
        _namespaces.push_back(std::move(child));
        return true;
    }

    //----------------------------------------------------------------------------
    Properties::~Properties() = default;

    //----------------------------------------------------------------------------
    void Properties::resolveInheritance(const std::string& id) noexcept {
        // Namespaces can be defined like so:
        // "name id : parentID { }"
        // This method merges data from the parent namespace into the child.

        // Get a top-level namespace.
        Properties* derived;
        if (!id.empty()) {
            derived = getNamespace(id);
        } else {
            derived = getNextNamespace();
        }
        while (derived) {
            // If the namespace has a parent ID, find the parent.
            if (!derived->_parentID.empty()) {
                derived->_visited = true;
                Properties* parent = getNamespace(derived->_parentID);
                // Inheriting replaces a namespace's children. It must not free the parent it copies from,
                // or a namespace that waits for its own parent to inherit first.
                if (parent && (parent->isInheriting() || parent->isInside(*derived))) {
                    Log::Error(
                        "Namespace '{}' cannot extend '{}': they are the same, or one extends or contains the other.",
                        derived->_id, derived->_parentID);
                } else if (parent) {
                    resolveInheritance(parent->getId());

                    // Copy the child.
                    const auto overrides =
                        std::make_unique<Properties>(Core::FactoryKey<Properties, Framework::Game>{}, *derived);

                    // Replace the child's data with a copy of the parent's.
                    derived->_properties = parent->_properties;
                    derived->_namespaces.clear();
                    derived->_namespaces.reserve(parent->_namespaces.size());
                    for (const auto& ns : parent->_namespaces)
                        derived->addCopy(*ns);

                    derived->rewind();

                    // Take the original copy of the child and override the data copied from the parent.
                    derived->mergeWith(overrides.get());
                }
                derived->_visited = false;
            }

            // Resolve inheritance within this namespace.
            derived->resolveInheritance();

            // Get the next top-level namespace and check again.
            if (id.empty()) {
                derived = getNextNamespace();
            } else {
                derived = nullptr;
            }
        }
    }

    //----------------------------------------------------------------------------
    bool Properties::isInheriting() const noexcept {
        return _visited || std::ranges::any_of(_namespaces, [](const auto& ns) {
                   return ns->isInheriting();
               });
    }

    //----------------------------------------------------------------------------
    bool Properties::isInside(const Properties& other) const noexcept {
        const Properties* ns = _parent;
        while (ns && ns != &other)
            ns = ns->_parent;
        return ns != nullptr;
    }

    //----------------------------------------------------------------------------
    void Properties::mergeWith(Properties* overrides) noexcept {
        assert(overrides);

        // Overwrite or add each property found in child.
        overrides->rewind();
        auto property = overrides->getNextProperty();
        while (property) {
            std::ignore = this->setString(property->name, overrides->getString());
            property = overrides->getNextProperty();
        }
        this->_propertiesItr = this->_properties.end();

        // Merge all common nested namespaces, add new ones.
        Properties* overridesNamespace = overrides->getNextNamespace();
        while (overridesNamespace) {
            bool merged = false;

            rewind();
            Properties* derivedNamespace = getNextNamespace();
            while (derivedNamespace) {
                if (derivedNamespace->getNamespace() == overridesNamespace->getNamespace() &&
                    derivedNamespace->getId() == overridesNamespace->getId()) {
                    derivedNamespace->mergeWith(overridesNamespace);
                    merged = true;
                }

                derivedNamespace = getNextNamespace();
            }

            if (!merged) {
                // Add this new namespace.
                addCopy(*overridesNamespace);
                this->_namespacesItr = this->_namespaces.end();
            }

            overridesNamespace = overrides->getNextNamespace();
        }
    }

    //----------------------------------------------------------------------------
    Property* Properties::getNextProperty() noexcept {
        if (_propertiesItr == _properties.end()) {
            // Restart from the beginning
            _propertiesItr = _properties.begin();
        } else {
            // Move to the next
            ++_propertiesItr;
        }

        return _propertiesItr == _properties.end() ? nullptr : &(*_propertiesItr);
    }

    //----------------------------------------------------------------------------
    Properties* Properties::getNextNamespace() noexcept {
        if (_namespacesItr == _namespaces.end()) {
            // Restart from the beginning
            _namespacesItr = _namespaces.begin();

            // indicate finished
            return nullptr;
        }

        // Get current namespace and advance iterator
        Properties* ns = _namespacesItr->get();

        // Move to the next
        ++_namespacesItr;

        return ns;
    }

    //----------------------------------------------------------------------------
    void Properties::rewind() noexcept {
        _propertiesItr = _properties.end();
        _namespacesItr = _namespaces.begin();
    }

    //----------------------------------------------------------------------------
    Properties* Properties::getNamespace(const std::string& id, NamespaceSearch search) const noexcept {
        for (const auto& p : _namespaces) {
            const std::string& compareStr = search.byName ? p->_namespace : p->_id;
            if (compareStr == id) {
                return p.get();
            }

            if (search.recursive) {
                // Search recursively.
                Properties* childNamespace = p->getNamespace(id, search);
                if (childNamespace) {
                    return childNamespace;
                }
            }
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    bool Properties::exists(std::string_view name) const noexcept {
        if (name.empty())
            return false;

        for (std::list<Property>::const_iterator itr = _properties.begin(); itr != _properties.end(); ++itr) {
            if (itr->name == name)
                return true;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    /**
     * Parses the number at the start of text, as std::stod does, but without exceptions.
     *
     * @return The number, or nothing if text does not start with one or it is out of range.
     */
    static std::optional<double> parseNumber(std::string_view text) noexcept {
        const std::string terminated(text);  // strtod reads a C string
        const char* begin = terminated.c_str();
        char* end = nullptr;
        errno = 0;
        const double value = std::strtod(begin, &end);
        if (end == begin || errno == ERANGE)
            return std::nullopt;
        return value;
    }

    //----------------------------------------------------------------------------
    static bool isStringNumeric(std::string_view str) noexcept {
        if (str.empty())
            return false;

        auto it = str.begin();

        // Check for optional leading '-' sign
        if (*it == '-')
            ++it;

        // Ensure there's at least one digit after the sign
        if (it == str.end() || !std::isdigit(*it))
            return false;

        // Check the rest of the string
        bool hasDecimalPoint = false;
        for (; it != str.end(); ++it) {
            if (*it == '.') {
                if (hasDecimalPoint)  // Only one decimal point is allowed
                    return false;
                hasDecimalPoint = true;
            } else if (!std::isdigit(*it)) {
                return false;
            }
        }

        return true;
    }

    //----------------------------------------------------------------------------
    Properties::Type Properties::getType(std::string_view name) const noexcept {
        const std::string_view value = getString(name);
        if (value.empty())
            return Properties::NONE;

        // Parse the value to determine the format
        size_t commaCount = std::count(value.begin(), value.end(), ',');

        switch (commaCount) {
            case 0: return isStringNumeric(value) ? Properties::NUMBER : Properties::STRING;
            case 1: return Properties::VECTOR2;
            case 2: return Properties::VECTOR3;
            case 3: return Properties::VECTOR4;
            case 15: return Properties::MATRIX;
            default: return Properties::STRING;
        }
    }

    //----------------------------------------------------------------------------
    std::string_view Properties::getString(std::string_view name, std::string_view defaultValue) const noexcept {
        if (name.empty())
            return _propertiesItr != _properties.end() ? std::string_view(_propertiesItr->value) : defaultValue;

        std::string_view variable;
        // If 'name' is a variable, return the variable value
        if (isVariable(name, variable))
            return getVariable(variable, defaultValue);

        auto it = std::find_if(_properties.begin(), _properties.end(), [&name](const Property& prop) {
            return prop.name == name;
        });

        if (it != _properties.end())
            return isVariable(it->value, variable) ? getVariable(variable, defaultValue) : std::string_view(it->value);

        return defaultValue;
    }

    //----------------------------------------------------------------------------
    bool Properties::setString(std::string_view name, std::string_view value) noexcept {
        // If the name is empty, return false immediately
        if (name.empty()) {
            // If there's no current property, return false
            if (_propertiesItr == _properties.end())
                return false;

            // Update the current property and clear cache
            _propertiesItr->value = value;
            _propertiesItr->clearCache();

            return true;
        }

        // Check if the property already exists and update it
        if (Property* prop = findProperty(name)) {
            prop->value = value;
            prop->clearCache();  // Clear cached typed value since string changed
            return true;
        }

        // Add a new property if no match is found
        _properties.emplace_back(std::string(name), std::string(value));

        return true;
    }

    //----------------------------------------------------------------------------
    const Property* Properties::findProperty(std::string_view name) const noexcept {
        auto it = std::find_if(_properties.begin(), _properties.end(), [&name](const Property& prop) {
            return prop.name == name;
        });
        return it != _properties.end() ? &(*it) : nullptr;
    }

    //----------------------------------------------------------------------------
    Property* Properties::findProperty(std::string_view name) noexcept {
        auto it = std::find_if(_properties.begin(), _properties.end(), [&name](const Property& prop) {
            return prop.name == name;
        });
        return it != _properties.end() ? &(*it) : nullptr;
    }

    //----------------------------------------------------------------------------
    bool Properties::getBool(std::string_view name, bool defaultValue) const noexcept {
        const std::string_view valueString = getString(name);
        return !valueString.empty() ? valueString == "true" : defaultValue;
    }

    //----------------------------------------------------------------------------
    int Properties::getInt(std::string_view name) const noexcept {
        // Use getString to properly resolve variable references like ${fontSize}
        const std::string_view valueString = getString(name);
        if (valueString.empty())
            return 0;

        const std::optional<double> value = parseNumber(valueString);
        if (!value) {
            Log::Error("Error attempting to parse property '{}' as an integer: invalid argument.", name);
            return 0;
        }
        return static_cast<int>(*value);
    }

    //----------------------------------------------------------------------------
    float Properties::getFloat(std::string_view name) const noexcept {
        // Use getString to properly resolve variable references
        const std::string_view valueString = getString(name);
        if (valueString.empty())
            return 0.0f;

        const std::optional<double> value = parseNumber(valueString);
        return value ? static_cast<float>(*value) : 0.0f;
    }

    //----------------------------------------------------------------------------
    long Properties::getLong(std::string_view name) const noexcept {
        // Use getString to properly resolve variable references
        const std::string_view valueString = getString(name);
        if (valueString.empty())
            return 0L;

        const std::optional<double> value = parseNumber(valueString);
        return value ? static_cast<long>(*value) : 0L;
    }

    //----------------------------------------------------------------------------
    template <typename T>
    std::optional<T> Properties::getParsedValue(std::string_view name,
                                                bool (*parse)(const std::string&, T*) noexcept) const noexcept {
        // An empty name reads the current property, as getString does. Material and PhysicsRigidBody
        // walk their properties with getNextProperty and read each value this way.
        const Property* property = nullptr;
        if (!name.empty())
            property = findProperty(name);
        else if (_propertiesItr != _properties.end())
            property = &*_propertiesItr;

        if (!property)
            return std::nullopt;

        if (const T* cached = property->getIf<T>())
            return *cached;

        T value;
        std::string_view variable;
        if (isVariable(property->value, variable)) {
            // Resolved as getString resolves it, and not cached, because the variable can be set
            // again later.
            if (!parse(std::string(getVariable(variable)), &value))
                return std::nullopt;
            return value;
        }

        if (!parse(property->value, &value))
            return std::nullopt;
        property->cache(value);
        return value;
    }

    //----------------------------------------------------------------------------
    /**
     * Reads exactly values.size() comma-separated numbers, such as "1, 2.5, -3", into values.
     *
     * std::from_chars, unlike sscanf, ignores the locale (a decimal comma locale reads "1.5" as 1),
     * and the text must hold nothing else: "1, 2" is not a Vector3, and "1, 2, 3x" is not either.
     */
    [[nodiscard]] static bool parseFloats(std::string_view text, std::span<float> values) noexcept {
        const auto isSpace = [](char c) {
            return c == ' ' || c == '\t';
        };
        std::size_t position = 0;
        for (std::size_t i = 0; i < values.size(); ++i) {
            while (position < text.size() && isSpace(text[position]))
                ++position;
            // from_chars does not take a leading '+'.
            if (position < text.size() && text[position] == '+')
                ++position;
            const char* first = text.data() + position;
            const char* last = text.data() + text.size();
            const auto [end, error] = std::from_chars(first, last, values[i]);
            if (error != std::errc{})
                return false;
            position = static_cast<std::size_t>(end - text.data());
            while (position < text.size() && isSpace(text[position]))
                ++position;
            const bool isLast = i + 1 == values.size();
            if (!isLast) {
                if (position >= text.size() || text[position] != ',')
                    return false;
                ++position;
            }
        }
        return position == text.size();
    }

    //----------------------------------------------------------------------------
    /** Reads "#" and exactly `digits` hexadecimal digits, such as "#ff8000", into color. */
    [[nodiscard]] static bool parseHexColor(std::string_view text, std::size_t digits, unsigned int* color) noexcept {
        if (text.size() != digits + 1 || text[0] != '#')
            return false;
        const char* last = text.data() + text.size();
        const auto [end, error] = std::from_chars(text.data() + 1, last, *color, 16);
        return error == std::errc{} && end == last;
    }

    //----------------------------------------------------------------------------
    static bool parseMatrix(const std::string& str, Matrix* out) noexcept {
        if (str.empty())
            return false;

        float m[16];
        if (!parseFloats(str, m)) {
            Log::Warning("Error attempting to parse property as a matrix: {}", str);
            return false;
        }

        out->set(m);
        return true;
    }

    //----------------------------------------------------------------------------
    std::optional<std::string> Properties::findPath(std::string_view name) const noexcept {
        const std::string valueString(getString(name));

        if (valueString.empty())
            return std::nullopt;

        if (FileSystem::fileExists(valueString))
            return valueString;

        const Properties* prop = this;
        while (prop != nullptr) {
            // Search for the file path relative to the bundle file
            if (!prop->_dirPath.empty()) {
                std::string relativePath = prop->_dirPath;
                relativePath.append(valueString);
                if (FileSystem::fileExists(relativePath))
                    return relativePath;
            }
            prop = prop->_parent;
        }

        // File not found
        return std::nullopt;
    }

    //----------------------------------------------------------------------------
    /** Reads all of text, but for spaces around it, as one number of type T; nothing else may follow. */
    template <typename T>
    [[nodiscard]] static std::optional<T> parseWholeNumber(std::string_view text) noexcept {
        while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
            text.remove_prefix(1);
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t'))
            text.remove_suffix(1);
        // from_chars does not take a leading '+'.
        if (!text.empty() && text.front() == '+')
            text.remove_prefix(1);
        T value{};
        const char* last = text.data() + text.size();
        const auto [end, error] = std::from_chars(text.data(), last, value);
        if (error != std::errc{} || end != last)
            return std::nullopt;
        return value;
    }

    //----------------------------------------------------------------------------
    template <ReadableProperty T>
    std::optional<PropertyValueOf<T>> Properties::get(std::string_view name) const noexcept {
        using Math::Matrix;
        using Math::Quaternion;
        using Math::Vector2;
        using Math::Vector3;
        using Math::Vector4;

        if constexpr (std::same_as<T, Matrix>) {
            return getParsedValue<Matrix>(name, &parseMatrix);
        } else if constexpr (std::same_as<T, Vector2>) {
            return getParsedValue<Vector2>(name, &parseVector2);
        } else if constexpr (std::same_as<T, Vector3>) {
            return getParsedValue<Vector3>(name, &parseVector3);
        } else if constexpr (std::same_as<T, Vector4>) {
            return getParsedValue<Vector4>(name, &parseVector4);
        } else if constexpr (std::same_as<T, FilePath>) {
            return findPath(name);
        } else {
            // The rest are read from the text, with variables resolved.
            const std::string text(getString(name));
            if (text.empty())
                return std::nullopt;

            std::optional<PropertyValueOf<T>> value;
            if constexpr (std::same_as<T, std::string>) {
                value = text;
            } else if constexpr (std::same_as<T, bool>) {
                if (text == "true")
                    value = true;
                else if (text == "false")
                    value = false;
            } else if constexpr (std::same_as<T, Color>) {
                unsigned int hex = 0;
                float components[4];
                if (parseHexColor(text, 6, &hex))
                    value = Vector4::fromColor((hex << 8) | 0xffu);
                else if (parseHexColor(text, 8, &hex))
                    value = Vector4::fromColor(hex);
                else if (parseFloats(text, components))
                    value = Vector4(components[0], components[1], components[2], components[3]);
                else if (parseFloats(text, std::span<float>(components).first(3)))
                    value = Vector4(components[0], components[1], components[2], 1.0f);
            } else if constexpr (std::same_as<T, ColorRgb> || std::same_as<T, AxisAngle>) {
                PropertyValueOf<T> parsed;
                bool ok = false;
                if constexpr (std::same_as<T, AxisAngle>)
                    ok = parseAxisAngle(text, &parsed);
                else
                    ok = parseColor(text, &parsed);
                if (ok)
                    value = parsed;
            } else {
                value = parseWholeNumber<T>(text);
            }

            if (!value)
                Log::Warning("Property '{}' has a value that cannot be read as the type asked for: '{}'.", name, text);
            return value;
        }
    }

    // The types get<T> is defined for; ReadableProperty lets no others through.
    template std::optional<bool> Properties::get<bool>(std::string_view) const noexcept;
    template std::optional<int> Properties::get<int>(std::string_view) const noexcept;
    template std::optional<long> Properties::get<long>(std::string_view) const noexcept;
    template std::optional<float> Properties::get<float>(std::string_view) const noexcept;
    template std::optional<std::string> Properties::get<std::string>(std::string_view) const noexcept;
    template std::optional<Math::Vector2> Properties::get<Math::Vector2>(std::string_view) const noexcept;
    template std::optional<Math::Vector3> Properties::get<Math::Vector3>(std::string_view) const noexcept;
    template std::optional<Math::Vector4> Properties::get<Math::Vector4>(std::string_view) const noexcept;
    template std::optional<Math::Matrix> Properties::get<Math::Matrix>(std::string_view) const noexcept;
    template std::optional<Math::Vector3> Properties::get<ColorRgb>(std::string_view) const noexcept;
    template std::optional<Math::Vector4> Properties::get<Color>(std::string_view) const noexcept;
    template std::optional<Math::Quaternion> Properties::get<AxisAngle>(std::string_view) const noexcept;
    template std::optional<std::string> Properties::get<FilePath>(std::string_view) const noexcept;

    //----------------------------------------------------------------------------
    std::string_view Properties::getVariable(std::string_view name, std::string_view defaultValue) const noexcept {
        if (name.empty())
            return defaultValue;

        // Search for variable in this Properties object
        auto it = std::ranges::find_if(_variables, [name](const Property& property) {
            return property.name == name;
        });

        if (it != _variables.end())
            return it->value;

        // Search for variable in parent Properties
        return _parent ? _parent->getVariable(name, defaultValue) : defaultValue;
    }

    //----------------------------------------------------------------------------
    void Properties::setVariable(const std::string& name, const std::string& value) noexcept {
        if (name.empty())
            return;

        // Search for existing variable in this Properties object and parents
        if (auto* prop = findVariableInHierarchy(name)) {
            prop->value = value;
            return;
        }

        // Add new variable to this Properties object
        _variables.emplace_back(name, value);
    }

    //----------------------------------------------------------------------------
    Property* Properties::findVariableInHierarchy(std::string_view name) noexcept {
        Properties* current = this;
        while (current) {
            auto it = std::ranges::find_if(current->_variables, [&name](const Property& p) {
                return p.name == name;
            });

            if (it != current->_variables.end())
                return &(*it);
            current = current->_parent;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Properties> Properties::clone() noexcept {
        auto p = std::make_unique<Properties>(Core::FactoryKey<Properties, Framework::Game>{});

        p->_namespace = _namespace;
        p->_id = _id;
        p->_parentID = _parentID;
        p->_properties = _properties;
        p->_propertiesItr = p->_properties.end();
        p->setDirectoryPath(_dirPath);
        p->_variables = _variables;

        for (const auto& ns : _namespaces) {
            assert(ns);
            std::unique_ptr<Properties> child = ns->clone();
            child->_parent = p.get();
            p->_namespaces.push_back(std::move(child));
        }
        p->_namespacesItr = p->_namespaces.end();

        return p;
    }

    //----------------------------------------------------------------------------
    void Properties::setDirectoryPath(const std::string* path) noexcept {
        if (path)
            setDirectoryPath(*path);
        else
            _dirPath.clear();
    }

    //----------------------------------------------------------------------------
    bool Properties::parseVector2(const std::string& str, Vector2* out) noexcept {
        if (str.empty())
            return false;

        float v[2];
        if (parseFloats(str, v)) {
            if (out)
                out->set(v[0], v[1]);
            return true;
        } else {
            Log::Warning("Error attempting to parse property as a two-dimensional vector: {}", str);
        }

        return false;
    }

    //----------------------------------------------------------------------------
    bool Properties::parseVector3(const std::string& str, Vector3* out) noexcept {
        if (str.empty())
            return false;

        float v[3];
        if (parseFloats(str, v)) {
            if (out)
                out->set(v[0], v[1], v[2]);
            return true;
        } else {
            Log::Warning("Error attempting to parse property as a three-dimensional vector: {}", str);
        }

        return false;
    }

    //----------------------------------------------------------------------------
    bool Properties::parseVector4(const std::string& str, Vector4* out) noexcept {
        if (str.empty())
            return false;

        float v[4];
        if (parseFloats(str, v)) {
            if (out)
                out->set(v[0], v[1], v[2], v[3]);
            return true;
        } else {
            Log::Warning("Error attempting to parse property as a four-dimensional vector: {}", str);
        }

        return false;
    }

    //----------------------------------------------------------------------------
    bool Properties::parseAxisAngle(const std::string& str, Quaternion* out) noexcept {
        if (str.empty())
            return false;

        float v[4];
        if (parseFloats(str, v)) {
            if (out)
                out->set(Vector3(v[0], v[1], v[2]), Degrees(v[3]));
            return true;
        } else {
            Log::Warning("Error attempting to parse property as an axis-angle rotation: {}", str);
        }

        return false;
    }

    //----------------------------------------------------------------------------
    bool Properties::parseColor(const std::string& str, Vector3* out) noexcept {
        if (str.empty())
            return false;

        if (str.length() == 7 && str[0] == '#') {
            // Read the string into an int as hex.
            unsigned int color;
            if (parseHexColor(str, 6, &color)) {
                if (out)
                    out->set(Vector3::fromColor(color));
                return true;
            } else {
                // Invalid format
                Log::Warning("Error attempting to parse property as an RGB color: {}", str);
            }
        } else {
            // Not a color string.
            Log::Warning(
                "Error attempting to parse property as an RGB color (not specified as a color "
                "string): {}",
                str);
        }

        return false;
    }

    //----------------------------------------------------------------------------
    bool Properties::parseColor(const std::string& str, Vector4* out) noexcept {
        if (str.empty())
            return false;

        if (str.length() == 9 && str[0] == '#') {
            // Read the string into an int as hex.
            unsigned int color;
            if (parseHexColor(str, 8, &color)) {
                if (out)
                    out->set(Vector4::fromColor(color));
                return true;
            } else {
                // Invalid format
                Log::Warning("Error attempting to parse property as an RGBA color: {}", str);
            }
        } else {
            // Not a color string.
            Log::Warning(
                "Error attempting to parse property as an RGBA color (not specified as a color "
                "string): {}",
                str);
        }

        return false;
    }

    //----------------------------------------------------------------------------
    void Properties::addNamespace(Stream* stream, const std::string& name, const std::string& id,
                                  const std::string& parentID, Properties* parent, int nestingDepth) noexcept {
        _namespaces.emplace_back(std::make_unique<Properties>(Core::FactoryKey<Properties, Framework::Game>{}, stream,
                                                              name, id, parentID, parent, nestingDepth));
    }

}  // namespace OnePlay::Scenes

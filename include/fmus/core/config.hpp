#pragma once

#include <string>
#include <memory>
#include <vector>
#include <unordered_map>
#include <variant>
#include <optional>

namespace fmus::core {

/**
 * @brief Configuration value types
 */
using ConfigValue = std::variant<
    std::string,
    int64_t,
    double,
    bool,
    std::vector<std::string>
>;

/**
 * @brief Configuration node representing a hierarchical configuration structure
 */
class ConfigNode {
public:
    ConfigNode() = default;
    explicit ConfigNode(ConfigValue value);
    ~ConfigNode() = default;

    // Copyable and movable
    ConfigNode(const ConfigNode&) = default;
    ConfigNode& operator=(const ConfigNode&) = default;
    ConfigNode(ConfigNode&&) = default;
    ConfigNode& operator=(ConfigNode&&) = default;

    /**
     * @brief Check if this node has a value
     */
    bool hasValue() const;

    /**
     * @brief Get the value of this node
     */
    const ConfigValue& getValue() const;

    /**
     * @brief Set the value of this node
     */
    void setValue(ConfigValue value);

    /**
     * @brief Get value as specific type with default
     */
    template<typename T>
    T getAs(const T& defaultValue = T{}) const {
        if (!hasValue()) return defaultValue;

        try {
            return std::get<T>(*value_);
        } catch (const std::bad_variant_access&) {
            return defaultValue;
        }
    }

    /**
     * @brief Check if this node has children
     */
    bool hasChildren() const;

    /**
     * @brief Get child node
     */
    ConfigNode& getChild(const std::string& key);
    const ConfigNode& getChild(const std::string& key) const;

    /**
     * @brief Get child node with path (dot-separated)
     */
    ConfigNode& getChildPath(const std::string& path);
    const ConfigNode& getChildPath(const std::string& path) const;

    /**
     * @brief Set child node
     */
    void setChild(const std::string& key, ConfigNode node);

    /**
     * @brief Check if child exists
     */
    bool hasChild(const std::string& key) const;

    /**
     * @brief Get all child keys
     */
    std::vector<std::string> getChildKeys() const;

    /**
     * @brief Remove child
     */
    void removeChild(const std::string& key);

    /**
     * @brief Clear all children
     */
    void clearChildren();

    /**
     * @brief Merge another node into this one
     */
    void merge(const ConfigNode& other);

private:
    std::optional<ConfigValue> value_;
    std::unordered_map<std::string, ConfigNode> children_;
};

/**
 * @brief Configuration loader interface
 */
class ConfigLoader {
public:
    virtual ~ConfigLoader() = default;

    /**
     * @brief Load configuration from file
     */
    virtual ConfigNode loadFromFile(const std::string& filename) = 0;

    /**
     * @brief Load configuration from string
     */
    virtual ConfigNode loadFromString(const std::string& content) = 0;

    /**
     * @brief Save configuration to file
     */
    virtual void saveToFile(const ConfigNode& config, const std::string& filename) = 0;

    /**
     * @brief Save configuration to string
     */
    virtual std::string saveToString(const ConfigNode& config) = 0;

    /**
     * @brief Get supported file extensions
     */
    virtual std::vector<std::string> getSupportedExtensions() const = 0;
};

/**
 * @brief Main configuration class
 */
class Configuration {
public:
    Configuration();
    ~Configuration();

    // Non-copyable but movable
    Configuration(const Configuration&) = delete;
    Configuration& operator=(const Configuration&) = delete;
    Configuration(Configuration&&) = default;
    Configuration& operator=(Configuration&&) = default;

    /**
     * @brief Load configuration from file
     */
    bool loadFromFile(const std::string& filename);

    /**
     * @brief Load configuration from string with format
     */
    bool loadFromString(const std::string& content, const std::string& format);

    /**
     * @brief Save configuration to file
     */
    bool saveToFile(const std::string& filename) const;

    /**
     * @brief Get configuration value with path
     */
    template<typename T>
    T get(const std::string& path, const T& defaultValue = T{}) const {
        try {
            return root_.getChildPath(path).template getAs<T>(defaultValue);
        } catch (...) {
            return defaultValue;
        }
    }

    /**
     * @brief Set configuration value with path
     */
    template<typename T>
    void set(const std::string& path, const T& value) {
        setValueAtPath(path, ConfigValue(value));
    }

    /**
     * @brief Check if path exists
     */
    bool has(const std::string& path) const;

    /**
     * @brief Remove configuration at path
     */
    void remove(const std::string& path);

    /**
     * @brief Get all keys at path
     */
    std::vector<std::string> getKeys(const std::string& path = "") const;

    /**
     * @brief Merge another configuration
     */
    void merge(const Configuration& other);

    /**
     * @brief Get the root configuration node
     */
    const ConfigNode& getRoot() const { return root_; }
    ConfigNode& getRoot() { return root_; }

    /**
     * @brief Register a custom configuration loader
     */
    static void registerLoader(const std::string& format, std::unique_ptr<ConfigLoader> loader);

    /**
     * @brief Get available configuration formats
     */
    static std::vector<std::string> getAvailableFormats();

private:
    void setValueAtPath(const std::string& path, ConfigValue value);
    std::vector<std::string> splitPath(const std::string& path) const;

    ConfigNode root_;

    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * @brief Configuration validator for schema validation
 */
class ConfigValidator {
public:
    ConfigValidator();
    ~ConfigValidator();

    /**
     * @brief Load validation schema from JSON
     */
    bool loadSchema(const std::string& schemaJson);

    /**
     * @brief Validate configuration against schema
     */
    bool validate(const Configuration& config, std::vector<std::string>& errors) const;

    /**
     * @brief Validate configuration node against schema
     */
    bool validate(const ConfigNode& node, std::vector<std::string>& errors) const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * @brief Factory functions for built-in loaders
 */
std::unique_ptr<ConfigLoader> createJsonLoader();
std::unique_ptr<ConfigLoader> createYamlLoader();
std::unique_ptr<ConfigLoader> createIniLoader();

} // namespace fmus::core

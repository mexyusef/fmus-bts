#include <fmus/core/config.hpp>
#include <spdlog/spdlog.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <unordered_map>
#include <memory>

namespace fmus::core {

// ConfigNode implementation
ConfigNode::ConfigNode(ConfigValue value) : value_(std::move(value)) {}

bool ConfigNode::hasValue() const {
    return value_.has_value();
}

const ConfigValue& ConfigNode::getValue() const {
    if (!value_.has_value()) {
        throw std::runtime_error("ConfigNode has no value");
    }
    return *value_;
}

void ConfigNode::setValue(ConfigValue value) {
    value_ = std::move(value);
}

bool ConfigNode::hasChildren() const {
    return !children_.empty();
}

ConfigNode& ConfigNode::getChild(const std::string& key) {
    return children_[key];
}

const ConfigNode& ConfigNode::getChild(const std::string& key) const {
    auto it = children_.find(key);
    if (it == children_.end()) {
        throw std::runtime_error("Child not found: " + key);
    }
    return it->second;
}

ConfigNode& ConfigNode::getChildPath(const std::string& path) {
    if (path.empty()) {
        return *this;
    }

    size_t pos = path.find('.');
    if (pos == std::string::npos) {
        return getChild(path);
    }

    std::string first = path.substr(0, pos);
    std::string rest = path.substr(pos + 1);
    return getChild(first).getChildPath(rest);
}

const ConfigNode& ConfigNode::getChildPath(const std::string& path) const {
    if (path.empty()) {
        return *this;
    }

    size_t pos = path.find('.');
    if (pos == std::string::npos) {
        return getChild(path);
    }

    std::string first = path.substr(0, pos);
    std::string rest = path.substr(pos + 1);
    return getChild(first).getChildPath(rest);
}

void ConfigNode::setChild(const std::string& key, ConfigNode node) {
    children_[key] = std::move(node);
}

bool ConfigNode::hasChild(const std::string& key) const {
    return children_.find(key) != children_.end();
}

std::vector<std::string> ConfigNode::getChildKeys() const {
    std::vector<std::string> keys;
    keys.reserve(children_.size());
    for (const auto& [key, node] : children_) {
        keys.push_back(key);
    }
    return keys;
}

void ConfigNode::removeChild(const std::string& key) {
    children_.erase(key);
}

void ConfigNode::clearChildren() {
    children_.clear();
}

void ConfigNode::merge(const ConfigNode& other) {
    // Merge values - other takes precedence
    if (other.hasValue()) {
        setValue(other.getValue());
    }

    // Merge children recursively
    for (const auto& [key, child] : other.children_) {
        if (hasChild(key)) {
            getChild(key).merge(child);
        } else {
            setChild(key, child);
        }
    }
}

// Simple INI loader implementation
class IniLoader : public ConfigLoader {
public:
    ConfigNode loadFromFile(const std::string& filename) override {
        std::ifstream file(filename);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file: " + filename);
        }

        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        return loadFromString(content);
    }

    ConfigNode loadFromString(const std::string& content) override {
        ConfigNode root;
        std::istringstream stream(content);
        std::string line;
        std::string current_section;

        while (std::getline(stream, line)) {
            // Trim whitespace
            line.erase(0, line.find_first_not_of(" \t\r\n"));
            line.erase(line.find_last_not_of(" \t\r\n") + 1);

            // Skip empty lines and comments
            if (line.empty() || line[0] == '#' || line[0] == ';') {
                continue;
            }

            // Section header
            if (line[0] == '[' && line.back() == ']') {
                current_section = line.substr(1, line.length() - 2);
                continue;
            }

            // Key-value pair
            size_t eq_pos = line.find('=');
            if (eq_pos != std::string::npos) {
                std::string key = line.substr(0, eq_pos);
                std::string value = line.substr(eq_pos + 1);

                // Trim key and value
                key.erase(0, key.find_first_not_of(" \t"));
                key.erase(key.find_last_not_of(" \t") + 1);
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t") + 1);

                // Remove quotes if present
                if (value.length() >= 2 && 
                    ((value.front() == '"' && value.back() == '"') ||
                     (value.front() == '\'' && value.back() == '\''))) {
                    value = value.substr(1, value.length() - 2);
                }

                // Convert value to appropriate type
                ConfigValue config_value = parseValue(value);

                if (current_section.empty()) {
                    root.getChild(key).setValue(config_value);
                } else {
                    root.getChild(current_section).getChild(key).setValue(config_value);
                }
            }
        }

        return root;
    }

    void saveToFile(const ConfigNode& config, const std::string& filename) override {
        std::ofstream file(filename);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot create file: " + filename);
        }
        file << saveToString(config);
    }

    std::string saveToString(const ConfigNode& config) override {
        std::ostringstream stream;
        saveNode(stream, config, "");
        return stream.str();
    }

    std::vector<std::string> getSupportedExtensions() const override {
        return {".ini", ".conf", ".cfg"};
    }

private:
    ConfigValue parseValue(const std::string& str) {
        // Try to parse as boolean
        std::string lower = str;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        if (lower == "true" || lower == "yes" || lower == "on" || lower == "1") {
            return true;
        }
        if (lower == "false" || lower == "no" || lower == "off" || lower == "0") {
            return false;
        }

        // Try to parse as integer
        try {
            size_t pos;
            int64_t int_val = std::stoll(str, &pos);
            if (pos == str.length()) {
                return int_val;
            }
        } catch (...) {}

        // Try to parse as double
        try {
            size_t pos;
            double double_val = std::stod(str, &pos);
            if (pos == str.length()) {
                return double_val;
            }
        } catch (...) {}

        // Default to string
        return str;
    }

    void saveNode(std::ostringstream& stream, const ConfigNode& node, const std::string& section) {
        if (!section.empty()) {
            stream << "[" << section << "]\n";
        }

        for (const auto& key : node.getChildKeys()) {
            const auto& child = node.getChild(key);
            
            if (child.hasValue()) {
                stream << key << " = ";
                std::visit([&stream](const auto& value) {
                    using T = std::decay_t<decltype(value)>;
                    if constexpr (std::is_same_v<T, std::string>) {
                        stream << "\"" << value << "\"";
                    } else if constexpr (std::is_same_v<T, bool>) {
                        stream << (value ? "true" : "false");
                    } else if constexpr (std::is_same_v<T, std::vector<std::string>>) {
                        // Handle vector<string> specially
                        stream << "[";
                        for (size_t i = 0; i < value.size(); ++i) {
                            if (i > 0) stream << ", ";
                            stream << "\"" << value[i] << "\"";
                        }
                        stream << "]";
                    } else {
                        stream << value;
                    }
                }, child.getValue());
                stream << "\n";
            } else if (child.hasChildren()) {
                if (!section.empty()) {
                    stream << "\n";
                }
                saveNode(stream, child, section.empty() ? key : section + "." + key);
                stream << "\n";
            }
        }
    }
};

// Configuration implementation
struct Configuration::Impl {
    static std::unordered_map<std::string, std::unique_ptr<ConfigLoader>> loaders;
    
    static void initializeDefaultLoaders() {
        if (loaders.empty()) {
            loaders["ini"] = std::make_unique<IniLoader>();
            loaders["conf"] = std::make_unique<IniLoader>();
            loaders["cfg"] = std::make_unique<IniLoader>();
        }
    }
};

std::unordered_map<std::string, std::unique_ptr<ConfigLoader>> Configuration::Impl::loaders;

Configuration::Configuration() : pimpl_(std::make_unique<Impl>()) {
    Impl::initializeDefaultLoaders();
}

Configuration::~Configuration() = default;

bool Configuration::loadFromFile(const std::string& filename) {
    try {
        // Determine format from extension
        size_t dot_pos = filename.find_last_of('.');
        if (dot_pos == std::string::npos) {
            spdlog::error("Cannot determine configuration format for file: {}", filename);
            return false;
        }

        std::string ext = filename.substr(dot_pos + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        auto it = pimpl_->loaders.find(ext);
        if (it == pimpl_->loaders.end()) {
            spdlog::error("Unsupported configuration format: {}", ext);
            return false;
        }

        ConfigNode loaded = it->second->loadFromFile(filename);
        root_.merge(loaded);
        spdlog::info("Loaded configuration from: {}", filename);
        return true;

    } catch (const std::exception& e) {
        spdlog::error("Failed to load configuration from {}: {}", filename, e.what());
        return false;
    }
}

bool Configuration::loadFromString(const std::string& content, const std::string& format) {
    try {
        auto it = pimpl_->loaders.find(format);
        if (it == pimpl_->loaders.end()) {
            spdlog::error("Unsupported configuration format: {}", format);
            return false;
        }

        ConfigNode loaded = it->second->loadFromString(content);
        root_.merge(loaded);
        return true;

    } catch (const std::exception& e) {
        spdlog::error("Failed to load configuration from string: {}", e.what());
        return false;
    }
}

bool Configuration::saveToFile(const std::string& filename) const {
    try {
        // Determine format from extension
        size_t dot_pos = filename.find_last_of('.');
        if (dot_pos == std::string::npos) {
            spdlog::error("Cannot determine configuration format for file: {}", filename);
            return false;
        }

        std::string ext = filename.substr(dot_pos + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        auto it = pimpl_->loaders.find(ext);
        if (it == pimpl_->loaders.end()) {
            spdlog::error("Unsupported configuration format: {}", ext);
            return false;
        }

        it->second->saveToFile(root_, filename);
        spdlog::info("Saved configuration to: {}", filename);
        return true;

    } catch (const std::exception& e) {
        spdlog::error("Failed to save configuration to {}: {}", filename, e.what());
        return false;
    }
}

bool Configuration::has(const std::string& path) const {
    try {
        root_.getChildPath(path);
        return true;
    } catch (...) {
        return false;
    }
}

void Configuration::remove(const std::string& path) {
    auto parts = splitPath(path);
    if (parts.empty()) {
        return;
    }

    try {
        if (parts.size() == 1) {
            root_.removeChild(parts[0]);
        } else {
            std::string parent_path;
            for (size_t i = 0; i < parts.size() - 1; ++i) {
                if (!parent_path.empty()) parent_path += ".";
                parent_path += parts[i];
            }
            root_.getChildPath(parent_path).removeChild(parts.back());
        }
    } catch (...) {
        // Path doesn't exist, nothing to remove
    }
}

std::vector<std::string> Configuration::getKeys(const std::string& path) const {
    try {
        if (path.empty()) {
            return root_.getChildKeys();
        } else {
            return root_.getChildPath(path).getChildKeys();
        }
    } catch (...) {
        return {};
    }
}

void Configuration::merge(const Configuration& other) {
    root_.merge(other.root_);
}

void Configuration::setValueAtPath(const std::string& path, ConfigValue value) {
    auto parts = splitPath(path);
    if (parts.empty()) {
        return;
    }

    ConfigNode* current = &root_;
    for (size_t i = 0; i < parts.size() - 1; ++i) {
        current = &current->getChild(parts[i]);
    }
    current->getChild(parts.back()).setValue(std::move(value));
}

std::vector<std::string> Configuration::splitPath(const std::string& path) const {
    std::vector<std::string> parts;
    std::istringstream stream(path);
    std::string part;
    
    while (std::getline(stream, part, '.')) {
        if (!part.empty()) {
            parts.push_back(part);
        }
    }
    
    return parts;
}

void Configuration::registerLoader(const std::string& format, std::unique_ptr<ConfigLoader> loader) {
    Impl::loaders[format] = std::move(loader);
}

std::vector<std::string> Configuration::getAvailableFormats() {
    std::vector<std::string> formats;
    for (const auto& [format, loader] : Impl::loaders) {
        formats.push_back(format);
    }
    return formats;
}

// Factory functions
std::unique_ptr<ConfigLoader> createIniLoader() {
    return std::make_unique<IniLoader>();
}

// Placeholder implementations for JSON and YAML loaders
std::unique_ptr<ConfigLoader> createJsonLoader() {
    // TODO: Implement JSON loader
    return nullptr;
}

std::unique_ptr<ConfigLoader> createYamlLoader() {
    // TODO: Implement YAML loader  
    return nullptr;
}

// ConfigValidator placeholder implementation
struct ConfigValidator::Impl {};

ConfigValidator::ConfigValidator() : pimpl_(std::make_unique<Impl>()) {}
ConfigValidator::~ConfigValidator() = default;

bool ConfigValidator::loadSchema([[maybe_unused]] const std::string& schemaJson) {
    // TODO: Implement schema loading
    return false;
}

bool ConfigValidator::validate([[maybe_unused]] const Configuration& config, [[maybe_unused]] std::vector<std::string>& errors) const {
    // TODO: Implement validation
    return true;
}

bool ConfigValidator::validate([[maybe_unused]] const ConfigNode& node, [[maybe_unused]] std::vector<std::string>& errors) const {
    // TODO: Implement validation
    return true;
}

} // namespace fmus::core

#include <fmus/core/plugin.hpp>
#include <fmus/core/message.hpp>
#include <spdlog/spdlog.h>
#include <filesystem>
#include <dlfcn.h>
#include <unordered_map>
#include <vector>
#include <algorithm>

namespace fmus::core {

// BasePlugin implementation
BasePlugin::BasePlugin(std::string name, std::string version, std::string description)
    : name_(std::move(name))
    , version_(std::move(version))
    , description_(std::move(description)) {
}

bool BasePlugin::initialize(MessageDispatcher* dispatcher) {
    if (initialized_) {
        return true;
    }

    dispatcher_ = dispatcher;
    
    try {
        if (doInitialize()) {
            initialized_ = true;
            spdlog::info("Plugin '{}' initialized successfully", name_);
            return true;
        }
    } catch (const std::exception& e) {
        spdlog::error("Plugin '{}' initialization failed: {}", name_, e.what());
    }
    
    return false;
}

bool BasePlugin::start() {
    if (!initialized_) {
        spdlog::error("Plugin '{}' not initialized", name_);
        return false;
    }
    
    if (running_) {
        return true;
    }

    try {
        if (doStart()) {
            running_ = true;
            spdlog::info("Plugin '{}' started successfully", name_);
            return true;
        }
    } catch (const std::exception& e) {
        spdlog::error("Plugin '{}' start failed: {}", name_, e.what());
    }
    
    return false;
}

void BasePlugin::stop() {
    if (!running_) {
        return;
    }

    try {
        doStop();
        running_ = false;
        spdlog::info("Plugin '{}' stopped", name_);
    } catch (const std::exception& e) {
        spdlog::error("Plugin '{}' stop failed: {}", name_, e.what());
    }
}

void BasePlugin::shutdown() {
    if (running_) {
        stop();
    }

    if (!initialized_) {
        return;
    }

    try {
        doShutdown();
        initialized_ = false;
        dispatcher_ = nullptr;
        spdlog::info("Plugin '{}' shutdown complete", name_);
    } catch (const std::exception& e) {
        spdlog::error("Plugin '{}' shutdown failed: {}", name_, e.what());
    }
}

// PluginManager implementation
struct PluginManager::Impl {
    MessageDispatcher* dispatcher = nullptr;
    std::vector<std::string> plugin_paths;
    std::unordered_map<std::string, PluginInfo> plugins;
    std::unordered_map<std::string, std::unique_ptr<Plugin>> loaded_plugins;
    std::unordered_map<std::string, void*> dynamic_handles;

    ~Impl() {
        // Close all dynamic library handles
        for (auto& [name, handle] : dynamic_handles) {
            if (handle) {
                dlclose(handle);
            }
        }
    }
};

PluginManager::PluginManager() : pimpl_(std::make_unique<Impl>()) {}
PluginManager::~PluginManager() = default;

void PluginManager::setMessageDispatcher(MessageDispatcher* dispatcher) {
    pimpl_->dispatcher = dispatcher;
}

void PluginManager::addPluginPath(const std::string& path) {
    pimpl_->plugin_paths.push_back(path);
    spdlog::debug("Added plugin search path: {}", path);
}

void PluginManager::registerStaticPlugin(const std::string& name, PluginFactory factory) {
    PluginInfo info;
    info.name = name;
    info.factory = std::move(factory);
    info.loaded = false;
    info.initialized = false;
    info.running = false;
    
    pimpl_->plugins[name] = std::move(info);
    spdlog::debug("Registered static plugin: {}", name);
}

void PluginManager::discoverPlugins() {
    for (const auto& path : pimpl_->plugin_paths) {
        if (!std::filesystem::exists(path)) {
            spdlog::debug("Plugin path does not exist: {}", path);
            continue;
        }

        try {
            for (const auto& entry : std::filesystem::directory_iterator(path)) {
                if (entry.is_regular_file()) {
                    auto filename = entry.path().filename().string();
                    
                    // Look for shared libraries
                    if (filename.ends_with(".so") || filename.ends_with(".dylib") || filename.ends_with(".dll")) {
                        auto plugin_name = filename.substr(0, filename.find_last_of('.'));
                        
                        // Remove lib prefix if present
                        if (plugin_name.starts_with("lib")) {
                            plugin_name = plugin_name.substr(3);
                        }

                        if (pimpl_->plugins.find(plugin_name) == pimpl_->plugins.end()) {
                            PluginInfo info;
                            info.name = plugin_name;
                            info.filename = entry.path().string();
                            info.loaded = false;
                            info.initialized = false;
                            info.running = false;
                            
                            pimpl_->plugins[plugin_name] = std::move(info);
                            spdlog::debug("Discovered plugin: {} at {}", plugin_name, info.filename);
                        }
                    }
                }
            }
        } catch (const std::exception& e) {
            spdlog::warn("Error discovering plugins in {}: {}", path, e.what());
        }
    }
}

bool PluginManager::loadPlugin(const std::string& name) {
    auto it = pimpl_->plugins.find(name);
    if (it == pimpl_->plugins.end()) {
        spdlog::error("Plugin not found: {}", name);
        return false;
    }

    auto& info = it->second;
    if (info.loaded) {
        return true;
    }

    try {
        std::unique_ptr<Plugin> plugin;

        if (info.factory) {
            // Static plugin
            plugin = info.factory();
        } else if (!info.filename.empty()) {
            // Dynamic plugin
            void* handle = dlopen(info.filename.c_str(), RTLD_LAZY);
            if (!handle) {
                spdlog::error("Failed to load plugin {}: {}", name, dlerror());
                return false;
            }

            // Look for the createPlugin function
            typedef std::unique_ptr<Plugin> (*CreatePluginFunc)();
            CreatePluginFunc createPlugin = (CreatePluginFunc) dlsym(handle, "createPlugin");
            
            if (!createPlugin) {
                spdlog::error("Plugin {} does not export createPlugin function", name);
                dlclose(handle);
                return false;
            }

            plugin = createPlugin();
            pimpl_->dynamic_handles[name] = handle;
        } else {
            spdlog::error("Plugin {} has no factory or filename", name);
            return false;
        }

        if (!plugin) {
            spdlog::error("Failed to create plugin instance: {}", name);
            return false;
        }

        // Update plugin info
        info.version = plugin->getVersion();
        info.description = plugin->getDescription();
        info.dependencies = plugin->getDependencies();
        info.loaded = true;

        pimpl_->loaded_plugins[name] = std::move(plugin);
        spdlog::info("Loaded plugin: {} v{}", name, info.version);
        return true;

    } catch (const std::exception& e) {
        spdlog::error("Exception loading plugin {}: {}", name, e.what());
        return false;
    }
}

void PluginManager::loadAllPlugins() {
    for (const auto& [name, info] : pimpl_->plugins) {
        if (!info.loaded) {
            loadPlugin(name);
        }
    }
}

bool PluginManager::initializePlugin(const std::string& name) {
    auto plugin_it = pimpl_->loaded_plugins.find(name);
    if (plugin_it == pimpl_->loaded_plugins.end()) {
        spdlog::error("Plugin not loaded: {}", name);
        return false;
    }

    auto info_it = pimpl_->plugins.find(name);
    if (info_it == pimpl_->plugins.end()) {
        return false;
    }

    auto& info = info_it->second;
    if (info.initialized) {
        return true;
    }

    // Check dependencies
    for (const auto& dep : info.dependencies) {
        auto dep_it = pimpl_->plugins.find(dep);
        if (dep_it == pimpl_->plugins.end() || !dep_it->second.initialized) {
            spdlog::error("Plugin {} dependency not satisfied: {}", name, dep);
            return false;
        }
    }

    if (plugin_it->second->initialize(pimpl_->dispatcher)) {
        info.initialized = true;
        return true;
    }

    return false;
}

void PluginManager::initializeAllPlugins() {
    // Simple dependency resolution - keep trying until no more progress
    bool progress = true;
    while (progress) {
        progress = false;
        for (const auto& [name, info] : pimpl_->plugins) {
            if (info.loaded && !info.initialized) {
                if (initializePlugin(name)) {
                    progress = true;
                }
            }
        }
    }
}

bool PluginManager::startPlugin(const std::string& name) {
    auto plugin_it = pimpl_->loaded_plugins.find(name);
    if (plugin_it == pimpl_->loaded_plugins.end()) {
        return false;
    }

    auto info_it = pimpl_->plugins.find(name);
    if (info_it == pimpl_->plugins.end()) {
        return false;
    }

    auto& info = info_it->second;
    if (!info.initialized) {
        spdlog::error("Plugin not initialized: {}", name);
        return false;
    }

    if (info.running) {
        return true;
    }

    if (plugin_it->second->start()) {
        info.running = true;
        return true;
    }

    return false;
}

void PluginManager::startAllPlugins() {
    for (const auto& [name, info] : pimpl_->plugins) {
        if (info.initialized && !info.running) {
            startPlugin(name);
        }
    }
}

void PluginManager::stopPlugin(const std::string& name) {
    auto plugin_it = pimpl_->loaded_plugins.find(name);
    if (plugin_it != pimpl_->loaded_plugins.end()) {
        plugin_it->second->stop();
        
        auto info_it = pimpl_->plugins.find(name);
        if (info_it != pimpl_->plugins.end()) {
            info_it->second.running = false;
        }
    }
}

void PluginManager::stopAllPlugins() {
    for (const auto& [name, plugin] : pimpl_->loaded_plugins) {
        plugin->stop();
        pimpl_->plugins[name].running = false;
    }
}

void PluginManager::shutdownPlugin(const std::string& name) {
    auto plugin_it = pimpl_->loaded_plugins.find(name);
    if (plugin_it != pimpl_->loaded_plugins.end()) {
        plugin_it->second->shutdown();
        
        auto info_it = pimpl_->plugins.find(name);
        if (info_it != pimpl_->plugins.end()) {
            info_it->second.initialized = false;
            info_it->second.running = false;
        }
    }
}

void PluginManager::shutdownAllPlugins() {
    for (const auto& [name, plugin] : pimpl_->loaded_plugins) {
        plugin->shutdown();
        pimpl_->plugins[name].initialized = false;
        pimpl_->plugins[name].running = false;
    }
}

const PluginInfo* PluginManager::getPluginInfo(const std::string& name) const {
    auto it = pimpl_->plugins.find(name);
    return it != pimpl_->plugins.end() ? &it->second : nullptr;
}

std::vector<const PluginInfo*> PluginManager::getAllPluginInfo() const {
    std::vector<const PluginInfo*> result;
    for (const auto& [name, info] : pimpl_->plugins) {
        result.push_back(&info);
    }
    return result;
}

Plugin* PluginManager::getPlugin(const std::string& name) const {
    auto it = pimpl_->loaded_plugins.find(name);
    return it != pimpl_->loaded_plugins.end() ? it->second.get() : nullptr;
}

bool PluginManager::isPluginLoaded(const std::string& name) const {
    auto it = pimpl_->plugins.find(name);
    return it != pimpl_->plugins.end() && it->second.loaded;
}

bool PluginManager::isPluginRunning(const std::string& name) const {
    auto it = pimpl_->plugins.find(name);
    return it != pimpl_->plugins.end() && it->second.running;
}

} // namespace fmus::core

#pragma once

#include <string>
#include <memory>
#include <vector>
#include <functional>
#include <unordered_map>

namespace fmus::core {

class MessageDispatcher;

/**
 * @brief Plugin interface for extending FMUS-BTS functionality
 */
class Plugin {
public:
    virtual ~Plugin() = default;

    /**
     * @brief Get the plugin name
     */
    virtual std::string getName() const = 0;

    /**
     * @brief Get the plugin version
     */
    virtual std::string getVersion() const = 0;

    /**
     * @brief Get plugin description
     */
    virtual std::string getDescription() const = 0;

    /**
     * @brief Get plugin dependencies
     */
    virtual std::vector<std::string> getDependencies() const { return {}; }

    /**
     * @brief Initialize the plugin
     * @param dispatcher Message dispatcher for communication
     * @return true if initialization successful
     */
    virtual bool initialize(MessageDispatcher* dispatcher) = 0;

    /**
     * @brief Start the plugin
     * @return true if start successful
     */
    virtual bool start() = 0;

    /**
     * @brief Stop the plugin
     */
    virtual void stop() = 0;

    /**
     * @brief Shutdown and cleanup the plugin
     */
    virtual void shutdown() = 0;

    /**
     * @brief Check if plugin is running
     */
    virtual bool isRunning() const = 0;

    /**
     * @brief Get plugin configuration schema
     */
    virtual std::string getConfigSchema() const { return "{}"; }
};

/**
 * @brief Plugin factory function type
 */
using PluginFactory = std::function<std::unique_ptr<Plugin>()>;

/**
 * @brief Plugin information structure
 */
struct PluginInfo {
    std::string name;
    std::string version;
    std::string description;
    std::string filename;
    std::vector<std::string> dependencies;
    PluginFactory factory;
    bool loaded = false;
    bool initialized = false;
    bool running = false;
};

/**
 * @brief Plugin manager for loading and managing plugins
 */
class PluginManager {
public:
    PluginManager();
    ~PluginManager();

    // Non-copyable, non-movable
    PluginManager(const PluginManager&) = delete;
    PluginManager& operator=(const PluginManager&) = delete;
    PluginManager(PluginManager&&) = delete;
    PluginManager& operator=(PluginManager&&) = delete;

    /**
     * @brief Set the message dispatcher
     */
    void setMessageDispatcher(MessageDispatcher* dispatcher);

    /**
     * @brief Add a plugin search path
     */
    void addPluginPath(const std::string& path);

    /**
     * @brief Register a static plugin
     */
    void registerStaticPlugin(const std::string& name, PluginFactory factory);

    /**
     * @brief Discover plugins in search paths
     */
    void discoverPlugins();

    /**
     * @brief Load a specific plugin
     */
    bool loadPlugin(const std::string& name);

    /**
     * @brief Load all discovered plugins
     */
    void loadAllPlugins();

    /**
     * @brief Initialize a specific plugin
     */
    bool initializePlugin(const std::string& name);

    /**
     * @brief Initialize all loaded plugins
     */
    void initializeAllPlugins();

    /**
     * @brief Start a specific plugin
     */
    bool startPlugin(const std::string& name);

    /**
     * @brief Start all initialized plugins
     */
    void startAllPlugins();

    /**
     * @brief Stop a specific plugin
     */
    void stopPlugin(const std::string& name);

    /**
     * @brief Stop all running plugins
     */
    void stopAllPlugins();

    /**
     * @brief Shutdown a specific plugin
     */
    void shutdownPlugin(const std::string& name);

    /**
     * @brief Shutdown all plugins
     */
    void shutdownAllPlugins();

    /**
     * @brief Get plugin information
     */
    const PluginInfo* getPluginInfo(const std::string& name) const;

    /**
     * @brief Get all plugin information
     */
    std::vector<const PluginInfo*> getAllPluginInfo() const;

    /**
     * @brief Get a loaded plugin instance
     */
    Plugin* getPlugin(const std::string& name) const;

    /**
     * @brief Check if a plugin is loaded
     */
    bool isPluginLoaded(const std::string& name) const;

    /**
     * @brief Check if a plugin is running
     */
    bool isPluginRunning(const std::string& name) const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * @brief Base class for implementing plugins
 */
class BasePlugin : public Plugin {
public:
    BasePlugin(std::string name, std::string version, std::string description);
    virtual ~BasePlugin() = default;

    std::string getName() const override { return name_; }
    std::string getVersion() const override { return version_; }
    std::string getDescription() const override { return description_; }

    bool initialize(MessageDispatcher* dispatcher) override;
    bool start() override;
    void stop() override;
    void shutdown() override;
    bool isRunning() const override { return running_; }

protected:
    /**
     * @brief Override this method to perform plugin-specific initialization
     */
    virtual bool doInitialize() { return true; }

    /**
     * @brief Override this method to perform plugin-specific startup
     */
    virtual bool doStart() { return true; }

    /**
     * @brief Override this method to perform plugin-specific shutdown
     */
    virtual void doStop() {}

    /**
     * @brief Override this method to perform plugin-specific cleanup
     */
    virtual void doShutdown() {}

    /**
     * @brief Get the message dispatcher
     */
    MessageDispatcher* getDispatcher() const { return dispatcher_; }

private:
    std::string name_;
    std::string version_;
    std::string description_;
    MessageDispatcher* dispatcher_ = nullptr;
    bool initialized_ = false;
    bool running_ = false;
};

} // namespace fmus::core

/**
 * @brief Macro to define a plugin entry point
 */
#define FMUS_PLUGIN_ENTRY_POINT(PluginClass) \
    extern "C" { \
        std::unique_ptr<fmus::core::Plugin> createPlugin() { \
            return std::make_unique<PluginClass>(); \
        } \
    }

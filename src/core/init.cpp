#include <fmus/core/init.hpp>
#include <fmus/core/message.hpp>
#include <fmus/core/plugin.hpp>
#include <fmus/core/config.hpp>
#include <fmus/core/threading.hpp>
#include <spdlog/spdlog.h>
#include <fmt/format.h>
#include <memory>
#include <atomic>

namespace fmus::core {

// Global state
static std::atomic<bool> g_initialized{false};
static std::unique_ptr<MessageDispatcher> g_dispatcher;
static std::unique_ptr<PluginManager> g_plugin_manager;
static std::unique_ptr<Configuration> g_config;
static std::unique_ptr<ThreadPool> g_thread_pool;

struct InitOptions::Impl {
    std::string config_path;
    std::string log_level{"info"};
    std::string transceiver_type{"uhd"};
    int engine_threads{0}; // 0 = auto-detect
    std::string plugin_path{"plugins"};
};

InitOptions::InitOptions() : pimpl_(std::make_unique<Impl>()) {}
InitOptions::~InitOptions() = default;

InitOptions& InitOptions::setConfigPath(std::string path) {
    pimpl_->config_path = std::move(path);
    return *this;
}

InitOptions& InitOptions::setLogLevel(std::string level) {
    pimpl_->log_level = std::move(level);
    return *this;
}

InitOptions& InitOptions::setTransceiverType(std::string type) {
    pimpl_->transceiver_type = std::move(type);
    return *this;
}

InitOptions& InitOptions::setEngineThreads(int threads) {
    pimpl_->engine_threads = threads;
    return *this;
}

InitOptions& InitOptions::setPluginPath(std::string path) {
    pimpl_->plugin_path = std::move(path);
    return *this;
}

const std::string& InitOptions::getConfigPath() const {
    return pimpl_->config_path;
}

const std::string& InitOptions::getLogLevel() const {
    return pimpl_->log_level;
}

const std::string& InitOptions::getTransceiverType() const {
    return pimpl_->transceiver_type;
}

int InitOptions::getEngineThreads() const {
    return pimpl_->engine_threads;
}

const std::string& InitOptions::getPluginPath() const {
    return pimpl_->plugin_path;
}

bool initialize(const InitOptions& options) {
    try {
        if (g_initialized.load()) {
            spdlog::warn("FMUS-BTS already initialized");
            return true;
        }

        // Set up logging
        spdlog::set_level(spdlog::level::from_str(options.getLogLevel()));
        spdlog::info("Initializing FMUS-BTS...");
        spdlog::info("Config path: {}", options.getConfigPath());
        spdlog::info("Transceiver type: {}", options.getTransceiverType());
        spdlog::info("Engine threads: {}", options.getEngineThreads());
        spdlog::info("Plugin path: {}", options.getPluginPath());

        // Initialize configuration system
        g_config = std::make_unique<Configuration>();
        if (!options.getConfigPath().empty()) {
            if (!g_config->loadFromFile(options.getConfigPath())) {
                spdlog::warn("Failed to load configuration from: {}", options.getConfigPath());
            }
        }

        // Initialize thread pool
        size_t thread_count = options.getEngineThreads() > 0
            ? static_cast<size_t>(options.getEngineThreads())
            : std::thread::hardware_concurrency();
        g_thread_pool = std::make_unique<ThreadPool>(thread_count);
        g_thread_pool->start();
        spdlog::info("Started thread pool with {} threads", thread_count);

        // Initialize message dispatcher
        g_dispatcher = createMessageDispatcher();
        g_dispatcher->start();
        spdlog::info("Started message dispatcher");

        // Initialize plugin manager
        g_plugin_manager = std::make_unique<PluginManager>();
        g_plugin_manager->setMessageDispatcher(g_dispatcher.get());
        g_plugin_manager->addPluginPath(options.getPluginPath());

        // Discover and load plugins
        g_plugin_manager->discoverPlugins();
        g_plugin_manager->loadAllPlugins();
        g_plugin_manager->initializeAllPlugins();
        spdlog::info("Initialized plugin system");

        g_initialized.store(true);
        spdlog::info("FMUS-BTS initialization complete");
        return true;

    } catch (const std::exception& e) {
        spdlog::error("Failed to initialize: {}", e.what());
        shutdown();
        return false;
    }
}

void shutdown() {
    try {
        if (!g_initialized.load()) {
            return;
        }

        spdlog::info("Shutting down FMUS-BTS...");

        // Shutdown plugins
        if (g_plugin_manager) {
            g_plugin_manager->stopAllPlugins();
            g_plugin_manager->shutdownAllPlugins();
            g_plugin_manager.reset();
            spdlog::info("Plugin system shutdown complete");
        }

        // Shutdown message dispatcher
        if (g_dispatcher) {
            g_dispatcher->stop();
            g_dispatcher.reset();
            spdlog::info("Message dispatcher shutdown complete");
        }

        // Shutdown thread pool
        if (g_thread_pool) {
            g_thread_pool->stop();
            g_thread_pool.reset();
            spdlog::info("Thread pool shutdown complete");
        }

        // Cleanup configuration
        g_config.reset();

        g_initialized.store(false);
        spdlog::info("FMUS-BTS shutdown complete");

    } catch (const std::exception& e) {
        spdlog::error("Error during shutdown: {}", e.what());
    }
}

bool isInitialized() {
    return g_initialized.load();
}
} 
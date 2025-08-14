#include <fmus/core/init.hpp>
#include <fmus/core/config.hpp>
#include <fmus/bts/bts_manager.hpp>
#include <spdlog/spdlog.h>
#include <iostream>
#include <cstdlib>
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>

// Global flag for graceful shutdown
std::atomic<bool> g_shutdown_requested{false};

void signalHandler(int signal) {
    spdlog::info("Received signal {}, requesting shutdown...", signal);
    g_shutdown_requested.store(true);
}

int main(int argc, char* argv[]) {
    // Set up signal handlers for graceful shutdown
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // Parse command line arguments
    std::string config_path = "config/fmus.conf";
    std::string log_level = "info";
    std::string transceiver_type = "uhd";

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--config" && i + 1 < argc) {
            config_path = argv[++i];
        } else if (arg == "--log-level" && i + 1 < argc) {
            log_level = argv[++i];
        } else if (arg == "--transceiver" && i + 1 < argc) {
            transceiver_type = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "FMUS-BTS - Modern GSM Base Transceiver Station\n\n";
            std::cout << "Usage: " << argv[0] << " [options]\n\n";
            std::cout << "Options:\n";
            std::cout << "  --config PATH       Configuration file path (default: config/fmus.conf)\n";
            std::cout << "  --log-level LEVEL   Log level: trace, debug, info, warn, error (default: info)\n";
            std::cout << "  --transceiver TYPE  Transceiver type: uhd, bladerf, dummy (default: uhd)\n";
            std::cout << "  --help, -h          Show this help message\n";
            return EXIT_SUCCESS;
        }
    }

    // Initialize the core system
    fmus::core::InitOptions options;
    options.setConfigPath(config_path)
           .setLogLevel(log_level)
           .setTransceiverType(transceiver_type)
           .setEngineThreads(4)
           .setPluginPath("plugins");

    if (!fmus::core::initialize(options)) {
        std::cerr << "Failed to initialize FMUS-BTS core system\n";
        return EXIT_FAILURE;
    }

    spdlog::info("FMUS-BTS starting up...");
    spdlog::info("Configuration: {}", config_path);
    spdlog::info("Log level: {}", log_level);
    spdlog::info("Transceiver: {}", transceiver_type);

    // TODO: Get message dispatcher from core system
    // For now, create a temporary one
    auto dispatcher = fmus::core::createMessageDispatcher();
    dispatcher->start();

    // Create and initialize BTS manager
    fmus::bts::BTSManager bts_manager(dispatcher.get());

    // Load BTS configuration
    fmus::bts::BTSConfig bts_config;
    // TODO: Load from configuration file
    // For now, use defaults

    if (!bts_manager.initialize(bts_config)) {
        spdlog::error("Failed to initialize BTS manager");
        fmus::core::shutdown();
        return EXIT_FAILURE;
    }

    if (!bts_manager.start()) {
        spdlog::error("Failed to start BTS");
        fmus::core::shutdown();
        return EXIT_FAILURE;
    }

    spdlog::info("FMUS-BTS is now running. Press Ctrl+C to stop.");

    // Main application loop
    while (!g_shutdown_requested.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        // TODO: Add periodic tasks here
        // - Statistics collection
        // - Health monitoring
        // - Configuration updates
    }

    spdlog::info("Shutting down FMUS-BTS...");

    // Graceful shutdown
    bts_manager.stop();
    bts_manager.shutdown();

    dispatcher->stop();

    fmus::core::shutdown();

    spdlog::info("FMUS-BTS shutdown complete");
    return EXIT_SUCCESS;
}
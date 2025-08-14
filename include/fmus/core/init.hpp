#pragma once

#include <string>
#include <memory>

namespace fmus::core {

class InitOptions {
public:
    InitOptions();
    ~InitOptions();

    InitOptions& setConfigPath(std::string path);
    InitOptions& setLogLevel(std::string level);
    InitOptions& setTransceiverType(std::string type);
    InitOptions& setEngineThreads(int threads);
    InitOptions& setPluginPath(std::string path);

    const std::string& getConfigPath() const;
    const std::string& getLogLevel() const;
    const std::string& getTransceiverType() const;
    int getEngineThreads() const;
    const std::string& getPluginPath() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

bool initialize(const InitOptions& options);
void shutdown();
bool isInitialized();

} // namespace fmus::core
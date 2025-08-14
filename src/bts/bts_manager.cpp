#include <fmus/bts/bts_manager.hpp>
#include <fmus/core/message.hpp>
#include <fmus/core/config.hpp>
#include <fmus/transceiver/transceiver.hpp>
#include <spdlog/spdlog.h>
#include <unordered_map>
#include <mutex>
#include <thread>
#include <atomic>

namespace fmus::bts {

// BTSConfig implementation
bool BTSConfig::loadFromConfig(const core::Configuration& config) {
    try {
        // Network identity
        mcc = config.get<std::string>("network.mcc", mcc);
        mnc = config.get<std::string>("network.mnc", mnc);
        lac = config.get<int64_t>("network.lac", lac);
        cell_id = config.get<int64_t>("network.cell_id", cell_id);
        
        // Radio parameters
        arfcn = config.get<int64_t>("radio.arfcn", arfcn);
        std::string band_str = config.get<std::string>("radio.band", "GSM900");
        if (band_str == "GSM850") band = gsm::FrequencyBand::GSM850;
        else if (band_str == "GSM900") band = gsm::FrequencyBand::GSM900;
        else if (band_str == "DCS1800") band = gsm::FrequencyBand::DCS1800;
        else if (band_str == "PCS1900") band = gsm::FrequencyBand::PCS1900;
        
        tx_power = config.get<double>("radio.tx_power", tx_power);
        
        // Transceiver settings
        transceiver_type = config.get<std::string>("transceiver.type", transceiver_type);
        device_args = config.get<std::string>("transceiver.device_args", device_args);
        sample_rate = config.get<double>("transceiver.sample_rate", sample_rate);
        gain = config.get<double>("transceiver.gain", gain);
        
        // Channel configuration
        num_sdcch = config.get<int64_t>("channels.num_sdcch", num_sdcch);
        num_tch = config.get<int64_t>("channels.num_tch", num_tch);
        
        // Security
        encryption_enabled = config.get<bool>("security.encryption_enabled", encryption_enabled);
        cipher_algorithm = config.get<std::string>("security.cipher_algorithm", cipher_algorithm);
        
        spdlog::info("Loaded BTS configuration: MCC={}, MNC={}, LAC={}, Cell={}", 
                    mcc, mnc, lac, cell_id);
        return true;
        
    } catch (const std::exception& e) {
        spdlog::error("Failed to load BTS configuration: {}", e.what());
        return false;
    }
}

// BTSManager implementation
struct BTSManager::Impl {
    core::MessageDispatcher* dispatcher;
    BTSConfig config;
    std::unique_ptr<transceiver::Transceiver> transceiver;
    
    // State
    std::atomic<bool> initialized{false};
    std::atomic<bool> running{false};
    
    // Mobile stations
    std::unordered_map<gsm::IMSI, MobileStation> mobile_stations;
    std::mutex mobile_stations_mutex;
    
    // Channel allocations
    std::vector<ChannelAllocation> channels;
    std::mutex channels_mutex;
    
    // Statistics
    BTSStatistics statistics;
    std::mutex statistics_mutex;
    
    // Worker threads
    std::thread system_info_thread;
    std::thread maintenance_thread;
    
    explicit Impl(core::MessageDispatcher* disp) : dispatcher(disp) {
        statistics.start_time = std::chrono::steady_clock::now();
        statistics.last_update = statistics.start_time;
    }
    
    ~Impl() {
        if (running.load()) {
            stop();
        }
    }
    
    bool initialize(const BTSConfig& cfg) {
        if (initialized.load()) {
            return true;
        }
        
        config = cfg;
        
        // Initialize transceiver
        transceiver::Transceiver::Config tx_config;
        tx_config.type = config.transceiver_type;
        tx_config.device_args = config.device_args;
        tx_config.sample_rate = config.sample_rate;
        tx_config.center_freq = gsm::FrequencyCalculator::arfcnToFrequency(config.arfcn, config.band);
        tx_config.gain = config.gain;
        
        transceiver = std::make_unique<transceiver::Transceiver>(tx_config);
        
        // Initialize channel allocations
        initializeChannels();
        
        // Register message handlers
        registerMessageHandlers();
        
        initialized.store(true);
        spdlog::info("BTS manager initialized successfully");
        return true;
    }
    
    bool start() {
        if (!initialized.load()) {
            spdlog::error("BTS manager not initialized");
            return false;
        }
        
        if (running.load()) {
            return true;
        }
        
        // Start transceiver
        if (!transceiver->start()) {
            spdlog::error("Failed to start transceiver");
            return false;
        }
        
        // Start worker threads
        running.store(true);
        system_info_thread = std::thread(&Impl::systemInfoWorker, this);
        maintenance_thread = std::thread(&Impl::maintenanceWorker, this);
        
        spdlog::info("BTS started successfully on ARFCN {} ({})", 
                    config.arfcn, gsm::FrequencyCalculator::arfcnToFrequency(config.arfcn, config.band));
        return true;
    }
    
    void stop() {
        if (!running.load()) {
            return;
        }
        
        running.store(false);
        
        // Stop worker threads
        if (system_info_thread.joinable()) {
            system_info_thread.join();
        }
        if (maintenance_thread.joinable()) {
            maintenance_thread.join();
        }
        
        // Disconnect all mobile stations
        {
            std::lock_guard<std::mutex> lock(mobile_stations_mutex);
            for (auto& [imsi, ms] : mobile_stations) {
                ms.state = MobileStation::State::Detached;
            }
            mobile_stations.clear();
        }
        
        // Stop transceiver
        if (transceiver) {
            transceiver->stop();
        }
        
        spdlog::info("BTS stopped");
    }
    
    void initializeChannels() {
        std::lock_guard<std::mutex> lock(channels_mutex);
        channels.clear();
        
        // Initialize SDCCH channels
        for (uint8_t i = 0; i < config.num_sdcch; ++i) {
            ChannelAllocation alloc;
            alloc.type = gsm::ChannelType::SDCCH;
            alloc.timeslot = 0; // SDCCH typically on TS0
            alloc.arfcn = config.arfcn;
            alloc.allocated = false;
            channels.push_back(alloc);
        }
        
        // Initialize TCH channels
        for (uint8_t i = 0; i < config.num_tch; ++i) {
            ChannelAllocation alloc;
            alloc.type = gsm::ChannelType::TCH_F;
            alloc.timeslot = i + 1; // TCH on TS1-7
            alloc.arfcn = config.arfcn;
            alloc.allocated = false;
            channels.push_back(alloc);
        }
        
        spdlog::info("Initialized {} SDCCH and {} TCH channels", config.num_sdcch, config.num_tch);
    }
    
    void registerMessageHandlers() {
        // Register handlers for BTS messages
        auto channel_request_handler = std::make_shared<core::TypedMessageHandler<ChannelRequestData>>(
            "bts_channel_request",
            [this](std::unique_ptr<core::TypedMessage<ChannelRequestData>> msg) {
                return handleChannelRequest(msg->getData());
            }
        );
        dispatcher->registerHandler(messages::CHANNEL_REQUEST, channel_request_handler);
        
        auto location_update_handler = std::make_shared<core::TypedMessageHandler<LocationUpdateData>>(
            "bts_location_update",
            [this](std::unique_ptr<core::TypedMessage<LocationUpdateData>> msg) {
                return handleLocationUpdate(msg->getData());
            }
        );
        dispatcher->registerHandler(messages::LOCATION_UPDATE, location_update_handler);
        
        spdlog::debug("Registered BTS message handlers");
    }
    
    bool handleChannelRequest(const ChannelRequestData& data) {
        std::lock_guard<std::mutex> lock(channels_mutex);
        
        // Find available channel of requested type
        for (auto& channel : channels) {
            if (channel.type == data.requested_type && !channel.allocated) {
                channel.allocated = true;
                channel.assigned_imsi = data.imsi;
                channel.allocation_time = std::chrono::steady_clock::now();
                
                spdlog::info("Allocated {} channel on TS{} to IMSI {}", 
                           static_cast<int>(channel.type), channel.timeslot, data.imsi);
                
                // Update statistics
                {
                    std::lock_guard<std::mutex> stats_lock(statistics_mutex);
                    statistics.channel_requests++;
                    statistics.channel_allocations++;
                }
                
                return true;
            }
        }
        
        spdlog::warn("No available {} channels for IMSI {}", 
                    static_cast<int>(data.requested_type), data.imsi);
        
        // Update statistics
        {
            std::lock_guard<std::mutex> stats_lock(statistics_mutex);
            statistics.channel_requests++;
            statistics.channel_failures++;
        }
        
        return false;
    }
    
    bool handleLocationUpdate(const LocationUpdateData& data) {
        std::lock_guard<std::mutex> lock(mobile_stations_mutex);
        
        auto& ms = mobile_stations[data.imsi];
        ms.imsi = data.imsi;
        ms.current_lac = data.new_lac;
        ms.current_cell = config.cell_id;
        ms.last_activity = std::chrono::steady_clock::now();
        ms.state = MobileStation::State::LocationUpdating;
        
        spdlog::info("Location update for IMSI {}: LAC {} -> {}", 
                    data.imsi, data.old_lac, data.new_lac);
        
        // Update statistics
        {
            std::lock_guard<std::mutex> stats_lock(statistics_mutex);
            if (mobile_stations.size() > statistics.active_connections) {
                statistics.total_connections++;
            }
            statistics.active_connections = mobile_stations.size();
        }
        
        return true;
    }
    
    void systemInfoWorker() {
        spdlog::debug("System information worker started");
        
        while (running.load()) {
            // Broadcast system information
            auto system_info = generateSystemInformation();
            
            // TODO: Send system information via transceiver
            // This would involve encoding the system information and
            // transmitting it on the BCCH
            
            // Sleep for system information broadcast interval (typically 235ms)
            std::this_thread::sleep_for(std::chrono::milliseconds(235));
        }
        
        spdlog::debug("System information worker stopped");
    }
    
    void maintenanceWorker() {
        spdlog::debug("Maintenance worker started");
        
        while (running.load()) {
            // Perform periodic maintenance tasks
            cleanupInactiveMobileStations();
            updateStatistics();
            
            // Sleep for maintenance interval (1 second)
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        
        spdlog::debug("Maintenance worker stopped");
    }
    
    void cleanupInactiveMobileStations() {
        std::lock_guard<std::mutex> lock(mobile_stations_mutex);
        auto now = std::chrono::steady_clock::now();
        
        auto it = mobile_stations.begin();
        while (it != mobile_stations.end()) {
            auto inactive_time = std::chrono::duration_cast<std::chrono::minutes>(
                now - it->second.last_activity);
            
            // Remove mobile stations inactive for more than 30 minutes
            if (inactive_time.count() > 30) {
                spdlog::info("Removing inactive mobile station: {}", it->first);
                it = mobile_stations.erase(it);
            } else {
                ++it;
            }
        }
    }
    
    void updateStatistics() {
        std::lock_guard<std::mutex> stats_lock(statistics_mutex);
        std::lock_guard<std::mutex> ms_lock(mobile_stations_mutex);
        
        statistics.active_connections = mobile_stations.size();
        statistics.last_update = std::chrono::steady_clock::now();
    }
    
    std::vector<uint8_t> generateSystemInformation() {
        // TODO: Generate proper GSM system information messages
        // This would include:
        // - System Information Type 1 (cell channel description)
        // - System Information Type 2 (neighbor cell description)
        // - System Information Type 3 (cell identity and location area)
        // - System Information Type 4 (location area identity and cell selection parameters)
        
        std::vector<uint8_t> system_info;
        
        // Placeholder system information
        system_info.push_back(0x06); // Protocol discriminator
        system_info.push_back(0x1B); // System Information Type 3
        
        // Add MCC, MNC, LAC, Cell ID
        // This is a simplified version - real implementation would be more complex
        
        return system_info;
    }
};

// Public interface implementation
BTSManager::BTSManager(core::MessageDispatcher* dispatcher) 
    : pimpl_(std::make_unique<Impl>(dispatcher)) {}

BTSManager::~BTSManager() = default;

bool BTSManager::initialize(const BTSConfig& config) {
    return pimpl_->initialize(config);
}

bool BTSManager::start() {
    return pimpl_->start();
}

void BTSManager::stop() {
    pimpl_->stop();
}

void BTSManager::shutdown() {
    stop();
    pimpl_->initialized.store(false);
}

bool BTSManager::isRunning() const {
    return pimpl_->running.load();
}

const BTSConfig& BTSManager::getConfig() const {
    return pimpl_->config;
}

bool BTSManager::updateConfig([[maybe_unused]] const BTSConfig& config) {
    // TODO: Implement runtime configuration update
    return false;
}

BTSStatistics BTSManager::getStatistics() const {
    std::lock_guard<std::mutex> lock(pimpl_->statistics_mutex);
    return pimpl_->statistics;
}

void BTSManager::resetStatistics() {
    std::lock_guard<std::mutex> lock(pimpl_->statistics_mutex);
    pimpl_->statistics = BTSStatistics{};
    pimpl_->statistics.start_time = std::chrono::steady_clock::now();
}

std::vector<MobileStation> BTSManager::getActiveMobileStations() const {
    std::lock_guard<std::mutex> lock(pimpl_->mobile_stations_mutex);
    std::vector<MobileStation> result;
    result.reserve(pimpl_->mobile_stations.size());
    
    for (const auto& [imsi, ms] : pimpl_->mobile_stations) {
        result.push_back(ms);
    }
    
    return result;
}

const MobileStation* BTSManager::getMobileStation(const gsm::IMSI& imsi) const {
    std::lock_guard<std::mutex> lock(pimpl_->mobile_stations_mutex);
    auto it = pimpl_->mobile_stations.find(imsi);
    return it != pimpl_->mobile_stations.end() ? &it->second : nullptr;
}

std::vector<ChannelAllocation> BTSManager::getChannelAllocations() const {
    std::lock_guard<std::mutex> lock(pimpl_->channels_mutex);
    return pimpl_->channels;
}

bool BTSManager::disconnectMobileStation(const gsm::IMSI& imsi, const std::string& reason) {
    std::lock_guard<std::mutex> lock(pimpl_->mobile_stations_mutex);
    auto it = pimpl_->mobile_stations.find(imsi);
    if (it != pimpl_->mobile_stations.end()) {
        it->second.state = MobileStation::State::Detached;
        spdlog::info("Disconnected mobile station {}: {}", imsi, reason);
        pimpl_->mobile_stations.erase(it);
        return true;
    }
    return false;
}

bool BTSManager::sendSMS(const gsm::IMSI& imsi, const std::string& message, const std::string& sender) {
    // TODO: Implement SMS sending
    spdlog::info("SMS to {}: {} (from: {})", imsi, message, sender);
    return false;
}

bool BTSManager::initiateCall(const gsm::IMSI& imsi, const std::string& caller_number) {
    // TODO: Implement call initiation
    spdlog::info("Initiating call to {} from {}", imsi, caller_number);
    return false;
}

std::vector<uint8_t> BTSManager::getSystemInformation() const {
    return pimpl_->generateSystemInformation();
}

bool BTSManager::handleEmergencyCall(const gsm::IMSI& imsi, const std::string& emergency_number) {
    if (!pimpl_->config.emergency_calls_allowed) {
        spdlog::warn("Emergency calls not allowed, rejecting call from {}", imsi);
        return false;
    }
    
    spdlog::critical("Emergency call from {} to {}", imsi, emergency_number);
    // TODO: Implement emergency call handling
    return false;
}

} // namespace fmus::bts

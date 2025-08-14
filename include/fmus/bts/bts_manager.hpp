#pragma once

#include <fmus/gsm/common.hpp>
#include <fmus/core/message.hpp>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

namespace fmus::core {
    class MessageDispatcher;
    class Configuration;
}

namespace fmus::transceiver {
    class Transceiver;
}

namespace fmus::bts {

/**
 * @brief BTS configuration parameters
 */
struct BTSConfig {
    // Network identity
    gsm::MCC mcc = "001";
    gsm::MNC mnc = "01";
    gsm::LAC lac = 1000;
    gsm::CellId cell_id = 1;
    
    // Radio parameters
    gsm::ARFCN arfcn = 51;
    gsm::FrequencyBand band = gsm::FrequencyBand::GSM900;
    double tx_power = 20.0; // dBm
    
    // Transceiver settings
    std::string transceiver_type = "uhd";
    std::string device_args;
    double sample_rate = 1625000.0 / 6.0; // GSM sample rate
    double gain = 30.0;
    
    // Timing parameters
    uint8_t timing_advance_max = 63;
    uint16_t cell_reselection_hysteresis = 2; // dB
    
    // Channel configuration
    uint8_t num_sdcch = 4;
    uint8_t num_tch = 7;
    
    // Security
    bool encryption_enabled = true;
    std::string cipher_algorithm = "A5/1";
    
    // Emergency services
    bool emergency_calls_allowed = true;
    
    // Load configuration from file
    bool loadFromConfig(const core::Configuration& config);
};

/**
 * @brief Mobile station information
 */
struct MobileStation {
    gsm::IMSI imsi;
    gsm::TMSI tmsi = 0;
    std::string msisdn;
    
    // Location
    gsm::LAC current_lac = 0;
    gsm::CellId current_cell = 0;
    
    // Radio parameters
    uint8_t timing_advance = 0;
    int16_t signal_strength = -100; // dBm
    uint8_t power_level = 0;
    
    // State
    enum class State {
        Idle,
        LocationUpdating,
        CallSetup,
        Active,
        Handover,
        Detached
    } state = State::Idle;
    
    // Timing
    std::chrono::steady_clock::time_point last_activity;
    
    // Security
    bool authenticated = false;
    bool ciphering_enabled = false;
    std::array<uint8_t, 8> cipher_key{};
};

/**
 * @brief Channel allocation information
 */
struct ChannelAllocation {
    gsm::ChannelType type;
    gsm::Timeslot timeslot;
    gsm::ARFCN arfcn;
    bool allocated = false;
    gsm::IMSI assigned_imsi;
    std::chrono::steady_clock::time_point allocation_time;
};

/**
 * @brief BTS statistics
 */
struct BTSStatistics {
    // Connection statistics
    uint32_t total_connections = 0;
    uint32_t active_connections = 0;
    uint32_t failed_connections = 0;
    uint32_t dropped_connections = 0;
    
    // Channel statistics
    uint32_t channel_requests = 0;
    uint32_t channel_allocations = 0;
    uint32_t channel_failures = 0;
    
    // Traffic statistics
    uint64_t bytes_transmitted = 0;
    uint64_t bytes_received = 0;
    uint32_t voice_calls = 0;
    uint32_t sms_messages = 0;
    
    // Error statistics
    uint32_t authentication_failures = 0;
    uint32_t cipher_errors = 0;
    uint32_t protocol_errors = 0;
    
    // Timing
    std::chrono::steady_clock::time_point start_time;
    std::chrono::steady_clock::time_point last_update;
};

/**
 * @brief Main BTS manager class
 */
class BTSManager {
public:
    explicit BTSManager(core::MessageDispatcher* dispatcher);
    ~BTSManager();

    // Non-copyable, non-movable
    BTSManager(const BTSManager&) = delete;
    BTSManager& operator=(const BTSManager&) = delete;
    BTSManager(BTSManager&&) = delete;
    BTSManager& operator=(BTSManager&&) = delete;

    /**
     * @brief Initialize the BTS with configuration
     */
    bool initialize(const BTSConfig& config);

    /**
     * @brief Start BTS operations
     */
    bool start();

    /**
     * @brief Stop BTS operations
     */
    void stop();

    /**
     * @brief Shutdown and cleanup
     */
    void shutdown();

    /**
     * @brief Check if BTS is running
     */
    bool isRunning() const;

    /**
     * @brief Get current configuration
     */
    const BTSConfig& getConfig() const;

    /**
     * @brief Update configuration (runtime reconfiguration)
     */
    bool updateConfig(const BTSConfig& config);

    /**
     * @brief Get BTS statistics
     */
    BTSStatistics getStatistics() const;

    /**
     * @brief Reset statistics
     */
    void resetStatistics();

    /**
     * @brief Get list of active mobile stations
     */
    std::vector<MobileStation> getActiveMobileStations() const;

    /**
     * @brief Get mobile station by IMSI
     */
    const MobileStation* getMobileStation(const gsm::IMSI& imsi) const;

    /**
     * @brief Get channel allocation status
     */
    std::vector<ChannelAllocation> getChannelAllocations() const;

    /**
     * @brief Force disconnect a mobile station
     */
    bool disconnectMobileStation(const gsm::IMSI& imsi, const std::string& reason = "");

    /**
     * @brief Send SMS to mobile station
     */
    bool sendSMS(const gsm::IMSI& imsi, const std::string& message, const std::string& sender = "");

    /**
     * @brief Initiate call to mobile station
     */
    bool initiateCall(const gsm::IMSI& imsi, const std::string& caller_number);

    /**
     * @brief Get system information broadcast
     */
    std::vector<uint8_t> getSystemInformation() const;

    /**
     * @brief Handle emergency call
     */
    bool handleEmergencyCall(const gsm::IMSI& imsi, const std::string& emergency_number);

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * @brief BTS message types for internal communication
 */
namespace messages {
    constexpr const char* CHANNEL_REQUEST = "bts.channel_request";
    constexpr const char* CHANNEL_RELEASE = "bts.channel_release";
    constexpr const char* LOCATION_UPDATE = "bts.location_update";
    constexpr const char* AUTHENTICATION_REQUEST = "bts.auth_request";
    constexpr const char* AUTHENTICATION_RESPONSE = "bts.auth_response";
    constexpr const char* CIPHER_MODE_COMMAND = "bts.cipher_mode_command";
    constexpr const char* CALL_SETUP = "bts.call_setup";
    constexpr const char* CALL_RELEASE = "bts.call_release";
    constexpr const char* SMS_DELIVER = "bts.sms_deliver";
    constexpr const char* HANDOVER_REQUIRED = "bts.handover_required";
    constexpr const char* EMERGENCY_CALL = "bts.emergency_call";
    constexpr const char* SYSTEM_INFO_UPDATE = "bts.system_info_update";
}

/**
 * @brief BTS message data structures
 */
struct ChannelRequestData {
    gsm::IMSI imsi;
    gsm::ChannelType requested_type;
    uint8_t establishment_cause;
    uint16_t random_reference;
};

struct LocationUpdateData {
    gsm::IMSI imsi;
    gsm::LAC old_lac;
    gsm::LAC new_lac;
    enum class Type {
        Normal,
        Periodic,
        IMSIAttach
    } type;
};

struct AuthenticationData {
    gsm::IMSI imsi;
    std::array<uint8_t, 16> rand;
    std::array<uint8_t, 4> sres;
    std::array<uint8_t, 8> kc;
};

struct CallSetupData {
    gsm::IMSI calling_imsi;
    gsm::IMSI called_imsi;
    std::string calling_number;
    std::string called_number;
    enum class Type {
        MobileOriginated,
        MobileTerminated,
        Emergency
    } type;
};

struct SMSData {
    gsm::IMSI sender_imsi;
    gsm::IMSI recipient_imsi;
    std::string sender_number;
    std::string recipient_number;
    std::string message;
    std::chrono::system_clock::time_point timestamp;
};

} // namespace fmus::bts

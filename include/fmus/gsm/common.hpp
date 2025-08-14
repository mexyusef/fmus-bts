#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>

namespace fmus::gsm {

/**
 * @brief GSM frequency bands
 */
enum class FrequencyBand : uint8_t {
    GSM850 = 0,
    GSM900 = 1,
    DCS1800 = 2,
    PCS1900 = 3
};

/**
 * @brief GSM channel types
 */
enum class ChannelType : uint8_t {
    // Traffic channels
    TCH_F = 0,      // Full rate traffic channel
    TCH_H = 1,      // Half rate traffic channel
    
    // Control channels
    BCCH = 10,      // Broadcast Control Channel
    CCCH = 11,      // Common Control Channel
    PCH = 12,       // Paging Channel
    RACH = 13,      // Random Access Channel
    AGCH = 14,      // Access Grant Channel
    
    // Dedicated control channels
    DCCH = 20,      // Dedicated Control Channel
    SDCCH = 21,     // Stand-alone Dedicated Control Channel
    SACCH = 22,     // Slow Associated Control Channel
    FACCH = 23      // Fast Associated Control Channel
};

/**
 * @brief GSM burst types
 */
enum class BurstType : uint8_t {
    Normal = 0,
    FrequencyCorrection = 1,
    Synchronization = 2,
    Dummy = 3,
    Access = 4
};

/**
 * @brief GSM timeslot number (0-7)
 */
using Timeslot = uint8_t;

/**
 * @brief GSM frame number (0-2715647)
 */
using FrameNumber = uint32_t;

/**
 * @brief ARFCN (Absolute Radio Frequency Channel Number)
 */
using ARFCN = uint16_t;

/**
 * @brief GSM burst data (148 bits)
 */
using BurstData = std::array<uint8_t, 148>;

/**
 * @brief Mobile Country Code
 */
using MCC = std::string;

/**
 * @brief Mobile Network Code
 */
using MNC = std::string;

/**
 * @brief Location Area Code
 */
using LAC = uint16_t;

/**
 * @brief Cell Identity
 */
using CellId = uint16_t;

/**
 * @brief IMSI (International Mobile Subscriber Identity)
 */
using IMSI = std::string;

/**
 * @brief TMSI (Temporary Mobile Subscriber Identity)
 */
using TMSI = uint32_t;

/**
 * @brief GSM constants
 */
namespace constants {
    constexpr size_t BURST_LENGTH = 148;
    constexpr size_t FRAME_LENGTH = 8;  // 8 timeslots per frame
    constexpr double SYMBOL_RATE = 270833.333333; // symbols per second
    constexpr double BIT_RATE = 270833.333333;    // bits per second
    constexpr size_t HYPERFRAME_LENGTH = 2715648; // frames in hyperframe
    constexpr size_t SUPERFRAME_LENGTH = 1326;    // frames in superframe
    constexpr size_t MULTIFRAME_26_LENGTH = 26;   // frames in 26-multiframe
    constexpr size_t MULTIFRAME_51_LENGTH = 51;   // frames in 51-multiframe
}

/**
 * @brief GSM frequency calculation utilities
 */
class FrequencyCalculator {
public:
    /**
     * @brief Convert ARFCN to frequency in Hz
     */
    static double arfcnToFrequency(ARFCN arfcn, FrequencyBand band, bool uplink = false);

    /**
     * @brief Convert frequency to ARFCN
     */
    static ARFCN frequencyToArfcn(double frequency, FrequencyBand band, bool uplink = false);

    /**
     * @brief Get band frequency range
     */
    static std::pair<double, double> getBandRange(FrequencyBand band, bool uplink = false);

    /**
     * @brief Check if ARFCN is valid for band
     */
    static bool isValidArfcn(ARFCN arfcn, FrequencyBand band);
};

/**
 * @brief GSM time utilities
 */
class TimeCalculator {
public:
    /**
     * @brief Convert frame number to time components
     */
    struct TimeComponents {
        uint32_t hyperframe;
        uint16_t superframe;
        uint8_t multiframe;
        uint8_t frame;
    };

    static TimeComponents frameToTime(FrameNumber fn);
    static FrameNumber timeToFrame(const TimeComponents& time);

    /**
     * @brief Calculate time difference between frame numbers
     */
    static int32_t frameDifference(FrameNumber fn1, FrameNumber fn2);

    /**
     * @brief Add frames to frame number (with wraparound)
     */
    static FrameNumber addFrames(FrameNumber fn, int32_t frames);
};

/**
 * @brief GSM burst utilities
 */
class BurstUtils {
public:
    /**
     * @brief Create a normal burst
     */
    static BurstData createNormalBurst(const std::vector<uint8_t>& data, 
                                      const std::vector<uint8_t>& training_sequence);

    /**
     * @brief Create a frequency correction burst
     */
    static BurstData createFrequencyCorrectionBurst();

    /**
     * @brief Create a synchronization burst
     */
    static BurstData createSynchronizationBurst(const std::vector<uint8_t>& sync_sequence);

    /**
     * @brief Create a dummy burst
     */
    static BurstData createDummyBurst();

    /**
     * @brief Create an access burst
     */
    static BurstData createAccessBurst(const std::vector<uint8_t>& sync_sequence,
                                      const std::vector<uint8_t>& data);

    /**
     * @brief Extract data from normal burst
     */
    static std::vector<uint8_t> extractDataFromNormalBurst(const BurstData& burst);

    /**
     * @brief Get training sequence from normal burst
     */
    static std::vector<uint8_t> extractTrainingSequence(const BurstData& burst);
};

/**
 * @brief GSM error detection and correction
 */
class ErrorCorrection {
public:
    /**
     * @brief Fire code for burst error detection
     */
    static bool checkFireCode(const std::vector<uint8_t>& data);
    static std::vector<uint8_t> addFireCode(const std::vector<uint8_t>& data);

    /**
     * @brief Convolutional coding
     */
    static std::vector<uint8_t> convolutionalEncode(const std::vector<uint8_t>& data);
    static std::vector<uint8_t> convolutionalDecode(const std::vector<uint8_t>& encoded_data);

    /**
     * @brief Block interleaving
     */
    static std::vector<uint8_t> interleave(const std::vector<uint8_t>& data, size_t block_size);
    static std::vector<uint8_t> deinterleave(const std::vector<uint8_t>& data, size_t block_size);
};

/**
 * @brief GSM ciphering utilities
 */
class Ciphering {
public:
    /**
     * @brief A5/1 cipher
     */
    static std::vector<uint8_t> a51Encrypt(const std::vector<uint8_t>& data, 
                                          const std::array<uint8_t, 8>& key,
                                          FrameNumber fn);
    
    static std::vector<uint8_t> a51Decrypt(const std::vector<uint8_t>& encrypted_data,
                                          const std::array<uint8_t, 8>& key,
                                          FrameNumber fn);

    /**
     * @brief A5/3 cipher (KASUMI)
     */
    static std::vector<uint8_t> a53Encrypt(const std::vector<uint8_t>& data,
                                          const std::array<uint8_t, 16>& key,
                                          FrameNumber fn);
    
    static std::vector<uint8_t> a53Decrypt(const std::vector<uint8_t>& encrypted_data,
                                          const std::array<uint8_t, 16>& key,
                                          FrameNumber fn);
};

/**
 * @brief GSM authentication utilities
 */
class Authentication {
public:
    /**
     * @brief Generate authentication triplet (RAND, SRES, Kc)
     */
    struct AuthTriplet {
        std::array<uint8_t, 16> rand;  // Random challenge
        std::array<uint8_t, 4> sres;   // Signed response
        std::array<uint8_t, 8> kc;     // Cipher key
    };

    static AuthTriplet generateTriplet(const std::string& imsi, 
                                      const std::array<uint8_t, 16>& ki);

    /**
     * @brief Verify authentication response
     */
    static bool verifyResponse(const AuthTriplet& triplet, 
                              const std::array<uint8_t, 4>& response);
};

} // namespace fmus::gsm

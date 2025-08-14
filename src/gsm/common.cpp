#include <fmus/gsm/common.hpp>
#include <stdexcept>
#include <cmath>
#include <algorithm>

namespace fmus::gsm {

// FrequencyCalculator implementation
double FrequencyCalculator::arfcnToFrequency(ARFCN arfcn, FrequencyBand band, bool uplink) {
    switch (band) {
        case FrequencyBand::GSM850:
            if (uplink) {
                if (arfcn >= 128 && arfcn <= 251) {
                    return 824.2e6 + (arfcn - 128) * 0.2e6;
                }
            } else {
                if (arfcn >= 128 && arfcn <= 251) {
                    return 869.2e6 + (arfcn - 128) * 0.2e6;
                }
            }
            break;
            
        case FrequencyBand::GSM900:
            if (uplink) {
                if (arfcn >= 1 && arfcn <= 124) {
                    return 890.0e6 + arfcn * 0.2e6;
                } else if (arfcn >= 975 && arfcn <= 1023) {
                    return 890.0e6 + (arfcn - 1024) * 0.2e6;
                }
            } else {
                if (arfcn >= 1 && arfcn <= 124) {
                    return 935.0e6 + arfcn * 0.2e6;
                } else if (arfcn >= 975 && arfcn <= 1023) {
                    return 935.0e6 + (arfcn - 1024) * 0.2e6;
                }
            }
            break;
            
        case FrequencyBand::DCS1800:
            if (uplink) {
                if (arfcn >= 512 && arfcn <= 885) {
                    return 1710.2e6 + (arfcn - 512) * 0.2e6;
                }
            } else {
                if (arfcn >= 512 && arfcn <= 885) {
                    return 1805.2e6 + (arfcn - 512) * 0.2e6;
                }
            }
            break;
            
        case FrequencyBand::PCS1900:
            if (uplink) {
                if (arfcn >= 512 && arfcn <= 810) {
                    return 1850.2e6 + (arfcn - 512) * 0.2e6;
                }
            } else {
                if (arfcn >= 512 && arfcn <= 810) {
                    return 1930.2e6 + (arfcn - 512) * 0.2e6;
                }
            }
            break;
    }
    
    throw std::invalid_argument("Invalid ARFCN for frequency band");
}

ARFCN FrequencyCalculator::frequencyToArfcn(double frequency, FrequencyBand band, bool uplink) {
    switch (band) {
        case FrequencyBand::GSM850:
            if (uplink) {
                if (frequency >= 824.2e6 && frequency <= 849.0e6) {
                    return static_cast<ARFCN>(128 + (frequency - 824.2e6) / 0.2e6);
                }
            } else {
                if (frequency >= 869.2e6 && frequency <= 894.0e6) {
                    return static_cast<ARFCN>(128 + (frequency - 869.2e6) / 0.2e6);
                }
            }
            break;
            
        case FrequencyBand::GSM900:
            if (uplink) {
                if (frequency >= 890.2e6 && frequency <= 914.8e6) {
                    return static_cast<ARFCN>((frequency - 890.0e6) / 0.2e6);
                } else if (frequency >= 880.2e6 && frequency <= 889.8e6) {
                    return static_cast<ARFCN>(1024 + (frequency - 890.0e6) / 0.2e6);
                }
            } else {
                if (frequency >= 935.2e6 && frequency <= 959.8e6) {
                    return static_cast<ARFCN>((frequency - 935.0e6) / 0.2e6);
                } else if (frequency >= 925.2e6 && frequency <= 934.8e6) {
                    return static_cast<ARFCN>(1024 + (frequency - 935.0e6) / 0.2e6);
                }
            }
            break;
            
        case FrequencyBand::DCS1800:
            if (uplink) {
                if (frequency >= 1710.2e6 && frequency <= 1784.8e6) {
                    return static_cast<ARFCN>(512 + (frequency - 1710.2e6) / 0.2e6);
                }
            } else {
                if (frequency >= 1805.2e6 && frequency <= 1879.8e6) {
                    return static_cast<ARFCN>(512 + (frequency - 1805.2e6) / 0.2e6);
                }
            }
            break;
            
        case FrequencyBand::PCS1900:
            if (uplink) {
                if (frequency >= 1850.2e6 && frequency <= 1909.8e6) {
                    return static_cast<ARFCN>(512 + (frequency - 1850.2e6) / 0.2e6);
                }
            } else {
                if (frequency >= 1930.2e6 && frequency <= 1989.8e6) {
                    return static_cast<ARFCN>(512 + (frequency - 1930.2e6) / 0.2e6);
                }
            }
            break;
    }
    
    throw std::invalid_argument("Frequency not valid for band");
}

std::pair<double, double> FrequencyCalculator::getBandRange(FrequencyBand band, bool uplink) {
    switch (band) {
        case FrequencyBand::GSM850:
            return uplink ? std::make_pair(824.0e6, 849.0e6) : std::make_pair(869.0e6, 894.0e6);
        case FrequencyBand::GSM900:
            return uplink ? std::make_pair(880.0e6, 915.0e6) : std::make_pair(925.0e6, 960.0e6);
        case FrequencyBand::DCS1800:
            return uplink ? std::make_pair(1710.0e6, 1785.0e6) : std::make_pair(1805.0e6, 1880.0e6);
        case FrequencyBand::PCS1900:
            return uplink ? std::make_pair(1850.0e6, 1910.0e6) : std::make_pair(1930.0e6, 1990.0e6);
    }
    return std::make_pair(0.0, 0.0);
}

bool FrequencyCalculator::isValidArfcn(ARFCN arfcn, FrequencyBand band) {
    switch (band) {
        case FrequencyBand::GSM850:
            return arfcn >= 128 && arfcn <= 251;
        case FrequencyBand::GSM900:
            return (arfcn >= 1 && arfcn <= 124) || (arfcn >= 975 && arfcn <= 1023);
        case FrequencyBand::DCS1800:
        case FrequencyBand::PCS1900:
            return arfcn >= 512 && arfcn <= 885;
    }
    return false;
}

// TimeCalculator implementation
TimeCalculator::TimeComponents TimeCalculator::frameToTime(FrameNumber fn) {
    TimeComponents time;
    
    time.hyperframe = fn / constants::HYPERFRAME_LENGTH;
    fn %= constants::HYPERFRAME_LENGTH;
    
    time.superframe = fn / constants::SUPERFRAME_LENGTH;
    fn %= constants::SUPERFRAME_LENGTH;
    
    time.multiframe = fn / constants::MULTIFRAME_51_LENGTH;
    time.frame = fn % constants::MULTIFRAME_51_LENGTH;
    
    return time;
}

FrameNumber TimeCalculator::timeToFrame(const TimeComponents& time) {
    return time.hyperframe * constants::HYPERFRAME_LENGTH +
           time.superframe * constants::SUPERFRAME_LENGTH +
           time.multiframe * constants::MULTIFRAME_51_LENGTH +
           time.frame;
}

int32_t TimeCalculator::frameDifference(FrameNumber fn1, FrameNumber fn2) {
    // Handle wraparound
    int64_t diff = static_cast<int64_t>(fn1) - static_cast<int64_t>(fn2);
    
    if (diff > static_cast<int64_t>(constants::HYPERFRAME_LENGTH / 2)) {
        diff -= static_cast<int64_t>(constants::HYPERFRAME_LENGTH);
    } else if (diff < -static_cast<int64_t>(constants::HYPERFRAME_LENGTH / 2)) {
        diff += static_cast<int64_t>(constants::HYPERFRAME_LENGTH);
    }
    
    return static_cast<int32_t>(diff);
}

FrameNumber TimeCalculator::addFrames(FrameNumber fn, int32_t frames) {
    int64_t result = static_cast<int64_t>(fn) + frames;
    
    while (result < 0) {
        result += static_cast<int64_t>(constants::HYPERFRAME_LENGTH);
    }
    while (result >= static_cast<int64_t>(constants::HYPERFRAME_LENGTH)) {
        result -= static_cast<int64_t>(constants::HYPERFRAME_LENGTH);
    }
    
    return static_cast<FrameNumber>(result);
}

// BurstUtils implementation
BurstData BurstUtils::createNormalBurst(const std::vector<uint8_t>& data, 
                                       const std::vector<uint8_t>& training_sequence) {
    BurstData burst{};
    
    // Normal burst structure:
    // 3 tail bits + 57 data bits + 1 stealing flag + 26 training sequence + 
    // 1 stealing flag + 57 data bits + 3 tail bits + 8.25 guard period
    
    size_t pos = 0;
    
    // Tail bits (3 bits of 0)
    for (int i = 0; i < 3; ++i) {
        burst[pos++] = 0;
    }
    
    // First data block (57 bits)
    for (size_t i = 0; i < 57 && i < data.size(); ++i) {
        burst[pos++] = data[i];
    }
    
    // Stealing flag
    burst[pos++] = 0;
    
    // Training sequence (26 bits)
    for (size_t i = 0; i < 26 && i < training_sequence.size(); ++i) {
        burst[pos++] = training_sequence[i];
    }
    
    // Stealing flag
    burst[pos++] = 0;
    
    // Second data block (57 bits)
    for (size_t i = 57; i < 114 && i < data.size(); ++i) {
        burst[pos++] = data[i];
    }
    
    // Tail bits (3 bits of 0)
    for (int i = 0; i < 3; ++i) {
        burst[pos++] = 0;
    }
    
    return burst;
}

BurstData BurstUtils::createFrequencyCorrectionBurst() {
    BurstData burst{};
    
    // Frequency correction burst: all zeros except for fixed bit pattern
    std::fill(burst.begin(), burst.end(), 0);
    
    // Set the frequency correction pattern (simplified)
    for (size_t i = 3; i < 145; ++i) {
        burst[i] = 0; // All zeros for frequency correction
    }
    
    return burst;
}

BurstData BurstUtils::createSynchronizationBurst(const std::vector<uint8_t>& sync_sequence) {
    BurstData burst{};
    
    size_t pos = 0;
    
    // Tail bits
    for (int i = 0; i < 3; ++i) {
        burst[pos++] = 0;
    }
    
    // Extended training sequence (64 bits for sync burst)
    for (size_t i = 0; i < 64 && i < sync_sequence.size(); ++i) {
        burst[pos++] = sync_sequence[i];
    }
    
    // Encrypted bits (39 bits)
    for (int i = 0; i < 39; ++i) {
        burst[pos++] = 0; // Placeholder
    }
    
    // Tail bits
    for (int i = 0; i < 3; ++i) {
        burst[pos++] = 0;
    }
    
    return burst;
}

BurstData BurstUtils::createDummyBurst() {
    BurstData burst{};
    
    // Dummy burst with predefined pattern
    const std::vector<uint8_t> dummy_pattern = {
        0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0,
        0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 1, 1, 0, 0, 1,
        1, 1, 1, 0, 1, 0, 0, 1, 1, 0, 1, 0, 1, 1, 0, 0,
        0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 1, 0, 0, 0, 1, 0,
        1, 0, 0, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0,
        1, 0, 0, 1, 1, 0, 1, 0, 1, 1, 0, 0, 0, 1, 0, 1,
        0, 1, 1, 1, 0, 1, 1, 0, 0, 0, 1, 0, 1, 0, 0, 1,
        0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 0, 0, 1,
        1, 0, 1, 0, 1, 1, 0, 0, 0, 1, 0, 1, 0, 1, 1, 1
    };
    
    for (size_t i = 0; i < burst.size() && i < dummy_pattern.size(); ++i) {
        burst[i] = dummy_pattern[i];
    }
    
    return burst;
}

BurstData BurstUtils::createAccessBurst(const std::vector<uint8_t>& sync_sequence,
                                       const std::vector<uint8_t>& data) {
    BurstData burst{};
    
    size_t pos = 0;
    
    // Extended tail bits (8 bits)
    for (int i = 0; i < 8; ++i) {
        burst[pos++] = 0;
    }
    
    // Sync sequence (41 bits)
    for (size_t i = 0; i < 41 && i < sync_sequence.size(); ++i) {
        burst[pos++] = sync_sequence[i];
    }
    
    // Data (36 bits)
    for (size_t i = 0; i < 36 && i < data.size(); ++i) {
        burst[pos++] = data[i];
    }
    
    // Tail bits (3 bits)
    for (int i = 0; i < 3; ++i) {
        burst[pos++] = 0;
    }
    
    // Extended guard period (60.25 bits)
    for (int i = 0; i < 60; ++i) {
        burst[pos++] = 0;
    }
    
    return burst;
}

std::vector<uint8_t> BurstUtils::extractDataFromNormalBurst(const BurstData& burst) {
    std::vector<uint8_t> data;
    data.reserve(114);
    
    // Extract first data block (bits 3-59)
    for (size_t i = 3; i < 60; ++i) {
        data.push_back(burst[i]);
    }
    
    // Extract second data block (bits 87-143)
    for (size_t i = 87; i < 144; ++i) {
        data.push_back(burst[i]);
    }
    
    return data;
}

std::vector<uint8_t> BurstUtils::extractTrainingSequence(const BurstData& burst) {
    std::vector<uint8_t> training;
    training.reserve(26);
    
    // Extract training sequence (bits 61-86)
    for (size_t i = 61; i < 87; ++i) {
        training.push_back(burst[i]);
    }
    
    return training;
}

// Placeholder implementations for error correction and ciphering
bool ErrorCorrection::checkFireCode([[maybe_unused]] const std::vector<uint8_t>& data) {
    // TODO: Implement Fire code checking
    return true;
}

std::vector<uint8_t> ErrorCorrection::addFireCode(const std::vector<uint8_t>& data) {
    // TODO: Implement Fire code addition
    return data;
}

std::vector<uint8_t> ErrorCorrection::convolutionalEncode(const std::vector<uint8_t>& data) {
    // TODO: Implement convolutional encoding
    return data;
}

std::vector<uint8_t> ErrorCorrection::convolutionalDecode(const std::vector<uint8_t>& encoded_data) {
    // TODO: Implement convolutional decoding
    return encoded_data;
}

std::vector<uint8_t> ErrorCorrection::interleave(const std::vector<uint8_t>& data, [[maybe_unused]] size_t block_size) {
    // TODO: Implement interleaving
    return data;
}

std::vector<uint8_t> ErrorCorrection::deinterleave(const std::vector<uint8_t>& data, [[maybe_unused]] size_t block_size) {
    // TODO: Implement deinterleaving
    return data;
}

std::vector<uint8_t> Ciphering::a51Encrypt(const std::vector<uint8_t>& data,
                                          [[maybe_unused]] const std::array<uint8_t, 8>& key,
                                          [[maybe_unused]] FrameNumber fn) {
    // TODO: Implement A5/1 encryption
    return data;
}

std::vector<uint8_t> Ciphering::a51Decrypt(const std::vector<uint8_t>& encrypted_data,
                                          [[maybe_unused]] const std::array<uint8_t, 8>& key,
                                          [[maybe_unused]] FrameNumber fn) {
    // TODO: Implement A5/1 decryption
    return encrypted_data;
}

std::vector<uint8_t> Ciphering::a53Encrypt(const std::vector<uint8_t>& data,
                                          [[maybe_unused]] const std::array<uint8_t, 16>& key,
                                          [[maybe_unused]] FrameNumber fn) {
    // TODO: Implement A5/3 encryption
    return data;
}

std::vector<uint8_t> Ciphering::a53Decrypt(const std::vector<uint8_t>& encrypted_data,
                                          [[maybe_unused]] const std::array<uint8_t, 16>& key,
                                          [[maybe_unused]] FrameNumber fn) {
    // TODO: Implement A5/3 decryption
    return encrypted_data;
}

Authentication::AuthTriplet Authentication::generateTriplet([[maybe_unused]] const std::string& imsi,
                                                           [[maybe_unused]] const std::array<uint8_t, 16>& ki) {
    // TODO: Implement authentication triplet generation
    AuthTriplet triplet{};
    // Placeholder implementation
    return triplet;
}

bool Authentication::verifyResponse([[maybe_unused]] const AuthTriplet& triplet,
                                   [[maybe_unused]] const std::array<uint8_t, 4>& response) {
    // TODO: Implement response verification
    return true;
}

} // namespace fmus::gsm

#pragma once

#include <memory>
#include <string>
#include <vector>
#include <complex>

namespace fmus::transceiver {

class Transceiver {
public:
    struct Config {
        std::string type;
        std::string device_args;
        double sample_rate;
        double center_freq;
        double gain;
    };

    explicit Transceiver(const Config& config);
    ~Transceiver();

    bool start();
    void stop();
    
    bool transmit(const std::vector<std::complex<float>>& samples);
    bool receive(std::vector<std::complex<float>>& samples, size_t num_samples);

    double getSampleRate() const;
    double getCenterFreq() const;
    double getGain() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

} // namespace fmus::transceiver 
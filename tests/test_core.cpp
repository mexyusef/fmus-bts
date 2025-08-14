#include <gtest/gtest.h>
#include <fmus/core/init.hpp>
#include <fmus/core/message.hpp>
#include <fmus/core/config.hpp>
#include <fmus/core/threading.hpp>
#include <fmus/gsm/common.hpp>
#include <fmus/bts/bts_manager.hpp>

class CoreTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup test environment
    }

    void TearDown() override {
        // Cleanup test environment
        if (fmus::core::isInitialized()) {
            fmus::core::shutdown();
        }
    }
};

TEST_F(CoreTest, InitializationTest) {
    fmus::core::InitOptions options;
    options.setConfigPath("")
           .setLogLevel("error")  // Reduce log noise in tests
           .setTransceiverType("dummy")
           .setEngineThreads(2);

    EXPECT_TRUE(fmus::core::initialize(options));
    EXPECT_TRUE(fmus::core::isInitialized());
    
    fmus::core::shutdown();
    EXPECT_FALSE(fmus::core::isInitialized());
}

TEST_F(CoreTest, MessageSystemTest) {
    auto dispatcher = fmus::core::createMessageDispatcher();
    ASSERT_NE(dispatcher, nullptr);
    
    dispatcher->start();
    EXPECT_TRUE(dispatcher->isRunning());
    
    // Test message creation
    auto message = std::make_unique<fmus::core::Message>("test.message");
    message->setParameter("test_param", std::string("test_value"));
    
    EXPECT_EQ(message->getId(), "test.message");
    EXPECT_TRUE(message->hasParameter("test_param"));
    EXPECT_EQ(message->getParameter<std::string>("test_param"), "test_value");
    
    dispatcher->stop();
    EXPECT_FALSE(dispatcher->isRunning());
}

TEST_F(CoreTest, ConfigurationTest) {
    fmus::core::Configuration config;
    
    // Test setting and getting values
    config.set("test.string", std::string("hello"));
    config.set("test.integer", int64_t(42));
    config.set("test.double", 3.14);
    config.set("test.boolean", true);
    
    EXPECT_EQ(config.get<std::string>("test.string"), "hello");
    EXPECT_EQ(config.get<int64_t>("test.integer"), 42);
    EXPECT_DOUBLE_EQ(config.get<double>("test.double"), 3.14);
    EXPECT_TRUE(config.get<bool>("test.boolean"));
    
    // Test default values
    EXPECT_EQ(config.get<std::string>("nonexistent", "default"), "default");
    EXPECT_EQ(config.get<int64_t>("nonexistent", 100), 100);
    
    // Test path existence
    EXPECT_TRUE(config.has("test.string"));
    EXPECT_FALSE(config.has("nonexistent"));
}

TEST_F(CoreTest, ThreadPoolTest) {
    fmus::core::ThreadPool pool(2);
    pool.start();
    EXPECT_TRUE(pool.isRunning());
    EXPECT_EQ(pool.getThreadCount(), 2);
    
    // Test task submission
    std::atomic<int> counter{0};
    
    for (int i = 0; i < 10; ++i) {
        pool.submit([&counter]() {
            counter.fetch_add(1);
        });
    }
    
    // Wait a bit for tasks to complete
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    EXPECT_EQ(counter.load(), 10);
    
    pool.stop();
    EXPECT_FALSE(pool.isRunning());
}

class GSMTest : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}
};

TEST_F(GSMTest, FrequencyCalculatorTest) {
    using namespace fmus::gsm;
    
    // Test GSM900 frequency calculation
    double freq = FrequencyCalculator::arfcnToFrequency(51, FrequencyBand::GSM900, false);
    EXPECT_DOUBLE_EQ(freq, 945.2e6);  // 935.0 + 51 * 0.2 MHz
    
    // Test reverse calculation
    ARFCN arfcn = FrequencyCalculator::frequencyToArfcn(945.2e6, FrequencyBand::GSM900, false);
    EXPECT_EQ(arfcn, 51);
    
    // Test ARFCN validation
    EXPECT_TRUE(FrequencyCalculator::isValidArfcn(51, FrequencyBand::GSM900));
    EXPECT_FALSE(FrequencyCalculator::isValidArfcn(2000, FrequencyBand::GSM900));
}

TEST_F(GSMTest, TimeCalculatorTest) {
    using namespace fmus::gsm;
    
    // Test frame number conversion
    FrameNumber fn = 1000;
    auto time = TimeCalculator::frameToTime(fn);
    FrameNumber reconstructed = TimeCalculator::timeToFrame(time);
    
    EXPECT_EQ(fn, reconstructed);
    
    // Test frame difference calculation
    int32_t diff = TimeCalculator::frameDifference(1000, 500);
    EXPECT_EQ(diff, 500);
    
    // Test frame addition
    FrameNumber result = TimeCalculator::addFrames(1000, 500);
    EXPECT_EQ(result, 1500);
}

TEST_F(GSMTest, BurstUtilsTest) {
    using namespace fmus::gsm;
    
    // Test normal burst creation
    std::vector<uint8_t> data(114, 1);  // 114 bits of data
    std::vector<uint8_t> training(26, 0);  // 26 bits of training sequence
    
    BurstData burst = BurstUtils::createNormalBurst(data, training);
    
    // Verify burst structure
    EXPECT_EQ(burst.size(), 148);
    
    // Extract data and verify
    std::vector<uint8_t> extracted = BurstUtils::extractDataFromNormalBurst(burst);
    EXPECT_EQ(extracted.size(), 114);
    
    // Extract training sequence and verify
    std::vector<uint8_t> extracted_training = BurstUtils::extractTrainingSequence(burst);
    EXPECT_EQ(extracted_training.size(), 26);
}

class BTSTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Initialize core system for BTS tests
        fmus::core::InitOptions options;
        options.setConfigPath("")
               .setLogLevel("error")
               .setTransceiverType("dummy")
               .setEngineThreads(2);
        
        fmus::core::initialize(options);
        dispatcher = fmus::core::createMessageDispatcher();
        dispatcher->start();
    }

    void TearDown() override {
        if (dispatcher) {
            dispatcher->stop();
        }
        fmus::core::shutdown();
    }

    std::unique_ptr<fmus::core::MessageDispatcher> dispatcher;
};

TEST_F(BTSTest, BTSManagerInitializationTest) {
    fmus::bts::BTSManager bts_manager(dispatcher.get());
    
    fmus::bts::BTSConfig config;
    config.mcc = "001";
    config.mnc = "01";
    config.lac = 1000;
    config.cell_id = 1;
    config.arfcn = 51;
    config.transceiver_type = "dummy";
    
    EXPECT_TRUE(bts_manager.initialize(config));
    
    const auto& loaded_config = bts_manager.getConfig();
    EXPECT_EQ(loaded_config.mcc, "001");
    EXPECT_EQ(loaded_config.mnc, "01");
    EXPECT_EQ(loaded_config.lac, 1000);
    EXPECT_EQ(loaded_config.cell_id, 1);
    EXPECT_EQ(loaded_config.arfcn, 51);
}

TEST_F(BTSTest, BTSManagerStartStopTest) {
    fmus::bts::BTSManager bts_manager(dispatcher.get());
    
    fmus::bts::BTSConfig config;
    config.transceiver_type = "dummy";
    
    EXPECT_TRUE(bts_manager.initialize(config));
    EXPECT_TRUE(bts_manager.start());
    EXPECT_TRUE(bts_manager.isRunning());
    
    bts_manager.stop();
    EXPECT_FALSE(bts_manager.isRunning());
}

TEST_F(BTSTest, BTSStatisticsTest) {
    fmus::bts::BTSManager bts_manager(dispatcher.get());
    
    fmus::bts::BTSConfig config;
    config.transceiver_type = "dummy";
    
    EXPECT_TRUE(bts_manager.initialize(config));
    
    auto stats = bts_manager.getStatistics();
    EXPECT_EQ(stats.total_connections, 0);
    EXPECT_EQ(stats.active_connections, 0);
    
    bts_manager.resetStatistics();
    stats = bts_manager.getStatistics();
    EXPECT_EQ(stats.total_connections, 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

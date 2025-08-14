#include <fmus/core/message.hpp>
#include <fmus/core/threading.hpp>
#include <spdlog/spdlog.h>
#include <queue>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>

namespace fmus::core {

// Message implementation
Message::Message(MessageId id, MessagePriority priority)
    : id_(std::move(id))
    , priority_(priority)
    , timestamp_(std::chrono::steady_clock::now()) {
}

// Default message dispatcher implementation
class DefaultMessageDispatcher : public MessageDispatcher {
public:
    DefaultMessageDispatcher() : running_(false) {}

    ~DefaultMessageDispatcher() {
        stop();
    }

    void registerHandler(const MessageId& messageId, std::shared_ptr<MessageHandler> handler) override {
        std::lock_guard<std::mutex> lock(handlers_mutex_);
        handlers_[messageId].push_back(handler);
        spdlog::debug("Registered handler '{}' for message '{}'", handler->getHandlerId(), messageId);
    }

    void unregisterHandler(const MessageId& messageId, const std::string& handlerId) override {
        std::lock_guard<std::mutex> lock(handlers_mutex_);
        auto it = handlers_.find(messageId);
        if (it != handlers_.end()) {
            auto& handlerList = it->second;
            handlerList.erase(
                std::remove_if(handlerList.begin(), handlerList.end(),
                    [&handlerId](const std::weak_ptr<MessageHandler>& weak_handler) {
                        if (auto handler = weak_handler.lock()) {
                            return handler->getHandlerId() == handlerId;
                        }
                        return true; // Remove expired weak_ptr
                    }),
                handlerList.end()
            );
            
            if (handlerList.empty()) {
                handlers_.erase(it);
            }
        }
        spdlog::debug("Unregistered handler '{}' for message '{}'", handlerId, messageId);
    }

    bool dispatch(std::unique_ptr<Message> message) override {
        if (!message) {
            return false;
        }

        std::vector<std::shared_ptr<MessageHandler>> handlersToCall;
        
        {
            std::lock_guard<std::mutex> lock(handlers_mutex_);
            auto it = handlers_.find(message->getId());
            if (it != handlers_.end()) {
                for (auto& weak_handler : it->second) {
                    if (auto handler = weak_handler.lock()) {
                        handlersToCall.push_back(handler);
                    }
                }
                
                // Clean up expired weak_ptr
                it->second.erase(
                    std::remove_if(it->second.begin(), it->second.end(),
                        [](const std::weak_ptr<MessageHandler>& weak_handler) {
                            return weak_handler.expired();
                        }),
                    it->second.end()
                );
            }
        }

        bool handled = false;
        for (auto& handler : handlersToCall) {
            try {
                // Create a copy of the message for each handler (except the last one)
                if (handler != handlersToCall.back()) {
                    // For now, we'll pass the same message to all handlers
                    // In a more sophisticated implementation, we might clone the message
                    if (handler->handleMessage(std::unique_ptr<Message>())) {
                        handled = true;
                    }
                } else {
                    if (handler->handleMessage(std::move(message))) {
                        handled = true;
                    }
                }
            } catch (const std::exception& e) {
                spdlog::error("Handler '{}' threw exception: {}", handler->getHandlerId(), e.what());
            }
        }

        return handled;
    }

    void dispatchAsync(std::unique_ptr<Message> message) override {
        if (!running_.load()) {
            spdlog::warn("Message dispatcher not running, dropping message: {}", message->getId());
            return;
        }

        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            
            // Priority queue implementation
            if (message->getPriority() == MessagePriority::Critical) {
                critical_queue_.push(std::move(message));
            } else if (message->getPriority() == MessagePriority::High) {
                high_queue_.push(std::move(message));
            } else if (message->getPriority() == MessagePriority::Normal) {
                normal_queue_.push(std::move(message));
            } else {
                low_queue_.push(std::move(message));
            }
        }
        
        queue_cv_.notify_one();
    }

    void start() override {
        if (running_.load()) {
            return;
        }

        running_.store(true);
        worker_thread_ = std::thread(&DefaultMessageDispatcher::workerLoop, this);
        spdlog::info("Message dispatcher started");
    }

    void stop() override {
        if (!running_.load()) {
            return;
        }

        running_.store(false);
        queue_cv_.notify_all();
        
        if (worker_thread_.joinable()) {
            worker_thread_.join();
        }
        
        spdlog::info("Message dispatcher stopped");
    }

    bool isRunning() const override {
        return running_.load();
    }

private:
    void workerLoop() {
        while (running_.load()) {
            std::unique_ptr<Message> message;
            
            {
                std::unique_lock<std::mutex> lock(queue_mutex_);
                queue_cv_.wait(lock, [this] {
                    return !running_.load() || 
                           !critical_queue_.empty() || 
                           !high_queue_.empty() || 
                           !normal_queue_.empty() || 
                           !low_queue_.empty();
                });

                if (!running_.load()) {
                    break;
                }

                // Process messages by priority
                if (!critical_queue_.empty()) {
                    message = std::move(critical_queue_.front());
                    critical_queue_.pop();
                } else if (!high_queue_.empty()) {
                    message = std::move(high_queue_.front());
                    high_queue_.pop();
                } else if (!normal_queue_.empty()) {
                    message = std::move(normal_queue_.front());
                    normal_queue_.pop();
                } else if (!low_queue_.empty()) {
                    message = std::move(low_queue_.front());
                    low_queue_.pop();
                }
            }

            if (message) {
                dispatch(std::move(message));
            }
        }
    }

    std::atomic<bool> running_;
    std::thread worker_thread_;
    
    std::mutex handlers_mutex_;
    std::unordered_map<MessageId, std::vector<std::weak_ptr<MessageHandler>>> handlers_;
    
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
    std::queue<std::unique_ptr<Message>> critical_queue_;
    std::queue<std::unique_ptr<Message>> high_queue_;
    std::queue<std::unique_ptr<Message>> normal_queue_;
    std::queue<std::unique_ptr<Message>> low_queue_;
};

std::unique_ptr<MessageDispatcher> createMessageDispatcher() {
    return std::make_unique<DefaultMessageDispatcher>();
}

} // namespace fmus::core

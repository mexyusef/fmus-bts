#pragma once

#include <string>
#include <memory>
#include <unordered_map>
#include <any>
#include <functional>
#include <chrono>
#include <typeindex>

namespace fmus::core {

/**
 * @brief Unique identifier for messages
 */
using MessageId = std::string;

/**
 * @brief Message priority levels
 */
enum class MessagePriority : int {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

/**
 * @brief Base class for all messages in the system
 */
class Message {
public:
    Message(MessageId id, MessagePriority priority = MessagePriority::Normal);
    virtual ~Message() = default;

    // Non-copyable but movable
    Message(const Message&) = delete;
    Message& operator=(const Message&) = delete;
    Message(Message&&) = default;
    Message& operator=(Message&&) = default;

    const MessageId& getId() const { return id_; }
    MessagePriority getPriority() const { return priority_; }
    
    // Timestamp when message was created
    std::chrono::steady_clock::time_point getTimestamp() const { return timestamp_; }
    
    // Source and destination identifiers
    void setSource(const std::string& source) { source_ = source; }
    void setDestination(const std::string& destination) { destination_ = destination; }
    const std::string& getSource() const { return source_; }
    const std::string& getDestination() const { return destination_; }

    // Generic parameter storage
    template<typename T>
    void setParameter(const std::string& key, T&& value) {
        parameters_[key] = std::forward<T>(value);
    }

    template<typename T>
    T getParameter(const std::string& key) const {
        auto it = parameters_.find(key);
        if (it != parameters_.end()) {
            return std::any_cast<T>(it->second);
        }
        throw std::runtime_error("Parameter not found: " + key);
    }

    template<typename T>
    T getParameter(const std::string& key, const T& defaultValue) const {
        auto it = parameters_.find(key);
        if (it != parameters_.end()) {
            try {
                return std::any_cast<T>(it->second);
            } catch (const std::bad_any_cast&) {
                return defaultValue;
            }
        }
        return defaultValue;
    }

    bool hasParameter(const std::string& key) const {
        return parameters_.find(key) != parameters_.end();
    }

private:
    MessageId id_;
    MessagePriority priority_;
    std::chrono::steady_clock::time_point timestamp_;
    std::string source_;
    std::string destination_;
    std::unordered_map<std::string, std::any> parameters_;
};

/**
 * @brief Type-safe message template
 */
template<typename T>
class TypedMessage : public Message {
public:
    TypedMessage(MessageId id, T data, MessagePriority priority = MessagePriority::Normal)
        : Message(std::move(id), priority), data_(std::move(data)) {}

    const T& getData() const { return data_; }
    T& getData() { return data_; }

    static std::type_index getTypeIndex() { return std::type_index(typeid(T)); }

private:
    T data_;
};

/**
 * @brief Message handler interface
 */
class MessageHandler {
public:
    virtual ~MessageHandler() = default;
    virtual bool handleMessage(std::unique_ptr<Message> message) = 0;
    virtual std::string getHandlerId() const = 0;
};

/**
 * @brief Type-safe message handler
 */
template<typename T>
class TypedMessageHandler : public MessageHandler {
public:
    using HandlerFunction = std::function<bool(std::unique_ptr<TypedMessage<T>>)>;

    TypedMessageHandler(std::string id, HandlerFunction handler)
        : id_(std::move(id)), handler_(std::move(handler)) {}

    bool handleMessage(std::unique_ptr<Message> message) override {
        if (auto typed = dynamic_cast<TypedMessage<T>*>(message.get())) {
            // Release from base pointer and wrap in typed pointer
            message.release();
            std::unique_ptr<TypedMessage<T>> typedPtr(typed);
            return handler_(std::move(typedPtr));
        }
        return false;
    }

    std::string getHandlerId() const override { return id_; }

private:
    std::string id_;
    HandlerFunction handler_;
};

/**
 * @brief Message dispatcher interface
 */
class MessageDispatcher {
public:
    virtual ~MessageDispatcher() = default;
    
    virtual void registerHandler(const MessageId& messageId, std::shared_ptr<MessageHandler> handler) = 0;
    virtual void unregisterHandler(const MessageId& messageId, const std::string& handlerId) = 0;
    
    virtual bool dispatch(std::unique_ptr<Message> message) = 0;
    virtual void dispatchAsync(std::unique_ptr<Message> message) = 0;
    
    virtual void start() = 0;
    virtual void stop() = 0;
    virtual bool isRunning() const = 0;
};

/**
 * @brief Factory function to create the default message dispatcher
 */
std::unique_ptr<MessageDispatcher> createMessageDispatcher();

} // namespace fmus::core

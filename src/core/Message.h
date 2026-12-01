#pragma once

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

// Сообщение для пользователя: стабильный ключ и позиционные аргументы
class Message {
public:
    struct Arg {
        std::string text;
        std::shared_ptr<const Message> message;
    };

    using Resolver = std::function<std::string(const std::string& key)>;

    Message() = default;
    explicit Message(std::string key) : key_(std::move(key)) {}

    Message& arg(std::string text);
    Message& arg(long long value);
    Message& arg(Message nested);

    const std::string& key() const { return key_; }
    const std::vector<Arg>& args() const { return args_; }
    bool empty() const { return key_.empty(); }

    std::string format(const Resolver& resolve) const;
    std::string debugString() const;

private:
    std::string key_;
    std::vector<Arg> args_;
};

class LocalizedError : public std::runtime_error {
public:
    explicit LocalizedError(Message message)
        : std::runtime_error(message.debugString()), message_(std::move(message)) {}

    const Message& message() const { return message_; }

private:
    Message message_;
};

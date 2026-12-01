#include "Message.h"

Message& Message::arg(std::string text) {
    args_.push_back({std::move(text), nullptr});
    return *this;
}

Message& Message::arg(long long value) { return arg(std::to_string(value)); }

Message& Message::arg(Message nested) {
    args_.push_back({std::string(), std::make_shared<const Message>(std::move(nested))});
    return *this;
}

std::string Message::format(const Resolver& resolve) const {
    if (key_.empty()) return {};
    const std::string pattern = resolve(key_);
    std::string out;
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        const char c = pattern[i];
        const bool placeholder = c == '%' && i + 1 < pattern.size() && pattern[i + 1] >= '1' && pattern[i + 1] <= '9';
        const std::size_t index = placeholder ? static_cast<std::size_t>(pattern[i + 1] - '1') : 0;
        if (!placeholder || index >= args_.size()) {
            out += c;
            continue;
        }
        const Arg& a = args_[index];
        out += a.message ? a.message->format(resolve) : a.text;
        ++i;
    }
    return out;
}

std::string Message::debugString() const {
    std::string out = key_;
    for (std::size_t i = 0; i < args_.size(); ++i) {
        out += i == 0 ? " [" : ", ";
        out += args_[i].message ? args_[i].message->debugString() : args_[i].text;
    }
    if (!args_.empty()) out += "]";
    return out;
}

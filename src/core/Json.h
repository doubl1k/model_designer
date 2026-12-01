#pragma once

#include <stdexcept>
#include <string>
#include <vector>

namespace json {

class JsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Value() = default;
    static Value boolean(bool b);
    static Value number(double d);
    static Value number(float f);
    static Value string(std::string s);
    static Value array();
    static Value object();

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    // Геттеры бросают JsonError при несовпадении типа.
    bool asBool() const;
    double asNumber() const;
    const std::string& asString() const;

    void push(Value v);
    std::size_t size() const;
    const Value& at(std::size_t i) const;

    void set(const std::string& key, Value v);
    const Value* find(const std::string& key) const;
    const std::string& keyAt(std::size_t i) const { return keys_.at(i); }
    const Value& valueAt(std::size_t i) const { return items_.at(i); }

private:
    Type type_ = Type::Null;
    bool bool_ = false;
    double number_ = 0.0;
    std::string string_;
    std::vector<std::string> keys_;  // только для объекта
    std::vector<Value> items_;
};

Value parse(const std::string& text);
std::string stringify(const Value& value, bool pretty = true);

}  // namespace json

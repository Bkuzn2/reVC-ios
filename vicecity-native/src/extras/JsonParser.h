//
// Created by bkuzn on 25.05.2026.
//
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

class JsonValue {
public:
    enum Type { OBJECT, ARRAY, STRING, NUMBER, BOOL, NULL_VAL };

    Type type = NULL_VAL;
    std::unordered_map<std::string, JsonValue> object;
    std::vector<JsonValue> array;
    std::string string;
    double number = 0;
    bool boolean = false;

    bool isObject() const { return type == OBJECT; }
    bool isArray() const { return type == ARRAY; }

    const JsonValue& operator[](const std::string& key) const {
        static JsonValue empty;
        auto it = object.find(key);
        return it != object.end() ? it->second : empty;
    }

    const JsonValue& operator[](size_t idx) const {
        static JsonValue empty;
        return idx < array.size() ? array[idx] : empty;
    }

    size_t size() const { return array.size(); }

    std::string toString() const { return string; }
    double toNumber() const { return number; }
    bool toBool() const { return boolean; }
};

class Json {
public:
    static JsonValue parse(const std::string& json);
};
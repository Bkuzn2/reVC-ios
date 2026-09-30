//
// Created by bkuzn on 25.05.2026.
//
#include "JsonParser.h"
#include <cctype>
#include <stdexcept>

class JsonParser {
    const char* p;

    void skipWhitespace() { while (*p && isspace(*p)) p++; }

    JsonValue parseNull() {
        if (strncmp(p, "null", 4) == 0) {
            p += 4;
            return JsonValue();
        }
        throw std::runtime_error("Expected null");
    }

    JsonValue parseBool() {
        if (strncmp(p, "true", 4) == 0) {
            p += 4;
            JsonValue v; v.type = JsonValue::BOOL; v.boolean = true;
            return v;
        }
        if (strncmp(p, "false", 5) == 0) {
            p += 5;
            JsonValue v; v.type = JsonValue::BOOL; v.boolean = false;
            return v;
        }
        throw std::runtime_error("Expected bool");
    }

    JsonValue parseNumber() {
        const char* start = p;
        if (*p == '-') p++;
        while (isdigit(*p)) p++;
        if (*p == '.') { p++; while (isdigit(*p)) p++; }
        if (*p == 'e' || *p == 'E') { p++; if (*p == '+' || *p == '-') p++; while (isdigit(*p)) p++; }

        JsonValue v; v.type = JsonValue::NUMBER;
        v.number = strtod(start, nullptr);
        return v;
    }

    JsonValue parseString() {
        p++; // skip "
        std::string result;
        while (*p && *p != '"') {
            if (*p == '\\') {
                p++;
                switch (*p) {
                    case 'n': result += '\n'; break;
                    case 't': result += '\t'; break;
                    case 'r': result += '\r'; break;
                    default: result += *p; break;
                }
            } else {
                result += *p;
            }
            p++;
        }
        if (*p == '"') p++;
        JsonValue v; v.type = JsonValue::STRING; v.string = result;
        return v;
    }

    JsonValue parseArray() {
        p++; // skip [
        JsonValue v; v.type = JsonValue::ARRAY;
        skipWhitespace();
        if (*p != ']') {
            while (true) {
                v.array.push_back(parseValue());
                skipWhitespace();
                if (*p == ',') { p++; skipWhitespace(); }
                else if (*p == ']') break;
            }
        }
        if (*p == ']') p++;
        return v;
    }

    JsonValue parseObject() {
        p++; // skip {
        JsonValue v; v.type = JsonValue::OBJECT;
        skipWhitespace();
        if (*p != '}') {
            while (true) {
                skipWhitespace();
                std::string key = parseString().toString();
                skipWhitespace();
                if (*p == ':') p++;
                skipWhitespace();
                v.object[key] = parseValue();
                skipWhitespace();
                if (*p == ',') { p++; skipWhitespace(); }
                else if (*p == '}') break;
            }
        }
        if (*p == '}') p++;
        return v;
    }

    JsonValue parseValue() {
        skipWhitespace();
        if (*p == '{') return parseObject();
        if (*p == '[') return parseArray();
        if (*p == '"') return parseString();
        if (isdigit(*p) || *p == '-') return parseNumber();
        if (*p == 't' || *p == 'f') return parseBool();
        if (strncmp(p, "null", 4) == 0) return parseNull();
        throw std::runtime_error("Unknown token");
    }

public:
    JsonValue parse(const char* str) {
        p = str;
        return parseValue();
    }
};

JsonValue Json::parse(const std::string& json) {
    JsonParser parser;
    return parser.parse(json.c_str());
}
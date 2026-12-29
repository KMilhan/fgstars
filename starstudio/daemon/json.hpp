/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <charconv>
#include <cmath>
#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace starstudio
{

struct JsonValue
{
    using Array = std::vector<JsonValue>;
    using Object = std::map<std::string, JsonValue, std::less<>>;
    using Storage = std::variant<std::nullptr_t, bool, int64_t, double, std::string, Array, Object>;

    Storage data{nullptr};

    JsonValue() = default;
    JsonValue(std::nullptr_t) : data(nullptr) {}
    JsonValue(bool value) : data(value) {}
    JsonValue(int value) : data(static_cast<int64_t>(value)) {}
    JsonValue(int64_t value) : data(value) {}
    JsonValue(double value) : data(std::isfinite(value) ? value : 0.0) {}
    JsonValue(const char *value) : data(std::string(value ? value : "")) {}
    JsonValue(std::string value) : data(std::move(value)) {}
    JsonValue(std::string_view value) : data(std::string(value)) {}
    JsonValue(Array value) : data(std::move(value)) {}
    JsonValue(Object value) : data(std::move(value)) {}

    [[nodiscard]] bool isNull() const
    {
        return std::holds_alternative<std::nullptr_t>(data);
    }
    [[nodiscard]] bool isBool() const
    {
        return std::holds_alternative<bool>(data);
    }
    [[nodiscard]] bool isInt() const
    {
        return std::holds_alternative<int64_t>(data);
    }
    [[nodiscard]] bool isDouble() const
    {
        return std::holds_alternative<double>(data);
    }
    [[nodiscard]] bool isString() const
    {
        return std::holds_alternative<std::string>(data);
    }
    [[nodiscard]] bool isArray() const
    {
        return std::holds_alternative<Array>(data);
    }
    [[nodiscard]] bool isObject() const
    {
        return std::holds_alternative<Object>(data);
    }

    [[nodiscard]] const Object *asObject() const
    {
        return std::get_if<Object>(&data);
    }
    [[nodiscard]] Object *asObject()
    {
        return std::get_if<Object>(&data);
    }
    [[nodiscard]] const Array *asArray() const
    {
        return std::get_if<Array>(&data);
    }
    [[nodiscard]] const std::string *asString() const
    {
        return std::get_if<std::string>(&data);
    }

    [[nodiscard]] std::optional<bool> asBool() const
    {
        if (const auto *v = std::get_if<bool>(&data))
            return *v;
        return std::nullopt;
    }

    [[nodiscard]] std::optional<int64_t> asInt() const
    {
        if (const auto *v = std::get_if<int64_t>(&data))
            return *v;
        if (const auto *v = std::get_if<double>(&data))
            return static_cast<int64_t>(*v);
        return std::nullopt;
    }

    [[nodiscard]] std::optional<double> asNumber() const
    {
        if (const auto *v = std::get_if<double>(&data))
            return *v;
        if (const auto *v = std::get_if<int64_t>(&data))
            return static_cast<double>(*v);
        return std::nullopt;
    }

    [[nodiscard]] const JsonValue *field(std::string_view key) const
    {
        const auto *obj = asObject();
        if (!obj)
            return nullptr;
        const auto it = obj->find(key);
        return it == obj->end() ? nullptr : &it->second;
    }

    [[nodiscard]] std::string stringField(std::string_view key, std::string fallback = {}) const
    {
        if (const auto *v = field(key))
            if (const auto *s = v->asString())
                return *s;
        return fallback;
    }

    [[nodiscard]] std::optional<int64_t> intField(std::string_view key) const
    {
        if (const auto *v = field(key))
            return v->asInt();
        return std::nullopt;
    }

    [[nodiscard]] std::optional<double> numberField(std::string_view key) const
    {
        if (const auto *v = field(key))
            return v->asNumber();
        return std::nullopt;
    }

    [[nodiscard]] std::optional<bool> boolField(std::string_view key) const
    {
        if (const auto *v = field(key))
            return v->asBool();
        return std::nullopt;
    }

    static void appendEscaped(std::string &out, std::string_view text)
    {
        out.push_back('"');
        for (const unsigned char ch : text)
        {
            switch (ch)
            {
                case '"':
                    out += "\\\"";
                    break;
                case '\\':
                    out += "\\\\";
                    break;
                case '\b':
                    out += "\\b";
                    break;
                case '\f':
                    out += "\\f";
                    break;
                case '\n':
                    out += "\\n";
                    break;
                case '\r':
                    out += "\\r";
                    break;
                case '\t':
                    out += "\\t";
                    break;
                default:
                    if (ch < 0x20)
                        out += std::format("\\u{:04x}", ch);
                    else
                        out.push_back(static_cast<char>(ch));
                    break;
            }
        }
        out.push_back('"');
    }

    void serializeInto(std::string &out) const
    {
        std::visit([&out](const auto & value)
        {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, std::nullptr_t>)
            {
                out += "null";
            }
            else if constexpr (std::is_same_v<T, bool>)
            {
                out += value ? "true" : "false";
            }
            else if constexpr (std::is_same_v<T, int64_t>)
            {
                out += std::to_string(value);
            }
            else if constexpr (std::is_same_v<T, double>)
            {
                out += std::format("{:.6g}", value);
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                appendEscaped(out, value);
            }
            else if constexpr (std::is_same_v<T, Array>)
            {
                out.push_back('[');
                for (size_t i = 0; i < value.size(); ++i)
                {
                    if (i > 0)
                        out.push_back(',');
                    value[i].serializeInto(out);
                }
                out.push_back(']');
            }
            else if constexpr (std::is_same_v<T, Object>)
            {
                out.push_back('{');
                bool first = true;
                for (const auto &[k, v] : value)
                {
                    if (!first)
                        out.push_back(',');
                    first = false;
                    appendEscaped(out, k);
                    out.push_back(':');
                    v.serializeInto(out);
                }
                out.push_back('}');
            }
        }, data);
    }

    [[nodiscard]] std::string serialize() const
    {
        std::string out;
        out.reserve(256);
        serializeInto(out);
        return out;
    }
};

class JsonParser
{
    public:
        explicit JsonParser(std::string_view input) : m_input(input) {}

        [[nodiscard]] std::expected<JsonValue, std::string> parse()
        {
            skipWs();
            auto value = parseValue();
            if (!value)
                return value;
            skipWs();
            if (m_pos != m_input.size())
                return std::unexpected("trailing characters after JSON value");
            return value;
        }

    private:
        std::string_view m_input;
        size_t m_pos = 0;

        void skipWs()
        {
            while (m_pos < m_input.size())
            {
                const char c = m_input[m_pos];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
                    ++m_pos;
                else
                    break;
            }
        }

        [[nodiscard]] bool consume(std::string_view token)
        {
            if (m_input.substr(m_pos).starts_with(token))
            {
                m_pos += token.size();
                return true;
            }
            return false;
        }

        [[nodiscard]] std::expected<JsonValue, std::string> parseValue()
        {
            skipWs();
            if (m_pos >= m_input.size())
                return std::unexpected("unexpected end of JSON");

            switch (m_input[m_pos])
            {
                case 'n':
                    if (consume("null"))
                        return JsonValue(nullptr);
                    return std::unexpected("invalid literal");
                case 't':
                    if (consume("true"))
                        return JsonValue(true);
                    return std::unexpected("invalid literal");
                case 'f':
                    if (consume("false"))
                        return JsonValue(false);
                    return std::unexpected("invalid literal");
                case '"':
                    return parseString().transform([](std::string s)
                    {
                        return JsonValue(std::move(s));
                    });
                case '[':
                    return parseArray();
                case '{':
                    return parseObject();
                default:
                    return parseNumber();
            }
        }

        [[nodiscard]] std::expected<std::string, std::string> parseString()
        {
            if (m_pos >= m_input.size() || m_input[m_pos] != '"')
                return std::unexpected("expected string");
            ++m_pos;
            std::string out;
            while (m_pos < m_input.size())
            {
                const char c = m_input[m_pos++];
                if (c == '"')
                    return out;
                if (c == '\\')
                {
                    if (m_pos >= m_input.size())
                        return std::unexpected("unterminated escape");
                    const char esc = m_input[m_pos++];
                    switch (esc)
                    {
                        case '"':
                            out.push_back('"');
                            break;
                        case '\\':
                            out.push_back('\\');
                            break;
                        case '/':
                            out.push_back('/');
                            break;
                        case 'b':
                            out.push_back('\b');
                            break;
                        case 'f':
                            out.push_back('\f');
                            break;
                        case 'n':
                            out.push_back('\n');
                            break;
                        case 'r':
                            out.push_back('\r');
                            break;
                        case 't':
                            out.push_back('\t');
                            break;
                        case 'u':
                        {
                            if (m_pos + 4 > m_input.size())
                                return std::unexpected("invalid unicode escape");
                            unsigned code = 0;
                            auto [ptr, ec] = std::from_chars(m_input.data() + m_pos, m_input.data() + m_pos + 4, code, 16);
                            if (ec != std::errc{} || ptr != m_input.data() + m_pos + 4)
                                return std::unexpected("invalid hex in unicode escape");
                            m_pos += 4;
                            if (code < 0x80)
                                out.push_back(static_cast<char>(code));
                            else if (code < 0x800)
                            {
                                out.push_back(static_cast<char>(0xC0 | (code >> 6)));
                                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                            }
                            else
                            {
                                out.push_back(static_cast<char>(0xE0 | (code >> 12)));
                                out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                            }
                            break;
                        }
                        default:
                            return std::unexpected("unknown escape sequence");
                    }
                }
                else
                {
                    out.push_back(c);
                }
            }
            return std::unexpected("unterminated string");
        }

        [[nodiscard]] std::expected<JsonValue, std::string> parseNumber()
        {
            const size_t start = m_pos;
            bool isFloat = false;
            if (m_pos < m_input.size() && m_input[m_pos] == '-')
                ++m_pos;
            while (m_pos < m_input.size() && m_input[m_pos] >= '0' && m_input[m_pos] <= '9')
                ++m_pos;
            if (m_pos < m_input.size() && m_input[m_pos] == '.')
            {
                isFloat = true;
                ++m_pos;
                while (m_pos < m_input.size() && m_input[m_pos] >= '0' && m_input[m_pos] <= '9')
                    ++m_pos;
            }
            if (m_pos < m_input.size() && (m_input[m_pos] == 'e' || m_input[m_pos] == 'E'))
            {
                isFloat = true;
                ++m_pos;
                if (m_pos < m_input.size() && (m_input[m_pos] == '+' || m_input[m_pos] == '-'))
                    ++m_pos;
                while (m_pos < m_input.size() && m_input[m_pos] >= '0' && m_input[m_pos] <= '9')
                    ++m_pos;
            }
            const std::string_view slice = m_input.substr(start, m_pos - start);
            if (slice.empty())
                return std::unexpected("expected number");
            if (isFloat)
            {
                double val = 0.0;
                auto [ptr, ec] = std::from_chars(slice.data(), slice.data() + slice.size(), val);
                if (ec != std::errc{} || ptr != slice.data() + slice.size())
                    return std::unexpected("invalid floating-point number");
                return JsonValue(val);
            }
            int64_t val = 0;
            auto [ptr, ec] = std::from_chars(slice.data(), slice.data() + slice.size(), val);
            if (ec != std::errc{} || ptr != slice.data() + slice.size())
                return std::unexpected("invalid integer number");
            return JsonValue(val);
        }

        [[nodiscard]] std::expected<JsonValue, std::string> parseArray()
        {
            ++m_pos;
            JsonValue::Array arr;
            skipWs();
            if (m_pos < m_input.size() && m_input[m_pos] == ']')
            {
                ++m_pos;
                return JsonValue(std::move(arr));
            }
            while (m_pos < m_input.size())
            {
                auto item = parseValue();
                if (!item)
                    return item;
                arr.push_back(std::move(*item));
                skipWs();
                if (m_pos < m_input.size() && m_input[m_pos] == ',')
                {
                    ++m_pos;
                    continue;
                }
                if (m_pos < m_input.size() && m_input[m_pos] == ']')
                {
                    ++m_pos;
                    return JsonValue(std::move(arr));
                }
                return std::unexpected("expected ',' or ']' in array");
            }
            return std::unexpected("unterminated array");
        }

        [[nodiscard]] std::expected<JsonValue, std::string> parseObject()
        {
            ++m_pos;
            JsonValue::Object obj;
            skipWs();
            if (m_pos < m_input.size() && m_input[m_pos] == '}')
            {
                ++m_pos;
                return JsonValue(std::move(obj));
            }
            while (m_pos < m_input.size())
            {
                skipWs();
                auto key = parseString();
                if (!key)
                    return std::unexpected(key.error());
                skipWs();
                if (m_pos >= m_input.size() || m_input[m_pos] != ':')
                    return std::unexpected("expected ':' in object");
                ++m_pos;
                auto val = parseValue();
                if (!val)
                    return val;
                obj.insert_or_assign(std::move(*key), std::move(*val));
                skipWs();
                if (m_pos < m_input.size() && m_input[m_pos] == ',')
                {
                    ++m_pos;
                    continue;
                }
                if (m_pos < m_input.size() && m_input[m_pos] == '}')
                {
                    ++m_pos;
                    return JsonValue(std::move(obj));
                }
                return std::unexpected("expected ',' or '}' in object");
            }
            return std::unexpected("unterminated object");
        }
};

[[nodiscard]] inline std::expected<JsonValue, std::string> parseJson(std::string_view input)
{
    return JsonParser(input).parse();
}

} // namespace starstudio

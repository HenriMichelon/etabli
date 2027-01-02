/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module;
#include <nlohmann/json.hpp>
module etabli.json;

import std;

namespace etabli {

    using json_value = nlohmann::ordered_json;

    namespace {

        json_value *node(void *value) { return static_cast<json_value *>(value); }

        json_value &asObject(void *value) {
            auto *json = node(value);
            if (json == nullptr) {
                throw std::runtime_error("JsonValue : writing into an undefined value");
            }
            if (json->is_null()) {
                *json = json_value::object();
            }
            if (!json->is_object()) {
                throw std::runtime_error("JsonValue : not a JSON object");
            }
            return *json;
        }

        json_value &asArray(void *value) {
            auto *json = node(value);
            if (json == nullptr) {
                throw std::runtime_error("JsonValue : writing into an undefined value");
            }
            if (json->is_null()) {
                *json = json_value::array();
            }
            if (!json->is_array()) {
                throw std::runtime_error("JsonValue : not a JSON array");
            }
            return *json;
        }

        bool readComponents(
            void *value,
            float *components,
            const std::size_t count) {
            const auto *json = node(value);
            if ((json == nullptr) || !json->is_array() || (json->size() < count)) {
                return false;
            }
            for (auto i = std::size_t{0}; i < count; i++) {
                const auto &component = (*json)[i];
                if (!component.is_number()) {
                    return false;
                }
                components[i] = component.get<float>();
            }
            return true;
        }

        json_value toArray(
            const float *components,
            const std::size_t count) {
            auto array = json_value::array();
            for (auto i = std::size_t{0}; i < count; i++) {
                array.push_back(components[i]);
            }
            return array;
        }

    }

    JsonType JsonValue::getType() const {
        const auto *json = node(value);
        if (json == nullptr) {
            return JsonType::UNDEFINED;
        }
        if (json->is_null()) {
            return JsonType::NULL_VALUE;
        }
        if (json->is_boolean()) {
            return JsonType::BOOLEAN;
        }
        if (json->is_number()) {
            return JsonType::NUMBER;
        }
        if (json->is_string()) {
            return JsonType::STRING;
        }
        if (json->is_array()) {
            return JsonType::ARRAY;
        }
        if (json->is_object()) {
            return JsonType::OBJECT;
        }
        return JsonType::UNDEFINED;
    }

    bool JsonValue::getBoolean(const bool defaultValue) const {
        const auto *json = node(value);
        return ((json != nullptr) && json->is_boolean()) ? json->get<bool>() : defaultValue;
    }

    std::int64_t JsonValue::getInteger(const std::int64_t defaultValue) const {
        const auto *json = node(value);
        return ((json != nullptr) && json->is_number()) ? json->get<std::int64_t>() : defaultValue;
    }

    double JsonValue::getDouble(const double defaultValue) const {
        const auto *json = node(value);
        return ((json != nullptr) && json->is_number()) ? json->get<double>() : defaultValue;
    }

    float JsonValue::getFloat(const float defaultValue) const {
        const auto *json = node(value);
        return ((json != nullptr) && json->is_number()) ? json->get<float>() : defaultValue;
    }

    std::string JsonValue::getString(const std::string &defaultValue) const {
        const auto *json = node(value);
        return ((json != nullptr) && json->is_string()) ? json->get<std::string>() : defaultValue;
    }

    std::array<
        float,
        2>
    JsonValue::getFloat2(
        const std::array<
            float,
            2> &defaultValue) const {
        float components[2];
        return readComponents(value, components, 2) ? std::array<float, 2>{components[0], components[1]} : defaultValue;
    }

    std::array<
        float,
        3>
    JsonValue::getFloat3(
        const std::array<
            float,
            3> &defaultValue) const {
        float components[3];
        return readComponents(value, components, 3) ? std::array<float, 3>{components[0], components[1], components[2]}
                                                    : defaultValue;
    }

    std::array<
        float,
        4>
    JsonValue::getFloat4(
        const std::array<
            float,
            4> &defaultValue) const {
        float components[4];
        return readComponents(value, components, 4)
                   ? std::array<float, 4>{components[0], components[1], components[2], components[3]}
                   : defaultValue;
    }

    std::array<
        float,
        4>
    JsonValue::getQuaternion(
        const std::array<
            float,
            4> &defaultValue) const {
        float components[4];
        return readComponents(value, components, 4)
                   ? std::array<float, 4>{components[0], components[1], components[2], components[3]}
                   : defaultValue;
    }

    bool JsonValue::contains(const std::string &key) const {
        const auto *json = node(value);
        return (json != nullptr) && json->is_object() && json->contains(key);
    }

    std::vector<std::string> JsonValue::getKeys() const {
        auto keys = std::vector<std::string>{};
        const auto *json = node(value);
        if ((json != nullptr) && json->is_object()) {
            keys.reserve(json->size());
            for (const auto &member : json->items()) {
                keys.push_back(member.key());
            }
        }
        return keys;
    }

    JsonValue JsonValue::operator[](const std::string &key) const {
        auto *json = node(value);
        if ((json == nullptr) || !json->is_object()) {
            return {};
        }
        const auto member = json->find(key);
        return member == json->end() ? JsonValue{} : JsonValue{&*member};
    }

    bool JsonValue::getBoolean(
        const std::string &key,
        const bool defaultValue) const {
        return (*this)[key].getBoolean(defaultValue);
    }

    std::int64_t JsonValue::getInteger(
        const std::string &key,
        const std::int64_t defaultValue) const {
        return (*this)[key].getInteger(defaultValue);
    }

    double JsonValue::getDouble(
        const std::string &key,
        const double defaultValue) const {
        return (*this)[key].getDouble(defaultValue);
    }

    float JsonValue::getFloat(
        const std::string &key,
        const float defaultValue) const {
        return (*this)[key].getFloat(defaultValue);
    }

    std::string JsonValue::getString(
        const std::string &key,
        const std::string &defaultValue) const {
        return (*this)[key].getString(defaultValue);
    }

    std::array<
        float,
        2>
    JsonValue::getFloat2(
        const std::string &key,
        const std::array<
            float,
            2> &defaultValue) const {
        return (*this)[key].getFloat2(defaultValue);
    }

    std::array<
        float,
        3>
    JsonValue::getFloat3(
        const std::string &key,
        const std::array<
            float,
            3> &defaultValue) const {
        return (*this)[key].getFloat3(defaultValue);
    }

    std::array<
        float,
        4>
    JsonValue::getFloat4(
        const std::string &key,
        const std::array<
            float,
            4> &defaultValue) const {
        return (*this)[key].getFloat4(defaultValue);
    }

    std::array<
        float,
        4>
    JsonValue::getQuaternion(
        const std::string &key,
        const std::array<
            float,
            4> &defaultValue) const {
        return (*this)[key].getQuaternion(defaultValue);
    }

    std::size_t JsonValue::getSize() const {
        const auto *json = node(value);
        return ((json != nullptr) && (json->is_array() || json->is_object())) ? json->size() : 0;
    }

    JsonValue JsonValue::operator[](const std::size_t index) const {
        auto *json = node(value);
        if ((json == nullptr) || !json->is_array() || (index >= json->size())) {
            return {};
        }
        return JsonValue{&(*json)[index]};
    }

    std::vector<JsonValue> JsonValue::getValues() const {
        auto values = std::vector<JsonValue>{};
        auto *json = node(value);
        if ((json != nullptr) && (json->is_array() || json->is_object())) {
            values.reserve(json->size());
            for (auto &element : *json) {
                values.push_back(JsonValue{&element});
            }
        }
        return values;
    }

    void JsonValue::setNull(const std::string &key) const { asObject(value)[key] = json_value{}; }

    void JsonValue::set(
        const std::string &key,
        const bool value) const {
        asObject(this->value)[key] = value;
    }

    void JsonValue::set(
        const std::string &key,
        const char *value) const {
        asObject(this->value)[key] = std::string{value};
    }

    void JsonValue::set(
        const std::string &key,
        const std::string &value) const {
        asObject(this->value)[key] = value;
    }

    void JsonValue::setInteger(
        const std::string &key,
        const std::int64_t value) const {
        asObject(this->value)[key] = value;
    }

    void JsonValue::setNumber(
        const std::string &key,
        const double value) const {
        asObject(this->value)[key] = value;
    }

    void JsonValue::set(
        const std::string &key,
        const std::array<
            float,
            2> &value) const {
        asObject(this->value)[key] = toArray(value.data(), value.size());
    }

    void JsonValue::set(
        const std::string &key,
        const std::array<
            float,
            3> &value) const {
        asObject(this->value)[key] = toArray(value.data(), value.size());
    }

    void JsonValue::set(
        const std::string &key,
        const std::array<
            float,
            4> &value) const {
        asObject(this->value)[key] = toArray(value.data(), value.size());
    }

    void JsonValue::setQuaternion(
        const std::string &key,
        const std::array<
            float,
            4> &value) const {
        asObject(this->value)[key] = toArray(value.data(), value.size());
    }

    JsonValue JsonValue::setObject(const std::string &key) const {
        auto &json = asObject(value);
        json[key] = json_value::object();
        return JsonValue{&json[key]};
    }

    JsonValue JsonValue::setArray(const std::string &key) const {
        auto &json = asObject(value);
        json[key] = json_value::array();
        return JsonValue{&json[key]};
    }

    void JsonValue::remove(const std::string &key) const {
        auto *json = node(value);
        if ((json != nullptr) && json->is_object()) {
            json->erase(key);
        }
    }

    void JsonValue::addNull() const { asArray(value).push_back(json_value{}); }

    void JsonValue::add(const bool value) const { asArray(this->value).push_back(value); }

    void JsonValue::add(const char *value) const { asArray(this->value).push_back(std::string{value}); }

    void JsonValue::add(const std::string &value) const { asArray(this->value).push_back(value); }

    void JsonValue::addInteger(const std::int64_t value) const { asArray(this->value).push_back(value); }

    void JsonValue::addNumber(const double value) const { asArray(this->value).push_back(value); }

    void JsonValue::add(
        const std::array<
            float,
            2> &value) const {
        asArray(this->value).push_back(toArray(value.data(), value.size()));
    }

    void JsonValue::add(
        const std::array<
            float,
            3> &value) const {
        asArray(this->value).push_back(toArray(value.data(), value.size()));
    }

    void JsonValue::add(
        const std::array<
            float,
            4> &value) const {
        asArray(this->value).push_back(toArray(value.data(), value.size()));
    }

    void JsonValue::addQuaternion(
        const std::array<
            float,
            4> &value) const {
        asArray(this->value).push_back(toArray(value.data(), value.size()));
    }

    JsonValue JsonValue::addObject() const {
        auto &json = asArray(value);
        json.push_back(json_value::object());
        return JsonValue{&json.back()};
    }

    JsonValue JsonValue::addArray() const {
        auto &json = asArray(value);
        json.push_back(json_value::array());
        return JsonValue{&json.back()};
    }

    void JsonValue::clear() const {
        auto *json = node(value);
        if (json != nullptr) {
            json->clear();
        }
    }

    struct JsonDocument::Data {
        json_value json;
    };

    JsonDocument::JsonDocument() : data{std::make_unique<Data>()} { data->json = json_value::object(); }

    JsonDocument::~JsonDocument() = default;

    JsonDocument::JsonDocument(JsonDocument &&other) noexcept = default;

    JsonDocument &JsonDocument::operator=(JsonDocument &&other) noexcept = default;

    JsonDocument JsonDocument::parse(const std::string &text) {
        auto document = JsonDocument{};
        try {
            document.data->json = json_value::parse(text);
        } catch (const nlohmann::json::parse_error &e) {
            throw std::runtime_error(std::string{"JSON syntax error: "} + e.what());
        }
        return document;
    }

    JsonDocument JsonDocument::parse(std::istream &stream) {
        auto document = JsonDocument{};
        try {
            document.data->json = json_value::parse(stream);
        } catch (const nlohmann::json::exception &error) {
            throw std::runtime_error(std::string{"Invalid JSON: "} + error.what());
        }
        return document;
    }

    JsonDocument JsonDocument::parseNext(std::istream &stream) {
        auto document = JsonDocument{};
        try {
            stream >> document.data->json;
        } catch (const nlohmann::json::exception &error) {
            throw std::runtime_error(std::string{"Invalid JSON: "} + error.what());
        }
        return document;
    }

    std::optional<JsonDocument> JsonDocument::tryParse(const std::string &text) {
        JsonDocument document;
        document.data->json = json_value::parse(text, nullptr, false);
        if (document.data->json.is_discarded()) return std::nullopt;
        return document;
    }

    JsonDocument JsonDocument::load(const std::filesystem::path &path) {
        auto stream = std::ifstream{path, std::ios::binary};
        if (!stream) {
            throw std::runtime_error("Error opening JSON file " + path.string());
        }
        auto document = JsonDocument{};
        try {
            document.data->json = json_value::parse(stream);
        } catch (const nlohmann::json::parse_error &error) {
            throw std::runtime_error("JSON syntax error in " + path.string() + ": " + error.what());
        }
        return document;
    }

    void JsonDocument::save(
        const std::filesystem::path &path,
        const int indent) const {
        auto stream = std::ofstream{path, std::ios::binary};
        if (!stream) {
            throw std::runtime_error("Error opening JSON file " + path.string());
        }
        stream << data->json.dump(indent);
        stream.close();
        if (!stream) {
            throw std::runtime_error("Error writing JSON file " + path.string());
        }
    }

    std::string JsonDocument::dump(const int indent) const { return data->json.dump(indent); }

    JsonValue JsonDocument::getRoot() const & { return JsonValue{&data->json}; }

}

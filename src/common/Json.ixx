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

export module etabli.json;

import std;

export namespace etabli {

    class JsonDocument;

    /**
     * Type of a JSON value
     */
    enum class JsonType {
        UNDEFINED,
        NULL_VALUE,
        BOOLEAN,
        NUMBER,
        STRING,
        ARRAY,
        OBJECT,
    };

    /**
     * %A read/write handle on a value of a JsonDocument.
     */
    class JsonValue {
    public:
        /** Constructs an UNDEFINED value */
        JsonValue() = default;

        /** Returns the type of the value */
        JsonType getType() const;

        /** Returns true if the value exists */
        bool isValid() const { return value != nullptr; }

        /** Returns `true` if the value is a JSON `null` */
        bool isNull() const { return getType() == JsonType::NULL_VALUE; }

        /** Returns `true` if the value is a boolean */
        bool isBoolean() const { return getType() == JsonType::BOOLEAN; }

        /** Returns `true` if the value is a number */
        bool isNumber() const { return getType() == JsonType::NUMBER; }

        /** Returns `true` if the value is a string */
        bool isString() const { return getType() == JsonType::STRING; }

        /** Returns `true` if the value is an array */
        bool isArray() const { return getType() == JsonType::ARRAY; }

        /** Returns `true` if the value is an object */
        bool isObject() const { return getType() == JsonType::OBJECT; }

        /** Returns the value as a boolean */
        bool getBoolean(bool defaultValue = false) const;

        /** Returns the value as an integer */
        std::int64_t getInteger(std::int64_t defaultValue = 0) const;

        /** Returns the value as a double */
        double getDouble(double defaultValue = 0.0) const;

        /** Returns the value as a float */
        float getFloat(float defaultValue = 0.0f) const;

        /** Returns the value as a string */
        std::string getString(const std::string &defaultValue = {}) const;

        /** Returns the value as a float2 */
        std::array<
            float,
            2>
        getFloat2(
            const std::array<
                float,
                2> &defaultValue = {}) const;

        /** Returns the value as a float3 */
        std::array<
            float,
            3>
        getFloat3(
            const std::array<
                float,
                3> &defaultValue = {}) const;

        /** Returns the value as a float4 */
        std::array<
            float,
            4>
        getFloat4(
            const std::array<
                float,
                4> &defaultValue = {}) const;

        /** Returns the value as a quaternion */
        std::array<
            float,
            4>
        getQuaternion(
            const std::array<
                float,
                4> &defaultValue = {}) const;

        /** Returns true if the value is an object having a `key` member */
        bool contains(const std::string &key) const;

        /** Returns the members names of an object, in the document order */
        std::vector<std::string> getKeys() const;

        /**
         * Returns the `key` member of an object or UNDEFINED if it does not exist.
         */
        JsonValue operator[](const std::string &key) const;

        /** Returns the `key` member as a boolean */
        bool getBoolean(
            const std::string &key,
            bool defaultValue) const;

        /** Returns the `key` member as an integer */
        std::int64_t getInteger(
            const std::string &key,
            std::int64_t defaultValue) const;

        /** Returns the `key` member as a double */
        double getDouble(
            const std::string &key,
            double defaultValue) const;

        /** Returns the `key` member as a float */
        float getFloat(
            const std::string &key,
            float defaultValue) const;

        /** Returns the `key` member as a string */
        std::string getString(
            const std::string &key,
            const std::string &defaultValue) const;

        /** Returns the `key` member as a float2 */
        std::array<
            float,
            2>
        getFloat2(
            const std::string &key,
            const std::array<
                float,
                2> &defaultValue) const;

        /** Returns the `key` member as a float3 */
        std::array<
            float,
            3>
        getFloat3(
            const std::string &key,
            const std::array<
                float,
                3> &defaultValue) const;

        /** Returns the `key` member as a float4 */
        std::array<
            float,
            4>
        getFloat4(
            const std::string &key,
            const std::array<
                float,
                4> &defaultValue) const;

        /** Returns the `key` member as a quaternion */
        std::array<
            float,
            4>
        getQuaternion(
            const std::string &key,
            const std::array<
                float,
                4> &defaultValue) const;

        /** Returns the number of elements of an array or the number of keys of an object */
        std::size_t getSize() const;

        /** Returns the element at `index` of an array or UNDEFINED */
        JsonValue operator[](std::size_t index) const;

        /** Returns all the elements of an array, or all the keys values of an object */
        std::vector<JsonValue> getValues() const;

        /** Sets the `key` member to a JSON `null` */
        void setNull(const std::string &key) const;

        /** Sets the `key` member to a boolean */
        void set(
            const std::string &key,
            bool value) const;

        /** Sets the `key` member to a string */
        void set(
            const std::string &key,
            const char *value) const;

        /** Sets the `key` member to a string */
        void set(
            const std::string &key,
            const std::string &value) const;

        /** Sets the `key` member to an integer number */
        template <std::integral T>
        void set(
            const std::string &key,
            const T value) const {
            setInteger(key, static_cast<std::int64_t>(value));
        }

        /** Sets the `key` member to a floating point number */
        template <std::floating_point T>
        void set(
            const std::string &key,
            const T value) const {
            setNumber(key, static_cast<double>(value));
        }

        /** Sets the `key` member to a float2, stored as an array */
        void set(
            const std::string &key,
            const std::array<
                float,
                2> &value) const;

        /** Sets the `key` member to a float3, stored as an array */
        void set(
            const std::string &key,
            const std::array<
                float,
                3> &value) const;

        /** Sets the `key` member to a float4, stored as an array */
        void set(
            const std::string &key,
            const std::array<
                float,
                4> &value) const;

        /** Sets the `key` member to a quaternion, stored as an array */
        void setQuaternion(
            const std::string &key,
            const std::array<
                float,
                4> &value) const;

        /** Sets the `key` member to an empty object and returns it */
        JsonValue setObject(const std::string &key) const;

        /** Sets the `key` member to an empty array and returns it */
        JsonValue setArray(const std::string &key) const;

        /** Removes the `key` member of an object */
        void remove(const std::string &key) const;

        /** Appends a JSON `null` to an array */
        void addNull() const;

        /** Appends a boolean to an array */
        void add(bool value) const;

        /** Appends a string to an array */
        void add(const char *value) const;

        /** Appends a string to an array */
        void add(const std::string &value) const;

        /** Appends an integer number to an array */
        template <std::integral T> void add(const T value) const { addInteger(static_cast<std::int64_t>(value)); }

        /** Appends a floating point number to an array */
        template <std::floating_point T> void add(const T value) const { addNumber(static_cast<double>(value)); }

        /** Appends a float2 to an array, stored as an array */
        void add(
            const std::array<
                float,
                2> &value) const;

        /** Appends a float3 to an array, stored as an array */
        void add(
            const std::array<
                float,
                3> &value) const;

        /** Appends a float4 to an array, stored as an array */
        void add(
            const std::array<
                float,
                4> &value) const;

        /** Appends a quaternion to an array, stored as an array */
        void addQuaternion(
            const std::array<
                float,
                4> &value) const;

        /** Appends an empty object to an array and returns it */
        JsonValue addObject() const;

        /** Appends an empty array to an array and returns it */
        JsonValue addArray() const;

        /** Removes all the elements of an array or all the members of an object */
        void clear() const;

    private:
        friend class JsonDocument;

        void *value{nullptr};

        JsonValue(void *value) : value{value} {}

        void setInteger(
            const std::string &key,
            std::int64_t value) const;

        void setNumber(
            const std::string &key,
            double value) const;

        void addInteger(std::int64_t value) const;

        void addNumber(double value) const;
    };

    /**
     * %A JSON document, owner of the values tree.
     */
    class JsonDocument {
    public:
        JsonDocument();

        ~JsonDocument();

        JsonDocument(JsonDocument &&other) noexcept;

        JsonDocument &operator=(JsonDocument &&other) noexcept;

        JsonDocument(const JsonDocument &) = delete;

        JsonDocument &operator=(const JsonDocument &) = delete;

        /**
         * Parses a document from a string
         */
        static JsonDocument parse(const std::string &text);
        static JsonDocument parse(std::istream &stream);
        static JsonDocument parseNext(std::istream &stream);

        /** Parses untrusted input, returning no document on a syntax error. */
        static std::optional<JsonDocument> tryParse(const std::string &text);

        /** Loads and parses a document from a file. */
        static JsonDocument load(const std::filesystem::path &path);

        /** Writes the document to a file using the given indentation. */
        void save(
            const std::filesystem::path &path,
            int indent = 4) const;

        /**
         * Returns the document as a JSON string
         * @param indent Number of spaces used to indent, -1 for the most compact form
         */
        std::string dump(int indent = 4) const;

        /** Returns a read/write handle on the root value of the document */
        JsonValue getRoot() const &;

        JsonValue getRoot() const && = delete;

    private:
        struct Data;
        std::unique_ptr<Data> data;
    };

}

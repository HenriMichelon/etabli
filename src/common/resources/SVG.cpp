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

module etabli.resources.svg;

import std;
import etabli.geometry_2d;

namespace etabli {

    namespace {

        constexpr float PI = std::numbers::pi_v<float>;
        constexpr float TWO_PI = 2.0f * PI;
        constexpr int MAX_SUBDIVISIONS{16};
        constexpr std::uint32_t MAX_ARC_SEGMENTS{512};
        constexpr float MIN_SEGMENT_LENGTH2{1e-12f};
        constexpr float CONTENT_MARGIN{0.03f};

        struct Point {
            float x{0.0f};
            float y{0.0f};
        };

        struct Matrix2D {
            float a{1.0f}, b{0.0f}, c{0.0f}, d{1.0f}, e{0.0f}, f{0.0f};

            Point transform(const Point &p) const { return {a * p.x + c * p.y + e, b * p.x + d * p.y + f}; }

            Matrix2D combine(const Matrix2D &inner) const {
                return {
                    a * inner.a + c * inner.b,
                    b * inner.a + d * inner.b,
                    a * inner.c + c * inner.d,
                    b * inner.c + d * inner.d,
                    a * inner.e + c * inner.f + e,
                    b * inner.e + d * inner.f + f,
                };
            }

            float scaleFactor() const {
                const auto determinant = std::abs(a * d - b * c);
                return determinant > 0.0f ? std::sqrt(determinant) : 1.0f;
            }
        };

        bool isSpace(const char c) { return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\n') || (c == '\f'); }

        bool isDigit(const char c) { return (c >= '0') && (c <= '9'); }

        class NumberScanner {
        public:
            explicit NumberScanner(const std::string_view text) : text{text} {}

            void skipSeparators() {
                while ((pos < text.size()) && (isSpace(text[pos]) || (text[pos] == ','))) {
                    ++pos;
                }
            }

            bool atEnd() {
                skipSeparators();
                return pos >= text.size();
            }

            char peekCommand() {
                skipSeparators();
                if (pos >= text.size()) {
                    return 0;
                }
                const auto c = text[pos];
                const auto isLetter = ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z'));
                if (!isLetter || (c == 'e') || (c == 'E')) {
                    return 0;
                }
                ++pos;
                return c;
            }

            bool readNumber(float &value) {
                skipSeparators();
                const auto first = pos;
                if ((pos < text.size()) && ((text[pos] == '+') || (text[pos] == '-'))) {
                    ++pos;
                }
                while ((pos < text.size()) && isDigit(text[pos])) {
                    ++pos;
                }
                if ((pos < text.size()) && (text[pos] == '.')) {
                    ++pos;
                    while ((pos < text.size()) && isDigit(text[pos])) {
                        ++pos;
                    }
                }
                if ((pos < text.size()) && ((text[pos] == 'e') || (text[pos] == 'E'))) {
                    const auto beforeExponent = pos;
                    ++pos;
                    if ((pos < text.size()) && ((text[pos] == '+') || (text[pos] == '-'))) {
                        ++pos;
                    }
                    if ((pos < text.size()) && isDigit(text[pos])) {
                        while ((pos < text.size()) && isDigit(text[pos])) {
                            ++pos;
                        }
                    } else {
                        pos = beforeExponent;
                    }
                }
                if (pos == first) {
                    return false;
                }
                const auto result = std::from_chars(text.data() + first, text.data() + pos, value);
                return result.ec == std::errc{};
            }

            bool readFlag(bool &flag) {
                skipSeparators();
                if ((pos >= text.size()) || ((text[pos] != '0') && (text[pos] != '1'))) {
                    return false;
                }
                flag = text[pos] == '1';
                ++pos;
                return true;
            }

        private:
            std::string_view text;
            std::size_t pos{0};
        };

        class SegmentsBuilder {
        public:
            SegmentsBuilder(
                std::vector<SVG::Segment> &segments,
                const float baseTolerance)
                : segments{segments},
                  baseTolerance{baseTolerance},
                  tolerance{baseTolerance} {}

            void beginElement(
                const Matrix2D &transform,
                const bool autoClose) {
                this->transform = transform;
                this->tolerance = baseTolerance / transform.scaleFactor();
                this->autoClose = autoClose;
                current = subpathStart = {};
                open = false;
                closed = false;
            }

            Point getCurrentPoint() const { return current; }

            bool hasCurves() const { return curves; }

            void moveTo(const Point &p) {
                endSubpath();
                current = subpathStart = p;
                open = true;
                closed = false;
            }

            void lineTo(const Point &p) {
                if (!open) {
                    moveTo(p);
                    return;
                }
                addSegment(current, p);
                current = p;
                closed = false;
            }

            void cubicTo(
                const Point &c1,
                const Point &c2,
                const Point &p) {
                if (!open) {
                    moveTo(current);
                }
                curves = true;
                flattenCubic(current, c1, c2, p, 0);
                current = p;
                closed = false;
            }

            void quadraticTo(
                const Point &c,
                const Point &p) {
                cubicTo(
                    {current.x + 2.0f / 3.0f * (c.x - current.x), current.y + 2.0f / 3.0f * (c.y - current.y)},
                    {p.x + 2.0f / 3.0f * (c.x - p.x), p.y + 2.0f / 3.0f * (c.y - p.y)},
                    p);
            }

            void arcTo(
                float rx,
                float ry,
                const float xAxisRotation,
                const bool largeArc,
                const bool sweep,
                const Point &to) {
                const auto from = current;
                rx = std::abs(rx);
                ry = std::abs(ry);
                if ((rx < 1e-9f) || (ry < 1e-9f)) {
                    lineTo(to);
                    return;
                }
                const auto phi = xAxisRotation * PI / 180.0f;
                const auto cosPhi = std::cos(phi);
                const auto sinPhi = std::sin(phi);
                const auto dx = (from.x - to.x) / 2.0f;
                const auto dy = (from.y - to.y) / 2.0f;
                const auto x1 = cosPhi * dx + sinPhi * dy;
                const auto y1 = -sinPhi * dx + cosPhi * dy;
                const auto lambda = (x1 * x1) / (rx * rx) + (y1 * y1) / (ry * ry);
                if (lambda > 1.0f) {
                    const auto correction = std::sqrt(lambda);
                    rx *= correction;
                    ry *= correction;
                }
                const auto denominator = rx * rx * y1 * y1 + ry * ry * x1 * x1;
                const auto numerator = rx * rx * ry * ry - denominator;
                auto factor = denominator > 0.0f ? std::sqrt(std::max(0.0f, numerator / denominator)) : 0.0f;
                if (largeArc == sweep) {
                    factor = -factor;
                }
                const auto cx1 = factor * rx * y1 / ry;
                const auto cy1 = -factor * ry * x1 / rx;
                const auto cx = cosPhi * cx1 - sinPhi * cy1 + (from.x + to.x) / 2.0f;
                const auto cy = sinPhi * cx1 + cosPhi * cy1 + (from.y + to.y) / 2.0f;

                const auto ux = (x1 - cx1) / rx;
                const auto uy = (y1 - cy1) / ry;
                const auto vx = (-x1 - cx1) / rx;
                const auto vy = (-y1 - cy1) / ry;
                const auto startAngle = angleBetween(1.0f, 0.0f, ux, uy);
                auto sweepAngle = angleBetween(ux, uy, vx, vy);
                if (!sweep && (sweepAngle > 0.0f)) {
                    sweepAngle -= TWO_PI;
                } else if (sweep && (sweepAngle < 0.0f)) {
                    sweepAngle += TWO_PI;
                }

                const auto steps = arcSteps(std::max(rx, ry), std::abs(sweepAngle));
                curves = true;
                for (auto step = 1u; step <= steps; ++step) {
                    const auto angle = startAngle + sweepAngle * static_cast<float>(step) / static_cast<float>(steps);
                    const auto cosAngle = std::cos(angle);
                    const auto sinAngle = std::sin(angle);
                    lineTo(
                        {cosPhi * rx * cosAngle - sinPhi * ry * sinAngle + cx,
                         sinPhi * rx * cosAngle + cosPhi * ry * sinAngle + cy});
                }
                current = to;
            }

            void ellipse(
                const Point &center,
                const float rx,
                const float ry) {
                if ((rx <= 0.0f) || (ry <= 0.0f)) {
                    return;
                }
                curves = true;
                const auto steps = arcSteps(std::max(rx, ry), TWO_PI);
                moveTo({center.x + rx, center.y});
                for (auto step = 1u; step < steps; ++step) {
                    const auto angle = TWO_PI * static_cast<float>(step) / static_cast<float>(steps);
                    lineTo({center.x + rx * std::cos(angle), center.y + ry * std::sin(angle)});
                }
                closeSubpath();
            }

            void closeSubpath() {
                if (open && !closed) {
                    addSegment(current, subpathStart);
                }
                current = subpathStart;
                closed = true;
            }

            void endSubpath() {
                if (open && !closed && autoClose) {
                    addSegment(current, subpathStart);
                }
                open = false;
                closed = false;
            }

        private:
            std::vector<SVG::Segment> &segments;
            Matrix2D transform{};
            const float baseTolerance;
            float tolerance;
            Point current{};
            Point subpathStart{};
            bool open{false};
            bool closed{false};
            bool autoClose{true};
            bool curves{false};

            void addSegment(
                const Point &from,
                const Point &to) const {
                const auto a = transform.transform(from);
                const auto b = transform.transform(to);
                const auto dx = b.x - a.x;
                const auto dy = b.y - a.y;
                if ((dx * dx + dy * dy) < MIN_SEGMENT_LENGTH2) {
                    return;
                }
                segments.push_back({a.x, a.y, b.x, b.y});
            }

            void flattenCubic(
                const Point &p0,
                const Point &p1,
                const Point &p2,
                const Point &p3,
                const int depth) {
                if (depth >= MAX_SUBDIVISIONS) {
                    addSegment(p0, p3);
                    return;
                }
                const auto d1x = p1.x - (p0.x + (p3.x - p0.x) / 3.0f);
                const auto d1y = p1.y - (p0.y + (p3.y - p0.y) / 3.0f);
                const auto d2x = p2.x - (p0.x + 2.0f * (p3.x - p0.x) / 3.0f);
                const auto d2y = p2.y - (p0.y + 2.0f * (p3.y - p0.y) / 3.0f);
                const auto error2 = std::max(d1x * d1x + d1y * d1y, d2x * d2x + d2y * d2y);
                if (error2 <= tolerance * tolerance) {
                    addSegment(p0, p3);
                    return;
                }
                const auto mid = [](const Point &a, const Point &b) {
                    return Point{(a.x + b.x) / 2.0f, (a.y + b.y) / 2.0f};
                };
                const auto p01 = mid(p0, p1);
                const auto p12 = mid(p1, p2);
                const auto p23 = mid(p2, p3);
                const auto p012 = mid(p01, p12);
                const auto p123 = mid(p12, p23);
                const auto middle = mid(p012, p123);
                flattenCubic(p0, p01, p012, middle, depth + 1);
                flattenCubic(middle, p123, p23, p3, depth + 1);
            }

            std::uint32_t arcSteps(
                const float radius,
                const float sweepAngle) const {
                if ((radius <= 0.0f) || (sweepAngle <= 0.0f)) {
                    return 1;
                }
                const auto ratio = std::clamp(1.0f - tolerance / radius, -1.0f, 1.0f);
                const auto maxAngle = std::max(2.0f * std::acos(ratio), 1e-3f);
                const auto steps = static_cast<std::uint32_t>(std::ceil(sweepAngle / maxAngle));
                return std::clamp(steps, 1u, MAX_ARC_SEGMENTS);
            }

            static float angleBetween(
                const float ux,
                const float uy,
                const float vx,
                const float vy) {
                const auto lengths = std::sqrt((ux * ux + uy * uy) * (vx * vx + vy * vy));
                if (lengths <= 0.0f) {
                    return 0.0f;
                }
                const auto cosAngle = std::clamp((ux * vx + uy * vy) / lengths, -1.0f, 1.0f);
                const auto angle = std::acos(cosAngle);
                return (ux * vy - uy * vx) < 0.0f ? -angle : angle;
            }
        };

        struct Attribute {
            std::string name;
            std::string value;
        };

        struct Tag {
            std::string name;
            std::vector<Attribute> attributes;
            bool closing{false};
            bool selfClosing{false};

            const std::string *find(const std::string_view attributeName) const {
                for (const auto &attribute : attributes) {
                    if (attribute.name == attributeName) {
                        return &attribute.value;
                    }
                }
                return nullptr;
            }
        };

        class TagScanner {
        public:
            explicit TagScanner(const std::string &document) : document{document} {}

            bool next(Tag &tag) {
                for (;;) {
                    pos = document.find('<', pos);
                    if (pos == std::string::npos) {
                        return false;
                    }
                    if (document.compare(pos, 4, "<!--") == 0) {
                        pos = document.find("-->", pos);
                        if (pos == std::string::npos) {
                            return false;
                        }
                        pos += 3;
                        continue;
                    }
                    if (((pos + 1) < document.size()) && ((document[pos + 1] == '?') || (document[pos + 1] == '!'))) {
                        pos = document.find('>', pos);
                        if (pos == std::string::npos) {
                            return false;
                        }
                        ++pos;
                        continue;
                    }
                    break;
                }
                ++pos;
                tag = Tag{};
                if ((pos < document.size()) && (document[pos] == '/')) {
                    tag.closing = true;
                    ++pos;
                }
                tag.name = stripNamespace(readToken());
                while (pos < document.size()) {
                    skipSpaces();
                    if (pos >= document.size()) {
                        break;
                    }
                    if (document[pos] == '>') {
                        ++pos;
                        break;
                    }
                    if (document[pos] == '/') {
                        tag.selfClosing = true;
                        ++pos;
                        continue;
                    }
                    auto name = readToken();
                    if (name.empty()) {
                        ++pos;
                        continue;
                    }
                    skipSpaces();
                    if ((pos >= document.size()) || (document[pos] != '=')) {
                        tag.attributes.push_back({std::move(name), {}});
                        continue;
                    }
                    ++pos;
                    skipSpaces();
                    tag.attributes.push_back({std::move(name), readValue()});
                }
                return !tag.name.empty();
            }

        private:
            const std::string &document;
            std::size_t pos{0};

            static std::string stripNamespace(std::string name) {
                const auto colon = name.find(':');
                return colon == std::string::npos ? name : name.substr(colon + 1);
            }

            void skipSpaces() {
                while ((pos < document.size()) && isSpace(document[pos])) {
                    ++pos;
                }
            }

            std::string readToken() {
                const auto first = pos;
                while (pos < document.size()) {
                    const auto c = document[pos];
                    if (isSpace(c) || (c == '=') || (c == '>') || (c == '/')) {
                        break;
                    }
                    ++pos;
                }
                return document.substr(first, pos - first);
            }

            std::string readValue() {
                if (pos >= document.size()) {
                    return {};
                }
                const auto quote = document[pos];
                if ((quote != '"') && (quote != '\'')) {
                    return readToken();
                }
                ++pos;
                const auto first = pos;
                pos = document.find(quote, pos);
                if (pos == std::string::npos) {
                    pos = document.size();
                    return document.substr(first);
                }
                auto value = document.substr(first, pos - first);
                ++pos;
                return value;
            }
        };

        std::vector<float> readNumbers(const std::string_view text) {
            auto scanner = NumberScanner{text};
            auto values = std::vector<float>{};
            auto value = 0.0f;
            while (scanner.readNumber(value)) {
                values.push_back(value);
            }
            return values;
        }

        float readLength(
            const std::string_view text,
            const float fallback = 0.0f) {
            auto scanner = NumberScanner{text};
            auto value = 0.0f;
            return scanner.readNumber(value) ? value : fallback;
        }

        std::string styleProperty(
            const std::string &style,
            const std::string_view name) {
            auto pos = std::size_t{0};
            while ((pos = style.find(name, pos)) != std::string::npos) {
                const auto before = pos == 0 ? ';' : style[pos - 1];
                auto after = pos + name.size();
                while ((after < style.size()) && isSpace(style[after])) {
                    ++after;
                }
                if (((before == ';') || isSpace(before)) && (after < style.size()) && (style[after] == ':')) {
                    ++after;
                    while ((after < style.size()) && isSpace(style[after])) {
                        ++after;
                    }
                    auto end = style.find(';', after);
                    if (end == std::string::npos) {
                        end = style.size();
                    }
                    while ((end > after) && isSpace(style[end - 1])) {
                        --end;
                    }
                    return style.substr(after, end - after);
                }
                pos += name.size();
            }
            return {};
        }

        std::string_view geometry(
            const Tag &tag,
            const std::string_view name) {
            const auto *value = tag.find(name);
            return value ? std::string_view{*value} : std::string_view{};
        }

        std::string paintProperty(
            const Tag &tag,
            const std::string_view name) {
            if (const auto *style = tag.find("style")) {
                if (auto value = styleProperty(*style, name); !value.empty()) {
                    return value;
                }
            }
            if (const auto *value = tag.find(name)) {
                return *value;
            }
            return {};
        }

        Matrix2D buildTransform(
            const std::string_view name,
            const std::vector<float> &values) {
            if (values.empty()) {
                return {};
            }
            if ((name == "matrix") && (values.size() >= 6)) {
                return {values[0], values[1], values[2], values[3], values[4], values[5]};
            }
            if (name == "translate") {
                return {1.0f, 0.0f, 0.0f, 1.0f, values[0], values.size() > 1 ? values[1] : 0.0f};
            }
            if (name == "scale") {
                return {values[0], 0.0f, 0.0f, values.size() > 1 ? values[1] : values[0], 0.0f, 0.0f};
            }
            if (name == "rotate") {
                const auto angle = values[0] * PI / 180.0f;
                const auto cosAngle = std::cos(angle);
                const auto sinAngle = std::sin(angle);
                const auto rotation = Matrix2D{cosAngle, sinAngle, -sinAngle, cosAngle, 0.0f, 0.0f};
                if (values.size() >= 3) {
                    return Matrix2D{1.0f, 0.0f, 0.0f, 1.0f, values[1], values[2]}.combine(rotation).combine(
                        {1.0f, 0.0f, 0.0f, 1.0f, -values[1], -values[2]});
                }
                return rotation;
            }
            if (name == "skewX") {
                return {1.0f, 0.0f, std::tan(values[0] * PI / 180.0f), 1.0f, 0.0f, 0.0f};
            }
            if (name == "skewY") {
                return {1.0f, std::tan(values[0] * PI / 180.0f), 0.0f, 1.0f, 0.0f, 0.0f};
            }
            return {};
        }

        Matrix2D parseTransform(const std::string &text) {
            auto result = Matrix2D{};
            auto pos = std::size_t{0};
            while (pos < text.size()) {
                while ((pos < text.size()) && (isSpace(text[pos]) || (text[pos] == ','))) {
                    ++pos;
                }
                const auto nameFirst = pos;
                while ((pos < text.size()) && !isSpace(text[pos]) && (text[pos] != '(')) {
                    ++pos;
                }
                const auto name = std::string_view{text}.substr(nameFirst, pos - nameFirst);
                while ((pos < text.size()) && (text[pos] != '(')) {
                    ++pos;
                }
                if (pos >= text.size()) {
                    break;
                }
                const auto argumentsFirst = pos + 1;
                const auto argumentsLast = text.find(')', argumentsFirst);
                if (argumentsLast == std::string::npos) {
                    break;
                }
                result = result.combine(buildTransform(
                    name,
                    readNumbers(std::string_view{text}.substr(argumentsFirst, argumentsLast - argumentsFirst))));
                pos = argumentsLast + 1;
            }
            return result;
        }

        void parsePathData(
            const std::string &data,
            SegmentsBuilder &builder) {
            auto scanner = NumberScanner{data};
            auto arguments = std::array<float, 7>{};
            auto lastControl = Point{};
            auto command = char{0};
            auto previousCommand = char{0};

            const auto read = [&](const int count) {
                for (auto i = 0; i < count; ++i) {
                    if (!scanner.readNumber(arguments[i])) {
                        return false;
                    }
                }
                return true;
            };

            while (!scanner.atEnd()) {
                if (const auto letter = scanner.peekCommand(); letter != 0) {
                    command = letter;
                } else if (command == 0) {
                    break;
                } else if (command == 'M') {
                    command = 'L';
                } else if (command == 'm') {
                    command = 'l';
                } else if ((command == 'Z') || (command == 'z')) {
                    break;
                }

                const auto relative = (command >= 'a') && (command <= 'z');
                const auto uppercase = static_cast<char>(relative ? command - ('a' - 'A') : command);
                const auto origin = builder.getCurrentPoint();
                const auto offsetX = relative ? origin.x : 0.0f;
                const auto offsetY = relative ? origin.y : 0.0f;
                auto point = Point{};

                switch (uppercase) {
                case 'M':
                    if (!read(2)) {
                        return;
                    }
                    builder.moveTo({offsetX + arguments[0], offsetY + arguments[1]});
                    break;
                case 'L':
                    if (!read(2)) {
                        return;
                    }
                    builder.lineTo({offsetX + arguments[0], offsetY + arguments[1]});
                    break;
                case 'H':
                    if (!read(1)) {
                        return;
                    }
                    builder.lineTo({offsetX + arguments[0], origin.y});
                    break;
                case 'V':
                    if (!read(1)) {
                        return;
                    }
                    builder.lineTo({origin.x, offsetY + arguments[0]});
                    break;
                case 'C':
                    if (!read(6)) {
                        return;
                    }
                    lastControl = {offsetX + arguments[2], offsetY + arguments[3]};
                    point = {offsetX + arguments[4], offsetY + arguments[5]};
                    builder.cubicTo({offsetX + arguments[0], offsetY + arguments[1]}, lastControl, point);
                    break;
                case 'S': {
                    if (!read(4)) {
                        return;
                    }
                    const auto smooth = (previousCommand == 'C') || (previousCommand == 'S');
                    const auto first = smooth ? Point{2.0f * origin.x - lastControl.x, 2.0f * origin.y - lastControl.y}
                                              : origin;
                    lastControl = {offsetX + arguments[0], offsetY + arguments[1]};
                    point = {offsetX + arguments[2], offsetY + arguments[3]};
                    builder.cubicTo(first, lastControl, point);
                    break;
                }
                case 'Q':
                    if (!read(4)) {
                        return;
                    }
                    lastControl = {offsetX + arguments[0], offsetY + arguments[1]};
                    builder.quadraticTo(lastControl, {offsetX + arguments[2], offsetY + arguments[3]});
                    break;
                case 'T': {
                    if (!read(2)) {
                        return;
                    }
                    const auto smooth = (previousCommand == 'Q') || (previousCommand == 'T');
                    lastControl = smooth ? Point{2.0f * origin.x - lastControl.x, 2.0f * origin.y - lastControl.y}
                                         : origin;
                    builder.quadraticTo(lastControl, {offsetX + arguments[0], offsetY + arguments[1]});
                    break;
                }
                case 'A': {
                    auto largeArc = false;
                    auto sweep = false;
                    if (!read(3)) {
                        return;
                    }
                    if (!scanner.readFlag(largeArc) || !scanner.readFlag(sweep)) {
                        return;
                    }
                    if (!scanner.readNumber(arguments[5]) || !scanner.readNumber(arguments[6])) {
                        return;
                    }
                    builder.arcTo(
                        arguments[0],
                        arguments[1],
                        arguments[2],
                        largeArc,
                        sweep,
                        {offsetX + arguments[5], offsetY + arguments[6]});
                    break;
                }
                case 'Z':
                    builder.closeSubpath();
                    break;
                default:
                    return;
                }
                previousCommand = uppercase;
            }
        }

        void parseRect(
            const Tag &tag,
            SegmentsBuilder &builder) {
            const auto x = readLength(geometry(tag, "x"));
            const auto y = readLength(geometry(tag, "y"));
            const auto width = readLength(geometry(tag, "width"));
            const auto height = readLength(geometry(tag, "height"));
            if ((width <= 0.0f) || (height <= 0.0f)) {
                return;
            }

            auto rx = tag.find("rx") ? readLength(geometry(tag, "rx")) : -1.0f;
            auto ry = tag.find("ry") ? readLength(geometry(tag, "ry")) : -1.0f;
            if ((rx < 0.0f) && (ry < 0.0f)) {
                rx = ry = 0.0f;
            } else if (rx < 0.0f) {
                rx = ry;
            } else if (ry < 0.0f) {
                ry = rx;
            }
            rx = std::min(rx, width / 2.0f);
            ry = std::min(ry, height / 2.0f);

            if ((rx <= 0.0f) || (ry <= 0.0f)) {
                builder.moveTo({x, y});
                builder.lineTo({x + width, y});
                builder.lineTo({x + width, y + height});
                builder.lineTo({x, y + height});
                builder.closeSubpath();
                return;
            }
            builder.moveTo({x + rx, y});
            builder.lineTo({x + width - rx, y});
            builder.arcTo(rx, ry, 0.0f, false, true, {x + width, y + ry});
            builder.lineTo({x + width, y + height - ry});
            builder.arcTo(rx, ry, 0.0f, false, true, {x + width - rx, y + height});
            builder.lineTo({x + rx, y + height});
            builder.arcTo(rx, ry, 0.0f, false, true, {x, y + height - ry});
            builder.lineTo({x, y + ry});
            builder.arcTo(rx, ry, 0.0f, false, true, {x + rx, y});
            builder.closeSubpath();
        }

        void parsePoints(
            const Tag &tag,
            const bool close,
            SegmentsBuilder &builder) {
            const auto *points = tag.find("points");
            if (points == nullptr) {
                return;
            }
            const auto values = readNumbers(*points);
            if (values.size() < 4) {
                return;
            }
            builder.moveTo({values[0], values[1]});
            for (auto i = std::size_t{2}; (i + 1) < values.size(); i += 2) {
                builder.lineTo({values[i], values[i + 1]});
            }
            if (close) {
                builder.closeSubpath();
            }
        }

        bool isDefinition(const std::string &name) {
            return (name == "defs") || (name == "clipPath") || (name == "mask") || (name == "symbol") ||
                   (name == "marker") || (name == "pattern") || (name == "title") || (name == "desc") ||
                   (name == "style") || (name == "metadata");
        }

        struct PaintColor {
            Color color{0.0f, 0.0f, 0.0f, 1.0f};
            bool currentColor{true};
        };

        PaintColor parsePaintColor(const std::string &value) {
            if (value == "currentColor") {
                return {};
            }
            if (value == "transparent") {
                return {Color{0, 0, 0, 0}, false};
            }
            if (value.starts_with('#')) {
                const auto count = value.size() - 1;
                if (count == 3 || count == 4 || count == 6 || count == 8) {
                    auto channels = std::array<float, 4>{0.0f, 0.0f, 0.0f, 1.0f};
                    const auto shortForm = count <= 4;
                    for (std::size_t i = 0; i < (count == 4 || count == 8 ? 4u : 3u); ++i) {
                        const auto begin = 1 + i * (shortForm ? 1 : 2);
                        unsigned int number{};
                        const auto end = begin + (shortForm ? 1 : 2);
                        const auto parsed = std::from_chars(value.data() + begin, value.data() + end, number, 16);
                        if (parsed.ec != std::errc{} || parsed.ptr != value.data() + end) {
                            return {};
                        }
                        channels[i] = static_cast<float>(number) / (shortForm ? 15.0f : 255.0f);
                    }
                    return {Color{channels[0], channels[1], channels[2], channels[3]}, false};
                }
            }
            if (value.starts_with("rgb(") || value.starts_with("rgba(")) {
                auto channels = std::array<float, 4>{0.0f, 0.0f, 0.0f, 1.0f};
                auto position = value.find('(') + 1;
                std::size_t count = 0;
                while (count < channels.size()) {
                    while (position < value.size() &&
                           (isSpace(value[position]) || value[position] == ',' || value[position] == '/')) {
                        ++position;
                    }
                    if (position >= value.size() || value[position] == ')') {
                        break;
                    }
                    float component{};
                    const auto parsed = std::from_chars(
                        value.data() + position,
                        value.data() + value.size(),
                        component);
                    if (parsed.ec != std::errc{} || parsed.ptr == value.data() + position) {
                        return {};
                    }
                    position = static_cast<std::size_t>(parsed.ptr - value.data());
                    const auto percent = position < value.size() && value[position] == '%';
                    if (percent) {
                        ++position;
                    }
                    channels[count] = std::clamp(
                        component / (percent     ? 100.0f
                                     : count < 3 ? 255.0f
                                                 : 1.0f),
                        0.0f,
                        1.0f);
                    ++count;
                }
                if (count >= 3) {
                    return {Color{channels[0], channels[1], channels[2], channels[3]}, false};
                }
            }
            static const std::map<std::string, Color> named{
                {"black", {0.0f, 0.0f, 0.0f, 1.0f}},
                {"white", {1.0f, 1.0f, 1.0f, 1.0f}},
                {"red", {1.0f, 0.0f, 0.0f, 1.0f}},
                {"green", {0.0f, 0.5f, 0.0f, 1.0f}},
                {"blue", {0.0f, 0.0f, 1.0f, 1.0f}},
                {"orange", {1.0f, 0.647059f, 0.0f, 1.0f}},
                {"yellow", {1.0f, 1.0f, 0.0f, 1.0f}},
                {"gray", {0.5f, 0.5f, 0.5f, 1.0f}}};
            if (const auto it = named.find(value); it != named.end()) {
                return {it->second, false};
            }
            return {};
        }

        struct ElementPaint {
            std::size_t start{}, count{};
            PaintColor paint;
            SVGFillRule fillRule{SVGFillRule::NON_ZERO};
            float strokeWidth{0.0f};
        };

        struct ElementState {
            Matrix2D transform{};
            PaintColor fill, stroke;
            float opacity{1.0f}, fillOpacity{1.0f}, strokeOpacity{1.0f};
            bool hasFill{true};
            bool hasStroke{false};
            float strokeWidth{1.0f};
            SVGFillRule fillRule{SVGFillRule::NON_ZERO};
        };

        void applyPaint(
            ElementState &state,
            const Tag &tag) {
            if (const auto fill = paintProperty(tag, "fill"); !fill.empty()) {
                state.hasFill = fill != "none";
                if (state.hasFill) {
                    state.fill = parsePaintColor(fill);
                }
            }
            if (const auto stroke = paintProperty(tag, "stroke"); !stroke.empty()) {
                state.hasStroke = stroke != "none";
                if (state.hasStroke) {
                    state.stroke = parsePaintColor(stroke);
                }
            }
            if (const auto opacity = paintProperty(tag, "opacity"); !opacity.empty()) {
                state.opacity *= std::clamp(readLength(opacity, 1.0f), 0.0f, 1.0f);
            }
            if (const auto opacity = paintProperty(tag, "fill-opacity"); !opacity.empty()) {
                state.fillOpacity = std::clamp(readLength(opacity, 1.0f), 0.0f, 1.0f);
            }
            if (const auto opacity = paintProperty(tag, "stroke-opacity"); !opacity.empty()) {
                state.strokeOpacity = std::clamp(readLength(opacity, 1.0f), 0.0f, 1.0f);
            }
            if (const auto width = paintProperty(tag, "stroke-width"); !width.empty()) {
                state.strokeWidth = readLength(width, state.strokeWidth);
            }
            if (const auto rule = paintProperty(tag, "fill-rule"); !rule.empty()) {
                state.fillRule = rule == "evenodd" ? SVGFillRule::EVEN_ODD : SVGFillRule::NON_ZERO;
            }
        }

        struct ParseResult {
            std::vector<SVG::Segment> segments;
            std::vector<ElementPaint> paints;
            SVGFillRule fillRule{SVGFillRule::NON_ZERO};
            float strokeWidth{0.0f};
            float aspectRatio{1.0f};
        };

        struct Geometry {
            std::vector<SVG::Segment> segments;
            std::vector<ElementPaint> paints;
            SVGFillRule fillRule{SVGFillRule::NON_ZERO};
            bool filled{false};
            bool stroked{false};
            bool curved{false};
            float strokeWidth{0.0f};
        };

        struct Box {
            float x{0.0f}, y{0.0f}, width{0.0f}, height{0.0f};

            bool isValid() const { return (width > 0.0f) && (height > 0.0f); }
            float size() const { return std::max(width, height); }
        };

        Geometry collectGeometry(
            const std::string &document,
            const float baseTolerance) {
            auto result = Geometry{};
            auto builder = SegmentsBuilder{result.segments, baseTolerance};
            auto stack = std::vector{ElementState{}};
            auto definitionDepth = -1;
            auto tag = Tag{};

            auto scanner = TagScanner{document};
            while (scanner.next(tag)) {
                if (tag.closing) {
                    if (stack.size() > 1) {
                        stack.pop_back();
                    }
                    if ((definitionDepth >= 0) && (static_cast<int>(stack.size()) <= definitionDepth)) {
                        definitionDepth = -1;
                    }
                    continue;
                }
                auto state = stack.back();
                if (const auto *transform = tag.find("transform")) {
                    state.transform = state.transform.combine(parseTransform(*transform));
                }
                applyPaint(state, tag);

                if (definitionDepth < 0) {
                    if (isDefinition(tag.name)) {
                        if (!tag.selfClosing) {
                            definitionDepth = static_cast<int>(stack.size());
                        }
                    } else {
                        const auto filled = (tag.name != "line") && state.hasFill &&
                                            static_cast<float>(state.fill.color.a) * state.opacity * state.fillOpacity >
                                                0.0f;
                        const auto stroked = state.hasStroke && static_cast<float>(state.stroke.color.a) *
                                                                        state.opacity * state.strokeOpacity >
                                                                    0.0f;
                        if (filled || stroked) {
                            builder.beginElement(state.transform, filled);
                            const auto before = result.segments.size();
                            if (tag.name == "path") {
                                if (const auto *data = tag.find("d")) {
                                    parsePathData(*data, builder);
                                }
                            } else if (tag.name == "rect") {
                                parseRect(tag, builder);
                            } else if (tag.name == "circle") {
                                const auto radius = readLength(geometry(tag, "r"));
                                builder.ellipse(
                                    {readLength(geometry(tag, "cx")), readLength(geometry(tag, "cy"))},
                                    radius,
                                    radius);
                            } else if (tag.name == "ellipse") {
                                builder.ellipse(
                                    {readLength(geometry(tag, "cx")), readLength(geometry(tag, "cy"))},
                                    readLength(geometry(tag, "rx")),
                                    readLength(geometry(tag, "ry")));
                            } else if (tag.name == "line") {
                                builder.moveTo({readLength(geometry(tag, "x1")), readLength(geometry(tag, "y1"))});
                                builder.lineTo({readLength(geometry(tag, "x2")), readLength(geometry(tag, "y2"))});
                            } else if ((tag.name == "polygon") || (tag.name == "polyline")) {
                                parsePoints(tag, tag.name == "polygon", builder);
                            }
                            builder.endSubpath();
                            if (result.segments.size() > before) {
                                const auto count = result.segments.size() - before;
                                if (filled) {
                                    auto paint = state.fill;
                                    paint.color.a *= state.opacity * state.fillOpacity;
                                    result.paints.push_back({before, count, paint, state.fillRule, 0.0f});
                                }
                                if (stroked) {
                                    auto paint = state.stroke;
                                    paint.color.a *= state.opacity * state.strokeOpacity;
                                    result.paints.push_back({before, count, paint, state.fillRule, state.strokeWidth});
                                }
                                if (filled) {
                                    result.filled = true;
                                    result.fillRule = state.fillRule;
                                } else {
                                    result.stroked = true;
                                    result.strokeWidth = std::max(result.strokeWidth, state.strokeWidth);
                                }
                            }
                        }
                    }
                }
                if (!tag.selfClosing) {
                    stack.push_back(state);
                }
            }
            result.curved = builder.hasCurves();
            return result;
        }

        Box boundingBox(const std::vector<SVG::Segment> &segments) {
            auto minX = std::numeric_limits<float>::max();
            auto minY = std::numeric_limits<float>::max();
            auto maxX = std::numeric_limits<float>::lowest();
            auto maxY = std::numeric_limits<float>::lowest();
            for (const auto &segment : segments) {
                minX = std::min(minX, std::min(segment.x0, segment.x1));
                minY = std::min(minY, std::min(segment.y0, segment.y1));
                maxX = std::max(maxX, std::max(segment.x0, segment.x1));
                maxY = std::max(maxY, std::max(segment.y0, segment.y1));
            }
            return {minX, minY, maxX - minX, maxY - minY};
        }

        Box growToContentBox(
            const Box &bounds,
            const float outline) {
            const auto margin = outline + CONTENT_MARGIN *
                                              std::max(bounds.width + 2.0f * outline, bounds.height + 2.0f * outline);
            return {bounds.x - margin, bounds.y - margin, bounds.width + 2.0f * margin, bounds.height + 2.0f * margin};
        }

        Box readDocumentBox(const std::string &document) {
            auto tag = Tag{};
            auto scanner = TagScanner{document};
            while (scanner.next(tag)) {
                if (tag.closing || (tag.name != "svg")) {
                    continue;
                }
                if (const auto *viewBox = tag.find("viewBox")) {
                    if (const auto values = readNumbers(*viewBox); values.size() >= 4) {
                        if ((values[2] > 0.0f) && (values[3] > 0.0f)) {
                            return {values[0], values[1], values[2], values[3]};
                        }
                    }
                }
                return {
                    0.0f,
                    0.0f,
                    tag.find("width") ? readLength(*tag.find("width")) : 0.0f,
                    tag.find("height") ? readLength(*tag.find("height")) : 0.0f};
            }
            return {};
        }

        ParseResult parseDocument(
            const std::string &document,
            const SVGBounds bounds,
            const float strokeWidthOverride,
            const float tolerance) {
            auto result = ParseResult{};

            const auto documentBox = readDocumentBox(document);
            auto geometry = collectGeometry(document, tolerance * std::max(documentBox.size(), 1.0f));
            if (geometry.segments.empty()) {
                return result;
            }

            auto shapeBox = boundingBox(geometry.segments);
            const auto stroked = geometry.stroked && !geometry.filled;
            auto strokeWidth = geometry.strokeWidth;
            if (stroked && (strokeWidthOverride > 0.0f)) {
                const auto documentSize = documentBox.isValid() ? documentBox.size() : shapeBox.size();
                strokeWidth = std::clamp(strokeWidthOverride, SVG::MIN_STROKE_WIDTH, SVG::MAX_STROKE_WIDTH) *
                              documentSize / SVG::STROKE_WIDTH_GRID;
            }

            auto box = documentBox;
            if ((bounds == SVGBounds::CONTENT) || !documentBox.isValid()) {
                const auto outline = stroked ? strokeWidth / 2.0f : 0.0f;
                box = growToContentBox(shapeBox, outline);
                if (geometry.curved && (box.size() < (1.0f - CONTENT_MARGIN) * std::max(documentBox.size(), 1.0f))) {
                    geometry = collectGeometry(document, tolerance * box.size());
                    shapeBox = boundingBox(geometry.segments);
                    box = growToContentBox(shapeBox, outline);
                }
            }
            if (!box.isValid()) {
                return result;
            }

            result.segments = std::move(geometry.segments);
            for (auto &segment : result.segments) {
                segment.x0 = (segment.x0 - box.x) / box.width;
                segment.x1 = (segment.x1 - box.x) / box.width;
                segment.y0 = (segment.y0 - box.y) / box.height;
                segment.y1 = (segment.y1 - box.y) / box.height;
            }
            result.paints = std::move(geometry.paints);
            for (auto &paint : result.paints) {
                if (paint.strokeWidth <= 0.0f) {
                    continue;
                }
                if (strokeWidthOverride > 0.0f) {
                    const auto documentSize = documentBox.isValid() ? documentBox.size() : shapeBox.size();
                    paint.strokeWidth = std::clamp(strokeWidthOverride, SVG::MIN_STROKE_WIDTH, SVG::MAX_STROKE_WIDTH) *
                                        documentSize / SVG::STROKE_WIDTH_GRID;
                }
                paint.strokeWidth *= 2.0f / (box.width + box.height);
            }
            result.fillRule = geometry.fillRule;
            result.aspectRatio = box.width / box.height;
            result.strokeWidth = stroked ? 2.0f * strokeWidth / (box.width + box.height) : 0.0f;
            return result;
        }
    }

    SVG::SVG(
        const std::string &document,
        const SVGBounds bounds,
        const float strokeWidthOverride,
        const float tolerance) {
        auto result = parseDocument(document, bounds, strokeWidthOverride, std::max(tolerance, 1e-5f));
        segments = std::move(result.segments);
        fillRule = result.fillRule;
        strokeWidth = result.strokeWidth;
        aspectRatio = result.aspectRatio;
        for (const auto &paint : result.paints) {
            auto shape = std::shared_ptr<SVG>{new SVG{}};
            shape->segments.assign(segments.begin() + paint.start, segments.begin() + paint.start + paint.count);
            shape->fillRule = paint.fillRule;
            shape->strokeWidth = paint.strokeWidth;
            shape->aspectRatio = aspectRatio;
            paints.push_back({std::move(shape), paint.paint.color, paint.paint.currentColor});
        }
    }

    SVG SVG::load(
        const std::string &uri,
        const SVGBounds bounds,
        const float strokeWidth,
        const float tolerance) {
        std::ifstream file{std::filesystem::u8path(uri), std::ios::binary};
        if (!file) {
            throw std::runtime_error("Cannot open SVG document " + uri);
        }
        file.exceptions(std::ios::badbit);
        const std::string document{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
        return SVG{document, bounds, strokeWidth, tolerance};
    }

    bool containsSVGPoint(
        const SVG &shape,
        float x,
        float y) {
        int winding = 0;
        const float radius = shape.getStrokeWidth() * 0.5f;
        for (const auto &edge : shape.getSegments()) {
            if (radius > 0.0f) {
                const float dx = edge.x1 - edge.x0;
                const float dy = edge.y1 - edge.y0;
                const float lengthSquared = dx * dx + dy * dy;
                const float t = lengthSquared > 0.0f
                                    ? std::clamp(((x - edge.x0) * dx + (y - edge.y0) * dy) / lengthSquared, 0.0f, 1.0f)
                                    : 0.0f;
                const float offsetX = x - edge.x0 - t * dx;
                const float offsetY = y - edge.y0 - t * dy;
                if (offsetX * offsetX + offsetY * offsetY <= radius * radius) {
                    return true;
                }
                continue;
            }
            const bool rising = edge.y0 <= y && y < edge.y1;
            const bool falling = edge.y1 <= y && y < edge.y0;
            if ((rising || falling) && x < edge.x0 + (y - edge.y0) * (edge.x1 - edge.x0) / (edge.y1 - edge.y0)) {
                winding += rising ? 1 : -1;
            }
        }
        return shape.getFillRule() == SVGFillRule::EVEN_ODD ? winding % 2 != 0 : winding != 0;
    }
}

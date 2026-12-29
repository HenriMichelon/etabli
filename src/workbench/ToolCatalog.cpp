module etabli.workbench.tool_catalog;

import std;
import etabli.json;

namespace etabli::workbench {
    namespace {
        std::string readField(
            const JsonValue &entry,
            const std::string &key) {
            const auto field = entry[key];
            auto value = field.getString();
            if (!field.isString() || value.empty() || value.contains('\0')) {
                throw std::runtime_error(std::format("Field '{}' must be a non-empty string", key));
            }
            return value;
        }

        std::string readFileName(
            const JsonValue &entry,
            const std::string &key) {
            auto value = readField(entry, key);
            if (value == "." || value == ".." || value.find_first_of("/\\:") != std::string::npos) {
                throw std::runtime_error(std::format("Field '{}' must be a file name", key));
            }
            return value;
        }

        DesktopEntry readEntry(const JsonValue &value) {
            if (!value.isObject()) {
                throw std::runtime_error("Expected an object");
            }
            const auto type = readField(value, "type");
            if (type != "tool" && type != "category") {
                throw std::runtime_error(std::format("Unknown entry type '{}'", type));
            }
            DesktopEntry entry{
                .kind = type == "tool" ? DesktopEntryKind::TOOL : DesktopEntryKind::CATEGORY,
                .id = readField(value, "id"),
                .label = readField(value, "label"),
                .icon = readFileName(value, "icon"),
            };
            if (entry.kind == DesktopEntryKind::TOOL) {
                entry.executable = readFileName(value, "executable");
                if (value.contains("category")) {
                    entry.category = readField(value, "category");
                }
            }
            return entry;
        }
    }

    ToolCatalog::ToolCatalog(const std::filesystem::path &path) {
        try {
            std::ifstream stream{path};
            if (!stream) {
                throw std::runtime_error("Cannot open file");
            }

            const auto document = JsonDocument::parse(stream);
            const auto root = document.getRoot();
            if (!root.isArray()) {
                throw std::runtime_error("Expected an array of desktop entries");
            }
            entries.reserve(root.getSize());
            std::set<std::string> ids;
            for (std::size_t index = 0; index < root.getSize(); ++index) {
                try {
                    auto entry = readEntry(root[index]);
                    if (!ids.insert(entry.id).second) {
                        throw std::runtime_error(std::format("Duplicate id '{}'", entry.id));
                    }
                    entries.push_back(std::move(entry));
                } catch (const std::runtime_error &error) {
                    throw std::runtime_error(std::format("Entry {}: {}", index + 1, error.what()));
                }
            }
            for (const auto &entry : entries) {
                if (!entry.category.empty() && !find(DesktopEntryKind::CATEGORY, entry.category)) {
                    throw std::runtime_error(
                        std::format("Tool '{}' references unknown category '{}'", entry.id, entry.category));
                }
            }
        } catch (const std::runtime_error &error) {
            throw std::runtime_error(std::format("Workbench catalog '{}': {}", path.string(), error.what()));
        }
    }

    const DesktopEntry *ToolCatalog::find(
        DesktopEntryKind kind,
        std::string_view id) const {
        const auto entry = std::ranges::find_if(entries, [kind, id](const DesktopEntry &item) {
            return item.kind == kind && item.id == id;
        });
        return entry == entries.end() ? nullptr : &*entry;
    }
}

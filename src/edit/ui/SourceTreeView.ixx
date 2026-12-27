export module etabli.edit.ui.source_tree_view;

import std;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.tree_view;
import etabli.window_event;
export import etabli.edit.preferences;

export namespace etabli::edit {

    struct SymbolCategoryStyle {
        SymbolCategory category;
        const char *label;
        const char *colorKey;
    };

    inline constexpr std::array SYMBOL_CATEGORY_STYLES{
        SymbolCategoryStyle{SymbolCategory::NAMESPACE, "symbols_namespaces", "namespace"},
        SymbolCategoryStyle{SymbolCategory::TYPE, "symbols_types", "type"},
        SymbolCategoryStyle{SymbolCategory::FUNCTION, "symbols_functions", "function"},
        SymbolCategoryStyle{SymbolCategory::VARIABLE, "symbols_variables", "variable"},
        SymbolCategoryStyle{SymbolCategory::CONSTANT, "symbols_constants", "constant"},
        SymbolCategoryStyle{SymbolCategory::VALUE, "symbols_values", "value"},
        SymbolCategoryStyle{SymbolCategory::EVENT, "symbols_events", "event"},
    };

    class SourceTreeView : public ui::TreeView {
    public:
        SourceTreeView(
            const Theme &theme,
            const Preferences &preferences);

        void eventAttach() override;

        const auto &getPath() const { return path; }

        void setSymbols(
            const std::filesystem::path &path,
            const std::vector<DocumentSymbol> &symbols);

        Color getCategoryColor(const SymbolCategoryStyle &style) const;

        bool showsCategory(SymbolCategory category) const;

        void toggleCategory(SymbolCategory category);

        bool showsDetails() const { return settings.displayDetails; }

        void setDisplayDetails(bool display);

        SymbolSort getSortOrder() const { return settings.sortOrder; }

        void setSortOrder(SymbolSort sort);

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

    private:
        struct SymbolRow {
            SymbolCategory category;
            std::size_t line;
            std::size_t utf16Column;
        };

        const Theme &theme;
        const Preferences &preferences;
        std::filesystem::path path;
        std::vector<DocumentSymbol> documentSymbols;
        SourceTreeSettings settings;

        void updateSettings(const SourceTreeSettings &updated);

        void saveSettings(const SourceTreeSettings &updated);

        static SymbolCategory categoryOf(SymbolKind kind);

        void rebuild();

        void applyCategoryFilter();

        void addSymbols(
            const std::vector<DocumentSymbol> &symbols,
            const std::shared_ptr<Item> &parent = {});
    };

}

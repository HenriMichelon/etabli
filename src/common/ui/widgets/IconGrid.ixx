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

export module etabli.ui.icon_grid;

import std;
import etabli.resources.image;
import etabli.types;
import etabli.ui.selection;
import etabli.ui.desktop_icon;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.tooltip;
import etabli.window_event;

export namespace etabli::ui {
    struct IconGridItem {
        std::string label;
        std::string iconPath;
        std::any userData;
        bool opensOnClick{};
        std::shared_ptr<const Image> iconImage{};
        std::string tooltipText{};
        std::function<std::shared_ptr<const Image>()> loadImage{};
    };

    struct IconGridStyle {
        float itemWidth{};
        float itemHeight{};
        float itemPadding{};
        std::string itemResource;
        float glyphWidth{};
        float glyphHeight{};
    };

    class IconGrid final : public Panel {
    public:
        static constexpr int32 NO_ITEM{-1};

        IconGrid(
            IconGridStyle style,
            std::shared_ptr<VScrollBar> scrollBar);
        void setItems(
            std::vector<IconGridItem> items,
            int32 selection = NO_ITEM);
        void refreshVisibleImages();
        void setTooltipManager(
            TooltipManager &manager,
            bool anchorToPointer = false);
        void setZoom(float factor);
        void setReferencePixelWidth(float width);
        void setHandCursorEnabled(bool enabled);
        void setContentHitTesting(bool enabled) { contentHitTesting = enabled; }
        void setAreaSelectionResource(std::string resource) { areaSelectionResource = std::move(resource); }
        void setMultiSelectionEnabled(bool enabled) { multiSelectionEnabled = enabled; }
        void setClearSelectionOnClick(bool enabled) {
            clearSelectionOnClick = enabled;
            clicked = NO_ITEM;
        }
        const std::set<int32> &getSelectedIndices() const { return selectionState.indices; }
        void setSelectedIndices(std::set<int32> indices);
        int32 getSelectedIndex() const { return selected; }
        int32 getItemCount() const { return static_cast<int32>(items.size()); }
        void setSelectedIndex(int32 index);
        int32 getItemAt(
            float x,
            float y) const;

        void onAttach() override;
        void onDetach() override;
        void onLostFocus() override;
        void onResize() override;
        void eventAspectRatioChanged() override;
        bool onKeyDown(KeyCode key) override;

    protected:
        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;
        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;
        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

    private:
        IconGridStyle style;
        bool handCursorEnabled{};
        float zoom{1.0f};
        float referencePixelWidth{};
        float horizontalScale{1.0f};
        std::shared_ptr<VScrollBar> scrollBar;
        std::vector<IconGridItem> items;
        std::vector<std::shared_ptr<DesktopIcon>> visibleIcons;
        std::vector<bool> pendingImages;
        std::string glyphResource;
        TooltipManager *tooltipManager{};
        bool anchorTooltipToPointer{};
        std::vector<TooltipManager::HoverRegistration> tooltips;
        int32 columns{1};
        int32 visibleRows{1};
        int32 firstRow{};
        ItemSelection selectionState;
        AreaSelection areaSelection;
        std::string areaSelectionResource;
        bool multiSelectionEnabled{};
        bool contentHitTesting{};
        bool clearSelectionOnClick{};
        int32 selected{NO_ITEM};
        int32 clicked{NO_ITEM};
        std::chrono::steady_clock::time_point lastClick{};

        void updateAreaSelection(
            float x,
            float y);
        void endAreaSelection();

        void updateLayout();
        void renderItems();
        void clearTooltips();
        void updateSelection();
        void select(
            int32 index,
            KeyModifiers modifiers = {});
        void updateSelectedItem();
        void revealSelection();
    };
}

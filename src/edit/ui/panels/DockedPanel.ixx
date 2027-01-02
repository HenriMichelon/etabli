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

export module etabli.edit.ui.panel.docked;

import std;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;
import etabli.window_event;

export namespace etabli::edit {
    class DockedPanel : public ui::Window {
    public:
        using ResizeCallback = std::function<void(const DockedPanel &)>;

        DockedPanel(
            const Rect &rect,
            const Theme &theme,
            std::string title,
            uint32 resizeBorder);

        void setContent(const std::shared_ptr<ui::Widget> &widget);
        void setOnResize(ResizeCallback callback);
        void setOnResizeFinished(ResizeCallback callback);
        void onAttach() override;
        void onDetach() override;
        void onResize() override;
        void onHide() override;
        bool onMouseDown(
            MouseButton button,
            float x,
            float y) override;
        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;

    protected:
        const Theme &theme;
        static constexpr float RESIZE_GRIP_SIZE{5.0f};

        void setResizeableBorders(uint32 borders);

    private:
        std::string title;
        std::shared_ptr<ui::Widget> content;
        std::shared_ptr<ui::Widget> resizeGrip;
        ResizeCallback onResizeCallback;
        ResizeCallback onResizeFinishedCallback;
        std::optional<float> dragOffset;
        float dragStartSize{};
        uint32 resizeBorder;
        inline static std::unordered_map<unique_id, DockedPanel *> resizeCursorOwners;

        bool isOnResizeEdge(
            float x,
            float y) const;
        void updateResizeCursor(bool resize);
        void finishResize();
        void resizeDrag(
            float x,
            float y);
    };
}

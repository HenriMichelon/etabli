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

export module etabli.ui.form_window;

import std;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli::ui {
    struct FormActionButton {
        std::shared_ptr<Button> button;
        std::shared_ptr<Text> label;
    };

    class FormWindow : public FloatingWindow {
    public:
        FormWindow(
            FloatingWindowConfiguration configuration,
            FloatingWindowStyle style,
            float margin);
        void onAttach() override;
        void onDetach() override;

    protected:
        Panel &getForm() const;
        std::shared_ptr<Panel> createFormRow(
            float height,
            Alignment alignment = Alignment::TOP);
        std::shared_ptr<Panel> createLabeledFormRow(
            float height,
            float labelWidth,
            const std::string &label);
        FormActionButton createFormButton(
            Panel &row,
            float width,
            const std::string &label,
            std::function<void()> action,
            Alignment alignment = Alignment::RIGHT);

    private:
        float margin;
        std::shared_ptr<Panel> form;
    };
}

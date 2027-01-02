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

module etabli.lock.screen_window;

import std;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.floating_window;
import etabli.ui.form_window;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.utils;

namespace etabli {
    namespace {
        Rect lockPanelRect(
            const theme::LockScreenLayout &layout,
            float aspect) {
            const auto width = std::min(layout.size.width / aspect, VECTOR_2D_SCREEN_SIZE - 2.0f * layout.padding);
            return {
                (VECTOR_2D_SCREEN_SIZE - width) / 2.0f,
                (VECTOR_2D_SCREEN_SIZE - layout.size.height) / 2.0f,
                width,
                layout.size.height};
        }
    }

    LockScreenWindow::LockScreenWindow(
        const theme::Theme &appearance,
        bool french,
        float outputAspect)
        : ui::FormWindow{
              ui::FloatingWindowConfiguration{
                  .initialRect = lockPanelRect(
                      appearance.getLockScreenLayout(),
                      outputAspect),
                  .workspace =
                      {0.0f,
                       0.0f,
                       VECTOR_2D_SCREEN_SIZE,
                       VECTOR_2D_SCREEN_SIZE},
                  .resizable = false},
              appearance.createLockScreenWindowStyle(),
              appearance.getLockScreenLayout().padding},
          appearance{appearance},
          french{french},
          layout{appearance.getLockScreenLayout()},
          outputAspect{outputAspect} {
        useNativeFrame();
        setDefaultKeyboardCloseEnabled(false);
    }

    void LockScreenWindow::onAttach() {
        ui::FormWindow::onAttach();
        auto &content = getForm();

        const auto header = content.create<ui::Panel>(appearance.getLockScreenHeaderResource(), ui::Alignment::TOP);
        header->setPadding(layout.spacing);
        icon = header->create<ui::IconSVG>(
            ui::Alignment::LEFTCENTER,
            appearance.iconPath("etabli-lock.svg").string(),
            appearance.getIconStrokeWidth());
        icon->setSize(layout.iconSide / outputAspect, layout.iconSide);
        iconGap = header->create<ui::Panel>(ui::Alignment::LEFTCENTER);
        iconGap->setDrawBackground(false);
        iconGap->setSize(layout.spacing / outputAspect, layout.iconSide);
        const auto title = header->create<ui::Text>(
            ui::Alignment::LEFTCENTER,
            french ? "Session verrouillée" : "Session locked");
        title->setFontScale(layout.titleScale);

        createFormRow(layout.spacing);
        const auto label = createFormRow(layout.labelHeight);
        label->create<ui::Text>(ui::Alignment::LEFTCENTER, french ? "Mot de passe" : "Password");

        password = content.create<ui::TextEdit>(std::format("height={}", layout.fieldHeight), ui::Alignment::TOP);
        password->setPasswordMode(true);
        password->setReadOnly(true);

        createFormRow(layout.spacing);
        const auto feedback = createFormRow(layout.statusHeight);
        status = feedback->create<ui::Text>(ui::Alignment::LEFTCENTER);
        status->setFontScale(layout.statusScale);
    }

    void LockScreenWindow::setOutputAspect(float aspect) {
        if (outputAspect == aspect) {
            return;
        }
        outputAspect = aspect;
        icon->setSize(layout.iconSide / aspect, layout.iconSide);
        iconGap->setSize(layout.spacing / aspect, layout.iconSide);
        setRect(lockPanelRect(layout, aspect));
    }

    void LockScreenWindow::update(
        bool hasPassword,
        bool authenticating,
        bool denied) {
        password->setText(hasPassword ? "********" : "");
        const char *message = french ? "Entrée pour déverrouiller" : "Press Enter to unlock";
        if (authenticating) {
            message = french ? "Vérification…" : "Checking…";
        } else if (denied) {
            message = french ? "Authentification refusée" : "Authentication failed";
        }
        const auto defaultColor = Color{0, 0, 0, 0};
        status->setTextColor(denied ? appearance.getLockScreenErrorColor().value_or(defaultColor) : defaultColor);
        status->setText(message);
    }
}

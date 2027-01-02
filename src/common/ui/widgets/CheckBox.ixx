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

export module etabli.ui.check_box;

import std;
import etabli.context;
import etabli.ui.alignment;
import etabli.ui.check_mark;
import etabli.ui.check_widget;

export namespace etabli::ui {

    /**
     * %A two-states box widget, displaying a CheckMark when checked.
     */
    class CheckBox : public CheckWidget {
    public:
        /**
         * Creates a default CheckBox widget.
         */
        CheckBox() : CheckWidget{CHECKBOX} { allowFocus = true; }

        /**
         * Sets the UI resources of the widgets created by the check box.
         * @param resCheckMark Resource for the check mark displayed when checked.
         */
        void setResources(const std::string &resCheckMark) {
            if (checkMark != nullptr) {
                return;
            }
            checkMark = create<CheckMark>(resCheckMark, Alignment::FILL);
            checkMark->setVisible(getState() == CHECK);
        }

        /**
         * Returns the check mark widget displayed when the check box is checked.
         */
        auto getCheckMark() const { return checkMark; }

        void setState(const State newState) override {
            CheckWidget::setState(newState);
            if (checkMark != nullptr) {
                checkMark->setVisible(getState() == CHECK);
            }
        }

    private:
        std::shared_ptr<CheckMark> checkMark;
    };

}

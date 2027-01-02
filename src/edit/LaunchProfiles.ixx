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

export module etabli.edit.launch_profiles;

import std;
import etabli.edit.launch_profile;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.resources.unique;

export namespace etabli::edit {
    inline constexpr Event<> LAUNCH_PROFILES_CHANGED;
    inline constexpr Event<> LAUNCH_CHOICES_CHANGED;

    class LaunchProfiles {
    public:
        LaunchProfiles(
            LaunchProfileList profiles,
            std::function<void(const LaunchProfileList &)> save);

        EventId getEventId() const { return eventTarget.id; }
        const LaunchProfileList &getList() const { return list; }
        const LaunchProfile *getSelected() const;
        std::vector<std::string> getLabels() const;
        std::string getSelectedLabel() const;
        void selectIndex(std::size_t index);
        void duplicate(const LaunchProfile &profile);
        void update(LaunchProfile profile);
        void removeSelected();
        void notifyChoicesChanged() const;
        LaunchProfile resolve(const LaunchProfile &defaults) const;

    private:
        UniqueResource eventTarget;
        LaunchProfileList list;
        std::function<void(const LaunchProfileList &)> save;

        void select(const std::string &id);
        void changed();
    };
}

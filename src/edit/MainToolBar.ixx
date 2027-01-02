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

export module etabli.edit.main_tool_bar;

import std;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
import etabli.edit.ui.settings.editor;
import etabli.edit.ui.settings.project;
import etabli.context;
import etabli.edit.events;
import etabli.edit.preferences;
import etabli.event_manager;
import etabli.edit.context;
import etabli.edit.cmake_project;
import etabli.edit.docker_project;
import etabli.edit.flutter_project;
import etabli.edit.golang_project;
import etabli.edit.keymap;
import etabli.edit.project;
import etabli.edit.project_preferences;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.panel;
import etabli.ui.button;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.core;
import etabli.ui.menu;
import etabli.ui.tooltip;
import etabli.ui.text;
import etabli.window_event;

export namespace etabli::edit {
    class MainToolBar {
    public:
        MainToolBar(
            Context &context,
            const Theme &theme,
            const Preferences &preferences,
            std::function<void()> openProject)
            : context{context},
              theme{theme} {
            auto &window = context.window;
            bar = window.createUiWindow(Rect{0.0f, VECTOR_2D_SCREEN_SIZE - HEIGHT, VECTOR_2D_SCREEN_SIZE, HEIGHT});
            bar->setWidget(std::make_shared<ui::Panel>(), "", theme.COMPACT_PADDING);

            const auto editor = Widgets{theme}.addIconButton(bar->getWidget(), "cog-pencil", ui::Alignment::LEFTCENTER);
            const auto project = Widgets{theme}.addIconButton(bar->getWidget(), "project", ui::Alignment::LEFTCENTER);
            profileSelector = Widgets{theme}.addToolbarSelector(bar->getWidget(), ui::Alignment::RIGHTCENTER);
            projectSelector = Widgets{theme}.addToolbarSelector(bar->getWidget(), ui::Alignment::RIGHTCENTER);
            projectSelector->setPlaceHolder(_T("project_type_directory"));
            projectSelector->setEnabled(false);
            profileSelector->setVisible(false);
            context.tooltipManager.add(profileSelector, _T("launch_profiles"), true);
            subscriptions.subscribe(ui::UIEvent::OnSelectItem, profileSelector->id, [this](const auto &event) {
                if (activeProfiles && event.payload.index >= 0 &&
                    event.payload.index == profileSelector->getSelectedIndex()) {
                    activeProfiles->selectIndex(static_cast<std::size_t>(event.payload.index));
                }
            });

            const auto resizeControls = [this, editor, project] {
                const auto width = ICON_SIZE / bar->getAspectRatio();
                editor->setSize(width, ICON_SIZE);
                project->setSize(width, ICON_SIZE);
                projectSelector->setSize(Theme::TOOLBAR_SELECTOR_WIDTH / bar->getAspectRatio(), ICON_SIZE);
                profileSelector->setSize(Theme::TOOLBAR_SELECTOR_WIDTH / bar->getAspectRatio(), ICON_SIZE);
            };
            resizeControls();
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, resizeControls](const auto &event) {
                if (event.windowId == id) {
                    resizeControls();
                }
            });
            context.tooltipManager.add(editor, _T("toolbar_editor"), true);

            for (const auto *action : {&RUN_PROJECT, &DEBUG_PROJECT, &BUILD_PROJECT}) {
                subscriptions.subscribe(*action, [this, action, id = window.id](const auto &event) {
                    if (event.windowId == id && projectControls && !workspace.expired()) {
                        ctx().events.push(*action, projectControls->id);
                    }
                });
            }

            const auto &keys = context.keymap.getKeyMap();
            context.tooltipManager.add(project, _T("toolbar_project"), true);
            subscriptions.subscribe(
                ui::UIEvent::OnClick,
                editor->id,
                [this, &window, &preferences, editor, quit = keys.QUIT, openProject = std::move(openProject)](
                    const auto &) {
                    window.addUiWindow(
                        std::make_shared<ui::PopupMenu>(
                            editor->getScreenRect(),
                            [quit, windowId = window.id, recentProjects = preferences.getRecentProjects()](
                                ui::MenuBox &menu) {
                                menu.addItem(_T("open_project"));
                                const auto recentMenu = menu.getParent()->create<ui::MenuBox>(ui::Alignment::NONE);
                                for (const auto &path : recentProjects) {
                                    recentMenu->addItem(path);
                                }
                                const auto recentIndex = menu.addSubmenu(_T("recent_projects"), recentMenu);
                                menu.getItem(recentIndex)->setEnabled(!recentProjects.empty());
                                menu.getItemShortcut(recentIndex)->setEnabled(!recentProjects.empty());

                                auto &popup = menu.getWindow();
                                popup.subscribe(
                                    ui::UIEvent::OnSelectItem,
                                    recentMenu->id,
                                    [&popup, windowId, recentProjects](const auto &event) {
                                        const auto &path = recentProjects.at(event.payload.index);
                                        ctx().events.pushFrom(
                                            windowId,
                                            OPEN_PROJECT,
                                            std::filesystem::path{std::u8string{path.begin(), path.end()}});
                                        popup.close();
                                    });
                                menu.addItem(_T("settings_editor_title"));
                                menu.addItem(_T(quit.labelKey), quit.shortcut());
                            },
                            [this, openProject, quit, &window](const auto index) {
                                if (index == 0) {
                                    openProject();
                                } else if (index == 2) {
                                    window.addUiWindow(std::make_shared<EditorSettingsPanel>(this->context.keymap));
                                } else if (index == 3) {
                                    quit.action();
                                }
                            }));
                });
            subscriptions.subscribe(
                ui::UIEvent::OnClick,
                project->id,
                [this, &window, project, search = keys.SEARCH_TEXT](const auto &) {
                    window.addUiWindow(
                        std::make_shared<ui::PopupMenu>(
                            project->getScreenRect(),
                            [search](ui::MenuBox &menu) {
                                menu.addItem(_T(search.labelKey), search.shortcut());
                                menu.addItem(_T("settings_project_title"));
                            },
                            [this, search, &window](const auto index) {
                                if (index == 0) {
                                    search.action();
                                } else if (index == 1) {
                                    std::weak_ptr<CMakeProject> cmake;
                                    std::function<LaunchProfileOptions()> options;
                                    if (const auto current = workspace.lock()) {
                                        const auto &projects = current->getProjects();
                                        const auto selected = static_cast<std::size_t>(
                                            projectSelector->getSelectedIndex());
                                        if (selected < projects.size()) {
                                            options = std::visit(
                                                [](const auto &instance) -> std::function<LaunchProfileOptions()> {
                                                    if constexpr (requires { instance->getLaunchProfileOptions(); }) {
                                                        return [weak = std::weak_ptr{instance}] {
                                                            const auto item = weak.lock();
                                                            return item ? item->getLaunchProfileOptions()
                                                                        : LaunchProfileOptions{};
                                                        };
                                                    }
                                                    return {};
                                                },
                                                projects[selected]);
                                            if (const auto instance = std::get_if<std::shared_ptr<CMakeProject>>(
                                                    &projects[selected])) {
                                                cmake = *instance;
                                            }
                                        }
                                    }
                                    window.addUiWindow(
                                        std::make_shared<ProjectSettingsPanel>(
                                            cmake,
                                            activeProfiles,
                                            std::move(options),
                                            this->context.tooltipManager));
                                }
                            }));
                });
            subscriptions.subscribe(ui::UIEvent::OnSelectItem, projectSelector->id, [this](const auto &event) {
                const auto index = static_cast<std::size_t>(event.payload.index);
                if (const auto project = workspace.lock(); project && index < project->getProjects().size() &&
                                                           event.payload.index == projectSelector->getSelectedIndex()) {
                    selectProject(*project, index);
                    project->getPreferences().setSelectedProject(
                        project->getProjectSelection(project->getProjects()[index]));
                }
            });
        }

        void setProject(const std::shared_ptr<Project> &project) {
            workspace = project;
            if (project->getProjects().empty()) {
                projectSelector->setItems({});
                projectSelector->setEnabled(false);
                bindProfiles({});
                clearProjectControls();
            } else {
                const auto saved = project->getPreferences().getSelectedProject();
                std::size_t selectedIndex{};
                std::vector<std::string> labels;
                for (const auto &instance : project->getProjects()) {
                    if (project->getProjectSelection(instance) == saved) {
                        selectedIndex = labels.size();
                    }
                    labels.push_back(project->getProjectLabel(instance));
                }
                projectSelector->setItems(labels, labels[selectedIndex]);
                projectSelector->setEnabled(true);
                selectProject(*project, selectedIndex);
            }
        }

    private:
        static constexpr float HEIGHT{Theme::MAIN_TOOLBAR_HEIGHT};
        static constexpr float ICON_SIZE{Theme::MAIN_TOOLBAR_ICON_SIZE};
        Context &context;
        const Theme &theme;
        std::shared_ptr<ui::Window> bar;
        std::weak_ptr<Project> workspace;
        std::shared_ptr<ui::DropDownList> projectSelector;
        std::shared_ptr<ui::DropDownList> profileSelector;
        std::shared_ptr<LaunchProfiles> activeProfiles;
        EventSubscriptions profileSubscriptions;
        std::shared_ptr<ui::Widget> projectControls;
        EventSubscriptions subscriptions;

        void bindProfiles(std::shared_ptr<LaunchProfiles> profiles) {
            if (profiles == activeProfiles) {
                return;
            }
            profileSubscriptions.clear();
            activeProfiles = std::move(profiles);
            profileSelector->setVisible(static_cast<bool>(activeProfiles));
            if (activeProfiles) {
                const auto update = [this] {
                    profileSelector->setItems(activeProfiles->getLabels(), activeProfiles->getSelectedLabel());
                };
                update();
                profileSubscriptions.subscribe(
                    LAUNCH_PROFILES_CHANGED,
                    activeProfiles->getEventId(),
                    [update](const auto &) { update(); });
            }
        }

        void clearProjectControls() {
            if (projectControls) {
                bar->remove(projectControls);
                projectControls.reset();
            }
        }

        void selectProject(
            Project &project,
            std::size_t index) {
            const auto &projects = project.getProjects();
            const auto &instance = projects.at(index);
            for (std::size_t projectIndex = 0; projectIndex < projects.size(); ++projectIndex) {
                if (const auto cmake = std::get_if<std::shared_ptr<CMakeProject>>(&projects[projectIndex])) {
                    (*cmake)->setProjectActive(projectIndex == index);
                } else if (const auto docker = std::get_if<std::shared_ptr<DockerProject>>(&projects[projectIndex])) {
                    (*docker)->setProjectActive(projectIndex == index);
                } else if (const auto go = std::get_if<std::shared_ptr<GoProject>>(&projects[projectIndex])) {
                    (*go)->setProjectActive(projectIndex == index);
                } else if (const auto flutter = std::get_if<std::shared_ptr<FlutterProject>>(&projects[projectIndex])) {
                    (*flutter)->setProjectActive(projectIndex == index);
                }
            }
            bindProfiles(
                std::visit(
                    [&](const auto &item) -> std::shared_ptr<LaunchProfiles> {
                        if constexpr (requires { item->bindLaunchProfiles(std::shared_ptr<LaunchProfiles>{}); }) {
                            auto profiles = project.getLaunchProfiles(instance);
                            item->bindLaunchProfiles(profiles);
                            return profiles;
                        }
                        return {};
                    },
                    instance));
            std::shared_ptr<ui::Widget> controls;
            if (const auto cmake = std::get_if<std::shared_ptr<CMakeProject>>(&instance)) {
                controls = (*cmake)->createToolbar(context, theme);
            } else if (const auto docker = std::get_if<std::shared_ptr<DockerProject>>(&instance)) {
                controls = (*docker)->createToolbar(context, theme);
            } else if (const auto go = std::get_if<std::shared_ptr<GoProject>>(&instance)) {
                controls = (*go)->createToolbar(context, theme);
            } else if (const auto flutter = std::get_if<std::shared_ptr<FlutterProject>>(&instance)) {
                controls = (*flutter)->createToolbar(context, theme);
            }
            if (controls != projectControls) {
                clearProjectControls();
                projectControls = controls;
                if (projectControls) {
                    bar->getWidget().addAfter(projectControls, nullptr, ui::Alignment::RIGHTCENTER);
                }
            }
        }
    };
}

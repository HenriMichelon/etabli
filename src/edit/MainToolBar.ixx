export module etabli.edit.main_tool_bar;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.preferences;
import etabli.event_manager;
import etabli.edit.context;
import etabli.edit.cmake_project;
import etabli.edit.keymap;
import etabli.edit.project;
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
import etabli.ui.event;
import etabli.ui.core;
import etabli.ui.menu;
import etabli.ui.tooltip;
import etabli.types;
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

            const auto editor = Widgets{theme}.addIconButton(
                bar->getWidget(),
                "cog-pencil.svg",
                ui::Alignment::LEFTCENTER);
            const auto project = Widgets{theme}.addIconButton(
                bar->getWidget(),
                "project.svg",
                ui::Alignment::LEFTCENTER);
            const auto resizeButtons = [this, editor, project] {
                const auto width = ICON_SIZE / bar->getAspectRatio();
                editor->setSize(width, ICON_SIZE);
                project->setSize(width, ICON_SIZE);
            };
            resizeButtons();
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, resizeButtons](const auto &event) {
                if (event.windowId == id) {
                    resizeButtons();
                }
            });
            context.tooltipManager.add(editor, _T("toolbar_editor"), true);

            const auto &keys = context.keymap.getKeyMap();
            context.tooltipManager.add(project, _T("toolbar_project"), true);
            subscriptions.subscribe(
                ui::UIEvent::OnClick,
                editor->id,
                [&window, &preferences, editor, quit = keys.QUIT, openProject = std::move(openProject)](const auto &) {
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
                                menu.addItem(_T(quit.labelKey), quit.shortcut());
                            },
                            [openProject, quit](const auto index) {
                                if (index == 0) {
                                    openProject();
                                } else if (index == 2) {
                                    quit.action();
                                }
                            }));
                });
            subscriptions.subscribe(
                ui::UIEvent::OnClick,
                project->id,
                [this, &window, project, search = keys.SEARCH_TEXT](const auto &) {
                    const auto current = workspace.lock();
                    std::vector<std::string> labels;
                    if (current && current->getProjects().size() > 1) {
                        for (const auto &instance : current->getProjects()) {
                            labels.push_back(current->getProjectLabel(instance));
                        }
                    }
                    window.addUiWindow(
                        std::make_shared<ui::PopupMenu>(
                            project->getScreenRect(),
                            [search, labels = std::move(labels)](ui::MenuBox &menu) {
                                menu.addItem(_T(search.labelKey), search.shortcut());
                                for (const auto &label : labels) {
                                    menu.addItem(label);
                                }
                            },
                            [this, search, opened = std::weak_ptr{current}](int32 index) {
                                if (index == 0) {
                                    search.action();
                                } else if (
                                    const auto selected = opened.lock(); selected && selected == workspace.lock()) {
                                    selectProject(*selected, static_cast<std::size_t>(index - 1));
                                }
                            }));
                });
        }

        void setProject(const std::shared_ptr<Project> &project) {
            workspace = project;
            if (project->getProjects().empty()) {
                clearProjectControls();
                ctx().events.pushFrom(context.window.id, PROJECT_TYPE_CHANGED, _T("project_type_directory"));
            } else {
                selectProject(*project, 0);
            }
        }

    private:
        static constexpr float HEIGHT{Theme::MAIN_TOOLBAR_HEIGHT};
        static constexpr float ICON_SIZE{Theme::MAIN_TOOLBAR_ICON_SIZE};
        Context &context;
        const Theme &theme;
        std::shared_ptr<ui::Window> bar;
        std::weak_ptr<Project> workspace;
        std::shared_ptr<ui::Widget> projectControls;
        EventSubscriptions subscriptions;

        void clearProjectControls() {
            if (projectControls) {
                bar->remove(projectControls);
                projectControls.reset();
            }
        }

        void selectProject(
            const Project &project,
            std::size_t index) {
            const auto &projects = project.getProjects();
            const auto &instance = projects.at(index);
            for (std::size_t projectIndex = 0; projectIndex < projects.size(); ++projectIndex) {
                std::visit(
                    [active = projectIndex == index](const auto &item) { item->setProjectActive(active); },
                    projects[projectIndex]);
            }
            const auto controls = std::visit(
                [this](const auto &item) { return item->createToolbar(context, theme); },
                instance);
            if (controls != projectControls) {
                clearProjectControls();
                projectControls = controls;
                bar->getWidget().add(projectControls, ui::Alignment::RIGHTCENTER);
            }
            ctx().events.pushFrom(context.window.id, PROJECT_TYPE_CHANGED, project.getProjectLabel(instance));
        }
    };
}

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

#include "etabli-display-settings-server-protocol.h"
#include "etabli-input-settings-server-protocol.h"
#include "etabli-window-actions-server-protocol.h"
#include <cairo.h>
#include <drm_fourcc.h>
#include <errno.h>
#include <json-c/json.h>
#include <libinput.h>
#include <libudev.h>
#include <linux/input-event-codes.h>
#include <math.h>
#include <pango/pangocairo.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/backend/libinput.h>
#include <wlr/interfaces/wlr_buffer.h>
#include <wlr/interfaces/wlr_keyboard.h>
#include <wlr/render/allocator.h>
#include <wlr/render/pass.h>
#include <wlr/render/swapchain.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_damage_ring.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_foreign_toplevel_management_v1.h>
#include <wlr/types/wlr_fractional_scale_v1.h>
#include <wlr/types/wlr_idle_inhibit_v1.h>
#include <wlr/types/wlr_idle_notify_v1.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_input_method_v2.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_output_management_v1.h>
#include <wlr/types/wlr_output_swapchain_manager.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_pointer_constraints_v1.h>
#include <wlr/types/wlr_pointer_gestures_v1.h>
#include <wlr/types/wlr_primary_selection.h>
#include <wlr/types/wlr_primary_selection_v1.h>
#include <wlr/types/wlr_relative_pointer_v1.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_screencopy_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_server_decoration.h>
#include <wlr/types/wlr_session_lock_v1.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_switch.h>
#include <wlr/types/wlr_tablet_pad.h>
#include <wlr/types/wlr_tablet_tool.h>
#include <wlr/types/wlr_tablet_v2.h>
#include <wlr/types/wlr_text_input_v3.h>
#include <wlr/types/wlr_touch.h>
#include <wlr/types/wlr_viewporter.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_activation_v1.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include <wlr/types/wlr_xdg_output_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/box.h>
#include <wlr/util/edges.h>
#include <wlr/util/log.h>
#include <wlr/util/region.h>
#ifdef ETABLI_XWAYLAND
#include <wlr/xwayland/server.h>
#include <wlr/xwayland/shell.h>
#include <wlr/xwayland/xwayland.h>
#include <xcb/xcb_icccm.h>
#endif
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon-names.h>
#include <xkbcommon/xkbcommon.h>

extern char **environ;

#define INPUT_SETTING(name) ETABLI_INPUT_SETTINGS_MANAGER_V1_SETTING_##name
#define INPUT_SETTING_COUNT (INPUT_SETTING(DISABLE_WHILE_TYPING) + 1)

extern void *etabli_display_profiles_create(bool nested);
extern void *etabli_input_profiles_create(bool nested);
extern void etabli_display_profiles_destroy(void *profiles);
extern const char *etabli_display_profiles_find(
    const void *profiles,
    const char *key);
extern bool etabli_display_profiles_save(
    void *profiles,
    const char *key,
    const char *value);
extern bool etabli_display_profiles_edit(
    void *profiles,
    const char *key,
    const char *renamed,
    const char *selectionKey,
    const char *selectionValue);
extern void etabli_display_profiles_visit(
    const void *profiles,
    const char *prefix,
    void (*callback)(
        void *,
        const char *),
    void *data);

extern const uint32_t *etabli_decoration_cursor(
    int shape,
    int *size,
    int *hotX,
    int *hotY);
extern int etabli_decoration_height(void);
extern int etabli_resize_bar_height(void);
extern int etabli_resize_grip_width(void);
extern int etabli_resize_bar_process_action(
    int width,
    bool resizable,
    bool canKill,
    bool confirming,
    double x);
extern void etabli_draw_resize_bar(
    unsigned char *pixels,
    int width,
    bool resizable,
    bool showStats,
    bool canKill,
    bool confirming,
    long pid,
    bool statsAvailable,
    unsigned long long virtualBytes,
    unsigned long long residentBytes,
    bool sharedAvailable,
    unsigned long long sharedBytes,
    double cpuPercent,
    unsigned long long cpuSeconds,
    const char *summary);
extern void etabli_decoration_border(
    bool light,
    float *rgba);
extern int etabli_decoration_action(
    int width,
    double x,
    double y,
    bool hasActions);
extern int etabli_decoration_button_x(
    int width,
    int action);
extern void etabli_draw_decoration(
    unsigned char *pixels,
    int width,
    const char *title,
    bool active,
    bool maximized,
    bool hasActions,
    bool listView);

extern bool etabli_reload_decoration_theme(void);
extern void etabli_window_menu_size(
    int *width,
    int *rowHeight);
extern void etabli_draw_window_menu(
    unsigned char *pixels,
    int width,
    int rowHeight,
    unsigned enabled,
    int highlighted,
    bool maximized,
    bool fullscreen);

enum ResizeBarProcessAction {
    RESIZE_BAR_PROCESS_NONE,
    RESIZE_BAR_PROCESS_KILL,
    RESIZE_BAR_PROCESS_CONFIRM,
    RESIZE_BAR_PROCESS_CANCEL
};

enum DecorationCursor {
    DECORATION_CURSOR_ARROW,
    DECORATION_CURSOR_HORIZONTAL,
    DECORATION_CURSOR_VERTICAL,
    DECORATION_CURSOR_NWSE,
    DECORATION_CURSOR_NESW
};

enum DecorationAction {
    DECORATION_MOVE,
    DECORATION_CLOSE,
    DECORATION_MAXIMIZE,
    DECORATION_MINIMIZE,
    DECORATION_PREFERENCES,
    DECORATION_ZOOM,
    DECORATION_TOGGLE_VIEW
};

enum WindowMenuAction {
    WINDOW_MENU_MOVE,
    WINDOW_MENU_RESIZE,
    WINDOW_MENU_MINIMIZE,
    WINDOW_MENU_MAXIMIZE,
    WINDOW_MENU_FULLSCREEN,
    WINDOW_MENU_CLOSE,
    WINDOW_MENU_ACTION_COUNT
};

struct DecorationBuffer {
    struct wlr_buffer base;
    unsigned char pixels[];
};

struct DecorationRequest {
    struct wlr_xdg_toplevel_decoration_v1 *decoration;
    struct wl_listener mode, destroy;
};

struct DesktopSession {
    struct wl_display *display;
    struct Server *server;
    struct wl_event_source *watch;
    const char *launcher;
    pid_t pid;
    int status;
};

struct TextInput {
    struct Server *server;
    struct wlr_text_input_v3 *input;
    struct wl_list link;
    struct wl_listener enable, disable, commit, destroy;
};

struct InputPopup {
    struct Server *server;
    struct wlr_input_popup_surface_v2 *popup;
    struct wlr_scene_tree *tree;
    struct wl_list link;
    struct wl_listener commit, destroy;
    struct wlr_box rectangle;
    bool rectangleSent;
};

struct SurfacePosition {
    struct wlr_surface *surface;
    int x, y;
    bool found;
};

struct Server {
    uint32_t nextSessionWindowId;
    struct wl_display *display;
    struct wlr_backend *backend;
    struct wlr_output_manager_v1 *outputManager;
    struct wl_event_source *outputConfigurationIdle;
    bool applyingOutputConfiguration;
    bool outputTopologyChanged;
    bool newDisplayConnected;
    bool displayTopologyPublished;
    struct wl_list displaySettingsResources, idleSettingsResources, inputSettingsResources;
    struct wlr_idle_notifier_v1 *idleNotifier;
    struct wlr_idle_inhibit_manager_v1 *idleInhibitors;
    struct wl_event_source *idleTimer;
    int64_t lastActivity, nextIdleLockAttempt;
    uint32_t idleSettings[4];
    bool idleInhibited, idleBlanked, lidClosed, lidLockPending;
    bool restoringDisplayProfile;
    void *displayProfiles, *inputProfiles;
    uint32_t nextInputSettingsId;
    struct wl_resource *displayPreviewOwner;
    struct wl_event_source *displayPreviewTimer;
    struct wlr_output_configuration_v1 *displayPreviewPrevious;
    struct wlr_output *primaryOutput;
    struct wlr_output *displayPreviewPrimary;
    struct wlr_scene_tree *displayIdentification;
    struct wl_event_source *displayIdentificationTimer;
    uint32_t displaySettingsRevision;
    struct wlr_scene *scene;
    struct wlr_output_layout *layout;
    struct wlr_scene_output_layout *sceneLayout;
    struct wlr_allocator *allocator;
    struct wlr_renderer *renderer;
    struct wlr_seat *seat;
    struct wlr_cursor *cursor;
    struct wlr_relative_pointer_manager_v1 *relativePointer;
    struct wlr_pointer_constraints_v1 *pointerConstraints;
    struct wlr_pointer_constraint_v1 *pointerConstraint;
    struct wl_listener newPointerConstraint, constraintRegion, constraintDestroy, pointerFocus;
    struct wlr_input_method_v2 *inputMethod;
    const char *inputMethodPath;
    struct wl_client *inputMethodClient;
    struct wl_event_source *inputMethodWatch;
    struct wl_listener inputMethodClientDestroy, inputMethodGrabDestroy;
    pid_t inputMethodPid;
    uint64_t inputMethodGrabGeneration;
    struct TextInput *activeTextInput;
    struct wl_list textInputs, inputPopups;
    struct wlr_scene_tree *inputPopupScene;
    uint32_t inputMethodSerial, inputMethodActivation;
    struct wl_listener textInput, keyboardTextFocus, newInputMethod;
    struct wl_listener inputMethodCommit, inputMethodPopup, inputMethodGrab, inputMethodDestroy;
    struct wlr_xcursor_manager *cursorTheme;
    const uint32_t *decorationCursorPixels;
    uint32_t decorationCursorEdges;
    bool decorationCursorActive;
    struct wlr_foreign_toplevel_manager_v1 *foreign;
    struct wlr_foreign_toplevel_handle_v1 *desktopEntry;
    struct wl_listener desktopActivate;
    pid_t desktopOwner;
    struct wl_resource *screenshotShortcuts;
    struct {
        uint32_t code, symbol, modifiers;
    } screenshotBindings[3];
    struct wlr_scene_tree *layers[4], *windows, *fullscreen;
    struct wlr_scene_tree *desktopScene, *dragIcon, *lockScene;
    struct wlr_scene_rect *lockBackground;
    struct wlr_session_lock_v1 *sessionLock;
#ifdef ETABLI_SESSION_LOCK
    struct wl_resource *locker;
    struct wl_event_source *lockerTimer;
    struct wl_resource *lockRequest;
    bool lockPending;
    bool managedLock;
#endif
    struct wlr_surface *lockFocus;
    bool locked;
    struct wlr_pointer_gestures_v1 *gestures;
    struct wlr_tablet_manager_v2 *tabletManager;
    struct wl_list outputs, views, layerSurfaces, inputs, contacts, tabletTools;
    uint32_t nextContactId;
    bool recoverWindowPositions;
    struct View *focused, *grabbed, *killConfirmation;
    struct View *previousDesktopView;
    struct wlr_surface *focusedLayerSurface;
    bool exclusiveLayerFocus;
    struct View *titleClickView;
    struct View *menuView;
    struct wlr_scene_buffer *menuBuffer;
    struct wlr_box menuBox;
    double menuAnchorX, menuAnchorY;
    int menuRowHeight, menuHighlight;
    unsigned menuEnabled;
    bool menuGrab;
    struct InputDevice *cycleKeyboard;
    bool cyclePreviewMinimized;
    double titleClickX, titleClickY;
    uint32_t titleClickTime;
    bool titleClickPressed, titleClickDouble;
    int killProcessFd;
    struct wl_event_source *processStatsTimer;
    const struct DesktopSession *desktopSession;
    struct wlr_box grabBox;
    double grabX, grabY;
    uint32_t edges, shortcutButton;
    unsigned placement;
#ifdef ETABLI_XWAYLAND
    struct wlr_xwayland *xwayland;
    struct wl_listener xsurface;
#endif
    struct wl_listener outputLayout, layer, activation;
    struct wl_listener outputApply, outputTest;
    struct wl_listener output, input, toplevel, decoration;
    struct wl_listener motion, absoluteMotion, button, axis, frame, selection, cursorRequest;
    struct wl_listener primarySelection, dragRequest, dragStart, dragIconDestroy;
    struct wl_listener touchDown, touchUp, touchMotion, touchCancel, touchFrame;
    struct wl_listener swipeBegin, swipeUpdate, swipeEnd, pinchBegin, pinchUpdate, pinchEnd, holdBegin, holdEnd;
    struct wl_listener tabletAxis, tabletProximity, tabletTip, tabletButton;
    struct wl_listener newLock, newLockSurface, unlock, lockDestroy;
};

struct Output {
    struct Server *server;
    struct wlr_output *device;
    struct wl_list link;
    struct wlr_box usable;
    int layoutX, layoutY;
    struct wlr_scene_output *sceneOutput;
    struct wlr_scene_buffer *displayLabel;
    bool displayLabelOverlaps;
    struct LockSurface *lockSurface;
    uint32_t lockCommitSeq;
    bool powerOff;
    struct wlr_output_mode *powerMode;
    int32_t powerWidth, powerHeight, powerRefresh;
    bool renderLock, frameFailed, renderingLockFrame, lockCommitPending, lockPresented;
    struct wl_listener frame, precommit, present, requestState, destroy;
};

struct LockSurface {
    struct Output *output;
    struct wlr_session_lock_surface_v1 *surface;
    struct wlr_scene_tree *tree;
    bool mapped;
    int width, height;
    struct wl_listener map, unmap, destroy, treeDestroy;
};

struct InputDevice {
    struct Server *server;
    struct wlr_input_device *device;
    struct wlr_keyboard *keyboard;
    struct wlr_tablet_v2_tablet *tablet, *padTablet;
    struct wlr_tablet_v2_tablet_pad *pad;
    struct wlr_surface *padSurface;
    bool padAttached;
    struct wl_list link;
    struct wl_listener key, modifiers, destroy, toggle;
    struct wl_listener padAttach, padButton, padRing, padStrip, padSurfaceDestroy;
    bool consumedKeys[KEY_MAX + 1];
    uint64_t inputMethodKeys[KEY_MAX + 1];
    struct libinput_device *libinput;
    uint32_t settingsId;
    bool touchpad;
    char settingsIdentity[676];
};

struct TouchContact {
    struct wlr_touch *touch;
    struct wlr_touch_point *point;
    struct wlr_scene_node *node;
    int32_t deviceId;
    double x, y;
    struct wl_list link;
    struct wl_listener destroy, nodeDestroy;
};

struct TabletTool {
    struct Server *server;
    struct wlr_tablet_v2_tablet_tool *tool;
    struct wlr_scene_node *node;
    struct wl_list link;
    struct wl_listener destroy, cursor, nodeDestroy;
    double tiltX, tiltY;
};

struct ResizeLimits {
    int minWidth, minHeight, maxWidth, maxHeight;
};

struct ProcessStats {
    bool available, sharedAvailable;
    pid_t pid;
    unsigned long long virtualBytes, residentBytes, sharedBytes, cpuSeconds, cpuTicks, startTicks;
    double sampledAt, cpuPercent;
};

enum SnapSide { SNAP_NONE, SNAP_LEFT, SNAP_RIGHT };

struct View {
    uint32_t sessionWindowId;
    struct Server *server;
    struct wlr_xdg_toplevel *toplevel;
    struct wlr_scene_tree *tree;
    struct wlr_scene_tree *decoration;
    struct wlr_scene_buffer *titleBar, *resizeBar;
    struct wl_resource *decorationActions;
    struct wl_resource *positionResource;
    bool hasInitialPosition;
    char *decorationSummary;
    bool listView;
    struct wlr_scene_rect *border[4];
    int decorationWidth, decorationHeight, resizeBarWidth;
    bool decorationActive, decorationMaximized, decorationDirty;
    bool resizeBarResizable, resizeBarDirty;
    struct ProcessStats processStats;
    struct wl_list link;
    struct wlr_surface *surface;
    struct wlr_output *output;
    struct wlr_foreign_toplevel_handle_v1 *handle;
    struct wlr_box restore;
    enum SnapSide snapSide;
    bool mapped, maximized, fullscreen, minimized;
    struct wl_listener map, unmap, commit, popup, destroy;
    struct wl_listener maximize, full, minimize, move, resize, menu, title, appId;
    struct wl_listener foreignActivate, foreignMaximize, foreignFullscreen, foreignMinimize, foreignClose;
#ifdef ETABLI_XWAYLAND
    struct wlr_xwayland_surface *xsurface;
    struct wl_listener associate, dissociate, configure, activate, geometry, decorations, hints, sceneDestroy;
#endif
};

struct Layer {
    struct Server *server;
    struct Output *output;
    struct wlr_layer_surface_v1 *surface;
    struct wlr_scene_layer_surface_v1 *scene;
    bool mapped;
    bool automaticOutput;
    struct wl_list link;
    struct wl_listener map, unmap, commit, popup, destroy;
};

static void arrange(struct Server *server);
static void recoverWindowPosition(struct View *view);
static void updateInputPopups(struct Server *server);
static void scheduleOutputConfiguration(struct Server *server);
static bool restoreDisplayProfile(struct Server *server);
static void moveAutomaticLayers(struct Server *server);
static struct Output *findOutput(
    struct Server *server,
    struct wlr_output *preferred);
static void finishDisplayPreview(
    struct Server *server,
    bool revert);
static void clearDisplayIdentification(struct Server *server);
static bool identifyDisplays(struct Server *server);

static bool synchronizeOutputLayout(
    struct Server *server,
    const struct wlr_output_configuration_v1 *positions);
static bool commitBackendOutputState(
    struct Output *output,
    const struct wlr_output_state *state);
static void updateOutputPower(struct Server *server);
static void notifyActivity(struct Server *server);
#ifdef ETABLI_SESSION_LOCK
static void startManagedLock(struct Server *server);
#endif
static bool outputEnabled(const struct Output *output) { return output->device->enabled || output->powerOff; }
static void updateLockLayout(struct Server *server);
static void maybeConfirmLock(struct Server *server);
static void destroyLockSurface(struct LockSurface *entry);
static bool managedView(struct View *view);
static void closeWindowMenu(struct Server *server);
static void refreshWindowMenuTheme(struct Server *server);
static void finishGrab(
    struct Server *server,
    uint32_t time);
static void updateTabletPads(
    struct Server *server,
    struct wlr_surface *surface);
static void updateDecoration(struct View *view);
static void fitView(struct View *view);
static void createPopup(
    struct Server *server,
    struct wlr_xdg_popup *popup,
    struct wlr_scene_tree *parent);

static void addSignalListener(
    struct wl_signal *signal,
    struct wl_listener *listener,
    wl_notify_func_t handler) {
    listener->notify = handler;
    wl_signal_add(signal, listener);
}

static void notifyFractionalScale(
    struct wlr_scene_buffer *buffer,
    int x,
    int y,
    void *data) {
    const struct wlr_scene_output *output = data;
    if (buffer->primary_output != output) {
        return;
    }
    struct wlr_scene_surface *surface = wlr_scene_surface_try_from_buffer(buffer);
    if (surface) {
        wlr_fractional_scale_v1_notify_scale(surface->surface, output->output->scale);
    }
}

static void outputFrame(
    struct wl_listener *listener,
    void *data) {
    struct Output *output = wl_container_of(listener, output, frame);
    if (output->server->displayIdentification) {
        struct Output *other;
        wl_list_for_each(other, &output->server->outputs, link) {
            if (other->displayLabel && other->displayLabelOverlaps) {
                wlr_scene_node_set_enabled(&other->displayLabel->node, other == output);
            }
        }
    }
    wlr_scene_output_for_each_buffer(output->sceneOutput, notifyFractionalScale, output->sceneOutput);
    bool fullscreenVisible = false;
    struct View *view;
    wl_list_for_each(view, &output->server->views, link) {
        if (view->output == output->device && view->mapped && view->fullscreen && !view->minimized) {
            fullscreenVisible = true;
            break;
        }
    }
    const bool renderLock = fullscreenVisible || output->server->locked;
    if (renderLock != output->renderLock) {
        wlr_output_lock_attach_render(output->device, renderLock);
        output->renderLock = renderLock;
    }
    output->renderingLockFrame = output->server->locked;
    if (output->renderingLockFrame && !output->lockPresented && !output->lockCommitPending) {
        wlr_damage_ring_add_whole(&output->sceneOutput->damage_ring);
    }
    const bool hadPendingLockFrame = output->lockCommitPending;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const bool committed = wlr_scene_output_commit(output->sceneOutput, NULL);
    output->renderingLockFrame = false;
    if (committed) {
        output->frameFailed = false;
        wlr_scene_output_send_frame_done(output->sceneOutput, &now);
    } else {
        if (!hadPendingLockFrame) {
            output->lockCommitPending = false;
        }
        if (!output->frameFailed) {
            output->frameFailed = true;
            wlr_log(WLR_ERROR, "Could not render output %s", output->device->name);
            wlr_output_schedule_frame(output->device);
        }
    }
}

static void outputPrecommit(
    struct wl_listener *listener,
    void *data) {
    struct Output *output = wl_container_of(listener, output, precommit);
    const struct wlr_output_event_precommit *event = data;
    if (output->renderingLockFrame && !output->lockPresented && !output->lockCommitPending &&
        (event->state->committed & WLR_OUTPUT_STATE_BUFFER)) {
        output->lockCommitSeq = output->device->commit_seq + 1;
        output->lockCommitPending = true;
    }
}

static void outputPresent(
    struct wl_listener *listener,
    void *data) {
    struct Output *output = wl_container_of(listener, output, present);
    const struct wlr_output_event_present *event = data;
    if (!output->lockCommitPending || output->lockCommitSeq != event->commit_seq) {
        return;
    }
    output->lockCommitPending = false;
    output->lockPresented = event->presented;
    if (output->lockPresented) {
        maybeConfirmLock(output->server);
    } else if (output->device->enabled && output->server->locked) {
        wlr_output_schedule_frame(output->device);
    }
}

static void outputRequestState(
    struct wl_listener *listener,
    void *data) {
    struct wlr_output_event_request_state *event = data;
    struct Output *output = wl_container_of(listener, output, requestState);
    struct Server *server = output->server;
    server->applyingOutputConfiguration = true;
    const bool committed = commitBackendOutputState(output, event->state);
    server->applyingOutputConfiguration = false;
    if (committed) {
        if (event->state->committed & WLR_OUTPUT_STATE_ENABLED) {
            output->powerOff = false;
        }
        synchronizeOutputLayout(server, NULL);
        updateOutputPower(server);
    }
}

static void detachOutputContent(struct Output *output) {
    struct Server *server = output->server;
    struct Layer *layer, *next;
    wl_list_for_each_safe(layer, next, &server->layerSurfaces, link) {
        if (layer->output == output) {
            if (layer->automaticOutput) {
                layer->output = NULL;
                layer->surface->output = NULL;
                wlr_scene_node_set_enabled(&layer->scene->tree->node, false);
            } else {
                wlr_layer_surface_v1_destroy(layer->surface);
            }
        }
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->output == output->device) {
            view->output = NULL;
            if (view->handle) {
                wlr_foreign_toplevel_handle_v1_output_leave(view->handle, output->device);
            }
        }
    }
}

static void outputDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Output *output = wl_container_of(listener, output, destroy);
    struct Server *server = output->server;
    closeWindowMenu(server);
    clearDisplayIdentification(server);
    if (server->primaryOutput == output->device) {
        server->primaryOutput = NULL;
    }
    wl_list_remove(&output->link);
    server->outputTopologyChanged = true;
    ++server->displaySettingsRevision;
    if (output->lockSurface) {
        destroyLockSurface(output->lockSurface);
    }
    detachOutputContent(output);
    moveAutomaticLayers(server);
    finishDisplayPreview(server, true);
    if (server->outputManager && !findOutput(server, NULL) && !wl_list_empty(&server->outputs)) {
        struct Output *fallback = wl_container_of(server->outputs.next, fallback, link);
        struct wlr_output_state state;
        wlr_output_state_init(&state);
        wlr_output_state_set_enabled(&state, true);
        struct wlr_output_mode *mode = wlr_output_preferred_mode(fallback->device);
        if (mode) {
            wlr_output_state_set_mode(&state, mode);
        }
        if (commitBackendOutputState(fallback, &state)) {
            synchronizeOutputLayout(server, NULL);
        }
        wlr_output_state_finish(&state);
    }
    wl_list_remove(&output->frame.link);
    wl_list_remove(&output->precommit.link);
    wl_list_remove(&output->present.link);
    wl_list_remove(&output->requestState.link);
    wl_list_remove(&output->destroy.link);
    free(output);
    server->recoverWindowPositions = true;
    arrange(server);
    scheduleOutputConfiguration(server);
}

static void newOutput(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, output);
    struct wlr_output *device = data;
    if (!wlr_output_init_render(device, server->allocator, server->renderer)) {
        return;
    }
    struct Output *output = calloc(1, sizeof(*output));
    if (!output) {
        return;
    }
    output->server = server;
    output->device = device;
    output->sceneOutput = wlr_scene_output_create(server->scene, device);
    if (!output->sceneOutput) {
        free(output);
        return;
    }
    struct wlr_output_state state;
    wlr_output_state_init(&state);
    wlr_output_state_set_enabled(&state, true);
    struct wlr_output_mode *mode = wlr_output_preferred_mode(device);
    if (mode) {
        wlr_output_state_set_mode(&state, mode);
    }
    if (!commitBackendOutputState(output, &state)) {
        wlr_log(WLR_ERROR, "Could not enable output %s with its default mode", device->name);
    }
    wlr_output_state_finish(&state);
    addSignalListener(&device->events.frame, &output->frame, outputFrame);
    addSignalListener(&device->events.precommit, &output->precommit, outputPrecommit);
    addSignalListener(&device->events.present, &output->present, outputPresent);
    addSignalListener(&device->events.request_state, &output->requestState, outputRequestState);
    addSignalListener(&device->events.destroy, &output->destroy, outputDestroy);
    finishDisplayPreview(server, true);
    wl_list_insert(server->outputs.prev, &output->link);
    server->outputTopologyChanged = true;
    server->newDisplayConnected = true;
    synchronizeOutputLayout(server, NULL);
    updateOutputPower(server);
}

static struct Output *lookupOutput(
    struct Server *server,
    struct wlr_output *device) {
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        if (output->device == device) {
            return output;
        }
    }
    return NULL;
}

static struct Output *findOutput(
    struct Server *server,
    struct wlr_output *preferred) {
    struct Output *fallback = NULL;
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        if (!outputEnabled(output) || !wlr_output_layout_get(server->layout, output->device)) {
            continue;
        }
        if (output->device == preferred) {
            return output;
        }
        if (!fallback || output->device == server->primaryOutput) {
            fallback = output;
        }
    }
    return fallback;
}

static struct wlr_output_configuration_v1 *currentOutputConfiguration(struct Server *server) {
    struct wlr_output_configuration_v1 *config = wlr_output_configuration_v1_create();
    if (!config) {
        return NULL;
    }
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        struct wlr_output_configuration_head_v1 *head = wlr_output_configuration_head_v1_create(config, output->device);
        if (!head) {
            wlr_output_configuration_v1_destroy(config);
            return NULL;
        }
        struct wlr_output_layout_output *layoutOutput = wlr_output_layout_get(server->layout, output->device);
        head->state.enabled = outputEnabled(output);
        if (output->powerOff) {
            head->state.mode = output->powerMode;
            head->state.custom_mode.width = output->powerWidth;
            head->state.custom_mode.height = output->powerHeight;
            head->state.custom_mode.refresh = output->powerRefresh;
        }
        head->state.x = layoutOutput ? layoutOutput->x : output->layoutX;
        head->state.y = layoutOutput ? layoutOutput->y : output->layoutY;
    }
    return config;
}

static void publishOutputConfiguration(void *data) {
    struct Server *server = data;
    server->outputConfigurationIdle = NULL;
    if (server->outputTopologyChanged) {
        server->outputTopologyChanged = false;
        server->restoringDisplayProfile = true;
        const bool restored = restoreDisplayProfile(server);
        server->restoringDisplayProfile = false;
        const char *prompt = server->displayProfiles
                                 ? etabli_display_profiles_find(server->displayProfiles, "prompt-new-outputs")
                                 : NULL;
        if (!restored && server->displayTopologyPublished && server->newDisplayConnected && prompt && *prompt == '1') {
            struct wl_resource *resource;
            wl_resource_for_each(resource, &server->displaySettingsResources) {
                etabli_display_settings_manager_v1_send_new_display(resource);
            }
        }
        server->newDisplayConnected = false;
        server->displayTopologyPublished = true;
    }
    struct wlr_output_configuration_v1 *config = currentOutputConfiguration(server);
    if (config) {
        wlr_output_manager_v1_set_configuration(server->outputManager, config);
    }
}

static void scheduleOutputConfiguration(struct Server *server) {
    if (server->outputManager && !server->outputConfigurationIdle && !server->restoringDisplayProfile) {
        server->outputConfigurationIdle = wl_event_loop_add_idle(
            wl_display_get_event_loop(server->display),
            publishOutputConfiguration,
            server);
    }
}

static const struct wlr_output_head_v1_state *findOutputHead(
    const struct wlr_output_configuration_v1 *config,
    const struct wlr_output *device) {
    if (config) {
        const struct wlr_output_configuration_head_v1 *head;
        wl_list_for_each(head, &config->heads, link) {
            if (head->state.output == device) {
                return &head->state;
            }
        }
    }
    return NULL;
}

static bool synchronizeOutputLayout(
    struct Server *server,
    const struct wlr_output_configuration_v1 *positions) {
    bool complete = true;
    clearDisplayIdentification(server);
    server->applyingOutputConfiguration = true;
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        struct wlr_output_layout_output *layoutOutput = wlr_output_layout_get(server->layout, output->device);
        if (!outputEnabled(output)) {
            const struct wlr_output_head_v1_state *head = findOutputHead(positions, output->device);
            if (head) {
                output->layoutX = head->x;
                output->layoutY = head->y;
            } else if (layoutOutput) {
                output->layoutX = layoutOutput->x;
                output->layoutY = layoutOutput->y;
            }
            if (layoutOutput) {
                detachOutputContent(output);
                wlr_output_layout_remove(server->layout, output->device);
            }
        }
    }
    wl_list_for_each(output, &server->outputs, link) {
        if (!outputEnabled(output)) {
            output->lockCommitPending = false;
            output->lockPresented = false;
            continue;
        }
        struct wlr_output_layout_output *layoutOutput = wlr_output_layout_get(server->layout, output->device);
        const bool needsAttach = !layoutOutput;
        const struct wlr_output_head_v1_state *head = findOutputHead(positions, output->device);
        if (head && head->enabled) {
            layoutOutput = wlr_output_layout_add(server->layout, output->device, head->x, head->y);
        } else if (needsAttach) {
            layoutOutput = wlr_output_layout_add_auto(server->layout, output->device);
        }
        if (!layoutOutput) {
            complete = false;
        } else if (needsAttach) {
            wlr_scene_output_layout_add_output(server->sceneLayout, layoutOutput, output->sceneOutput);
        }
        if (server->locked) {
            output->lockCommitPending = false;
            output->lockPresented = false;
        }
        wlr_damage_ring_add_whole(&output->sceneOutput->damage_ring);
        wlr_output_schedule_frame(output->device);
    }
    moveAutomaticLayers(server);
    server->applyingOutputConfiguration = false;
    ++server->displaySettingsRevision;
    server->recoverWindowPositions = true;
    closeWindowMenu(server);
    arrange(server);
    scheduleOutputConfiguration(server);
    return complete;
}

static bool validOutputConfiguration(
    struct Server *server,
    const struct wlr_output_configuration_v1 *config) {
    if (wl_list_length(&config->heads) != wl_list_length(&server->outputs)) {
        return false;
    }
    double left = INT32_MAX, top = INT32_MAX, right = INT32_MIN, bottom = INT32_MIN;
    bool enabled = false;
    const struct wlr_output_configuration_head_v1 *head;
    wl_list_for_each(head, &config->heads, link) {
        const struct wlr_output_head_v1_state *state = &head->state;
        if (!lookupOutput(server, state->output)) {
            return false;
        }
        if (!state->enabled) {
            continue;
        }
        enabled = true;
        if (!isfinite(state->scale) || state->scale <= 0 ||
            (unsigned)state->transform > WL_OUTPUT_TRANSFORM_FLIPPED_270) {
            return false;
        }
        const int width = state->mode ? state->mode->width : state->custom_mode.width;
        const int height = state->mode ? state->mode->height : state->custom_mode.height;
        const bool rotated = state->transform & 1;
        const double logicalWidth = (rotated ? height : width) / (double)state->scale;
        const double logicalHeight = (rotated ? width : height) / (double)state->scale;
        const double endX = (double)state->x + logicalWidth;
        const double endY = (double)state->y + logicalHeight;
        if (logicalWidth < 1 || logicalHeight < 1 || logicalWidth > INT32_MAX || logicalHeight > INT32_MAX ||
            endX > INT32_MAX || endY > INT32_MAX) {
            return false;
        }
        left = state->x < left ? state->x : left;
        top = state->y < top ? state->y : top;
        right = endX > right ? endX : right;
        bottom = endY > bottom ? endY : bottom;
    }
    return enabled && right - left <= INT32_MAX && bottom - top <= INT32_MAX;
}

static bool prepareBlackOutput(
    struct Server *server,
    struct wlr_output_state *state,
    struct wlr_swapchain *swapchain) {
    struct wlr_buffer *buffer = wlr_swapchain_acquire(swapchain, NULL);
    if (!buffer) {
        return false;
    }
    struct wlr_render_pass *pass = wlr_renderer_begin_buffer_pass(server->renderer, buffer, NULL);
    bool rendered = false;
    if (pass) {
        const struct wlr_render_rect_options rectangle = {
            .box = {.width = buffer->width, .height = buffer->height},
            .color = {.a = 1},
            .blend_mode = WLR_RENDER_BLEND_MODE_NONE};
        wlr_render_pass_add_rect(pass, &rectangle);
        rendered = wlr_render_pass_submit(pass);
        if (rendered) {
            wlr_output_state_set_buffer(state, buffer);
        }
    }
    wlr_buffer_unlock(buffer);
    return rendered;
}

static bool commitBackendOutputState(
    struct Output *output,
    const struct wlr_output_state *state) {
    struct Server *server = output->server;
    if (!server->locked) {
        return wlr_output_commit_state(output->device, state);
    }
    if (state->committed & WLR_OUTPUT_STATE_BUFFER) {
        return false;
    }
    const bool enabled = state->committed & WLR_OUTPUT_STATE_ENABLED ? state->enabled : output->device->enabled;
    if (!enabled) {
        return wlr_output_commit_state(output->device, state);
    }
    struct wlr_output_state secure;
    wlr_output_state_init(&secure);
    struct wlr_swapchain *swapchain = NULL;
    const bool committed = wlr_output_state_copy(&secure, state) &&
                           wlr_output_configure_primary_swapchain(output->device, &secure, &swapchain) &&
                           prepareBlackOutput(server, &secure, swapchain) &&
                           wlr_output_commit_state(output->device, &secure);
    if (committed) {
        if (output->device->swapchain != swapchain) {
            wlr_swapchain_destroy(output->device->swapchain);
            output->device->swapchain = swapchain;
        }
        wlr_swapchain_set_buffer_submitted(swapchain, secure.buffer);
    } else if (swapchain) {
        wlr_swapchain_destroy(swapchain);
    }
    wlr_output_state_finish(&secure);
    return committed;
}

static void updateOutputPower(struct Server *server) {
    bool changed = false;
    const bool applying = server->applyingOutputConfiguration;
    server->applyingOutputConfiguration = true;
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        const char *name = output->device->name;
        const bool internal = strncmp(name, "eDP-", 4) == 0 || strncmp(name, "LVDS-", 5) == 0 ||
                              strncmp(name, "DSI-", 4) == 0;
        const bool off = outputEnabled(output) &&
                         (server->idleBlanked || (internal && server->lidClosed && server->idleSettings[3]));
        if (off == output->powerOff) {
            continue;
        }
        struct wlr_output_state state;
        wlr_output_state_init(&state);
        wlr_output_state_set_enabled(&state, !off);
        if (off) {
            output->powerMode = output->device->current_mode;
            output->powerWidth = output->device->width;
            output->powerHeight = output->device->height;
            output->powerRefresh = output->device->refresh;
        } else if (output->powerMode) {
            wlr_output_state_set_mode(&state, output->powerMode);
        } else if (output->powerWidth > 0 && output->powerHeight > 0) {
            wlr_output_state_set_custom_mode(&state, output->powerWidth, output->powerHeight, output->powerRefresh);
        }
        if (commitBackendOutputState(output, &state)) {
            changed = true;
            output->powerOff = off;
            output->lockCommitPending = false;
            output->lockPresented = false;
            if (!off) {
                wlr_damage_ring_add_whole(&output->sceneOutput->damage_ring);
                wlr_output_schedule_frame(output->device);
            }
        }
        wlr_output_state_finish(&state);
    }
    server->applyingOutputConfiguration = applying;
    if (changed) {
        updateLockLayout(server);
    }
}

static int64_t idleClock(void) {
    struct timespec now = {0};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void notifyActivity(struct Server *server) {
    server->lastActivity = idleClock();
    server->nextIdleLockAttempt = 0;
    wlr_idle_notifier_v1_notify_activity(server->idleNotifier, server->seat);
    if (server->idleBlanked) {
        server->idleBlanked = false;
        updateOutputPower(server);
    }
}

static const char *const idleSettingKeys[] = {"idle-lock", "idle-output-off", "lid-lock", "lid-output-off"};

static bool commitOutputConfiguration(
    struct Server *server,
    const struct wlr_output_configuration_v1 *config,
    bool apply,
    bool *commitAttempted) {
    size_t count = 0;
    struct wlr_backend_output_state *states = wlr_output_configuration_v1_build_state(config, &count);
    if (!states) {
        return wl_list_empty(&config->heads);
    }
    struct wlr_output_swapchain_manager swapchains;
    wlr_output_swapchain_manager_init(&swapchains, server->backend);
    bool ok = wlr_output_swapchain_manager_prepare(&swapchains, states, count);
    if (ok && apply) {
        for (size_t i = 0; i < count; ++i) {
            struct wlr_backend_output_state *state = &states[i];
            struct wlr_swapchain *swapchain = wlr_output_swapchain_manager_get_swapchain(&swapchains, state->output);
            if (!swapchain) {
                continue;
            }
            struct Output *output = lookupOutput(server, state->output);
            if (server->locked || !state->output->enabled) {
                ok = prepareBlackOutput(server, &state->base, swapchain);
            } else {
                const struct wlr_scene_output_state_options options = {.swapchain = swapchain};
                ok = wlr_scene_output_build_state(output->sceneOutput, &state->base, &options);
            }
            if (!ok) {
                break;
            }
        }
        if (ok) {
            *commitAttempted = true;
            ok = wlr_backend_commit(server->backend, states, count);
            if (ok) {
                for (size_t i = 0; i < count; ++i) {
                    struct wlr_swapchain *swapchain = wlr_output_swapchain_manager_get_swapchain(
                        &swapchains,
                        states[i].output);
                    if (swapchain && states[i].base.buffer) {
                        wlr_swapchain_set_buffer_submitted(swapchain, states[i].base.buffer);
                    }
                }
                wlr_output_swapchain_manager_apply(&swapchains);
            }
        }
    }
    for (size_t i = 0; i < count; ++i) {
        wlr_output_state_finish(&states[i].base);
    }
    wlr_output_swapchain_manager_finish(&swapchains);
    free(states);
    return ok;
}

static bool applyOutputConfiguration(
    struct Server *server,
    const struct wlr_output_configuration_v1 *config) {
    if (!validOutputConfiguration(server, config) || !commitOutputConfiguration(server, config, false, NULL)) {
        return false;
    }
    struct wlr_output_configuration_v1 *previous = currentOutputConfiguration(server);
    if (!previous) {
        return false;
    }
    bool commitAttempted = false;
    server->applyingOutputConfiguration = true;
    bool ok = commitOutputConfiguration(server, config, true, &commitAttempted);
    if (ok) {
        struct Output *output;
        wl_list_for_each(output, &server->outputs, link) { output->powerOff = false; }
        ok = synchronizeOutputLayout(server, config);
    }
    if (!ok) {
        if (commitAttempted) {
            bool rollbackAttempted = false;
            server->applyingOutputConfiguration = true;
            if (!commitOutputConfiguration(server, previous, true, &rollbackAttempted)) {
                wlr_log(WLR_ERROR, "Could not restore the previous output configuration");
            } else {
                struct Output *output;
                wl_list_for_each(output, &server->outputs, link) { output->powerOff = false; }
            }
        }
        synchronizeOutputLayout(server, previous);
    }
    updateOutputPower(server);
    wlr_output_configuration_v1_destroy(previous);
    return ok;
}

struct DisplayProfileOutput {
    struct wlr_output *device;
    char *identity;
};

static const char *outputIdentityPart(const char *part) { return part ? part : ""; }

static bool sameOutputIdentity(
    const struct wlr_output *first,
    const struct wlr_output *second) {
    return strcmp(outputIdentityPart(first->make), outputIdentityPart(second->make)) == 0 &&
           strcmp(outputIdentityPart(first->model), outputIdentityPart(second->model)) == 0 &&
           strcmp(outputIdentityPart(first->serial), outputIdentityPart(second->serial)) == 0;
}

static int compareDisplayProfileOutputs(
    const void *left,
    const void *right) {
    const struct DisplayProfileOutput *first = left;
    const struct DisplayProfileOutput *second = right;
    return strcmp(first->identity, second->identity);
}

static struct json_object *displayProfileTopology(
    struct Server *server,
    struct DisplayProfileOutput *outputs,
    size_t count) {
    struct json_object *topology = json_object_new_array();
    if (!topology) {
        return NULL;
    }
    size_t index = 0;
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        struct wlr_output *device = output->device;
        bool useConnector = !*outputIdentityPart(device->serial);
        struct Output *other;
        wl_list_for_each(other, &server->outputs, link) {
            if (other != output && sameOutputIdentity(device, other->device)) {
                useConnector = true;
                break;
            }
        }
        struct json_object *identity = json_object_new_array();
        if (identity) {
            json_object_array_add(identity, json_object_new_string(outputIdentityPart(device->make)));
            json_object_array_add(identity, json_object_new_string(outputIdentityPart(device->model)));
            json_object_array_add(identity, json_object_new_string(outputIdentityPart(device->serial)));
            json_object_array_add(identity, json_object_new_string(useConnector ? device->name : ""));
            outputs[index].identity = strdup(json_object_to_json_string_ext(identity, JSON_C_TO_STRING_PLAIN));
            json_object_put(identity);
        }
        if (!outputs[index].identity) {
            json_object_put(topology);
            return NULL;
        }
        outputs[index++].device = device;
    }
    qsort(outputs, count, sizeof(*outputs), compareDisplayProfileOutputs);
    for (size_t i = 0; i < count; ++i) {
        if (json_object_array_add(topology, json_object_new_string(outputs[i].identity)) != 0) {
            json_object_put(topology);
            return NULL;
        }
    }
    return topology;
}

static void destroyDisplayProfileOutputs(
    struct DisplayProfileOutput *outputs,
    size_t count) {
    for (size_t i = 0; i < count; ++i) {
        free(outputs[i].identity);
    }
    free(outputs);
}

static struct json_object *serializeDisplayConfiguration(
    struct Server *server,
    const struct DisplayProfileOutput *outputs,
    size_t count) {
    struct json_object *settings = json_object_new_array();
    struct wlr_output_configuration_v1 *current = currentOutputConfiguration(server);
    bool complete = settings && current;
    for (size_t i = 0; complete && i < count; ++i) {
        const struct wlr_output_head_v1_state *head = findOutputHead(current, outputs[i].device);
        struct json_object *entry = json_object_new_array();
        if (!entry || !head) {
            json_object_put(entry);
            complete = false;
            break;
        }
        const int fields[] = {
            head->enabled,
            head->x,
            head->y,
            head->mode ? head->mode->width : head->custom_mode.width,
            head->mode ? head->mode->height : head->custom_mode.height,
            head->mode ? head->mode->refresh : head->custom_mode.refresh,
            head->transform,
            head->adaptive_sync_enabled,
            head->mode != NULL,
        };
        for (size_t field = 0; field < sizeof(fields) / sizeof(*fields); ++field) {
            json_object_array_add(entry, json_object_new_int(fields[field]));
        }
        json_object_array_add(entry, json_object_new_double(head->scale));
        json_object_array_add(entry, json_object_new_int(head->enabled && server->primaryOutput == outputs[i].device));
        complete = json_object_array_add(settings, entry) == 0;
        if (!complete) {
            json_object_put(entry);
        }
    }
    if (current) {
        wlr_output_configuration_v1_destroy(current);
    }
    if (!complete) {
        json_object_put(settings);
        return NULL;
    }
    return settings;
}

static char *displayProfileKey(
    const char *topology,
    const char *name) {
    const size_t size = strlen(topology) + strlen(name) + 2;
    char *key = malloc(size);
    if (key) {
        snprintf(key, size, "%s\n%s", topology, name);
    }
    return key;
}

static bool saveDisplayProfile(
    struct Server *server,
    const char *name) {
    const size_t count = wl_list_length(&server->outputs);
    if (!server->displayProfiles || !count) {
        return false;
    }
    struct DisplayProfileOutput *outputs = calloc(count, sizeof(*outputs));
    if (!outputs) {
        return false;
    }
    struct json_object *topology = displayProfileTopology(server, outputs, count);
    struct json_object *settings = topology ? serializeDisplayConfiguration(server, outputs, count) : NULL;
    const char *base = topology ? json_object_to_json_string_ext(topology, JSON_C_TO_STRING_PLAIN) : NULL;
    char *key = name && base ? displayProfileKey(base, name) : NULL;
    const bool saved = settings && (!name || key) &&
                       etabli_display_profiles_save(
                           server->displayProfiles,
                           name ? key : base,
                           json_object_to_json_string_ext(settings, JSON_C_TO_STRING_PLAIN));
    free(key);
    json_object_put(settings);
    json_object_put(topology);
    destroyDisplayProfileOutputs(outputs, count);
    return saved;
}

static bool readDisplayProfileHead(
    struct wlr_output_configuration_v1 *configuration,
    struct wlr_output *device,
    struct json_object *entry) {
    int fields[9];
    if (!json_object_is_type(entry, json_type_array) ||
        (json_object_array_length(entry) != 10 && json_object_array_length(entry) != 11)) {
        return false;
    }
    for (size_t i = 0; i < sizeof(fields) / sizeof(*fields); ++i) {
        struct json_object *field = json_object_array_get_idx(entry, i);
        if (!json_object_is_type(field, json_type_int)) {
            return false;
        }
        const int64_t value = json_object_get_int64(field);
        if (value < INT32_MIN || value > INT32_MAX) {
            return false;
        }
        fields[i] = value;
    }
    struct json_object *scale = json_object_array_get_idx(entry, 9);
    if (!json_object_is_type(scale, json_type_double) && !json_object_is_type(scale, json_type_int)) {
        return false;
    }
    struct wlr_output_configuration_head_v1 *head = wlr_output_configuration_head_v1_create(configuration, device);
    if (!head) {
        return false;
    }
    head->state.enabled = fields[0];
    head->state.x = fields[1];
    head->state.y = fields[2];
    if (!head->state.enabled) {
        return true;
    }
    head->state.transform = fields[6];
    head->state.adaptive_sync_enabled = fields[7];
    head->state.scale = json_object_get_double(scale);
    head->state.mode = NULL;
    if (fields[8]) {
        struct wlr_output_mode *mode;
        wl_list_for_each(mode, &device->modes, link) {
            if (mode->width == fields[3] && mode->height == fields[4] && mode->refresh == fields[5]) {
                head->state.mode = mode;
                return true;
            }
        }
        return false;
    }
    head->state.custom_mode.width = fields[3];
    head->state.custom_mode.height = fields[4];
    head->state.custom_mode.refresh = fields[5];
    return fields[3] > 0 && fields[4] > 0 && fields[5] >= 0;
}

static struct wlr_output_configuration_v1 *parseDisplayConfiguration(
    const struct DisplayProfileOutput *outputs,
    size_t count,
    const char *saved,
    struct wlr_output **primary) {
    struct json_object *document = json_tokener_parse(saved);
    struct json_object *settings = document;
    if (json_object_is_type(document, json_type_object)) {
        json_object_object_get_ex(document, "outputs", &settings);
    }
    *primary = NULL;
    struct wlr_output_configuration_v1 *configuration = wlr_output_configuration_v1_create();
    bool complete = configuration && json_object_is_type(settings, json_type_array) &&
                    json_object_array_length(settings) == count;
    bool enabled = false;
    for (size_t i = 0; complete && i < count; ++i) {
        complete = readDisplayProfileHead(configuration, outputs[i].device, json_object_array_get_idx(settings, i));
        if (complete && findOutputHead(configuration, outputs[i].device)->enabled) {
            enabled = true;
            if (json_object_get_int(json_object_array_get_idx(json_object_array_get_idx(settings, i), 10))) {
                if (*primary) {
                    complete = false;
                } else {
                    *primary = outputs[i].device;
                }
            }
        }
    }
    json_object_put(document);
    if ((!complete || !enabled) && configuration) {
        wlr_output_configuration_v1_destroy(configuration);
        configuration = NULL;
    }
    return configuration;
}

static char *displayAutomaticKey(const char *topology) { return displayProfileKey(topology, ""); }

static bool restoreDisplayProfile(struct Server *server) {
    const size_t count = wl_list_length(&server->outputs);
    if (!server->displayProfiles || !count) {
        return false;
    }
    struct DisplayProfileOutput *outputs = calloc(count, sizeof(*outputs));
    if (!outputs) {
        return false;
    }
    bool restored = false;
    struct json_object *topology = displayProfileTopology(server, outputs, count);
    if (topology) {
        const char *base = json_object_to_json_string_ext(topology, JSON_C_TO_STRING_PLAIN);
        char *automaticKey = displayAutomaticKey(base);
        const char *automatic = automaticKey ? etabli_display_profiles_find(server->displayProfiles, automaticKey)
                                             : NULL;
        const bool lastLayout = !automatic || strcmp(automatic, "\t") == 0;
        char *key = !lastLayout && *automatic ? displayProfileKey(base, automatic) : NULL;
        const char *saved = key          ? etabli_display_profiles_find(server->displayProfiles, key)
                            : lastLayout ? etabli_display_profiles_find(server->displayProfiles, base)
                                         : NULL;
        if (saved) {
            struct wlr_output *primary;
            struct wlr_output_configuration_v1 *configuration = parseDisplayConfiguration(
                outputs,
                count,
                saved,
                &primary);
            struct wlr_output *previousPrimary = server->primaryOutput;
            server->primaryOutput = primary;
            restored = configuration && applyOutputConfiguration(server, configuration);
            if (!restored) {
                server->primaryOutput = previousPrimary;
                wlr_log(WLR_ERROR, "Could not restore the saved display profile");
            }
            if (configuration) {
                wlr_output_configuration_v1_destroy(configuration);
            }
        }
        free(key);
        free(automaticKey);
    }
    json_object_put(topology);
    destroyDisplayProfileOutputs(outputs, count);
    return restored;
}

static void finishDisplayPreview(
    struct Server *server,
    bool revert) {
    if (!server->displayPreviewOwner) {
        return;
    }
    wl_event_source_remove(server->displayPreviewTimer);
    struct wlr_output_configuration_v1 *previous = server->displayPreviewPrevious;
    server->displayPreviewOwner = NULL;
    server->displayPreviewTimer = NULL;
    server->displayPreviewPrevious = NULL;
    struct wlr_output *primary = server->primaryOutput;
    if (revert) {
        struct wlr_output_configuration_v1 *remaining = currentOutputConfiguration(server);
        bool hasEnabled = false;
        if (remaining) {
            struct wlr_output_configuration_head_v1 *head;
            wl_list_for_each(head, &remaining->heads, link) {
                const struct wlr_output_head_v1_state *saved = findOutputHead(previous, head->state.output);
                if (saved) {
                    head->state = *saved;
                }
                hasEnabled |= head->state.enabled;
            }
        }
        struct Output *oldPrimary = lookupOutput(server, server->displayPreviewPrimary);
        server->primaryOutput = oldPrimary ? oldPrimary->device : NULL;
        if (remaining && hasEnabled && !applyOutputConfiguration(server, remaining)) {
            server->primaryOutput = primary;
            wlr_log(WLR_ERROR, "Could not revert the display preview");
        }
        if (remaining) {
            wlr_output_configuration_v1_destroy(remaining);
        }
    }
    server->displayPreviewPrimary = NULL;
    wlr_output_configuration_v1_destroy(previous);
}

static int expireDisplayPreview(void *data) {
    finishDisplayPreview(data, true);
    return 0;
}

static bool startDisplayPreview(
    struct Server *server,
    struct wl_resource *resource,
    const struct wlr_output_configuration_v1 *configuration,
    struct wlr_output *primary) {
    if (server->locked || server->displayPreviewOwner || !configuration || server->outputTopologyChanged) {
        return false;
    }
    struct wlr_output_configuration_v1 *previous = currentOutputConfiguration(server);
    if (!previous) {
        return false;
    }
    struct wl_event_source *timer = wl_event_loop_add_timer(
        wl_display_get_event_loop(server->display),
        expireDisplayPreview,
        server);
    struct wlr_output *previousPrimary = server->primaryOutput;
    server->primaryOutput = primary;
    if (!timer || wl_event_source_timer_update(timer, 15000) != 0 || !applyOutputConfiguration(server, configuration)) {
        if (timer) {
            wl_event_source_remove(timer);
        }
        server->primaryOutput = previousPrimary;
        wlr_output_configuration_v1_destroy(previous);
        return false;
    }
    server->displayPreviewPrimary = previousPrimary;
    server->displayPreviewOwner = resource;
    server->displayPreviewTimer = timer;
    server->displayPreviewPrevious = previous;
    return true;
}

static void addDisplayProfileName(
    void *data,
    const char *name) {
    if (*name) {
        json_object_array_add(data, json_object_new_string(name));
    }
}

static void displaySettingsState(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    const size_t count = wl_list_length(&server->outputs);
    struct DisplayProfileOutput *outputs = calloc(count, sizeof(*outputs));
    struct json_object *snapshot = json_object_new_object();
    struct json_object *topology = outputs ? displayProfileTopology(server, outputs, count) : NULL;
    if (!snapshot) {
        goto cleanup;
    }
    if (topology) {
        const char *base = json_object_to_json_string_ext(topology, JSON_C_TO_STRING_PLAIN);
        char *automaticKey = displayAutomaticKey(base);
        const char *automatic = automaticKey && server->displayProfiles
                                    ? etabli_display_profiles_find(server->displayProfiles, automaticKey)
                                    : NULL;
        json_object_object_add(snapshot, "automatic", json_object_new_string(automatic ? automatic : "\t"));
        struct json_object *profiles = json_object_new_array();
        if (profiles && automaticKey && server->displayProfiles) {
            etabli_display_profiles_visit(server->displayProfiles, automaticKey, addDisplayProfileName, profiles);
        }
        free(automaticKey);
        json_object_object_add(snapshot, "profiles", profiles);
        json_object_object_add(snapshot, "settings", serializeDisplayConfiguration(server, outputs, count));
        struct json_object *devices = json_object_new_array();
        if (devices) {
            for (size_t i = 0; i < count; ++i) {
                struct wlr_output *device = outputs[i].device;
                struct json_object *entry = json_object_new_object();
                struct json_object *modes = json_object_new_array();
                if (entry && modes) {
                    struct wlr_output_mode *mode;
                    wl_list_for_each(mode, &device->modes, link) {
                        struct json_object *dimensions = json_object_new_array();
                        if (dimensions) {
                            json_object_array_add(dimensions, json_object_new_int(mode->width));
                            json_object_array_add(dimensions, json_object_new_int(mode->height));
                            json_object_array_add(dimensions, json_object_new_int(mode->refresh));
                            json_object_array_add(modes, dimensions);
                        }
                    }
                    json_object_object_add(entry, "name", json_object_new_string(device->name));
                    json_object_object_add(
                        entry,
                        "description",
                        json_object_new_string(outputIdentityPart(device->description)));
                    json_object_object_add(entry, "modes", modes);
                    json_object_array_add(devices, entry);
                } else {
                    json_object_put(entry);
                    json_object_put(modes);
                }
            }
        }
        json_object_object_add(snapshot, "devices", devices);
    }
    const char *prompt = server->displayProfiles
                             ? etabli_display_profiles_find(server->displayProfiles, "prompt-new-outputs")
                             : NULL;
    json_object_object_add(snapshot, "prompt", json_object_new_boolean(prompt && *prompt == '1'));
    json_object_object_add(snapshot, "preview", json_object_new_boolean(server->displayPreviewOwner == resource));
    const char *payload = json_object_to_json_string_ext(snapshot, JSON_C_TO_STRING_PLAIN);
    if (payload) {
        size_t remaining = strlen(payload);
        while (remaining) {
            const size_t size = remaining > 3000 ? 3000 : remaining;
            struct wl_array part = {.size = size, .alloc = size, .data = (void *)payload};
            etabli_display_settings_manager_v1_send_state_part(resource, &part);
            payload += size;
            remaining -= size;
        }
    }
    etabli_display_settings_manager_v1_send_state_done(resource, server->displaySettingsRevision);
cleanup:
    json_object_put(snapshot);
    json_object_put(topology);
    if (outputs) {
        destroyDisplayProfileOutputs(outputs, count);
    }
}

static void displaySettingsPreview(
    struct wl_client *client,
    struct wl_resource *resource,
    uint32_t revision,
    const char *payload) {
    struct Server *server = wl_resource_get_user_data(resource);
    const size_t count = wl_list_length(&server->outputs);
    bool ok = false;
    if (count && revision == server->displaySettingsRevision) {
        struct DisplayProfileOutput *outputs = calloc(count, sizeof(*outputs));
        if (outputs) {
            struct json_object *topology = displayProfileTopology(server, outputs, count);
            struct wlr_output *primary = NULL;
            struct wlr_output_configuration_v1
                *configuration = topology ? parseDisplayConfiguration(outputs, count, payload, &primary) : NULL;
            ok = startDisplayPreview(server, resource, configuration, primary);
            if (configuration) {
                wlr_output_configuration_v1_destroy(configuration);
            }
            json_object_put(topology);
            destroyDisplayProfileOutputs(outputs, count);
        }
    }
    etabli_display_settings_manager_v1_send_result(resource, ok);
}

static void displaySettingsConfirm(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    bool ok = server->displayPreviewOwner == resource;
    if (ok) {
        ok = saveDisplayProfile(server, NULL);
        finishDisplayPreview(server, !ok);
    }
    etabli_display_settings_manager_v1_send_result(resource, ok);
}

static void displaySettingsRevert(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    const bool ok = server->displayPreviewOwner == resource;
    if (ok) {
        finishDisplayPreview(server, true);
    }
    etabli_display_settings_manager_v1_send_result(resource, ok);
}

static void displaySettingsIdentify(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    etabli_display_settings_manager_v1_send_result(resource, identifyDisplays(server));
}

static bool validDisplayProfileName(const char *name) {
    return name && *name && strlen(name) <= 128 && !strchr(name, '\n') && !strchr(name, '\r') && !strchr(name, '\t');
}

static void displaySettingsSave(
    struct wl_client *client,
    struct wl_resource *resource,
    const char *name) {
    struct Server *server = wl_resource_get_user_data(resource);
    const bool ok = !server->displayPreviewOwner && validDisplayProfileName(name) && saveDisplayProfile(server, name);
    etabli_display_settings_manager_v1_send_result(resource, ok);
}

enum DisplayProfileAction {
    DISPLAY_PROFILE_LOAD,
    DISPLAY_PROFILE_RENAME,
    DISPLAY_PROFILE_DELETE,
    DISPLAY_PROFILE_AUTOMATIC,
};

static bool manageDisplayProfile(
    struct wl_resource *resource,
    enum DisplayProfileAction action,
    const char *name,
    const char *newName) {
    struct Server *server = wl_resource_get_user_data(resource);
    const size_t count = wl_list_length(&server->outputs);
    const bool automaticDefault = action == DISPLAY_PROFILE_AUTOMATIC && (!*name || strcmp(name, "\t") == 0);
    if (!server->displayProfiles || !count || server->displayPreviewOwner ||
        (!validDisplayProfileName(name) && !automaticDefault) ||
        (action == DISPLAY_PROFILE_RENAME && !validDisplayProfileName(newName))) {
        return false;
    }
    struct DisplayProfileOutput *outputs = calloc(count, sizeof(*outputs));
    if (!outputs) {
        return false;
    }
    bool ok = false;
    struct json_object *topology = displayProfileTopology(server, outputs, count);
    if (topology) {
        const char *base = json_object_to_json_string_ext(topology, JSON_C_TO_STRING_PLAIN);
        char *key = displayProfileKey(base, name);
        char *automaticKey = displayAutomaticKey(base);
        const char *saved = key && *name ? etabli_display_profiles_find(server->displayProfiles, key) : NULL;
        const char *automatic = automaticKey ? etabli_display_profiles_find(server->displayProfiles, automaticKey)
                                             : NULL;
        const bool selected = automatic && strcmp(automatic, name) == 0;
        if (action == DISPLAY_PROFILE_AUTOMATIC && automaticKey && (saved || automaticDefault)) {
            ok = etabli_display_profiles_save(server->displayProfiles, automaticKey, name);
        } else if (saved && action == DISPLAY_PROFILE_LOAD) {
            struct wlr_output *primary;
            struct wlr_output_configuration_v1 *configuration = parseDisplayConfiguration(
                outputs,
                count,
                saved,
                &primary);
            ok = startDisplayPreview(server, resource, configuration, primary);
            if (configuration) {
                wlr_output_configuration_v1_destroy(configuration);
            }
        } else if (saved && action == DISPLAY_PROFILE_DELETE) {
            ok = etabli_display_profiles_edit(server->displayProfiles, key, NULL, selected ? automaticKey : NULL, "");
        } else if (saved && action == DISPLAY_PROFILE_RENAME) {
            char *renamed = displayProfileKey(base, newName);
            ok = renamed && etabli_display_profiles_edit(
                                server->displayProfiles,
                                key,
                                renamed,
                                selected ? automaticKey : NULL,
                                newName);
            free(renamed);
        }
        free(automaticKey);
        free(key);
    }
    json_object_put(topology);
    destroyDisplayProfileOutputs(outputs, count);
    return ok;
}

static void displaySettingsLoad(
    struct wl_client *client,
    struct wl_resource *resource,
    const char *name) {
    etabli_display_settings_manager_v1_send_result(
        resource,
        manageDisplayProfile(resource, DISPLAY_PROFILE_LOAD, name, NULL));
}

static void displaySettingsRename(
    struct wl_client *client,
    struct wl_resource *resource,
    const char *name,
    const char *newName) {
    etabli_display_settings_manager_v1_send_result(
        resource,
        manageDisplayProfile(resource, DISPLAY_PROFILE_RENAME, name, newName));
}

static void displaySettingsDelete(
    struct wl_client *client,
    struct wl_resource *resource,
    const char *name) {
    etabli_display_settings_manager_v1_send_result(
        resource,
        manageDisplayProfile(resource, DISPLAY_PROFILE_DELETE, name, NULL));
}

static void displaySettingsAutomatic(
    struct wl_client *client,
    struct wl_resource *resource,
    const char *name) {
    etabli_display_settings_manager_v1_send_result(
        resource,
        manageDisplayProfile(resource, DISPLAY_PROFILE_AUTOMATIC, name, NULL));
}

static void displaySettingsPrompt(
    struct wl_client *client,
    struct wl_resource *resource,
    uint32_t enabled) {
    struct Server *server = wl_resource_get_user_data(resource);
    const bool ok = server->displayProfiles &&
                    etabli_display_profiles_save(server->displayProfiles, "prompt-new-outputs", enabled ? "1" : "0");
    etabli_display_settings_manager_v1_send_result(resource, ok);
}

static void getIdleSettings(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    for (uint32_t key = 0; key < 4; ++key) {
        etabli_idle_settings_manager_v1_send_idle_setting(resource, key, server->idleSettings[key]);
    }
}

static void setIdleSetting(
    struct wl_client *client,
    struct wl_resource *resource,
    uint32_t key,
    uint32_t value) {
    struct Server *server = wl_resource_get_user_data(resource);
    pid_t pid = 0;
    wl_client_get_credentials(client, &pid, NULL, NULL);
    if (pid <= 0 || pid != server->desktopSession->pid || key >= 4 || value > (key < 2 ? 1440u : 1u) ||
        server->locked) {
        getIdleSettings(client, resource);
        return;
    }
    char setting[16];
    snprintf(setting, sizeof(setting), "%u", value);
    if (server->displayProfiles &&
        etabli_display_profiles_save(server->displayProfiles, idleSettingKeys[key], setting)) {
        server->idleSettings[key] = value;
        notifyActivity(server);
        updateOutputPower(server);
        struct wl_resource *target;
        wl_resource_for_each(target, &server->idleSettingsResources) {
            etabli_idle_settings_manager_v1_send_idle_setting(target, key, value);
        }
    } else {
        getIdleSettings(client, resource);
    }
}

static void displaySettingsDestroy(
    struct wl_client *client,
    struct wl_resource *resource) {
    wl_resource_destroy(resource);
}

static void idleSettingsDisconnected(struct wl_resource *resource) { wl_list_remove(wl_resource_get_link(resource)); }

static void bindIdleSettings(
    struct wl_client *client,
    void *data,
    uint32_t version,
    uint32_t id) {
    struct wl_resource *resource = wl_resource_create(client, &etabli_idle_settings_manager_v1_interface, version, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    static const struct etabli_idle_settings_manager_v1_interface implementation = {
        .destroy = displaySettingsDestroy,
        .get_idle_settings = getIdleSettings,
        .set_idle_setting = setIdleSetting,
    };
    struct Server *server = data;
    wl_list_insert(&server->idleSettingsResources, wl_resource_get_link(resource));
    wl_resource_set_implementation(resource, &implementation, server, idleSettingsDisconnected);
}

static void displaySettingsDisconnected(struct wl_resource *resource) {
    wl_list_remove(wl_resource_get_link(resource));
    struct Server *server = wl_resource_get_user_data(resource);
    if (server->displayPreviewOwner == resource) {
        finishDisplayPreview(server, true);
    }
}

static void bindDisplaySettings(
    struct wl_client *client,
    void *data,
    uint32_t version,
    uint32_t id) {
    struct wl_resource *resource = wl_resource_create(
        client,
        &etabli_display_settings_manager_v1_interface,
        version,
        id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    static const struct etabli_display_settings_manager_v1_interface implementation = {
        .destroy = displaySettingsDestroy,
        .get_state = displaySettingsState,
        .preview = displaySettingsPreview,
        .confirm = displaySettingsConfirm,
        .revert = displaySettingsRevert,
        .identify = displaySettingsIdentify,
        .save_profile = displaySettingsSave,
        .load_profile = displaySettingsLoad,
        .rename_profile = displaySettingsRename,
        .delete_profile = displaySettingsDelete,
        .set_automatic_profile = displaySettingsAutomatic,
        .set_prompt = displaySettingsPrompt,
    };
    struct Server *server = data;
    wl_list_insert(&server->displaySettingsResources, wl_resource_get_link(resource));
    wl_resource_set_implementation(resource, &implementation, data, displaySettingsDisconnected);
}

static void handleOutputConfiguration(
    struct Server *server,
    struct wlr_output_configuration_v1 *config,
    bool apply) {
    const bool ok = apply ? !server->displayPreviewOwner && applyOutputConfiguration(server, config)
                          : validOutputConfiguration(server, config) &&
                                commitOutputConfiguration(server, config, false, NULL);
    if (ok) {
        if (apply) {
            server->outputTopologyChanged = false;
            if (!saveDisplayProfile(server, NULL)) {
                wlr_log(WLR_ERROR, "Could not save the display profile");
            }
        }
        wlr_output_configuration_v1_send_succeeded(config);
    } else {
        wlr_output_configuration_v1_send_failed(config);
    }
    wlr_output_configuration_v1_destroy(config);
    if (apply && server->outputConfigurationIdle) {
        wl_event_source_remove(server->outputConfigurationIdle);
        publishOutputConfiguration(server);
    }
}

static void outputApply(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, outputApply);
    handleOutputConfiguration(server, data, true);
}

static void outputTest(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, outputTest);
    handleOutputConfiguration(server, data, false);
}

static void setViewOutput(
    struct View *view,
    struct wlr_output *output) {
    if (view->output == output) {
        return;
    }
    if (view->handle && view->output) {
        wlr_foreign_toplevel_handle_v1_output_leave(view->handle, view->output);
    }
    view->output = output;
    if (view->handle && output) {
        wlr_foreign_toplevel_handle_v1_output_enter(view->handle, output);
    }
}

static struct wlr_box viewBox(struct View *view) {
    struct wlr_box box = {0};
    if (view->toplevel) {
        wlr_xdg_surface_get_geometry(view->toplevel->base, &box);
    }
#ifdef ETABLI_XWAYLAND
    else {
        box.width = view->xsurface->width;
        box.height = view->xsurface->height;
    }
#endif
    wlr_scene_node_coords(&view->tree->node, &box.x, &box.y);
    return box;
}

static void destroyDecorationBuffer(struct wlr_buffer *buffer) {
    struct DecorationBuffer *decoration = wl_container_of(buffer, decoration, base);
    free(decoration);
}

static bool accessDecorationBuffer(
    struct wlr_buffer *buffer,
    uint32_t flags,
    void **data,
    uint32_t *format,
    size_t *stride) {
    if (flags & WLR_BUFFER_DATA_PTR_ACCESS_WRITE) {
        return false;
    }
    struct DecorationBuffer *decoration = wl_container_of(buffer, decoration, base);
    *data = decoration->pixels;
    *format = DRM_FORMAT_ARGB8888;
    *stride = (size_t)buffer->width * 4;
    return true;
}

static void endDecorationBufferAccess(struct wlr_buffer *buffer) { (void)buffer; }

static const struct wlr_buffer_impl decorationBufferImpl = {
    .destroy = destroyDecorationBuffer,
    .begin_data_ptr_access = accessDecorationBuffer,
    .end_data_ptr_access = endDecorationBufferAccess,
};

static void setDefaultCursor(struct Server *server) {
    server->decorationCursorActive = false;
    wlr_cursor_set_xcursor(server->cursor, server->cursorTheme, "default");
}

static void setDecorationCursor(
    struct Server *server,
    uint32_t edges) {
    const bool horizontal = edges & (WLR_EDGE_LEFT | WLR_EDGE_RIGHT);
    const bool vertical = edges & (WLR_EDGE_TOP | WLR_EDGE_BOTTOM);
    enum DecorationCursor shape = DECORATION_CURSOR_ARROW;
    if (horizontal && vertical) {
        shape = edges == (WLR_EDGE_LEFT | WLR_EDGE_TOP) || edges == (WLR_EDGE_RIGHT | WLR_EDGE_BOTTOM)
                    ? DECORATION_CURSOR_NWSE
                    : DECORATION_CURSOR_NESW;
    } else if (horizontal) {
        shape = DECORATION_CURSOR_HORIZONTAL;
    } else if (vertical) {
        shape = DECORATION_CURSOR_VERTICAL;
    }

    int size, hotX, hotY;
    const bool mirror = shape == DECORATION_CURSOR_NESW;
    const uint32_t *pixels = etabli_decoration_cursor(mirror ? DECORATION_CURSOR_NWSE : shape, &size, &hotX, &hotY);
    if (server->decorationCursorActive && server->decorationCursorEdges == edges &&
        server->decorationCursorPixels == pixels) {
        return;
    }
    struct DecorationBuffer *buffer = pixels ? malloc(sizeof(*buffer) + (size_t)size * size * 4) : NULL;
    server->decorationCursorPixels = buffer ? pixels : NULL;
    if (buffer) {
        wlr_buffer_init(&buffer->base, &decorationBufferImpl, size, size);
        if (mirror) {
            uint32_t *target = (uint32_t *)buffer->pixels;
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    target[y * size + x] = pixels[y * size + size - 1 - x];
                }
            }
            hotX = size - 1 - hotX;
        } else {
            memcpy(buffer->pixels, pixels, (size_t)size * size * 4);
        }
        wlr_cursor_set_buffer(server->cursor, &buffer->base, hotX, hotY, 1);
        wlr_buffer_drop(&buffer->base);
    } else {
        const char *name = "default";
        switch (edges) {
        case WLR_EDGE_LEFT:
            name = "left_side";
            break;
        case WLR_EDGE_RIGHT:
            name = "right_side";
            break;
        case WLR_EDGE_TOP:
            name = "top_side";
            break;
        case WLR_EDGE_BOTTOM:
            name = "bottom_side";
            break;
        case WLR_EDGE_TOP | WLR_EDGE_LEFT:
            name = "top_left_corner";
            break;
        case WLR_EDGE_TOP | WLR_EDGE_RIGHT:
            name = "top_right_corner";
            break;
        case WLR_EDGE_BOTTOM | WLR_EDGE_LEFT:
            name = "bottom_left_corner";
            break;
        case WLR_EDGE_BOTTOM | WLR_EDGE_RIGHT:
            name = "bottom_right_corner";
            break;
        }
        wlr_cursor_set_xcursor(server->cursor, server->cursorTheme, name);
    }
    server->decorationCursorActive = true;
    server->decorationCursorEdges = edges;
}

static void clearDisplayIdentification(struct Server *server) {
    if (server->displayIdentificationTimer) {
        wl_event_source_remove(server->displayIdentificationTimer);
        server->displayIdentificationTimer = NULL;
    }
    if (server->displayIdentification) {
        struct Output *output;
        wl_list_for_each(output, &server->outputs, link) {
            output->displayLabel = NULL;
            output->displayLabelOverlaps = false;
        }
        wlr_scene_node_destroy(&server->displayIdentification->node);
        server->displayIdentification = NULL;
    }
}

static int expireDisplayIdentification(void *data) {
    clearDisplayIdentification(data);
    return 0;
}

static bool displayLabelAcceptsInput(
    struct wlr_scene_buffer *buffer,
    double *x,
    double *y) {
    return false;
}

static bool identifyDisplays(struct Server *server) {
    clearDisplayIdentification(server);
    const size_t count = wl_list_length(&server->outputs);
    if (server->locked || !count) {
        return false;
    }
    struct DisplayProfileOutput *outputs = calloc(count, sizeof(*outputs));
    if (!outputs) {
        return false;
    }
    struct json_object *topology = displayProfileTopology(server, outputs, count);
    bool drawn = false;
    if (!topology) {
        destroyDisplayProfileOutputs(outputs, count);
        return false;
    }
    server->displayIdentification = wlr_scene_tree_create(server->desktopScene);
    if (server->displayIdentification) {
        for (size_t i = 0; i < count; ++i) {
            struct wlr_output *device = outputs[i].device;
            if (!device->enabled) {
                continue;
            }
            struct wlr_box box;
            wlr_output_layout_get_box(server->layout, device, &box);
            const int width = box.width < 360 ? box.width : 360;
            const int height = box.height < 48 ? box.height : 48;
            if (width <= 0 || height <= 0) {
                continue;
            }
            struct DecorationBuffer *buffer = calloc(1, sizeof(*buffer) + (size_t)width * height * 4);
            if (!buffer) {
                continue;
            }
            char label[256];
            snprintf(label, sizeof(label), "%zu · %s · %d × %d", i + 1, device->name, device->width, device->height);
            cairo_surface_t *surface = cairo_image_surface_create_for_data(
                buffer->pixels,
                CAIRO_FORMAT_ARGB32,
                width,
                height,
                width * 4);
            cairo_t *cr = cairo_create(surface);
            cairo_set_source_rgb(cr, 0.12, 0.18, 0.26);
            cairo_paint(cr);
            PangoLayout *layout = pango_cairo_create_layout(cr);
            PangoFontDescription *font = pango_font_description_from_string("Sans Bold 15");
            pango_layout_set_font_description(layout, font);
            pango_layout_set_text(layout, label, -1);
            pango_layout_set_width(layout, width * PANGO_SCALE);
            pango_layout_set_alignment(layout, PANGO_ALIGN_CENTER);
            pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
            int textHeight;
            pango_layout_get_pixel_size(layout, NULL, &textHeight);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_move_to(cr, 0, (height - textHeight) / 2);
            pango_cairo_show_layout(cr, layout);
            pango_font_description_free(font);
            g_object_unref(layout);
            cairo_destroy(cr);
            cairo_surface_flush(surface);
            cairo_surface_destroy(surface);
            wlr_buffer_init(&buffer->base, &decorationBufferImpl, width, height);
            struct wlr_scene_buffer *scene = wlr_scene_buffer_create(server->displayIdentification, &buffer->base);
            wlr_buffer_drop(&buffer->base);
            if (scene) {
                scene->point_accepts_input = displayLabelAcceptsInput;
                const struct wlr_box labelBox = {
                    .x = box.x + (box.width - width) / 2,
                    .y = box.y + box.height - height,
                    .width = width,
                    .height = height};
                wlr_scene_node_set_position(&scene->node, labelBox.x, labelBox.y);
                struct Output *output = lookupOutput(server, device);
                output->displayLabel = scene;
                struct Output *other;
                wl_list_for_each(other, &server->outputs, link) {
                    struct wlr_box otherBox, overlap;
                    if (other != output && outputEnabled(other)) {
                        wlr_output_layout_get_box(server->layout, other->device, &otherBox);
                        if (wlr_box_intersection(&overlap, &labelBox, &otherBox)) {
                            output->displayLabelOverlaps = true;
                            break;
                        }
                    }
                }
                drawn = true;
            }
        }
    }
    json_object_put(topology);
    destroyDisplayProfileOutputs(outputs, count);
    if (drawn) {
        server->displayIdentificationTimer = wl_event_loop_add_timer(
            wl_display_get_event_loop(server->display),
            expireDisplayIdentification,
            server);
        if (server->displayIdentificationTimer &&
            wl_event_source_timer_update(server->displayIdentificationTimer, 4000) == 0) {
            return true;
        }
    }
    clearDisplayIdentification(server);
    return false;
}

static bool createDecoration(struct View *view) {
    view->decoration = wlr_scene_tree_create(view->tree);
    if (!view->decoration) {
        return false;
    }
    view->titleBar = wlr_scene_buffer_create(view->decoration, NULL);
    for (size_t side = 0; side < 4; ++side) {
        float color[4];
        etabli_decoration_border(side == 0, color);
        view->border[side] = wlr_scene_rect_create(view->decoration, 1, 1, color);
    }
    view->resizeBar = wlr_scene_buffer_create(view->decoration, NULL);
    if (!view->titleBar || !view->resizeBar || !view->border[0] || !view->border[1] || !view->border[2] ||
        !view->border[3]) {
        wlr_scene_node_destroy(&view->decoration->node);
        view->decoration = NULL;
        return false;
    }
    wlr_scene_node_lower_to_bottom(&view->decoration->node);
    view->decorationDirty = true;
    return true;
}

static int viewTitleHeight(const struct View *view) {
    if (view->fullscreen) {
        return 0;
    }
#ifdef ETABLI_XWAYLAND
    if (view->xsurface && (view->xsurface->decorations & WLR_XWAYLAND_SURFACE_DECORATIONS_NO_TITLE)) {
        return 0;
    }
#endif
    return etabli_decoration_height();
}

static int viewBorderSize(const struct View *view) {
    if (view->fullscreen) {
        return 0;
    }
#ifdef ETABLI_XWAYLAND
    if (view->xsurface && (view->xsurface->decorations & WLR_XWAYLAND_SURFACE_DECORATIONS_NO_BORDER)) {
        return 0;
    }
#endif
    return 1;
}

static struct ResizeLimits viewResizeLimits(const struct View *view) {
    struct ResizeLimits limits = {0};
    if (view->toplevel) {
        const struct wlr_xdg_toplevel_state *state = &view->toplevel->current;
        limits = (struct ResizeLimits){state->min_width, state->min_height, state->max_width, state->max_height};
    }
#ifdef ETABLI_XWAYLAND
    else if (view->xsurface->size_hints) {
        const xcb_size_hints_t *hints = view->xsurface->size_hints;
        if (hints->flags & XCB_ICCCM_SIZE_HINT_P_MIN_SIZE) {
            limits.minWidth = hints->min_width;
            limits.minHeight = hints->min_height;
        }
        if (hints->flags & XCB_ICCCM_SIZE_HINT_P_MAX_SIZE) {
            limits.maxWidth = hints->max_width;
            limits.maxHeight = hints->max_height;
        }
    }
#endif
    return limits;
}

static bool viewHasFixedSize(const struct View *view) {
    const struct ResizeLimits limits = viewResizeLimits(view);
    return limits.maxWidth > 0 && limits.maxWidth == limits.minWidth && limits.maxHeight > 0 &&
           limits.maxHeight == limits.minHeight;
}

static uint32_t resizeGripEdges(const struct View *view) {
    if (view->maximized || view->fullscreen) {
        return 0;
    }
    const struct ResizeLimits limits = viewResizeLimits(view);
    uint32_t edges = 0;
    if (limits.maxWidth <= 0 || limits.maxWidth != limits.minWidth) {
        edges |= WLR_EDGE_RIGHT;
    }
    if (limits.maxHeight <= 0 || limits.maxHeight != limits.minHeight) {
        edges |= WLR_EDGE_BOTTOM;
    }
    return edges;
}

static pid_t viewProcessId(const struct View *view) {
    pid_t pid = 0;
    if (view->toplevel) {
        wl_client_get_credentials(wl_resource_get_client(view->toplevel->resource), &pid, NULL, NULL);
    }
#ifdef ETABLI_XWAYLAND
    else if (view->xsurface) {
        pid = view->xsurface->pid;
    }
#endif
    return pid;
}

static bool desktopView(const struct View *view) {
    const pid_t owner = view->server->desktopOwner;
    const pid_t desktopPid = owner > 0 ? owner : view->server->desktopSession->pid;
    return desktopPid > 0 && viewProcessId(view) == desktopPid;
}

static bool showProcessStats(const struct View *view) {
    if (view->toplevel && view->toplevel->app_id && strcmp(view->toplevel->app_id, "etabli") == 0) {
        return false;
    }
    return !desktopView(view);
}

static int viewResizeBarHeight(const struct View *view) {
    if (!viewTitleHeight(view) && !viewBorderSize(view)) {
        return 0;
    }
    return (showProcessStats(view) || view->decorationSummary || resizeGripEdges(view)) ? etabli_resize_bar_height()
                                                                                        : 0;
}

static struct ProcessStats readProcessStats(const struct View *view) {
    const pid_t pid = viewProcessId(view);
    struct ProcessStats stats = {.pid = pid, .cpuPercent = -1};
    const long pageSize = sysconf(_SC_PAGESIZE);
    const long ticksPerSecond = sysconf(_SC_CLK_TCK);
    if (pid <= 0 || pageSize <= 0 || ticksPerSecond <= 0) {
        return stats;
    }
    char path[64];
    snprintf(path, sizeof(path), "/proc/%ld/stat", (long)pid);
    FILE *file = fopen(path, "r");
    if (!file) {
        return stats;
    }
    char stat[4096];
    const size_t count = fread(stat, 1, sizeof(stat) - 1, file);
    const bool complete = feof(file) && !ferror(file);
    fclose(file);
    stat[count] = '\0';
    char *fields = strrchr(stat, ')');
    if (!complete || !fields) {
        return stats;
    }
    unsigned long long userTicks = 0, systemTicks = 0, virtualBytes = 0;
    long long residentPages = 0;
    char *save = NULL;
    char *token = strtok_r(fields + 1, " ", &save);
    for (int field = 3; field <= 24; ++field) {
        if (!token) {
            return stats;
        }
        switch (field) {
        case 14:
            userTicks = strtoull(token, NULL, 10);
            break;
        case 15:
            systemTicks = strtoull(token, NULL, 10);
            break;
        case 22:
            stats.startTicks = strtoull(token, NULL, 10);
            break;
        case 23:
            virtualBytes = strtoull(token, NULL, 10);
            break;
        case 24:
            residentPages = strtoll(token, NULL, 10);
            break;
        }
        token = strtok_r(NULL, " ", &save);
    }
    stats.available = true;
    stats.virtualBytes = virtualBytes;
    stats.residentBytes = residentPages > 0 ? (unsigned long long)residentPages * pageSize : 0;
    stats.cpuTicks = userTicks + systemTicks;
    stats.cpuSeconds = stats.cpuTicks / ticksPerSecond;
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) == 0) {
        stats.sampledAt = now.tv_sec + now.tv_nsec / 1e9;
        const struct ProcessStats previous = view->processStats;
        if (previous.available && previous.pid == pid && previous.startTicks == stats.startTicks &&
            previous.sampledAt > 0 && stats.sampledAt > previous.sampledAt && stats.cpuTicks >= previous.cpuTicks) {
            stats.cpuPercent = 100.0 * (stats.cpuTicks - previous.cpuTicks) /
                               (ticksPerSecond * (stats.sampledAt - previous.sampledAt));
        }
    }
    snprintf(path, sizeof(path), "/proc/%ld/statm", (long)pid);
    file = fopen(path, "r");
    if (file) {
        unsigned long long sizePages, rssPages, sharedPages;
        if (fscanf(file, "%llu %llu %llu", &sizePages, &rssPages, &sharedPages) == 3) {
            stats.sharedAvailable = true;
            stats.sharedBytes = sharedPages * pageSize;
        }
        fclose(file);
    }
    return stats;
}

static bool canKillViewProcess(const struct View *view) {
    return view->processStats.available && view->processStats.pid > 1 && view->processStats.pid != getpid() &&
           showProcessStats(view);
}

static void cancelKillConfirmation(struct View *view) {
    struct Server *server = view->server;
    if (server->killConfirmation == view) {
        close(server->killProcessFd);
        server->killProcessFd = -1;
        server->killConfirmation = NULL;
        view->resizeBarDirty = true;
    }
}

static void handleResizeBarProcessAction(
    struct View *view,
    int action) {
    struct Server *server = view->server;
    if (action == RESIZE_BAR_PROCESS_KILL && canKillViewProcess(view)) {
        const struct ProcessStats displayed = view->processStats;
        const int fd = (int)syscall(SYS_pidfd_open, displayed.pid, 0);
        if (fd < 0) {
            wlr_log_errno(WLR_ERROR, "Could not open application process");
            return;
        }
        const struct ProcessStats current = readProcessStats(view);
        if (!current.available || current.pid != displayed.pid || current.startTicks != displayed.startTicks) {
            close(fd);
            return;
        }
        server->killProcessFd = fd;
        server->killConfirmation = view;
        view->resizeBarDirty = true;
    } else if (server->killConfirmation == view && action != RESIZE_BAR_PROCESS_NONE) {
        if (action == RESIZE_BAR_PROCESS_CONFIRM &&
            syscall(SYS_pidfd_send_signal, server->killProcessFd, SIGKILL, NULL, 0) < 0) {
            wlr_log_errno(WLR_ERROR, "Could not force application to stop");
        }
        cancelKillConfirmation(view);
    }
    updateDecoration(view);
}

static void refreshDecorationTheme(struct Server *server) {
    const int titleHeight = etabli_decoration_height();
    const int resizeBarHeight = etabli_resize_bar_height();
    if (!etabli_reload_decoration_theme()) {
        return;
    }
    const bool dimensionsChanged = titleHeight != etabli_decoration_height() ||
                                   resizeBarHeight != etabli_resize_bar_height();
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        view->decorationDirty = true;
        view->resizeBarDirty = true;
        if (view->decoration) {
            for (size_t side = 0; side < 4; ++side) {
                float color[4];
                etabli_decoration_border(side == 0, color);
                wlr_scene_rect_set_color(view->border[side], color);
            }
        }
        if (dimensionsChanged && view->mapped && (view->maximized || view->snapSide) && !view->fullscreen &&
            managedView(view)) {
            fitView(view);
        }
        updateDecoration(view);
    }
    refreshWindowMenuTheme(server);
    if (server->decorationCursorActive) {
        setDecorationCursor(server, server->decorationCursorEdges);
    }
}

static int refreshProcessStats(void *data) {
    struct Server *server = data;
    refreshDecorationTheme(server);
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (!view->mapped || view->minimized || view->fullscreen || !managedView(view) || !showProcessStats(view)) {
            continue;
        }
        const struct ProcessStats stats = readProcessStats(view);
        const struct ProcessStats previous = view->processStats;
        if (!stats.available || stats.pid != previous.pid || stats.startTicks != previous.startTicks) {
            cancelKillConfirmation(view);
        }
        view->processStats = stats;
        if (view->resizeBarDirty || stats.pid != previous.pid || stats.available != previous.available ||
            stats.virtualBytes != previous.virtualBytes || stats.residentBytes != previous.residentBytes ||
            stats.sharedAvailable != previous.sharedAvailable || stats.sharedBytes != previous.sharedBytes ||
            stats.cpuPercent != previous.cpuPercent || stats.cpuSeconds != previous.cpuSeconds) {
            view->resizeBarDirty = true;
            updateDecoration(view);
        }
    }
    wl_event_source_timer_update(server->processStatsTimer, 1000);
    return 0;
}

static void updateResizeBar(
    struct View *view,
    int width,
    int height,
    int borderSize) {
    if (!height) {
        wlr_scene_node_set_enabled(&view->resizeBar->node, false);
        return;
    }
    const bool resizable = resizeGripEdges(view) != 0;
    if (view->resizeBarWidth != width || view->resizeBarResizable != resizable || view->resizeBarDirty) {
        struct DecorationBuffer *buffer = calloc(1, sizeof(*buffer) + (size_t)width * height * 4);
        if (!buffer) {
            wlr_scene_node_set_enabled(&view->resizeBar->node, false);
            return;
        }
        wlr_buffer_init(&buffer->base, &decorationBufferImpl, width, height);
        etabli_draw_resize_bar(
            buffer->pixels,
            width,
            resizable,
            showProcessStats(view),
            canKillViewProcess(view),
            view->server->killConfirmation == view,
            (long)view->processStats.pid,
            view->processStats.available,
            view->processStats.virtualBytes,
            view->processStats.residentBytes,
            view->processStats.sharedAvailable,
            view->processStats.sharedBytes,
            view->processStats.cpuPercent,
            view->processStats.cpuSeconds,
            view->decorationSummary);
        wlr_scene_buffer_set_buffer(view->resizeBar, &buffer->base);
        wlr_buffer_drop(&buffer->base);
        view->resizeBarWidth = width;
        view->resizeBarResizable = resizable;
        view->resizeBarDirty = false;
    }
    wlr_scene_node_set_position(&view->resizeBar->node, -borderSize, view->decorationHeight);
    wlr_scene_node_set_enabled(&view->resizeBar->node, true);
}

static void updateDecoration(struct View *view) {
    if (!view->tree || !view->mapped || !managedView(view)) {
        return;
    }
    const int titleHeight = viewTitleHeight(view);
    const int borderSize = viewBorderSize(view);
    const int resizeBarHeight = viewResizeBarHeight(view);
    if (!titleHeight && !borderSize && !resizeBarHeight) {
        if (view->decoration) {
            wlr_scene_node_set_enabled(&view->decoration->node, false);
        }
        return;
    }
    struct wlr_box box = viewBox(view);
    if (box.width <= 0 || box.height <= 0 || (!view->decoration && !createDecoration(view))) {
        return;
    }
    const bool active = view->server->focused == view;
    const int width = box.width + 2 * borderSize;
    if (titleHeight && (view->decorationDirty || view->decorationWidth != width || view->decorationActive != active ||
                        view->decorationMaximized != view->maximized)) {
        struct DecorationBuffer *buffer = calloc(1, sizeof(*buffer) + (size_t)width * titleHeight * 4);
        if (!buffer) {
            return;
        }
        const char *title = view->toplevel ? view->toplevel->title : NULL;
#ifdef ETABLI_XWAYLAND
        if (view->xsurface) {
            title = view->xsurface->title;
        }
#endif
        wlr_buffer_init(&buffer->base, &decorationBufferImpl, width, titleHeight);
        etabli_draw_decoration(
            buffer->pixels,
            width,
            title ? title : "",
            active,
            view->maximized,
            view->decorationActions != NULL,
            view->listView);
        wlr_scene_buffer_set_buffer(view->titleBar, &buffer->base);
        wlr_buffer_drop(&buffer->base);
        wlr_scene_node_set_position(&view->titleBar->node, -borderSize, -titleHeight);
        view->decorationDirty = false;
        view->decorationWidth = width;
        view->decorationActive = active;
        view->decorationMaximized = view->maximized;
    }
    if (view->decorationHeight != box.height || view->border[2]->width != width) {
        wlr_scene_rect_set_size(view->border[0], 1, box.height);
        wlr_scene_rect_set_size(view->border[1], 1, box.height);
        wlr_scene_rect_set_size(view->border[2], width, 1);
        wlr_scene_node_set_position(&view->border[0]->node, -1, 0);
        wlr_scene_node_set_position(&view->border[1]->node, box.width, 0);
        wlr_scene_node_set_position(&view->border[2]->node, -1, box.height);
        wlr_scene_rect_set_size(view->border[3], width, 1);
        wlr_scene_node_set_position(&view->border[3]->node, -1, -1);
        view->decorationHeight = box.height;
    }
    wlr_scene_node_set_enabled(&view->titleBar->node, titleHeight > 0);
    for (size_t side = 0; side < 2; ++side) {
        wlr_scene_node_set_enabled(&view->border[side]->node, borderSize > 0);
    }
    wlr_scene_node_set_enabled(&view->border[2]->node, borderSize > 0 && !resizeBarHeight);
    wlr_scene_node_set_enabled(&view->border[3]->node, borderSize > 0 && !titleHeight);
    updateResizeBar(view, width, resizeBarHeight, borderSize);
    wlr_scene_node_set_enabled(&view->decoration->node, true);
}

static void destroyWindowActions(
    struct wl_client *client,
    struct wl_resource *resource) {
    (void)client;
    wl_resource_destroy(resource);
}

static void setWindowActionsListView(
    struct wl_client *client,
    struct wl_resource *resource,
    uint32_t enabled) {
    (void)client;
    struct View *view = wl_resource_get_user_data(resource);
    if (view && view->listView != (enabled != 0)) {
        view->listView = enabled != 0;
        view->decorationDirty = true;
        updateDecoration(view);
    }
}

static void updateWindowDecorationSummary(
    struct View *view,
    char *summary) {
    const bool visibilityChanged = (view->decorationSummary != NULL) != (summary != NULL);
    free(view->decorationSummary);
    view->decorationSummary = summary;
    view->resizeBarDirty = true;
    if (visibilityChanged && view->mapped && (view->maximized || view->snapSide) && !view->fullscreen) {
        fitView(view);
    }
    updateDecoration(view);
}

static void setWindowActionsSummary(
    struct wl_client *client,
    struct wl_resource *resource,
    const char *summary) {
    struct View *view = wl_resource_get_user_data(resource);
    if (!view || strcmp(view->decorationSummary ? view->decorationSummary : "", summary) == 0) {
        return;
    }
    char *copy = *summary ? strdup(summary) : NULL;
    if (*summary && !copy) {
        wl_client_post_no_memory(client);
        return;
    }
    updateWindowDecorationSummary(view, copy);
}

static void windowActionsDestroyed(struct wl_resource *resource) {
    struct View *view = wl_resource_get_user_data(resource);
    if (view) {
        view->decorationActions = NULL;
        view->decorationDirty = true;
        updateWindowDecorationSummary(view, NULL);
    }
}

static const struct etabli_window_actions_v1_interface windowActionsImplementation = {
    .destroy = destroyWindowActions,
    .set_list_view = setWindowActionsListView,
    .set_summary = setWindowActionsSummary,
};

static void getWindowActions(
    struct wl_client *client,
    struct wl_resource *manager,
    uint32_t id,
    struct wl_resource *surfaceResource) {
    struct Server *server = wl_resource_get_user_data(manager);
    struct wlr_surface *surface = wlr_surface_from_resource(surfaceResource);
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (!view->toplevel || view->surface != surface) {
            continue;
        }
        if (view->decorationActions) {
            break;
        }
        struct wl_resource *resource = wl_resource_create(
            client,
            &etabli_window_actions_v1_interface,
            wl_resource_get_version(manager) < 3 ? wl_resource_get_version(manager) : 3,
            id);
        if (!resource) {
            wl_client_post_no_memory(client);
            return;
        }
        view->decorationActions = resource;
        view->decorationDirty = true;
        wl_resource_set_implementation(resource, &windowActionsImplementation, view, windowActionsDestroyed);
        updateDecoration(view);
        return;
    }
    wl_resource_post_error(
        manager,
        ETABLI_WINDOW_ACTIONS_MANAGER_V1_ERROR_INVALID_WINDOW,
        "Expected a toplevel without existing window actions");
}

static void sendWindowPosition(struct View *view) {
    if (!view->positionResource || !view->mapped) {
        return;
    }
    const struct wlr_box box = view->maximized || view->fullscreen || view->snapSide ? view->restore : viewBox(view);
    etabli_window_position_v1_send_position(view->positionResource, box.x, box.y);
}

static void restoreWindowPosition(
    struct wl_client *client,
    struct wl_resource *resource,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height) {
    (void)client;
    struct View *view = wl_resource_get_user_data(resource);
    if (!view || view->mapped || x < -100000000 || x > 100000000 || y < -100000000 || y > 100000000 || width <= 0 ||
        width > 65535 || height <= 0 || height > 65535) {
        return;
    }
    view->hasInitialPosition = true;
    view->restore = (struct wlr_box){.x = x, .y = y, .width = width, .height = height};
}

static void windowPositionDestroyed(struct wl_resource *resource) {
    struct View *view = wl_resource_get_user_data(resource);
    if (view) {
        view->positionResource = NULL;
    }
}

static const struct etabli_window_position_v1_interface windowPositionImplementation = {
    .destroy = destroyWindowActions,
    .restore = restoreWindowPosition,
};

static void trackWindowPosition(
    struct wl_client *client,
    struct wl_resource *manager,
    uint32_t id,
    struct wl_resource *surfaceResource) {
    struct Server *server = wl_resource_get_user_data(manager);
    struct wlr_surface *surface = wlr_surface_from_resource(surfaceResource);
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (!view->toplevel || view->surface != surface) {
            continue;
        }
        if (view->positionResource) {
            break;
        }
        struct wl_resource *resource = wl_resource_create(client, &etabli_window_position_v1_interface, 1, id);
        if (!resource) {
            wl_client_post_no_memory(client);
            return;
        }
        view->positionResource = resource;
        wl_resource_set_implementation(resource, &windowPositionImplementation, view, windowPositionDestroyed);
        sendWindowPosition(view);
        return;
    }
    wl_resource_post_error(
        manager,
        ETABLI_WINDOW_ACTIONS_MANAGER_V1_ERROR_INVALID_WINDOW,
        "Expected a toplevel without existing position tracking");
}

static void getExternalSession(
    struct wl_client *client,
    struct wl_resource *manager,
    uint32_t id);

static const struct etabli_window_actions_manager_v1_interface windowActionsManagerImplementation = {
    .destroy = destroyWindowActions,
    .get_actions = getWindowActions,
    .track_position = trackWindowPosition,
    .get_session = getExternalSession,
};

static void bindWindowActions(
    struct wl_client *client,
    void *data,
    uint32_t version,
    uint32_t id) {
    struct wl_resource *resource = wl_resource_create(client, &etabli_window_actions_manager_v1_interface, version, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_resource_set_implementation(resource, &windowActionsManagerImplementation, data, NULL);
}

static void configureView(
    struct View *view,
    const struct wlr_box *box) {
    wlr_scene_node_set_position(&view->tree->node, box->x, box->y);
    sendWindowPosition(view);
    updateInputPopups(view->server);
    if (view->toplevel) {
        wlr_xdg_toplevel_set_size(view->toplevel, box->width, box->height);
    }
#ifdef ETABLI_XWAYLAND
    else {
        wlr_xwayland_surface_configure(view->xsurface, box->x, box->y, box->width, box->height);
    }
#endif
}

extern void etabli_inset_window_bounds(
    int *x,
    int *y,
    int *width,
    int *height,
    int left,
    int top,
    int right,
    int bottom);
extern void etabli_window_mode_transition(
    bool maximized,
    bool fullscreen,
    bool requestMaximized,
    bool requestFullscreen,
    bool *saveBounds,
    bool *fitOutput,
    bool *restoreBounds);
extern void etabli_toggle_window_mode(
    bool *maximized,
    bool *fullscreen,
    bool toggleFullscreen);

static struct wlr_box fittedViewBox(
    struct View *view,
    struct Output *output,
    enum SnapSide side) {
    struct wlr_box box = output->usable;
    if (view->fullscreen && side == SNAP_NONE) {
        wlr_output_layout_get_box(view->server->layout, output->device, &box);
    }
    const int halfWidth = box.width / 2;
    if (side == SNAP_LEFT) {
        box.width = halfWidth;
    } else if (side == SNAP_RIGHT) {
        box.x += halfWidth;
        box.width -= halfWidth;
    }
    const int borderSize = viewBorderSize(view);
    const int titleHeight = viewTitleHeight(view);
    const int top = titleHeight ? titleHeight : borderSize;
    const int barHeight = viewResizeBarHeight(view);
    const int bottom = barHeight ? barHeight : borderSize;
    etabli_inset_window_bounds(&box.x, &box.y, &box.width, &box.height, borderSize, top, borderSize, bottom);
    return box;
}

static void fitView(struct View *view) {
    if (!view->tree) {
        return;
    }
    struct Output *output = findOutput(view->server, view->output);
    if (!output) {
        return;
    }
    setViewOutput(view, output->device);
    const struct wlr_box box = fittedViewBox(view, output, view->snapSide);
    if (box.width > 0 && box.height > 0) {
        if (view->toplevel && view->tree->node.x == box.x && view->tree->node.y == box.y &&
            view->toplevel->scheduled.width == box.width && view->toplevel->scheduled.height == box.height) {
            return;
        }
        configureView(view, &box);
    }
}

static void setViewState(
    struct View *view,
    bool maximized,
    bool fullscreen,
    struct wlr_output *output) {
    if ((maximized || fullscreen) && viewHasFixedSize(view)) {
        return;
    }
    bool saveBounds, fitOutput, restoreBounds;
    etabli_window_mode_transition(
        view->maximized,
        view->fullscreen,
        maximized,
        fullscreen,
        &saveBounds,
        &fitOutput,
        &restoreBounds);
    if (saveBounds && view->snapSide == SNAP_NONE) {
        view->restore = viewBox(view);
    }
    if (maximized || fullscreen) {
        view->snapSide = SNAP_NONE;
    }
    if (view->server->menuView == view) {
        closeWindowMenu(view->server);
    }
    view->maximized = maximized;
    view->fullscreen = fullscreen;
    if (fullscreen) {
        cancelKillConfirmation(view);
    }
    struct wlr_scene_tree *parent = fullscreen ? view->server->fullscreen : view->server->windows;
    if (view->tree->node.parent != parent) {
        wlr_scene_node_reparent(&view->tree->node, parent);
    }
    if (view->toplevel) {
        wlr_xdg_toplevel_set_maximized(view->toplevel, maximized);
        wlr_xdg_toplevel_set_fullscreen(view->toplevel, fullscreen);
    }
#ifdef ETABLI_XWAYLAND
    else {
        wlr_xwayland_surface_set_maximized(view->xsurface, maximized);
        wlr_xwayland_surface_set_fullscreen(view->xsurface, fullscreen);
    }
#endif
    if (view->handle) {
        wlr_foreign_toplevel_handle_v1_set_maximized(view->handle, maximized);
        wlr_foreign_toplevel_handle_v1_set_fullscreen(view->handle, fullscreen);
    }
    if (output) {
        setViewOutput(view, output);
    }
    if (fitOutput) {
        fitView(view);
    } else if (restoreBounds) {
        configureView(view, &view->restore);
        if (view->positionResource) {
            recoverWindowPosition(view);
        }
    }
    updateDecoration(view);
}

static bool snapView(
    struct View *view,
    enum SnapSide side) {
    if (!view->mapped || !view->tree || view->minimized || !managedView(view) || viewHasFixedSize(view)) {
        return false;
    }
    if (view->snapSide == side) {
        view->snapSide = SNAP_NONE;
        configureView(view, &view->restore);
        recoverWindowPosition(view);
        return true;
    }
    struct Output *output = findOutput(view->server, view->output);
    if (!output) {
        return false;
    }
    const struct wlr_box box = fittedViewBox(view, output, side);
    if (box.width <= 0 || box.height <= 0) {
        return false;
    }
    if (view->maximized || view->fullscreen) {
        setViewState(view, false, false, NULL);
    } else if (view->snapSide == SNAP_NONE) {
        view->restore = viewBox(view);
    }
    view->snapSide = side;
    setViewOutput(view, output->device);
    fitView(view);
    return true;
}

static void toggleViewMode(
    struct View *view,
    bool toggleFullscreen) {
    bool maximized = view->maximized;
    bool fullscreen = toggleFullscreen && view->fullscreen;
    etabli_toggle_window_mode(&maximized, &fullscreen, toggleFullscreen);
    setViewState(view, maximized, fullscreen, NULL);
}

static void findSurfacePosition(
    struct wlr_scene_buffer *buffer,
    int x,
    int y,
    void *data) {
    struct SurfacePosition *position = data;
    struct wlr_scene_surface *surface = wlr_scene_surface_try_from_buffer(buffer);
    if (!position->found && surface && surface->surface == position->surface) {
        position->x = x;
        position->y = y;
        position->found = true;
    }
}

static struct SurfacePosition surfacePosition(
    struct Server *server,
    struct wlr_surface *surface) {
    struct SurfacePosition position = {.surface = surface};
    if (surface) {
        wlr_scene_node_for_each_buffer(&server->scene->tree.node, findSurfacePosition, &position);
    }
    return position;
}

static void clearPointerConstraint(
    struct Server *server,
    bool destroyed) {
    struct wlr_pointer_constraint_v1 *constraint = server->pointerConstraint;
    if (!constraint) {
        return;
    }
    server->pointerConstraint = NULL;
    wl_list_remove(&server->constraintRegion.link);
    wl_list_remove(&server->constraintDestroy.link);
    if (!server->locked && !server->grabbed && !server->menuView && !server->seat->drag &&
        constraint->type == WLR_POINTER_CONSTRAINT_V1_LOCKED && constraint->current.cursor_hint.enabled) {
        struct SurfacePosition position = surfacePosition(server, constraint->surface);
        if (position.found) {
            wlr_cursor_warp_closest(
                server->cursor,
                NULL,
                position.x + constraint->current.cursor_hint.x,
                position.y + constraint->current.cursor_hint.y);
            if (server->seat->pointer_state.focused_surface == constraint->surface) {
                wlr_seat_pointer_warp(server->seat, server->cursor->x - position.x, server->cursor->y - position.y);
            }
        }
    }
    if (!destroyed) {
        wlr_pointer_constraint_v1_send_deactivated(constraint);
    }
}

static void pointerConstraintDestroyed(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, constraintDestroy);
    clearPointerConstraint(server, true);
}

static bool constraintContains(
    struct wlr_pointer_constraint_v1 *constraint,
    double x,
    double y) {
    return pixman_region32_contains_point(&constraint->region, (int)floor(x), (int)floor(y), NULL);
}

static void constrainCursorToRegion(struct Server *server) {
    struct wlr_pointer_constraint_v1 *constraint = server->pointerConstraint;
    if (!constraint) {
        return;
    }
    const struct SurfacePosition position = surfacePosition(server, constraint->surface);
    if (!position.found || !pixman_region32_not_empty(&constraint->region)) {
        clearPointerConstraint(server, false);
        return;
    }
    const double x = server->cursor->x - position.x;
    const double y = server->cursor->y - position.y;
    if (constraintContains(constraint, x, y)) {
        return;
    }

    int count = 0;
    const pixman_box32_t *rects = pixman_region32_rectangles(&constraint->region, &count);
    double bestX = x, bestY = y, bestDistance = INFINITY;
    for (int i = 0; i < count; ++i) {
        const double px = fmax(rects[i].x1, fmin(x, rects[i].x2 - 0.001));
        const double py = fmax(rects[i].y1, fmin(y, rects[i].y2 - 0.001));
        const double distance = hypot(px - x, py - y);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestX = px;
            bestY = py;
        }
    }
    wlr_cursor_warp_closest(server->cursor, NULL, position.x + bestX, position.y + bestY);
    wlr_seat_pointer_warp(server->seat, server->cursor->x - position.x, server->cursor->y - position.y);
}

static void pointerConstraintRegion(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, constraintRegion);
    constrainCursorToRegion(server);
}

static void updatePointerConstraint(struct Server *server) {
    struct wlr_surface *surface = server->seat->pointer_state.focused_surface;
    struct wlr_surface *keyboard = server->seat->keyboard_state.focused_surface;
    struct wlr_pointer_constraint_v1 *next = NULL;
    if (!server->locked && !server->menuView && !server->grabbed && !server->seat->drag && surface &&
        (!keyboard || wlr_surface_get_root_surface(surface) == wlr_surface_get_root_surface(keyboard))) {
        next = wlr_pointer_constraints_v1_constraint_for_surface(server->pointerConstraints, surface, server->seat);
    }
    if (server->pointerConstraint == next) {
        return;
    }
    clearPointerConstraint(server, false);
    if (next) {
        const struct SurfacePosition position = surfacePosition(server, surface);
        if (position.found &&
            constraintContains(next, server->cursor->x - position.x, server->cursor->y - position.y)) {
            server->pointerConstraint = next;
            addSignalListener(&next->events.set_region, &server->constraintRegion, pointerConstraintRegion);
            addSignalListener(&next->events.destroy, &server->constraintDestroy, pointerConstraintDestroyed);
            wlr_pointer_constraint_v1_send_activated(next);
        }
    }
}

static void newPointerConstraint(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, newPointerConstraint);
    updatePointerConstraint(server);
}

static void pointerFocusChanged(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, pointerFocus);
    updatePointerConstraint(server);
}

static bool constrainPointerMotion(
    struct Server *server,
    double *x,
    double *y) {
    struct wlr_pointer_constraint_v1 *constraint = server->pointerConstraint;
    if (!constraint) {
        return true;
    }
    if (constraint->type == WLR_POINTER_CONSTRAINT_V1_LOCKED) {
        return false;
    }
    const struct SurfacePosition position = surfacePosition(server, constraint->surface);
    if (!position.found) {
        clearPointerConstraint(server, false);
        return true;
    }
    double confinedX, confinedY;
    if (!wlr_region_confine(
            &constraint->region,
            server->cursor->x - position.x,
            server->cursor->y - position.y,
            *x - position.x,
            *y - position.y,
            &confinedX,
            &confinedY)) {
        return false;
    }
    *x = confinedX + position.x;
    *y = confinedY + position.y;
    return true;
}

static void updateInputPopups(struct Server *server) {
    if (wl_list_empty(&server->inputPopups)) {
        return;
    }
    const struct wlr_text_input_v3 *input = server->activeTextInput ? server->activeTextInput->input : NULL;
    const struct SurfacePosition position = surfacePosition(server, input ? input->focused_surface : NULL);
    struct InputPopup *entry;
    wl_list_for_each(entry, &server->inputPopups, link) {
        if (server->locked || !server->inputMethod || !server->inputMethod->active || !position.found) {
            wlr_scene_node_set_enabled(&entry->tree->node, false);
            continue;
        }
        const struct wlr_box cursor = (input->active_features & WLR_TEXT_INPUT_V3_FEATURE_CURSOR_RECTANGLE)
                                          ? input->current.cursor_rectangle
                                          : (struct wlr_box){0, 0, 0, 0};
        const int width = entry->popup->surface->current.width;
        const int height = entry->popup->surface->current.height;
        double x = (double)position.x + cursor.x;
        double y = (double)position.y + cursor.y;
        double pointX, pointY;
        wlr_output_layout_closest_point(server->layout, NULL, x, y, &pointX, &pointY);
        struct wlr_output *output = wlr_output_layout_output_at(server->layout, pointX, pointY);
        if (!output) {
            output = wlr_output_layout_output_at(server->layout, position.x, position.y);
        }
        if (!output) {
            wlr_scene_node_set_enabled(&entry->tree->node, false);
            continue;
        }
        struct wlr_box box;
        wlr_output_layout_get_box(server->layout, output, &box);
        x = fmax(box.x, fmin(x, (double)box.x + box.width - width));
        const double below = y + fmax(cursor.height, 0);
        if (below + height <= (double)box.y + box.height || y - height < box.y) {
            y = below;
        } else {
            y -= height;
        }
        y = fmax(box.y, fmin(y, (double)box.y + box.height - height));
        wlr_scene_node_set_position(&entry->tree->node, (int)x, (int)y);
        struct wlr_box rectangle = {
            .x = (int)fmax(INT32_MIN, fmin(INT32_MAX, (double)position.x + cursor.x - x)),
            .y = (int)fmax(INT32_MIN, fmin(INT32_MAX, (double)position.y + cursor.y - y)),
            .width = cursor.width,
            .height = cursor.height,
        };
        if (!entry->rectangleSent || !wlr_box_equal(&entry->rectangle, &rectangle)) {
            wlr_input_popup_surface_v2_send_text_input_rectangle(entry->popup, &rectangle);
            entry->rectangle = rectangle;
            entry->rectangleSent = true;
        }
        wlr_scene_node_set_enabled(&entry->tree->node, true);
    }
}

static void sendInputMethodState(struct Server *server) {
    struct wlr_input_method_v2 *method = server->inputMethod;
    const struct wlr_text_input_v3 *input = server->activeTextInput->input;
    const struct wlr_text_input_v3_state *state = &input->current;
    if (input->active_features & WLR_TEXT_INPUT_V3_FEATURE_SURROUNDING_TEXT) {
        wlr_input_method_v2_send_surrounding_text(
            method,
            state->surrounding.text ? state->surrounding.text : "",
            state->surrounding.cursor,
            state->surrounding.anchor);
    }
    wlr_input_method_v2_send_text_change_cause(method, state->text_change_cause);
    if (input->active_features & WLR_TEXT_INPUT_V3_FEATURE_CONTENT_TYPE) {
        wlr_input_method_v2_send_content_type(method, state->content_type.hint, state->content_type.purpose);
    }
    wlr_input_method_v2_send_done(method);
    ++server->inputMethodSerial;
    updateInputPopups(server);
}

static void activateInputMethod(struct Server *server) {
    if (server->locked || !server->inputMethod || !server->activeTextInput) {
        return;
    }
    wlr_input_method_v2_send_activate(server->inputMethod);
    sendInputMethodState(server);
    server->inputMethodActivation = server->inputMethodSerial;
    if (server->inputMethod->keyboard_grab) {
        wlr_input_method_keyboard_grab_v2_set_keyboard(
            server->inputMethod->keyboard_grab,
            wlr_seat_get_keyboard(server->seat));
    }
}

static void clearTextInput(struct Server *server) {
    if (!server->activeTextInput) {
        return;
    }
    server->activeTextInput = NULL;
    ++server->inputMethodGrabGeneration;
    if (server->inputMethod) {
        wlr_input_method_v2_send_deactivate(server->inputMethod);
        wlr_input_method_v2_send_done(server->inputMethod);
        ++server->inputMethodSerial;
    }
    updateInputPopups(server);
}

static void updateTextInputFocus(
    struct Server *server,
    struct wlr_surface *surface) {
    if (server->locked) {
        surface = NULL;
    }
    if (server->activeTextInput && (!surface || server->activeTextInput->input->focused_surface != surface)) {
        clearTextInput(server);
    }
    struct TextInput *entry;
    wl_list_for_each(entry, &server->textInputs, link) {
        if (entry->input->focused_surface && entry->input->focused_surface != surface) {
            wlr_text_input_v3_send_leave(entry->input);
        }
        if (surface && entry->input->focused_surface != surface &&
            wl_resource_get_client(entry->input->resource) == wl_resource_get_client(surface->resource)) {
            wlr_text_input_v3_send_enter(entry->input, surface);
        }
    }
}

static void keyboardTextFocusChanged(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, keyboardTextFocus);
    const struct wlr_seat_keyboard_focus_change_event *event = data;
    updateTextInputFocus(server, event->new_surface);
    updatePointerConstraint(server);
}

static void textInputEnable(
    struct wl_listener *listener,
    void *data) {
    struct TextInput *entry = wl_container_of(listener, entry, enable);
    struct Server *server = entry->server;
    if (server->locked || !entry->input->focused_surface) {
        return;
    }
    clearTextInput(server);
    server->activeTextInput = entry;
    activateInputMethod(server);
}

static void textInputDisable(
    struct wl_listener *listener,
    void *data) {
    struct TextInput *entry = wl_container_of(listener, entry, disable);
    if (entry->server->activeTextInput == entry) {
        clearTextInput(entry->server);
    }
}

static void textInputCommit(
    struct wl_listener *listener,
    void *data) {
    struct TextInput *entry = wl_container_of(listener, entry, commit);
    struct Server *server = entry->server;
    if (!server->locked && server->activeTextInput == entry && server->inputMethod) {
        sendInputMethodState(server);
    }
}

static void textInputDestroyed(
    struct wl_listener *listener,
    void *data) {
    struct TextInput *entry = wl_container_of(listener, entry, destroy);
    if (entry->server->activeTextInput == entry) {
        clearTextInput(entry->server);
    }
    wl_list_remove(&entry->enable.link);
    wl_list_remove(&entry->disable.link);
    wl_list_remove(&entry->commit.link);
    wl_list_remove(&entry->destroy.link);
    wl_list_remove(&entry->link);
    free(entry);
}

static void newTextInput(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, textInput);
    struct wlr_text_input_v3 *input = data;
    if (input->seat != server->seat) {
        return;
    }
    struct TextInput *entry = calloc(1, sizeof(*entry));
    if (!entry) {
        wl_resource_post_no_memory(input->resource);
        return;
    }
    entry->server = server;
    entry->input = input;
    wl_list_insert(&server->textInputs, &entry->link);
    addSignalListener(&input->events.enable, &entry->enable, textInputEnable);
    addSignalListener(&input->events.disable, &entry->disable, textInputDisable);
    addSignalListener(&input->events.commit, &entry->commit, textInputCommit);
    addSignalListener(&input->events.destroy, &entry->destroy, textInputDestroyed);
    updateTextInputFocus(server, server->seat->keyboard_state.focused_surface);
}

static void inputMethodCommit(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, inputMethodCommit);
    struct wlr_input_method_v2 *method = data;
    if (server->locked || !server->activeTextInput || !method->active ||
        method->current_serial - server->inputMethodActivation >
            server->inputMethodSerial - server->inputMethodActivation) {
        return;
    }
    struct wlr_text_input_v3 *input = server->activeTextInput->input;
    const struct wlr_input_method_v2_state *state = &method->current;
    if (state->delete.before_length || state->delete.after_length) {
        wlr_text_input_v3_send_delete_surrounding_text(input, state->delete.before_length, state->delete.after_length);
    }
    if (state->commit_text) {
        wlr_text_input_v3_send_commit_string(input, state->commit_text);
    }
    wlr_text_input_v3_send_preedit_string(
        input,
        state->preedit.text,
        state->preedit.cursor_begin,
        state->preedit.cursor_end);
    wlr_text_input_v3_send_done(input);
}

static void inputPopupCommit(
    struct wl_listener *listener,
    void *data) {
    struct InputPopup *entry = wl_container_of(listener, entry, commit);
    updateInputPopups(entry->server);
}

static void inputPopupDestroyed(
    struct wl_listener *listener,
    void *data) {
    struct InputPopup *entry = wl_container_of(listener, entry, destroy);
    wl_list_remove(&entry->commit.link);
    wl_list_remove(&entry->destroy.link);
    wl_list_remove(&entry->link);
    wlr_scene_node_destroy(&entry->tree->node);
    free(entry);
}

static void newInputPopup(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, inputMethodPopup);
    struct wlr_input_popup_surface_v2 *popup = data;
    struct InputPopup *entry = calloc(1, sizeof(*entry));
    if (!entry) {
        wl_resource_post_no_memory(popup->resource);
        return;
    }
    entry->tree = wlr_scene_tree_create(server->inputPopupScene);
    if (!entry->tree || !wlr_scene_subsurface_tree_create(entry->tree, popup->surface)) {
        if (entry->tree) {
            wlr_scene_node_destroy(&entry->tree->node);
        }
        free(entry);
        wl_resource_post_no_memory(popup->resource);
        return;
    }
    entry->server = server;
    entry->popup = popup;
    wl_list_insert(&server->inputPopups, &entry->link);
    addSignalListener(&popup->surface->events.commit, &entry->commit, inputPopupCommit);
    addSignalListener(&popup->events.destroy, &entry->destroy, inputPopupDestroyed);
    updateInputPopups(server);
}

static struct wlr_input_method_keyboard_grab_v2 *activeInputMethodGrab(struct Server *server) {
    if (server->locked || !server->activeTextInput || !server->inputMethod || !server->inputMethod->active) {
        return NULL;
    }
    return server->inputMethod->keyboard_grab;
}

static void inputMethodGrabDestroyed(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, inputMethodGrabDestroy);
    wl_list_remove(&server->inputMethodGrabDestroy.link);
    ++server->inputMethodGrabGeneration;
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    if (!server->locked && keyboard) {
        wlr_seat_keyboard_notify_modifiers(server->seat, &keyboard->modifiers);
    }
}

static void inputMethodGrab(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, inputMethodGrab);
    struct wlr_input_method_keyboard_grab_v2 *grab = data;
    ++server->inputMethodGrabGeneration;
    addSignalListener(&grab->events.destroy, &server->inputMethodGrabDestroy, inputMethodGrabDestroyed);
    if (activeInputMethodGrab(server)) {
        wlr_input_method_keyboard_grab_v2_set_keyboard(grab, wlr_seat_get_keyboard(server->seat));
    }
}

static void inputMethodDestroyed(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, inputMethodDestroy);
    server->inputMethod = NULL;
    wl_list_remove(&server->inputMethodCommit.link);
    wl_list_remove(&server->inputMethodPopup.link);
    wl_list_remove(&server->inputMethodGrab.link);
    wl_list_remove(&server->inputMethodDestroy.link);
}

static void newInputMethod(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, newInputMethod);
    struct wlr_input_method_v2 *method = data;
    if (method->seat != server->seat || server->inputMethod ||
        server->inputMethodClient != wl_resource_get_client(method->resource)) {
        wlr_input_method_v2_send_unavailable(method);
        return;
    }
    server->inputMethod = method;
    server->inputMethodSerial = 0;
    ++server->inputMethodGrabGeneration;
    addSignalListener(&method->events.commit, &server->inputMethodCommit, inputMethodCommit);
    addSignalListener(&method->events.new_popup_surface, &server->inputMethodPopup, newInputPopup);
    addSignalListener(&method->events.grab_keyboard, &server->inputMethodGrab, inputMethodGrab);
    addSignalListener(&method->events.destroy, &server->inputMethodDestroy, inputMethodDestroyed);
    activateInputMethod(server);
}

static void keyboardFocus(
    struct Server *server,
    struct wlr_surface *surface) {
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    if (surface && keyboard) {
        const struct InputDevice *input;
        const struct InputDevice *active = NULL;
        wl_list_for_each(input, &server->inputs, link) {
            if (input->keyboard == keyboard) {
                active = input;
                break;
            }
        }
        uint32_t keys[WLR_KEYBOARD_KEYS_CAP];
        size_t count = 0;
        for (size_t i = 0; i < keyboard->num_keycodes; ++i) {
            const uint32_t key = keyboard->keycodes[i];
            if (!active || key > KEY_MAX || (!active->consumedKeys[key] && !active->inputMethodKeys[key])) {
                keys[count++] = key;
            }
        }
        wlr_seat_keyboard_notify_enter(server->seat, surface, keys, count, &keyboard->modifiers);
    } else {
        wlr_seat_keyboard_notify_clear_focus(server->seat);
    }
}

static void activateView(
    struct View *view,
    bool activated) {
    if (view->toplevel) {
        wlr_xdg_toplevel_set_activated(view->toplevel, activated);
    }
#ifdef ETABLI_XWAYLAND
    else {
        wlr_xwayland_surface_activate(view->xsurface, activated);
        if (activated) {
            wlr_xwayland_surface_restack(view->xsurface, NULL, XCB_STACK_MODE_ABOVE);
        }
    }
#endif
    if (view->handle) {
        wlr_foreign_toplevel_handle_v1_set_activated(view->handle, activated);
    }
}

static void updateViewVisibility(struct View *view) {
    if (view->tree) {
        wlr_scene_node_set_enabled(&view->tree->node, view->mapped && !view->minimized);
    }
}

static void setMinimized(
    struct View *view,
    bool minimized) {
    view->minimized = minimized;
    if (minimized) {
        if (view->server->menuView == view) {
            closeWindowMenu(view->server);
        }
        cancelKillConfirmation(view);
    }
    updateViewVisibility(view);
#ifdef ETABLI_XWAYLAND
    if (view->xsurface) {
        wlr_xwayland_surface_set_minimized(view->xsurface, minimized);
    }
#endif
    if (view->handle) {
        wlr_foreign_toplevel_handle_v1_set_minimized(view->handle, minimized);
    }
}

static struct Layer *exclusiveKeyboardLayer(struct Server *server) {
    struct Layer *selected = NULL;
    struct Layer *layer;
    wl_list_for_each(layer, &server->layerSurfaces, link) {
        const struct wlr_layer_surface_v1_state *state = &layer->surface->current;
        if (!layer->mapped || state->layer < ZWLR_LAYER_SHELL_V1_LAYER_TOP ||
            state->keyboard_interactive != ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE) {
            continue;
        }
        if (!selected || state->layer > selected->surface->current.layer ||
            (state->layer == selected->surface->current.layer &&
             layer->surface->surface == server->focusedLayerSurface)) {
            selected = layer;
        }
    }
    return selected;
}

static void promoteView(struct View *view) {
    wl_list_remove(&view->link);
    wl_list_insert(&view->server->views, &view->link);
}

static void endWindowCycle(struct Server *server) {
    if (server->cycleKeyboard) {
        server->cycleKeyboard = NULL;
        server->cyclePreviewMinimized = false;
        if (server->focused) {
            promoteView(server->focused);
        }
    }
}

static void setFocus(
    struct Server *server,
    struct View *view,
    struct wlr_surface *surface,
    bool cycling) {
    if (server->locked) {
        return;
    }
    if (!cycling) {
        endWindowCycle(server);
        if (view != server->menuView) {
            closeWindowMenu(server);
        }
    }
    struct Layer *exclusive = exclusiveKeyboardLayer(server);
    if (exclusive) {
        view = NULL;
        surface = exclusive->surface->surface;
    }
    server->focusedLayerSurface = view ? NULL : surface;
    server->exclusiveLayerFocus = exclusive != NULL;
    struct View *previous = server->focused;
    server->focused = view;
    if (previous && previous != view) {
        cancelKillConfirmation(previous);
        activateView(previous, false);
        updateDecoration(previous);
    }
    if (view) {
        if (server->desktopEntry && !desktopView(view)) {
            server->previousDesktopView = NULL;
            wlr_foreign_toplevel_handle_v1_set_activated(server->desktopEntry, false);
        }
        if (view->minimized) {
            setMinimized(view, false);
        }
        activateView(view, true);
        updateDecoration(view);
        wlr_scene_node_raise_to_top(&view->tree->node);
        if (!cycling) {
            promoteView(view);
        }
        surface = view->surface;
    }
    keyboardFocus(server, surface);
    updateTabletPads(server, surface);
}

static void focus(
    struct Server *server,
    struct View *view,
    struct wlr_surface *surface) {
    setFocus(server, view, surface, false);
}

static bool managedView(struct View *view) {
#ifdef ETABLI_XWAYLAND
    return !view->xsurface || !view->xsurface->override_redirect;
#else
    return view->toplevel != NULL;
#endif
}

static void focusNext(struct Server *server) {
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->mapped && !view->minimized && managedView(view)) {
            setFocus(server, view, NULL, false);
            return;
        }
    }
    struct Layer *layer;
    wl_list_for_each(layer, &server->layerSurfaces, link) {
        if (layer->mapped && layer->surface->current.layer == ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND &&
            layer->surface->current.keyboard_interactive != ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
            setFocus(server, NULL, layer->surface->surface, false);
            return;
        }
    }
    setFocus(server, NULL, NULL, false);
}

static void showDesktop(struct Server *server) {
    if (server->locked || server->grabbed || exclusiveKeyboardLayer(server)) {
        return;
    }
    if (server->focused && !desktopView(server->focused) && managedView(server->focused)) {
        server->previousDesktopView = server->focused;
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->mapped && !view->minimized && managedView(view) && !desktopView(view)) {
            setMinimized(view, true);
        }
    }
    focusNext(server);
    wlr_foreign_toplevel_handle_v1_set_activated(server->desktopEntry, true);
}

static void activateDesktop(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, desktopActivate);
    struct wlr_foreign_toplevel_handle_v1_activated_event *event = data;
    if (event->seat == server->seat) {
        showDesktop(server);
    }
}

static void minimizeView(
    struct View *view,
    bool minimized) {
    setMinimized(view, minimized);
    if (minimized && view->server->focused == view) {
        focusNext(view->server);
    }
}

static void foreignActivate(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, foreignActivate);
    struct wlr_foreign_toplevel_handle_v1_activated_event *event = data;
    if (view->mapped && event->seat == view->server->seat &&
        (!view->server->cycleKeyboard || view->server->focused != view)) {
        focus(view->server, view, NULL);
    }
}

static void foreignMaximize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, foreignMaximize);
    struct wlr_foreign_toplevel_handle_v1_maximized_event *event = data;
    setViewState(view, event->maximized, view->fullscreen, NULL);
}

static void foreignFullscreen(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, foreignFullscreen);
    struct wlr_foreign_toplevel_handle_v1_fullscreen_event *event = data;
    setViewState(view, view->maximized, event->fullscreen, event->output);
}

static void foreignMinimize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, foreignMinimize);
    struct wlr_foreign_toplevel_handle_v1_minimized_event *event = data;
    minimizeView(view, event->minimized);
}

static void closeView(struct View *view) {
    if (view->toplevel) {
        wlr_xdg_toplevel_send_close(view->toplevel);
    }
#ifdef ETABLI_XWAYLAND
    else {
        wlr_xwayland_surface_close(view->xsurface);
    }
#endif
}

static void foreignClose(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, foreignClose);
    closeView(view);
}

static void requestActivation(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, activation);
    struct wlr_xdg_activation_v1_request_activate_event *event = data;
    if (event->token->seat != server->seat) {
        return;
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->mapped && view->surface == event->surface) {
            if (!server->cycleKeyboard || server->focused != view) {
                focus(server, view, NULL);
            }
            return;
        }
    }
}

static void updateMetadata(struct View *view) {
    if (!view->handle) {
        return;
    }
    const char *title = NULL;
    const char *appId = NULL;
    if (view->toplevel) {
        title = view->toplevel->title;
        appId = view->toplevel->app_id;
    }
#ifdef ETABLI_XWAYLAND
    else {
        title = view->xsurface->title;
        appId = view->xsurface->class;
    }
#endif
    wlr_foreign_toplevel_handle_v1_set_title(view->handle, title ? title : "");
    wlr_foreign_toplevel_handle_v1_set_app_id(view->handle, appId ? appId : "");
}

static void viewTitle(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, title);
    updateMetadata(view);
    view->decorationDirty = true;
    updateDecoration(view);
}

static void viewAppId(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, appId);
    updateMetadata(view);
    if (!showProcessStats(view)) {
        cancelKillConfirmation(view);
    }
    view->resizeBarDirty = true;
    if (view->mapped && (view->maximized || view->snapSide) && !view->fullscreen && managedView(view)) {
        fitView(view);
    }
    updateDecoration(view);
}

static void viewMap(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, map);
    view->mapped = true;
    updateViewVisibility(view);
#ifdef ETABLI_XWAYLAND
    if (view->xsurface && view->xsurface->override_redirect) {
        wlr_scene_node_set_position(&view->tree->node, view->xsurface->x, view->xsurface->y);
        wlr_scene_node_raise_to_top(&view->tree->node);
        return;
    }
#endif
    struct Output *output = findOutput(view->server, view->output);
    if (view->hasInitialPosition) {
        view->hasInitialPosition = false;
        if (view->fullscreen || view->maximized) {
            struct wlr_output *restoredOutput = wlr_output_layout_output_at(
                view->server->layout,
                view->restore.x,
                view->restore.y);
            if (restoredOutput) {
                setViewOutput(view, restoredOutput);
                fitView(view);
            }
        } else {
            wlr_scene_node_set_position(&view->tree->node, view->restore.x, view->restore.y);
            recoverWindowPosition(view);
            updateInputPopups(view->server);
        }
    } else if (output && !view->fullscreen && !view->maximized) {
        struct wlr_box box = viewBox(view);
        int offset = (int)(view->server->placement++ % 8) * 24;
        const int borderSize = viewBorderSize(view);
        const int titleHeight = viewTitleHeight(view);
        const int top = titleHeight ? titleHeight : borderSize;
        int availableX = output->usable.width - box.width - 2 * borderSize;
        const int barHeight = viewResizeBarHeight(view);
        const int bottom = barHeight ? barHeight : borderSize;
        int availableY = output->usable.height - box.height - top - bottom;
        box.x = output->usable.x + borderSize;
        box.y = output->usable.y + top;
        if (availableX > 0) {
            box.x += availableX / 3 + (offset < availableX / 3 ? offset : 0);
        }
        if (availableY > 0) {
            box.y += availableY / 3 + (offset < availableY / 3 ? offset : 0);
        }
        configureView(view, &box);
        setViewOutput(view, output->device);
    }
    sendWindowPosition(view);
    view->handle = wlr_foreign_toplevel_handle_v1_create(view->server->foreign);
    if (view->handle) {
        updateMetadata(view);
        if (view->output) {
            wlr_foreign_toplevel_handle_v1_output_enter(view->handle, view->output);
        }
        wlr_foreign_toplevel_handle_v1_set_maximized(view->handle, view->maximized);
        wlr_foreign_toplevel_handle_v1_set_fullscreen(view->handle, view->fullscreen);
        addSignalListener(&view->handle->events.request_activate, &view->foreignActivate, foreignActivate);
        addSignalListener(&view->handle->events.request_maximize, &view->foreignMaximize, foreignMaximize);
        addSignalListener(&view->handle->events.request_fullscreen, &view->foreignFullscreen, foreignFullscreen);
        addSignalListener(&view->handle->events.request_minimize, &view->foreignMinimize, foreignMinimize);
        addSignalListener(&view->handle->events.request_close, &view->foreignClose, foreignClose);
    }
    focus(view->server, view, NULL);
}

static void hideView(struct View *view) {
    if (view->server->menuView == view) {
        closeWindowMenu(view->server);
    }
    cancelKillConfirmation(view);
    if (view->server->titleClickView == view) {
        view->server->titleClickView = NULL;
    }
    if (view->server->previousDesktopView == view) {
        view->server->previousDesktopView = NULL;
    }
    view->mapped = false;
    view->snapSide = SNAP_NONE;
    view->minimized = false;
    view->processStats = (struct ProcessStats){0};
    view->resizeBarDirty = true;
    if (view->tree) {
        wlr_scene_node_set_enabled(&view->tree->node, false);
    }
    if (view->server->grabbed == view) {
        view->server->grabbed = NULL;
        view->server->menuGrab = false;
    }
    if (view->server->focused == view) {
        view->server->focused = NULL;
        focusNext(view->server);
    }
    if (view->handle) {
        wl_list_remove(&view->foreignActivate.link);
        wl_list_remove(&view->foreignMaximize.link);
        wl_list_remove(&view->foreignFullscreen.link);
        wl_list_remove(&view->foreignMinimize.link);
        wl_list_remove(&view->foreignClose.link);
        wlr_foreign_toplevel_handle_v1_destroy(view->handle);
        view->handle = NULL;
    }
}

static void viewUnmap(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, unmap);
    hideView(view);
}

static void viewCommit(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, commit);
    if (view->toplevel && view->toplevel->base->initial_commit) {
        view->maximized = false;
        view->fullscreen = false;
        struct Output *output = findOutput(view->server, view->toplevel->requested.fullscreen_output);
        if (output) {
            wlr_fractional_scale_v1_notify_scale(view->surface, output->device->scale);
        }
        wlr_xdg_toplevel_set_wm_capabilities(
            view->toplevel,
            WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MAXIMIZE | WLR_XDG_TOPLEVEL_WM_CAPABILITIES_FULLSCREEN |
                WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MINIMIZE);
        setViewState(
            view,
            view->toplevel->requested.maximized,
            view->toplevel->requested.fullscreen,
            view->toplevel->requested.fullscreen_output);
    }
    updateDecoration(view);
}

static void viewMaximize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, maximize);
    if (view->toplevel->base->initialized) {
        setViewState(view, view->toplevel->requested.maximized, view->fullscreen, NULL);
    }
}

static void viewFullscreen(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, full);
    if (view->toplevel->base->initialized) {
        setViewState(
            view,
            view->maximized,
            view->toplevel->requested.fullscreen,
            view->toplevel->requested.fullscreen_output);
    }
}

static void viewMinimize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, minimize);
    if (view->mapped) {
        minimizeView(view, true);
    }
}

static void beginGrab(
    struct View *view,
    uint32_t edges,
    bool fromDecoration) {
    struct Server *server = view->server;
    struct wlr_surface *pointerSurface = server->seat->pointer_state.focused_surface;
    if (server->locked || !view->mapped || view->minimized || view->maximized || view->fullscreen ||
        (edges && viewHasFixedSize(view)) ||
        (!fromDecoration && (!pointerSurface || wlr_surface_get_root_surface(pointerSurface) != view->surface))) {
        return;
    }
    closeWindowMenu(server);
    if (view->snapSide != SNAP_NONE) {
        view->snapSide = SNAP_NONE;
        sendWindowPosition(view);
    }
    server->grabbed = view;
    updatePointerConstraint(server);
    server->edges = edges;
    if (fromDecoration) {
        setDecorationCursor(server, edges);
    }
    server->grabBox = viewBox(view);
    server->grabX = server->cursor->x;
    server->grabY = server->cursor->y;
    if (edges && view->toplevel) {
        wlr_xdg_toplevel_set_resizing(view->toplevel, true);
    }
}

static void viewMove(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, move);
    struct wlr_xdg_toplevel_move_event *event = data;
    if (event->seat->seat == view->server->seat &&
        wlr_seat_validate_pointer_grab_serial(view->server->seat, view->surface, event->serial)) {
        beginGrab(view, 0, false);
    }
}

static void viewResize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, resize);
    struct wlr_xdg_toplevel_resize_event *event = data;
    if (event->seat->seat == view->server->seat &&
        wlr_seat_validate_pointer_grab_serial(view->server->seat, view->surface, event->serial)) {
        beginGrab(view, event->edges, false);
    }
}

static void openWindowMenu(
    struct View *view,
    double x,
    double y);

static void viewMenu(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, menu);
    struct wlr_xdg_toplevel_show_window_menu_event *event = data;
    if (event->seat->seat == view->server->seat && wlr_seat_client_validate_event_serial(event->seat, event->serial)) {
        const struct wlr_box box = viewBox(view);
        struct wlr_box geometry;
        wlr_xdg_surface_get_geometry(view->toplevel->base, &geometry);
        openWindowMenu(view, (double)box.x - geometry.x + event->x, (double)box.y - geometry.y + event->y);
    }
}

static void viewPopup(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, popup);
    createPopup(view->server, data, view->tree);
}

static void viewDestroy(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, destroy);
    cancelKillConfirmation(view);
    if (view->decorationActions) {
        wl_resource_set_user_data(view->decorationActions, NULL);
    }
    if (view->positionResource) {
        wl_resource_set_user_data(view->positionResource, NULL);
    }
    wl_list_remove(&view->map.link);
    wl_list_remove(&view->unmap.link);
    wl_list_remove(&view->commit.link);
    wl_list_remove(&view->popup.link);
    wl_list_remove(&view->maximize.link);
    wl_list_remove(&view->full.link);
    wl_list_remove(&view->minimize.link);
    wl_list_remove(&view->move.link);
    wl_list_remove(&view->resize.link);
    wl_list_remove(&view->menu.link);
    wl_list_remove(&view->title.link);
    wl_list_remove(&view->appId.link);
    wl_list_remove(&view->destroy.link);
    wl_list_remove(&view->link);
    free(view->decorationSummary);
    free(view);
}

static void decorationMode(
    struct wl_listener *listener,
    void *data) {
    (void)data;
    struct DecorationRequest *request = wl_container_of(listener, request, mode);
    wlr_xdg_toplevel_decoration_v1_set_mode(request->decoration, WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
}

static void decorationDestroy(
    struct wl_listener *listener,
    void *data) {
    (void)data;
    struct DecorationRequest *request = wl_container_of(listener, request, destroy);
    wl_list_remove(&request->mode.link);
    wl_list_remove(&request->destroy.link);
    free(request);
}

static void newDecoration(
    struct wl_listener *listener,
    void *data) {
    (void)listener;
    struct wlr_xdg_toplevel_decoration_v1 *decoration = data;
    struct DecorationRequest *request = calloc(1, sizeof(*request));
    if (!request) {
        wl_resource_post_no_memory(decoration->resource);
        return;
    }
    request->decoration = decoration;
    addSignalListener(&decoration->events.request_mode, &request->mode, decorationMode);
    addSignalListener(&decoration->events.destroy, &request->destroy, decorationDestroy);
    decorationMode(&request->mode, NULL);
}

static void newToplevel(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, toplevel);
    struct wlr_xdg_toplevel *toplevel = data;
    struct View *view = calloc(1, sizeof(*view));
    if (!view) {
        wl_resource_post_no_memory(toplevel->resource);
        return;
    }
    view->server = server;
    view->toplevel = toplevel;
    view->surface = toplevel->base->surface;
    view->tree = wlr_scene_xdg_surface_create(server->windows, toplevel->base);
    if (!view->tree) {
        free(view);
        wl_resource_post_no_memory(toplevel->resource);
        return;
    }
    wl_list_insert(server->views.prev, &view->link);
    toplevel->base->data = view->tree;
    addSignalListener(&view->surface->events.map, &view->map, viewMap);
    addSignalListener(&view->surface->events.unmap, &view->unmap, viewUnmap);
    addSignalListener(&view->surface->events.commit, &view->commit, viewCommit);
    addSignalListener(&toplevel->base->events.new_popup, &view->popup, viewPopup);
    addSignalListener(&toplevel->events.request_maximize, &view->maximize, viewMaximize);
    addSignalListener(&toplevel->events.request_fullscreen, &view->full, viewFullscreen);
    addSignalListener(&toplevel->events.request_minimize, &view->minimize, viewMinimize);
    addSignalListener(&toplevel->events.request_move, &view->move, viewMove);
    addSignalListener(&toplevel->events.request_resize, &view->resize, viewResize);
    addSignalListener(&toplevel->events.request_show_window_menu, &view->menu, viewMenu);
    addSignalListener(&toplevel->events.set_title, &view->title, viewTitle);
    addSignalListener(&toplevel->events.set_app_id, &view->appId, viewAppId);
    addSignalListener(&toplevel->events.destroy, &view->destroy, viewDestroy);
}

struct Popup {
    struct Server *server;
    struct wlr_xdg_popup *popup;
    struct wlr_scene_tree *parent;
    struct wl_listener commit, child, reposition, destroy;
};

static struct wlr_box closestOutputBox(
    struct Server *server,
    double x,
    double y) {
    struct wlr_box constraint = {0};
    double nearestDistance = 0;
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        struct wlr_box box;
        wlr_output_layout_get_box(server->layout, output->device, &box);
        if (!outputEnabled(output) || wlr_box_empty(&box)) {
            continue;
        }
        if (wlr_box_contains_point(&box, x, y)) {
            constraint = box;
            break;
        }
        double closestX, closestY;
        wlr_box_closest_point(&box, x, y, &closestX, &closestY);
        const double dx = closestX - x;
        const double dy = closestY - y;
        const double distance = dx * dx + dy * dy;
        if (wlr_box_empty(&constraint) || distance < nearestDistance) {
            constraint = box;
            nearestDistance = distance;
        }
    }
    return constraint;
}

static void configurePopup(struct Popup *entry) {
    struct wlr_xdg_popup *popup = entry->popup;
    const struct wlr_xdg_positioner_rules *rules = &popup->scheduled.rules;
    int parentX, parentY;
    wlr_scene_node_coords(&entry->parent->node, &parentX, &parentY);
    const struct wlr_box *anchor = &rules->anchor_rect;
    double x = (double)parentX + anchor->x;
    double y = (double)parentY + anchor->y;
    switch (rules->anchor) {
    case XDG_POSITIONER_ANCHOR_TOP_RIGHT:
    case XDG_POSITIONER_ANCHOR_RIGHT:
    case XDG_POSITIONER_ANCHOR_BOTTOM_RIGHT:
        x += anchor->width;
        break;
    case XDG_POSITIONER_ANCHOR_TOP_LEFT:
    case XDG_POSITIONER_ANCHOR_LEFT:
    case XDG_POSITIONER_ANCHOR_BOTTOM_LEFT:
        break;
    default:
        x += anchor->width / 2;
        break;
    }
    switch (rules->anchor) {
    case XDG_POSITIONER_ANCHOR_BOTTOM_LEFT:
    case XDG_POSITIONER_ANCHOR_BOTTOM:
    case XDG_POSITIONER_ANCHOR_BOTTOM_RIGHT:
        y += anchor->height;
        break;
    case XDG_POSITIONER_ANCHOR_TOP_LEFT:
    case XDG_POSITIONER_ANCHOR_TOP:
    case XDG_POSITIONER_ANCHOR_TOP_RIGHT:
        break;
    default:
        y += anchor->height / 2;
        break;
    }

    struct wlr_box constraint = closestOutputBox(entry->server, x, y);
    if (!wlr_box_empty(&constraint)) {
        constraint.x -= parentX;
        constraint.y -= parentY;
        wlr_xdg_positioner_rules_unconstrain_box(rules, &constraint, &popup->scheduled.geometry);
    }
    wlr_xdg_surface_schedule_configure(popup->base);
}

static void popupCommit(
    struct wl_listener *listener,
    void *data) {
    struct Popup *popup = wl_container_of(listener, popup, commit);
    if (popup->popup->base->initial_commit) {
        configurePopup(popup);
    }
}

static void popupReposition(
    struct wl_listener *listener,
    void *data) {
    struct Popup *popup = wl_container_of(listener, popup, reposition);
    configurePopup(popup);
}

static void popupDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Popup *popup = wl_container_of(listener, popup, destroy);
    wl_list_remove(&popup->commit.link);
    wl_list_remove(&popup->child.link);
    wl_list_remove(&popup->reposition.link);
    wl_list_remove(&popup->destroy.link);
    free(popup);
}

static void childPopup(
    struct wl_listener *listener,
    void *data) {
    struct Popup *parent = wl_container_of(listener, parent, child);
    createPopup(parent->server, data, parent->popup->base->data);
}

static void createPopup(
    struct Server *server,
    struct wlr_xdg_popup *popup,
    struct wlr_scene_tree *parent) {
    struct Popup *entry = calloc(1, sizeof(*entry));
    if (!entry) {
        wl_resource_post_no_memory(popup->resource);
        return;
    }
    popup->base->data = wlr_scene_xdg_surface_create(parent, popup->base);
    if (!popup->base->data) {
        free(entry);
        wl_resource_post_no_memory(popup->resource);
        return;
    }
    entry->server = server;
    entry->popup = popup;
    entry->parent = parent;
    addSignalListener(&popup->base->surface->events.commit, &entry->commit, popupCommit);
    addSignalListener(&popup->base->events.new_popup, &entry->child, childPopup);
    addSignalListener(&popup->events.reposition, &entry->reposition, popupReposition);
    addSignalListener(&popup->events.destroy, &entry->destroy, popupDestroy);
}

static int clampPosition(
    double position,
    int minimum,
    int maximum) {
    if (position < minimum) {
        return minimum;
    }
    return position > maximum ? maximum : position;
}

static void recoverWindowPosition(struct View *view) {
    struct wlr_box box = viewBox(view);
    box.x = view->tree->node.x;
    box.y = view->tree->node.y;
    if (box.width <= 0 || box.height <= 0) {
        return;
    }
    const int border = viewBorderSize(view);
    const int titleHeight = viewTitleHeight(view);
    const int stripWidth = box.width + 2 * border;
    const int stripHeight = titleHeight ? titleHeight : (box.height < 32 ? box.height : 32);
    const int stripX = box.x - border;
    const int stripY = box.y - titleHeight;
    struct Output *nearest = NULL;
    double nearestDistance = 0;
    int moveX = 0, moveY = 0;
    struct Output *output;
    wl_list_for_each(output, &view->server->outputs, link) {
        const struct wlr_box *usable = &output->usable;
        if (!outputEnabled(output) || usable->width <= 0 || usable->height <= 0) {
            continue;
        }
        int visibleWidth = stripWidth < 32 ? stripWidth : 32;
        if (usable->width < visibleWidth) {
            visibleWidth = usable->width;
        }
        const int visibleHeight = stripHeight < usable->height ? stripHeight : usable->height;
        const int dx = clampPosition(
                           stripX,
                           usable->x + visibleWidth - stripWidth,
                           usable->x + usable->width - visibleWidth) -
                       stripX;
        const int dy = clampPosition(stripY, usable->y, usable->y + usable->height - visibleHeight) - stripY;
        const double distance = (double)dx * dx + (double)dy * dy;
        if (!nearest || distance < nearestDistance || (distance == nearestDistance && output->device == view->output)) {
            nearest = output;
            nearestDistance = distance;
            moveX = dx;
            moveY = dy;
        }
    }
    if (!nearest) {
        return;
    }
    if (moveX || moveY) {
        box.x += moveX;
        box.y += moveY;
        if (view->toplevel) {
            wlr_scene_node_set_position(&view->tree->node, box.x, box.y);
            sendWindowPosition(view);
        } else {
            configureView(view, &box);
        }
        if (view->server->grabbed == view) {
            view->server->grabBox.x += moveX;
            view->server->grabBox.y += moveY;
        }
    }
    setViewOutput(view, nearest->device);
}

static void arrange(struct Server *server) {
    if (server->applyingOutputConfiguration) {
        return;
    }
    updateLockLayout(server);
    struct Output *output;
    bool hasUsableOutput = false;
    wl_list_for_each(output, &server->outputs, link) {
        struct wlr_box full;
        wlr_output_layout_get_box(server->layout, output->device, &full);
        output->usable = full;
        if (!outputEnabled(output) || !wlr_output_layout_get(server->layout, output->device)) {
            continue;
        }
        for (int pass = 0; pass < 2; ++pass) {
            for (int level = ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY; level >= ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND;
                 --level) {
                struct Layer *layer;
                wl_list_for_each(layer, &server->layerSurfaces, link) {
                    struct wlr_layer_surface_v1 *surface = layer->surface;
                    bool reserves = surface->surface->mapped && surface->current.exclusive_zone > 0;
                    if (layer->output != output || !surface->initialized || surface->current.layer != (uint32_t)level ||
                        reserves != (pass == 0)) {
                        continue;
                    }
                    struct wlr_box usable = output->usable;
                    wlr_scene_layer_surface_v1_configure(layer->scene, &full, &usable);
                    if (reserves) {
                        output->usable = usable;
                    }
                }
            }
        }
        if (outputEnabled(output) && output->usable.width > 0 && output->usable.height > 0) {
            hasUsableOutput = true;
        }
    }
    const bool recover = server->recoverWindowPositions && hasUsableOutput;
    if (recover) {
        server->recoverWindowPositions = false;
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->fullscreen || view->maximized || view->snapSide) {
            fitView(view);
        } else if (recover && view->mapped && managedView(view)) {
            recoverWindowPosition(view);
        }
    }
    updateInputPopups(server);
}

static void layoutChanged(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, outputLayout);
    if (!server->applyingOutputConfiguration) {
        closeWindowMenu(server);
        arrange(server);
        scheduleOutputConfiguration(server);
    }
}

static struct Layer *findDesktopLayer(
    struct Server *server,
    pid_t *owner) {
    const pid_t sessionPid = server->desktopSession->pid;
    *owner = 0;
    struct Layer *layer;
    wl_list_for_each(layer, &server->layerSurfaces, link) {
        if (!layer->mapped || layer->surface->current.layer != ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND ||
            strcmp(layer->surface->namespace, "etabli-desktop") != 0) {
            continue;
        }
        pid_t pid = 0;
        wl_client_get_credentials(wl_resource_get_client(layer->surface->resource), &pid, NULL, NULL);
        if (pid > 0 && (sessionPid <= 0 || pid == sessionPid)) {
            *owner = pid;
            return layer;
        }
    }
    return NULL;
}

static void updateDesktopEntry(struct Server *server) {
    pid_t owner;
    findDesktopLayer(server, &owner);
    server->desktopOwner = owner;
    if (owner > 0 && !server->desktopEntry) {
        server->desktopEntry = wlr_foreign_toplevel_handle_v1_create(server->foreign);
        if (server->desktopEntry) {
            wlr_foreign_toplevel_handle_v1_set_app_id(server->desktopEntry, "etabli.show-desktop");
            wlr_foreign_toplevel_handle_v1_set_title(server->desktopEntry, "Établi");
            addSignalListener(
                &server->desktopEntry->events.request_activate,
                &server->desktopActivate,
                activateDesktop);
        }
    } else if (owner == 0 && server->desktopEntry) {
        wl_list_remove(&server->desktopActivate.link);
        wlr_foreign_toplevel_handle_v1_destroy(server->desktopEntry);
        server->desktopEntry = NULL;
        server->previousDesktopView = NULL;
    }
}

static void layerMap(
    struct wl_listener *listener,
    void *data) {
    struct Layer *layer = wl_container_of(listener, layer, map);
    layer->mapped = true;
    updateDesktopEntry(layer->server);
    arrange(layer->server);
    if (layer->surface->current.keyboard_interactive == ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE ||
        (!layer->server->focused && !layer->server->focusedLayerSurface &&
         layer->surface->current.keyboard_interactive == ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND)) {
        focus(layer->server, NULL, layer->surface->surface);
    }
}

static void layerUnmap(
    struct wl_listener *listener,
    void *data) {
    struct Layer *layer = wl_container_of(listener, layer, unmap);
    layer->mapped = false;
    updateDesktopEntry(layer->server);
    arrange(layer->server);
    if (layer->server->focusedLayerSurface == layer->surface->surface) {
        focusNext(layer->server);
    }
}

static void layerCommit(
    struct wl_listener *listener,
    void *data) {
    struct Layer *layer = wl_container_of(listener, layer, commit);
    if (layer->surface->initial_commit || layer->surface->current.committed) {
        struct wlr_scene_tree *parent = layer->server->layers[layer->surface->current.layer];
        if (layer->scene->tree->node.parent != parent) {
            wlr_scene_node_reparent(&layer->scene->tree->node, parent);
        }
        arrange(layer->server);
        struct Server *server = layer->server;
        if (layer->mapped) {
            struct Layer *exclusive = exclusiveKeyboardLayer(server);
            if (exclusive) {
                if (server->focusedLayerSurface != exclusive->surface->surface || !server->exclusiveLayerFocus) {
                    focus(server, NULL, exclusive->surface->surface);
                }
            } else if (
                server->focusedLayerSurface == layer->surface->surface &&
                (server->exclusiveLayerFocus ||
                 layer->surface->current.keyboard_interactive == ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE)) {
                focusNext(server);
            }
        }
    }
}

static void layerPopup(
    struct wl_listener *listener,
    void *data) {
    struct Layer *layer = wl_container_of(listener, layer, popup);
    createPopup(layer->server, data, layer->scene->tree);
}

static void layerDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Layer *layer = wl_container_of(listener, layer, destroy);
    struct Server *server = layer->server;
    wl_list_remove(&layer->link);
    wl_list_remove(&layer->map.link);
    wl_list_remove(&layer->unmap.link);
    wl_list_remove(&layer->commit.link);
    wl_list_remove(&layer->popup.link);
    wl_list_remove(&layer->destroy.link);
    updateDesktopEntry(server);
    if (server->focusedLayerSurface == layer->surface->surface) {
        focusNext(server);
    }
    free(layer);
    arrange(server);
}

static void moveAutomaticLayers(struct Server *server) {
    struct Output *primary = lookupOutput(server, server->primaryOutput);
    if (primary && !outputEnabled(primary)) {
        primary = NULL;
    }
    struct Layer *layer;
    wl_list_for_each(layer, &server->layerSurfaces, link) {
        if (!layer->automaticOutput) {
            continue;
        }
        struct Output *output = layer->output;
        if (primary) {
            output = primary;
        } else if (!output || !outputEnabled(output)) {
            output = findOutput(server, NULL);
        }
        if (layer->output != output) {
            layer->output = output;
            layer->surface->output = output ? output->device : NULL;
            wlr_scene_node_set_enabled(&layer->scene->tree->node, output != NULL);
            if (output) {
                wlr_fractional_scale_v1_notify_scale(layer->surface->surface, output->device->scale);
            }
        }
    }
}

static void newLayer(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, layer);
    struct wlr_layer_surface_v1 *surface = data;
    const bool automaticOutput = !surface->output;
    struct wlr_output *preferred = automaticOutput ? server->primaryOutput : surface->output;
    if (!preferred) {
        preferred = wlr_output_layout_output_at(server->layout, server->cursor->x, server->cursor->y);
    }
    struct Output *output = surface->output ? lookupOutput(server, surface->output) : findOutput(server, preferred);
    if (!output || !outputEnabled(output) || !wlr_output_layout_get(server->layout, output->device)) {
        wlr_layer_surface_v1_destroy(surface);
        return;
    }
    struct Layer *layer = calloc(1, sizeof(*layer));
    if (!layer) {
        wl_resource_post_no_memory(surface->resource);
        return;
    }
    surface->output = output->device;
    wlr_fractional_scale_v1_notify_scale(surface->surface, output->device->scale);
    layer->scene = wlr_scene_layer_surface_v1_create(server->layers[surface->pending.layer], surface);
    if (!layer->scene) {
        free(layer);
        wl_resource_post_no_memory(surface->resource);
        return;
    }
    layer->server = server;
    layer->output = output;
    layer->automaticOutput = automaticOutput;
    layer->surface = surface;
    wl_list_insert(server->layerSurfaces.prev, &layer->link);
    addSignalListener(&surface->surface->events.map, &layer->map, layerMap);
    addSignalListener(&surface->surface->events.unmap, &layer->unmap, layerUnmap);
    addSignalListener(&surface->surface->events.commit, &layer->commit, layerCommit);
    addSignalListener(&surface->events.new_popup, &layer->popup, layerPopup);
    addSignalListener(&surface->events.destroy, &layer->destroy, layerDestroy);
}

#ifdef ETABLI_XWAYLAND
static void xSceneDestroy(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, sceneDestroy);
    wl_list_remove(&view->sceneDestroy.link);
    view->tree = NULL;
    view->decoration = NULL;
    view->resizeBar = NULL;
    view->decorationHeight = 0;
    view->resizeBarWidth = 0;
}

static void xAssociate(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, associate);
    view->surface = view->xsurface->surface;
    view->tree = wlr_scene_subsurface_tree_create(view->server->windows, view->surface);
    if (!view->tree) {
        view->surface = NULL;
        return;
    }
    addSignalListener(&view->tree->node.events.destroy, &view->sceneDestroy, xSceneDestroy);
    wlr_scene_node_set_enabled(&view->tree->node, false);
    addSignalListener(&view->surface->events.map, &view->map, viewMap);
    addSignalListener(&view->surface->events.unmap, &view->unmap, viewUnmap);
    addSignalListener(&view->surface->events.commit, &view->commit, viewCommit);
    if (!view->xsurface->override_redirect) {
        setViewState(
            view,
            view->xsurface->maximized_horz && view->xsurface->maximized_vert,
            view->xsurface->fullscreen,
            NULL);
    }
}

static void detachXSurface(struct View *view) {
    if (!view->surface) {
        return;
    }
    if (view->mapped) {
        hideView(view);
    }
    wl_list_remove(&view->map.link);
    wl_list_remove(&view->unmap.link);
    wl_list_remove(&view->commit.link);
    if (view->tree) {
        wlr_scene_node_destroy(&view->tree->node);
    }
    view->surface = NULL;
}

static void xDissociate(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, dissociate);
    detachXSurface(view);
}

static void xDestroy(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, destroy);
    detachXSurface(view);
    wl_list_remove(&view->associate.link);
    wl_list_remove(&view->dissociate.link);
    wl_list_remove(&view->configure.link);
    wl_list_remove(&view->geometry.link);
    wl_list_remove(&view->decorations.link);
    wl_list_remove(&view->hints.link);
    wl_list_remove(&view->activate.link);
    wl_list_remove(&view->maximize.link);
    wl_list_remove(&view->full.link);
    wl_list_remove(&view->minimize.link);
    wl_list_remove(&view->move.link);
    wl_list_remove(&view->resize.link);
    wl_list_remove(&view->title.link);
    wl_list_remove(&view->appId.link);
    wl_list_remove(&view->destroy.link);
    wl_list_remove(&view->link);
    free(view);
}

static void xDecorations(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, decorations);
    if (view->mapped && (view->maximized || view->snapSide) && !view->fullscreen && managedView(view)) {
        fitView(view);
    }
    updateDecoration(view);
}

static void xHints(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, hints);
    updateDecoration(view);
}

static void xConfigure(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, configure);
    struct wlr_xwayland_surface_configure_event *event = data;
    if (view->tree && (view->fullscreen || view->maximized || view->snapSide)) {
        fitView(view);
    } else {
        struct wlr_box box = {event->x, event->y, event->width, event->height};
        if (view->tree) {
            configureView(view, &box);
        } else {
            wlr_xwayland_surface_configure(view->xsurface, event->x, event->y, event->width, event->height);
        }
    }
}

static void xGeometry(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, geometry);
    if (view->tree && view->xsurface->override_redirect) {
        wlr_scene_node_set_position(&view->tree->node, view->xsurface->x, view->xsurface->y);
    }
    updateDecoration(view);
}

static void xActivate(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, activate);
    if (view->mapped && !view->xsurface->override_redirect) {
        focus(view->server, view, NULL);
    }
}

static void xMaximize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, maximize);
    if (view->tree) {
        setViewState(view, view->xsurface->maximized_horz && view->xsurface->maximized_vert, view->fullscreen, NULL);
    }
}

static void xFullscreen(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, full);
    if (view->tree) {
        setViewState(view, view->maximized, view->xsurface->fullscreen, NULL);
    }
}

static void xMinimize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, minimize);
    struct wlr_xwayland_minimize_event *event = data;
    if (view->tree) {
        minimizeView(view, event->minimize);
    }
}

static void xMove(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, move);
    if (view->server->seat->pointer_state.button_count) {
        beginGrab(view, 0, false);
    }
}

static void xResize(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, resize);
    struct wlr_xwayland_resize_event *event = data;
    if (view->server->seat->pointer_state.button_count) {
        beginGrab(view, event->edges, false);
    }
}

static bool xwaylandGlobalFilter(
    const struct wl_client *client,
    const struct wl_global *global,
    void *data) {
    struct Server *server = data;
    if (!server->xwayland || !server->xwayland->shell_v1 || global != server->xwayland->shell_v1->global) {
        return true;
    }
    return client == server->xwayland->server->client;
}

static void newXSurface(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, xsurface);
    struct wlr_xwayland_surface *surface = data;
    struct View *view = calloc(1, sizeof(*view));
    if (!view) {
        return;
    }
    view->server = server;
    view->xsurface = surface;
    wl_list_insert(server->views.prev, &view->link);
    addSignalListener(&surface->events.associate, &view->associate, xAssociate);
    addSignalListener(&surface->events.dissociate, &view->dissociate, xDissociate);
    addSignalListener(&surface->events.request_configure, &view->configure, xConfigure);
    addSignalListener(&surface->events.set_geometry, &view->geometry, xGeometry);
    addSignalListener(&surface->events.set_decorations, &view->decorations, xDecorations);
    addSignalListener(&surface->events.set_hints, &view->hints, xHints);
    addSignalListener(&surface->events.request_activate, &view->activate, xActivate);
    addSignalListener(&surface->events.request_maximize, &view->maximize, xMaximize);
    addSignalListener(&surface->events.request_fullscreen, &view->full, xFullscreen);
    addSignalListener(&surface->events.request_minimize, &view->minimize, xMinimize);
    addSignalListener(&surface->events.request_move, &view->move, xMove);
    addSignalListener(&surface->events.request_resize, &view->resize, xResize);
    addSignalListener(&surface->events.set_title, &view->title, viewTitle);
    addSignalListener(&surface->events.set_class, &view->appId, viewAppId);
    addSignalListener(&surface->events.destroy, &view->destroy, xDestroy);
}
#endif

static int limitDimension(
    int value,
    int minimum,
    int maximum) {
    if (minimum < 1) {
        minimum = 1;
    }
    if (maximum >= minimum && value > maximum) {
        return maximum;
    }
    return value < minimum ? minimum : value;
}

static void updateGrab(struct Server *server) {
    struct View *view = server->grabbed;
    struct wlr_box box = server->grabBox;
    int dx = (int)(server->cursor->x - server->grabX);
    int dy = (int)(server->cursor->y - server->grabY);
    uint32_t edges = server->edges;
    if (!edges) {
        box.x += dx;
        box.y += dy;
        if (view->toplevel) {
            wlr_scene_node_set_position(&view->tree->node, box.x, box.y);
            sendWindowPosition(view);
        } else {
            configureView(view, &box);
        }
        return;
    }
    const struct ResizeLimits limits = viewResizeLimits(view);
    if (edges & (WLR_EDGE_LEFT | WLR_EDGE_RIGHT)) {
        box.width = limitDimension(box.width + ((edges & WLR_EDGE_LEFT) ? -dx : dx), limits.minWidth, limits.maxWidth);
        if (edges & WLR_EDGE_LEFT) {
            box.x += server->grabBox.width - box.width;
        }
    }
    if (edges & (WLR_EDGE_TOP | WLR_EDGE_BOTTOM)) {
        box.height = limitDimension(
            box.height + ((edges & WLR_EDGE_TOP) ? -dy : dy),
            limits.minHeight,
            limits.maxHeight);
        if (edges & WLR_EDGE_TOP) {
            box.y += server->grabBox.height - box.height;
        }
    }
    configureView(view, &box);
}

static void closeWindowMenu(struct Server *server) {
    if (server->menuBuffer) {
        wlr_scene_node_destroy(&server->menuBuffer->node);
        server->menuBuffer = NULL;
    }
    server->menuView = NULL;
}

static bool drawWindowMenu(
    struct Server *server,
    int highlighted) {
    const int width = server->menuBox.width;
    const int height = server->menuBox.height;
    struct DecorationBuffer *buffer = calloc(1, sizeof(*buffer) + (size_t)width * height * 4);
    if (!buffer) {
        return false;
    }
    wlr_buffer_init(&buffer->base, &decorationBufferImpl, width, height);
    etabli_draw_window_menu(
        buffer->pixels,
        width,
        server->menuRowHeight,
        server->menuEnabled,
        highlighted,
        server->menuView->maximized,
        server->menuView->fullscreen);
    if (server->menuBuffer) {
        wlr_scene_buffer_set_buffer(server->menuBuffer, &buffer->base);
    } else {
        server->menuBuffer = wlr_scene_buffer_create(server->desktopScene, &buffer->base);
    }
    wlr_buffer_drop(&buffer->base);
    if (!server->menuBuffer) {
        return false;
    }
    wlr_scene_node_set_position(&server->menuBuffer->node, server->menuBox.x, server->menuBox.y);
    server->menuHighlight = highlighted;
    return true;
}

static bool layoutWindowMenu(struct Server *server) {
    const struct wlr_box output = closestOutputBox(server, server->menuAnchorX, server->menuAnchorY);
    if (output.width < 3 || output.height < WINDOW_MENU_ACTION_COUNT + 2) {
        return false;
    }
    int width, rowHeight;
    etabli_window_menu_size(&width, &rowHeight);
    if (width > output.width) {
        width = output.width;
    }
    const int maxRowHeight = (output.height - 2) / WINDOW_MENU_ACTION_COUNT;
    if (rowHeight > maxRowHeight) {
        rowHeight = maxRowHeight;
    }
    const int height = rowHeight * WINDOW_MENU_ACTION_COUNT + 2;
    server->menuRowHeight = rowHeight;
    server->menuBox = (struct wlr_box){
        clampPosition(server->menuAnchorX, output.x, output.x + output.width - width),
        clampPosition(server->menuAnchorY, output.y, output.y + output.height - height),
        width,
        height};
    return true;
}

static void openWindowMenu(
    struct View *view,
    double x,
    double y) {
    struct Server *server = view->server;
    if (server->locked || !view->mapped || view->minimized || server->grabbed || server->seat->drag ||
        exclusiveKeyboardLayer(server)) {
        return;
    }
    closeWindowMenu(server);
    server->menuAnchorX = x;
    server->menuAnchorY = y;
    if (!layoutWindowMenu(server)) {
        return;
    }
    focus(server, view, NULL);
    server->menuView = view;
    updatePointerConstraint(server);
    server->menuEnabled = (1u << WINDOW_MENU_ACTION_COUNT) - 1;
    if (view->maximized || view->fullscreen) {
        server->menuEnabled &= ~(1u << WINDOW_MENU_MOVE);
    }
    if (!resizeGripEdges(view)) {
        server->menuEnabled &= ~(1u << WINDOW_MENU_RESIZE);
    }
    if (viewHasFixedSize(view)) {
        server->menuEnabled &= ~((1u << WINDOW_MENU_MAXIMIZE) | (1u << WINDOW_MENU_FULLSCREEN));
    }
    server->titleClickView = NULL;
    if (!drawWindowMenu(server, -1)) {
        closeWindowMenu(server);
    }
}

static int windowMenuRowAtCursor(struct Server *server) {
    const double x = server->cursor->x;
    const double y = server->cursor->y;
    const struct wlr_box *box = &server->menuBox;
    if (x < box->x + 1 || x >= box->x + box->width - 1 || y < box->y + 1 || y >= box->y + box->height - 1) {
        return -1;
    }
    const int row = (int)(y - box->y - 1) / server->menuRowHeight;
    return server->menuEnabled & (1u << row) ? row : -1;
}

static void refreshWindowMenuTheme(struct Server *server) {
    if (!server->menuView) {
        return;
    }
    const bool pointerInMenu = wlr_box_contains_point(&server->menuBox, server->cursor->x, server->cursor->y);
    if (!layoutWindowMenu(server) ||
        !drawWindowMenu(server, pointerInMenu ? windowMenuRowAtCursor(server) : server->menuHighlight)) {
        closeWindowMenu(server);
    }
}

static void runWindowMenuAction(
    struct Server *server,
    int action) {
    struct View *view = server->menuView;
    closeWindowMenu(server);
    switch (action) {
    case WINDOW_MENU_MOVE:
    case WINDOW_MENU_RESIZE:
        beginGrab(view, action == WINDOW_MENU_RESIZE ? resizeGripEdges(view) : 0, true);
        server->menuGrab = server->grabbed != NULL;
        break;
    case WINDOW_MENU_MINIMIZE:
        minimizeView(view, true);
        break;
    case WINDOW_MENU_MAXIMIZE:
        setViewState(view, !view->fullscreen && !view->maximized, false, NULL);
        break;
    case WINDOW_MENU_FULLSCREEN:
        toggleViewMode(view, true);
        break;
    case WINDOW_MENU_CLOSE:
        closeView(view);
        break;
    default:
        break;
    }
}

extern void *etabli_next_window_in_cycle(
    void *context,
    void *boundary,
    void *selected,
    bool previewWasMinimized,
    bool reverse,
    void *(*neighbor)(
        void *,
        void *,
        bool),
    bool (*eligible)(
        void *,
        void *),
    bool *reminimizeSelection);

static void *cycleNeighbor(
    void *context,
    void *window,
    bool reverse) {
    (void)context;
    struct wl_list *link = window;
    return reverse ? link->prev : link->next;
}

static bool cycleEligible(
    void *context,
    void *window) {
    (void)context;
    struct wl_list *link = window;
    struct View *view = wl_container_of(link, view, link);
    return view->mapped && managedView(view);
}

static bool cycleWindow(
    struct InputDevice *input,
    bool reverse) {
    struct Server *server = input->server;
    if (server->grabbed || exclusiveKeyboardLayer(server)) {
        return false;
    }
    if (server->cycleKeyboard && server->cycleKeyboard != input) {
        endWindowCycle(server);
    }
    closeWindowMenu(server);
    struct wl_list *head = &server->views;
    bool reminimizeSelection;
    struct wl_list *link = etabli_next_window_in_cycle(
        server,
        head,
        server->focused ? &server->focused->link : NULL,
        server->cyclePreviewMinimized,
        reverse,
        cycleNeighbor,
        cycleEligible,
        &reminimizeSelection);
    if (!link) {
        return true;
    }
    if (reminimizeSelection) {
        setMinimized(server->focused, true);
    }
    server->cycleKeyboard = input;
    struct View *view = wl_container_of(link, view, link);
    server->cyclePreviewMinimized = view->minimized;
    setFocus(server, view, NULL, true);
    return true;
}

static bool windowMenuKey(
    struct Server *server,
    xkb_keysym_t symbol) {
    if (symbol == XKB_KEY_Escape) {
        closeWindowMenu(server);
        return true;
    }
    if (symbol == XKB_KEY_Return || symbol == XKB_KEY_KP_Enter) {
        if (server->menuHighlight >= 0) {
            runWindowMenuAction(server, server->menuHighlight);
        }
        return true;
    }
    if (symbol != XKB_KEY_Up && symbol != XKB_KEY_Down) {
        return false;
    }
    const int direction = symbol == XKB_KEY_Up ? -1 : 1;
    int row = server->menuHighlight < 0 && direction < 0 ? 0 : server->menuHighlight;
    do {
        row = (row + direction + WINDOW_MENU_ACTION_COUNT) % WINDOW_MENU_ACTION_COUNT;
    } while (!(server->menuEnabled & (1u << row)));
    drawWindowMenu(server, row);
    return true;
}

static bool screenshotShortcut(
    struct Server *server,
    uint32_t code,
    xkb_keysym_t symbol,
    uint32_t modifiers) {
    if (!server->screenshotShortcuts) {
        return false;
    }
    const uint32_t mask = (modifiers & WLR_MODIFIER_CTRL ? 1u : 0u) | (modifiers & WLR_MODIFIER_SHIFT ? 2u : 0u) |
                          (modifiers & WLR_MODIFIER_ALT ? 4u : 0u) | (modifiers & WLR_MODIFIER_LOGO ? 8u : 0u);
    uint32_t character = xkb_keysym_to_utf32(symbol);
    if (character >= 'a' && character <= 'z') {
        character -= 'a' - 'A';
    }
    for (size_t i = 0; i < sizeof(server->screenshotBindings) / sizeof(server->screenshotBindings[0]); ++i) {
        if (server->screenshotBindings[i].modifiers == mask &&
            ((code && server->screenshotBindings[i].code == code) ||
             (character && server->screenshotBindings[i].symbol == character))) {
            if (i == ETABLI_SCREENSHOT_V1_SHORTCUT_SLOT_DESKTOP) {
                if (!server->desktopEntry || server->grabbed || exclusiveKeyboardLayer(server)) {
                    return false;
                }
                if (server->previousDesktopView && !server->locked) {
                    focus(server, server->previousDesktopView, NULL);
                } else {
                    showDesktop(server);
                }
            } else {
                etabli_screenshot_v1_send_shortcut(server->screenshotShortcuts);
            }
            return true;
        }
    }
    return false;
}

static void keyboardKey(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, key);
    notifyActivity(input->server);
    struct Server *server = input->server;
    struct wlr_keyboard_key_event *event = data;
    wlr_seat_set_keyboard(server->seat, input->keyboard);
    if (event->keycode <= KEY_MAX) {
        if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED && input->inputMethodKeys[event->keycode]) {
            const uint64_t generation = input->inputMethodKeys[event->keycode];
            input->inputMethodKeys[event->keycode] = 0;
            struct wlr_input_method_keyboard_grab_v2 *grab = activeInputMethodGrab(server);
            if (grab && generation == server->inputMethodGrabGeneration) {
                wlr_input_method_keyboard_grab_v2_set_keyboard(grab, input->keyboard);
                wlr_input_method_keyboard_grab_v2_send_key(grab, event->time_msec, event->keycode, event->state);
            }
            return;
        }
        if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED && input->consumedKeys[event->keycode]) {
            input->consumedKeys[event->keycode] = false;
            return;
        }
        const uint32_t shortcutModifiers = WLR_MODIFIER_LOGO | WLR_MODIFIER_SHIFT | WLR_MODIFIER_CTRL |
                                           WLR_MODIFIER_ALT | WLR_MODIFIER_MOD3 | WLR_MODIFIER_MOD5;
        if (!server->locked && event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
            const uint32_t modifiers = wlr_keyboard_get_modifiers(input->keyboard) & shortcutModifiers;
            const xkb_keysym_t symbol = xkb_state_key_get_one_sym(input->keyboard->xkb_state, event->keycode + 8);
            if (modifiers == WLR_MODIFIER_LOGO && (symbol == XKB_KEY_l || symbol == XKB_KEY_L)) {
                input->consumedKeys[event->keycode] = true;
                startManagedLock(server);
                return;
            }
        }
        if (!server->locked && !server->seat->drag && event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
            const xkb_keysym_t symbol = xkb_state_key_get_one_sym(input->keyboard->xkb_state, event->keycode + 8);
            const uint32_t modifiers = wlr_keyboard_get_modifiers(input->keyboard);
            input->consumedKeys[event->keycode] = true;
            if (screenshotShortcut(server, event->keycode, symbol, modifiers)) {
                return;
            }
            if ((modifiers & WLR_MODIFIER_ALT) && (symbol == XKB_KEY_Tab || symbol == XKB_KEY_ISO_Left_Tab)) {
                if (cycleWindow(input, modifiers & WLR_MODIFIER_SHIFT)) {
                    return;
                }
            } else if (server->menuView && windowMenuKey(server, symbol)) {
                return;
            } else if (server->menuGrab && symbol == XKB_KEY_Escape) {
                finishGrab(server, event->time_msec);
                return;
            } else if (server->focused && (modifiers & WLR_MODIFIER_ALT)) {
                struct View *view = server->focused;
                switch (symbol) {
                case XKB_KEY_Left:
                case XKB_KEY_Right:
                    if ((modifiers & shortcutModifiers) == (WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT) && !server->grabbed &&
                        !server->menuView && !server->cycleKeyboard &&
                        snapView(view, symbol == XKB_KEY_Left ? SNAP_LEFT : SNAP_RIGHT)) {
                        return;
                    }
                    break;
                case XKB_KEY_F4:
                    if (!(modifiers & (WLR_MODIFIER_CTRL | WLR_MODIFIER_SHIFT | WLR_MODIFIER_LOGO)) && view->toplevel &&
                        view->toplevel->app_id && strcmp(view->toplevel->app_id, "etabli") == 0) {
                        break;
                    }
                    closeView(view);
                    return;
                case XKB_KEY_F9:
                    minimizeView(view, true);
                    return;
                case XKB_KEY_F10:
                    toggleViewMode(view, false);
                    return;
                case XKB_KEY_F11:
                    toggleViewMode(view, true);
                    return;
                default:
                    break;
                }
            } else if (
                symbol == XKB_KEY_F4 && (modifiers & WLR_MODIFIER_ALT) &&
                !(modifiers & (WLR_MODIFIER_CTRL | WLR_MODIFIER_SHIFT | WLR_MODIFIER_LOGO)) && !server->focused &&
                !server->seat->keyboard_state.focused_surface && !server->grabbed && !exclusiveKeyboardLayer(server)) {
                pid_t owner;
                struct Layer *desktop = findDesktopLayer(server, &owner);
                if (desktop && desktop->surface->current.keyboard_interactive !=
                                   ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
                    focus(server, NULL, desktop->surface->surface);
                }
            }
            input->consumedKeys[event->keycode] = false;
        }
    }
    struct wlr_input_method_keyboard_grab_v2 *grab = activeInputMethodGrab(server);
    if (grab && event->state == WL_KEYBOARD_KEY_STATE_PRESSED && event->keycode <= KEY_MAX) {
        input->inputMethodKeys[event->keycode] = server->inputMethodGrabGeneration;
        wlr_input_method_keyboard_grab_v2_set_keyboard(grab, input->keyboard);
        wlr_input_method_keyboard_grab_v2_send_key(grab, event->time_msec, event->keycode, event->state);
    } else {
        wlr_seat_keyboard_notify_key(server->seat, event->time_msec, event->keycode, event->state);
    }
}

static void keyboardModifiers(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, modifiers);
    struct Server *server = input->server;
    if (server->cycleKeyboard == input && !(wlr_keyboard_get_modifiers(input->keyboard) & WLR_MODIFIER_ALT)) {
        endWindowCycle(server);
    }
    wlr_seat_set_keyboard(server->seat, input->keyboard);
    struct wlr_input_method_keyboard_grab_v2 *grab = activeInputMethodGrab(server);
    if (grab) {
        wlr_input_method_keyboard_grab_v2_set_keyboard(grab, input->keyboard);
        wlr_input_method_keyboard_grab_v2_send_modifiers(grab, &input->keyboard->modifiers);
    } else {
        wlr_seat_keyboard_notify_modifiers(server->seat, &input->keyboard->modifiers);
    }
}

static void updateInputCapabilities(struct Server *server) {
    uint32_t capabilities = 0;
    struct InputDevice *input;
    wl_list_for_each(input, &server->inputs, link) {
        switch (input->device->type) {
        case WLR_INPUT_DEVICE_KEYBOARD:
            capabilities |= WL_SEAT_CAPABILITY_KEYBOARD;
            break;
        case WLR_INPUT_DEVICE_POINTER:
            capabilities |= WL_SEAT_CAPABILITY_POINTER;
            break;
        case WLR_INPUT_DEVICE_TOUCH:
            capabilities |= WL_SEAT_CAPABILITY_TOUCH;
            break;
        default:
            break;
        }
    }
    wlr_seat_set_capabilities(server->seat, capabilities);
}

static struct TouchContact *findTouchContact(
    struct Server *server,
    struct wlr_touch *touch,
    int32_t deviceId) {
    struct TouchContact *contact;
    wl_list_for_each(contact, &server->contacts, link) {
        if (contact->touch == touch && contact->deviceId == deviceId) {
            return contact;
        }
    }
    return NULL;
}

static void destroyTouchContact(struct TouchContact *contact) {
    wl_list_remove(&contact->destroy.link);
    wl_list_remove(&contact->nodeDestroy.link);
    wl_list_remove(&contact->link);
    free(contact);
}

static void touchPointDestroy(
    struct wl_listener *listener,
    void *data) {
    struct TouchContact *contact = wl_container_of(listener, contact, destroy);
    destroyTouchContact(contact);
}

static void touchNodeDestroy(
    struct wl_listener *listener,
    void *data) {
    struct TouchContact *contact = wl_container_of(listener, contact, nodeDestroy);
    wl_list_remove(&contact->nodeDestroy.link);
    wl_list_init(&contact->nodeDestroy.link);
    contact->node = NULL;
}

static void clearTouchPoint(
    struct Server *server,
    struct wlr_touch_point *point) {
    if (point->client) {
        wlr_seat_touch_notify_cancel(server->seat, point->client);
    } else {
        struct timespec time;
        clock_gettime(CLOCK_MONOTONIC, &time);
        wlr_seat_touch_notify_up(server->seat, time.tv_sec * 1000 + time.tv_nsec / 1000000, point->touch_id);
    }
}

static void setPadFocus(
    struct InputDevice *input,
    struct wlr_surface *surface) {
    if (!input->padTablet || (surface && !wlr_surface_accepts_tablet_v2(input->padTablet, surface))) {
        surface = NULL;
    }
    if (input->padSurface == surface) {
        return;
    }
    if (input->padSurface) {
        wlr_tablet_v2_tablet_pad_notify_leave(input->pad, input->padSurface);
        wl_list_remove(&input->padSurfaceDestroy.link);
    }
    input->padSurface = NULL;
    if (surface && wlr_tablet_v2_tablet_pad_notify_enter(input->pad, input->padTablet, surface)) {
        input->padSurface = surface;
        wl_signal_add(&surface->events.destroy, &input->padSurfaceDestroy);
    }
}

static void padSurfaceDestroy(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, padSurfaceDestroy);
    setPadFocus(input, NULL);
}

static struct wlr_surface *inputFocusSurface(struct Server *server) {
    if (server->locked) {
        return server->lockFocus;
    }
    return server->focused ? server->focused->surface : server->focusedLayerSurface;
}

static void updateTabletPads(
    struct Server *server,
    struct wlr_surface *surface) {
    struct InputDevice *input;
    wl_list_for_each(input, &server->inputs, link) {
        if (input->pad) {
            setPadFocus(input, surface);
        }
    }
}

static void padAttach(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, padAttach);
    struct InputDevice *tablet;
    wl_list_for_each(tablet, &input->server->inputs, link) {
        if (tablet->tablet && tablet->device == data) {
            setPadFocus(input, NULL);
            input->padAttached = true;
            input->padTablet = tablet->tablet;
            setPadFocus(input, inputFocusSurface(input->server));
            return;
        }
    }
}

static void padButton(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, padButton);
    notifyActivity(input->server);
    struct wlr_tablet_pad_button_event *event = data;
    setPadFocus(input, inputFocusSurface(input->server));
    if (event->group < input->pad->group_count) {
        wlr_tablet_v2_tablet_pad_notify_mode(input->pad, event->group, event->mode, event->time_msec);
    }
    wlr_tablet_v2_tablet_pad_notify_button(
        input->pad,
        event->button,
        event->time_msec,
        event->state == WLR_BUTTON_PRESSED ? ZWP_TABLET_PAD_V2_BUTTON_STATE_PRESSED
                                           : ZWP_TABLET_PAD_V2_BUTTON_STATE_RELEASED);
}

static void padRing(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, padRing);
    notifyActivity(input->server);
    struct wlr_tablet_pad_ring_event *event = data;
    setPadFocus(input, inputFocusSurface(input->server));
    wlr_tablet_v2_tablet_pad_notify_ring(
        input->pad,
        event->ring,
        event->position,
        event->source == WLR_TABLET_PAD_RING_SOURCE_FINGER,
        event->time_msec);
}

static void padStrip(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, padStrip);
    notifyActivity(input->server);
    struct wlr_tablet_pad_strip_event *event = data;
    setPadFocus(input, inputFocusSurface(input->server));
    wlr_tablet_v2_tablet_pad_notify_strip(
        input->pad,
        event->strip,
        event->position,
        event->source == WLR_TABLET_PAD_STRIP_SOURCE_FINGER,
        event->time_msec);
}

static void refreshPadTablets(struct Server *server) {
    struct InputDevice *input;
    struct wlr_tablet_v2_tablet *onlyTablet = NULL;
    wl_list_for_each(input, &server->inputs, link) {
        if (input->tablet) {
            if (onlyTablet) {
                onlyTablet = NULL;
                break;
            }
            onlyTablet = input->tablet;
        }
    }
    wl_list_for_each(input, &server->inputs, link) {
        if (input->pad && !input->padAttached && input->padTablet != onlyTablet) {
            setPadFocus(input, NULL);
            input->padTablet = onlyTablet;
            setPadFocus(input, inputFocusSurface(server));
        }
    }
}

static int32_t inputSetting(
    const struct InputDevice *input,
    uint32_t setting) {
    if (input->keyboard) {
        if (setting == INPUT_SETTING(REPEAT_RATE)) {
            return input->keyboard->repeat_info.rate;
        }
        if (setting == INPUT_SETTING(REPEAT_DELAY)) {
            return input->keyboard->repeat_info.delay;
        }
        return INT32_MIN;
    }
    struct libinput_device *device = input->libinput;
    if (!device) {
        return INT32_MIN;
    }
    switch (setting) {
    case INPUT_SETTING(ACCELERATION):
        if (libinput_device_config_accel_is_available(device)) {
            return lround(libinput_device_config_accel_get_speed(device) * 100);
        }
        break;
    case INPUT_SETTING(ACCELERATION_PROFILE): {
        const uint32_t profiles = LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT | LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE;
        if ((libinput_device_config_accel_get_profiles(device) & profiles) == profiles) {
            const enum libinput_config_accel_profile profile = libinput_device_config_accel_get_profile(device);
            if (profile == LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE || profile == LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT) {
                return profile == LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT;
            }
        }
        break;
    }
    case INPUT_SETTING(TAP):
        if (input->touchpad && libinput_device_config_tap_get_finger_count(device)) {
            return libinput_device_config_tap_get_enabled(device) == LIBINPUT_CONFIG_TAP_ENABLED;
        }
        break;
    case INPUT_SETTING(NATURAL_SCROLL):
        if (libinput_device_config_scroll_has_natural_scroll(device)) {
            return libinput_device_config_scroll_get_natural_scroll_enabled(device);
        }
        break;
    case INPUT_SETTING(TWO_FINGER_SCROLL):
        if (input->touchpad && (libinput_device_config_scroll_get_methods(device) & LIBINPUT_CONFIG_SCROLL_2FG)) {
            return libinput_device_config_scroll_get_method(device);
        }
        break;
    case INPUT_SETTING(DISABLE_WHILE_TYPING):
        if (input->touchpad && libinput_device_config_dwt_is_available(device)) {
            return libinput_device_config_dwt_get_enabled(device) == LIBINPUT_CONFIG_DWT_ENABLED;
        }
        break;
    }
    return INT32_MIN;
}

static bool applyInputSetting(
    struct InputDevice *input,
    uint32_t setting,
    int32_t value) {
    struct wlr_keyboard *keyboard = input->keyboard;
    if (setting == INPUT_SETTING(REPEAT_RATE) && value >= 0 && value <= 1000) {
        wlr_keyboard_set_repeat_info(keyboard, value, keyboard->repeat_info.delay);
        return true;
    }
    if (setting == INPUT_SETTING(REPEAT_DELAY) && value >= 0 && value <= 10000) {
        wlr_keyboard_set_repeat_info(keyboard, keyboard->repeat_info.rate, value);
        return true;
    }
    struct libinput_device *device = input->libinput;
    if (setting == INPUT_SETTING(ACCELERATION)) {
        return value >= -100 && value <= 100 &&
               libinput_device_config_accel_set_speed(device, value / 100.0) == LIBINPUT_CONFIG_STATUS_SUCCESS;
    }
    if (setting == INPUT_SETTING(TWO_FINGER_SCROLL)) {
        const uint32_t methods = libinput_device_config_scroll_get_methods(device);
        return (value == LIBINPUT_CONFIG_SCROLL_NO_SCROLL ||
                ((value == LIBINPUT_CONFIG_SCROLL_2FG || value == LIBINPUT_CONFIG_SCROLL_EDGE ||
                  value == LIBINPUT_CONFIG_SCROLL_ON_BUTTON_DOWN) &&
                 (methods & value))) &&
               libinput_device_config_scroll_set_method(device, value) == LIBINPUT_CONFIG_STATUS_SUCCESS;
    }
    if (value != 0 && value != 1) {
        return false;
    }
    switch (setting) {
    case INPUT_SETTING(ACCELERATION_PROFILE):
        return libinput_device_config_accel_set_profile(
                   device,
                   value ? LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT : LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE) ==
               LIBINPUT_CONFIG_STATUS_SUCCESS;
    case INPUT_SETTING(TAP):
        return libinput_device_config_tap_set_enabled(
                   device,
                   value ? LIBINPUT_CONFIG_TAP_ENABLED : LIBINPUT_CONFIG_TAP_DISABLED) ==
               LIBINPUT_CONFIG_STATUS_SUCCESS;
    case INPUT_SETTING(NATURAL_SCROLL):
        return libinput_device_config_scroll_set_natural_scroll_enabled(device, value) ==
               LIBINPUT_CONFIG_STATUS_SUCCESS;
    case INPUT_SETTING(DISABLE_WHILE_TYPING):
        return libinput_device_config_dwt_set_enabled(
                   device,
                   value ? LIBINPUT_CONFIG_DWT_ENABLED : LIBINPUT_CONFIG_DWT_DISABLED) ==
               LIBINPUT_CONFIG_STATUS_SUCCESS;
    default:
        return false;
    }
}

static void inputProfileKey(
    const struct InputDevice *input,
    uint32_t setting,
    char *key,
    size_t size) {
    snprintf(key, size, "%s:%u", input->settingsIdentity, setting);
}

static void configureInputSettings(struct InputDevice *input) {
    if (!input->keyboard && input->device->type != WLR_INPUT_DEVICE_POINTER) {
        return;
    }
    struct wlr_input_device *device = input->device;
    struct udev_device *udev = NULL;
    if (wlr_input_device_is_libinput(device)) {
        input->libinput = wlr_libinput_get_device_handle(device);
        udev = libinput_device_get_udev_device(input->libinput);
    }
    if (!input->keyboard && !input->libinput) {
        return;
    }
    const char *path = udev ? udev_device_get_property_value(udev, "ID_PATH") : NULL;
    if (!path && udev) {
        struct udev_device *parent = udev_device_get_parent_with_subsystem_devtype(udev, "input", NULL);
        parent = parent ? udev_device_get_parent(parent) : NULL;
        path = parent ? udev_device_get_syspath(parent) : NULL;
    }
    const char *serial = udev ? udev_device_get_property_value(udev, "ID_SERIAL_SHORT") : NULL;
    const char *interface = udev ? udev_device_get_property_value(udev, "ID_USB_INTERFACE_NUM") : NULL;
    input->touchpad = input->libinput && ((udev && udev_device_get_property_value(udev, "ID_INPUT_TOUCHPAD")) ||
                                          libinput_device_config_tap_get_finger_count(input->libinput) > 0);
    const char *location = serial ? serial : path;
    if (!location) {
        location = input->libinput ? libinput_device_get_sysname(input->libinput) : "wayland";
    }
    snprintf(
        input->settingsIdentity,
        sizeof(input->settingsIdentity),
        "%u:%04x:%04x:%.32s:%.360s:%.240s",
        (unsigned)device->type,
        input->libinput ? libinput_device_get_id_vendor(input->libinput) : 0u,
        input->libinput ? libinput_device_get_id_product(input->libinput) : 0u,
        serial && interface ? interface : "",
        location ? location : "",
        device->name ? device->name : "");
    if (udev) {
        udev_device_unref(udev);
    }
    bool configurable = false;
    for (uint32_t setting = 0; setting < INPUT_SETTING_COUNT; ++setting) {
        if (inputSetting(input, setting) == INT32_MIN) {
            continue;
        }
        configurable = true;
        if (input->server->inputProfiles) {
            char key[sizeof(input->settingsIdentity) + 16];
            inputProfileKey(input, setting, key, sizeof(key));
            const char *saved = etabli_display_profiles_find(input->server->inputProfiles, key);
            if (saved && *saved) {
                char *end;
                const long value = strtol(saved, &end, 10);
                if (!*end && value >= INT32_MIN && value <= INT32_MAX) {
                    applyInputSetting(input, setting, value);
                }
            }
        }
    }
    if (configurable) {
        input->settingsId = ++input->server->nextInputSettingsId;
    }
}

static void sendInputDevice(
    struct wl_resource *resource,
    const struct InputDevice *input) {
    char name[256];
    snprintf(name, sizeof(name), "%s", input->device->name ? input->device->name : "");
    etabli_input_settings_manager_v1_send_device(resource, input->settingsId, input->settingsIdentity, name);
    for (uint32_t setting = 0; setting < INPUT_SETTING_COUNT; ++setting) {
        const int32_t value = inputSetting(input, setting);
        if (value != INT32_MIN) {
            etabli_input_settings_manager_v1_send_setting(resource, input->settingsId, setting, value);
        }
    }
}

static void setInputSetting(
    struct wl_client *client,
    struct wl_resource *resource,
    uint32_t id,
    uint32_t setting,
    int32_t value) {
    struct Server *server = wl_resource_get_user_data(resource);
    pid_t pid = 0;
    wl_client_get_credentials(client, &pid, NULL, NULL);
    if (server->locked || (server->desktopSession->launcher && pid != server->desktopSession->pid)) {
        etabli_input_settings_manager_v1_send_failed(resource);
        return;
    }
    struct InputDevice *input;
    wl_list_for_each(input, &server->inputs, link) {
        if (!id || input->settingsId != id) {
            continue;
        }
        const int32_t previous = inputSetting(input, setting);
        if (previous != INT32_MIN) {
            if (previous == value) {
                return;
            }
            if (server->inputProfiles && applyInputSetting(input, setting, value)) {
                char key[sizeof(input->settingsIdentity) + 16], saved[16];
                inputProfileKey(input, setting, key, sizeof(key));
                snprintf(saved, sizeof(saved), "%d", value);
                if (etabli_display_profiles_save(server->inputProfiles, key, saved)) {
                    struct wl_resource *observer;
                    wl_resource_for_each(observer, &server->inputSettingsResources) {
                        etabli_input_settings_manager_v1_send_setting(
                            observer,
                            id,
                            setting,
                            inputSetting(input, setting));
                    }
                    return;
                }
                applyInputSetting(input, setting, previous);
            }
            etabli_input_settings_manager_v1_send_setting(resource, id, setting, inputSetting(input, setting));
        }
        break;
    }
    etabli_input_settings_manager_v1_send_failed(resource);
}

static void inputSettingsDisconnected(struct wl_resource *resource) { wl_list_remove(wl_resource_get_link(resource)); }

static void bindInputSettings(
    struct wl_client *client,
    void *data,
    uint32_t version,
    uint32_t id) {
    struct wl_resource *resource = wl_resource_create(client, &etabli_input_settings_manager_v1_interface, version, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    static const struct etabli_input_settings_manager_v1_interface implementation = {
        .destroy = displaySettingsDestroy,
        .set_setting = setInputSetting,
    };
    struct Server *server = data;
    wl_list_insert(&server->inputSettingsResources, wl_resource_get_link(resource));
    wl_resource_set_implementation(resource, &implementation, data, inputSettingsDisconnected);
    struct InputDevice *input;
    wl_list_for_each_reverse(input, &server->inputs, link) {
        if (input->settingsId) {
            sendInputDevice(resource, input);
        }
    }
    etabli_input_settings_manager_v1_send_done(resource);
}

static void inputDestroy(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, destroy);
    struct Server *server = input->server;
    wl_list_remove(&input->link);
    wl_list_remove(&input->destroy.link);
    if (input->keyboard) {
        if (server->cycleKeyboard == input) {
            endWindowCycle(server);
        }
        wl_list_remove(&input->key.link);
        wl_list_remove(&input->modifiers.link);
        if (wlr_seat_get_keyboard(server->seat) == input->keyboard) {
            struct wlr_keyboard *replacement = NULL;
            struct InputDevice *candidate;
            wl_list_for_each(candidate, &server->inputs, link) {
                if (candidate->keyboard) {
                    replacement = candidate->keyboard;
                    break;
                }
            }
            wlr_seat_set_keyboard(server->seat, replacement);
            keyboardFocus(server, inputFocusSurface(server));
        }
    } else if (input->device->type == WLR_INPUT_DEVICE_SWITCH) {
        wl_list_remove(&input->toggle.link);
    } else if (input->device->type == WLR_INPUT_DEVICE_TOUCH) {
        struct wlr_touch *touch = wlr_touch_from_input_device(input->device);
        struct wl_list *link = server->contacts.next;
        while (link != &server->contacts) {
            struct TouchContact *contact = wl_container_of(link, contact, link);
            if (contact->touch == touch) {
                struct wlr_touch_point *point = contact->point;
                destroyTouchContact(contact);
                clearTouchPoint(server, point);
                link = server->contacts.next;
            } else {
                link = link->next;
            }
        }
    } else if (input->pad) {
        setPadFocus(input, NULL);
        wl_list_remove(&input->padAttach.link);
        wl_list_remove(&input->padButton.link);
        wl_list_remove(&input->padRing.link);
        wl_list_remove(&input->padStrip.link);
    } else if (input->tablet) {
        struct InputDevice *pad;
        wl_list_for_each(pad, &server->inputs, link) {
            if (pad->padTablet == input->tablet) {
                setPadFocus(pad, NULL);
                pad->padTablet = NULL;
                pad->padAttached = false;
            }
        }
        refreshPadTablets(server);
    }
    updateInputCapabilities(server);
    if (input->settingsId) {
        struct wl_resource *resource;
        wl_resource_for_each(resource, &server->inputSettingsResources) {
            etabli_input_settings_manager_v1_send_removed(resource, input->settingsId);
        }
    }
    free(input);
}

static void enableNumLock(struct wlr_keyboard *keyboard) {
    const xkb_mod_index_t index = xkb_keymap_mod_get_index(keyboard->keymap, XKB_MOD_NAME_NUM);
    if (index >= sizeof(xkb_mod_mask_t) * 8) {
        return;
    }

    const struct wlr_keyboard_modifiers modifiers = keyboard->modifiers;
    wlr_keyboard_notify_modifiers(
        keyboard,
        modifiers.depressed,
        modifiers.latched,
        modifiers.locked | ((xkb_mod_mask_t)1 << index),
        modifiers.group);
}

static bool configureKeyboard(struct InputDevice *input) {
    struct wlr_keyboard *keyboard = wlr_keyboard_from_input_device(input->device);
    struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *keymap = context ? xkb_keymap_new_from_names(context, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS) : NULL;
    const bool configured = keymap && wlr_keyboard_set_keymap(keyboard, keymap);
    xkb_keymap_unref(keymap);
    xkb_context_unref(context);
    if (!configured) {
        return false;
    }
    input->keyboard = keyboard;
    enableNumLock(keyboard);
    wlr_keyboard_set_repeat_info(keyboard, 25, 600);
    addSignalListener(&keyboard->events.key, &input->key, keyboardKey);
    addSignalListener(&keyboard->events.modifiers, &input->modifiers, keyboardModifiers);
    return true;
}

static void lidToggle(
    struct wl_listener *listener,
    void *data) {
    struct InputDevice *input = wl_container_of(listener, input, toggle);
    struct wlr_switch_toggle_event *event = data;
    struct Server *server = input->server;
    if (!server->desktopSession->launcher || event->switch_type != WLR_SWITCH_TYPE_LID) {
        return;
    }
    server->lidClosed = event->switch_state == WLR_SWITCH_STATE_ON;
#ifdef ETABLI_SESSION_LOCK
    server->lidLockPending = server->lidClosed && server->idleSettings[2];
    if (server->lidLockPending) {
        startManagedLock(server);
    }
#endif
    notifyActivity(server);
    updateOutputPower(server);
}

static void newInput(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, input);
    struct wlr_input_device *device = data;
    struct InputDevice *input = calloc(1, sizeof(*input));
    if (!input) {
        return;
    }
    input->server = server;
    input->device = device;
    if (device->type == WLR_INPUT_DEVICE_KEYBOARD && !configureKeyboard(input)) {
        free(input);
        return;
    }
    configureInputSettings(input);
    wl_list_insert(&server->inputs, &input->link);
    if (input->settingsId) {
        struct wl_resource *resource;
        wl_resource_for_each(resource, &server->inputSettingsResources) { sendInputDevice(resource, input); }
    }
    addSignalListener(&device->events.destroy, &input->destroy, inputDestroy);
    switch (device->type) {
    case WLR_INPUT_DEVICE_SWITCH:
        addSignalListener(&wlr_switch_from_input_device(device)->events.toggle, &input->toggle, lidToggle);
        break;
    case WLR_INPUT_DEVICE_KEYBOARD:
        wlr_seat_set_keyboard(server->seat, input->keyboard);
        break;
    case WLR_INPUT_DEVICE_TABLET:
        input->tablet = wlr_tablet_create(server->tabletManager, server->seat, device);
        wlr_tablet_from_input_device(device)->data = input->tablet;
        wlr_cursor_attach_input_device(server->cursor, device);
        refreshPadTablets(server);
        break;
    case WLR_INPUT_DEVICE_TABLET_PAD: {
        struct wlr_tablet_pad *pad = wlr_tablet_pad_from_input_device(device);
        input->pad = wlr_tablet_pad_create(server->tabletManager, server->seat, device);
        if (input->pad) {
            input->padSurfaceDestroy.notify = padSurfaceDestroy;
            addSignalListener(&pad->events.attach_tablet, &input->padAttach, padAttach);
            addSignalListener(&pad->events.button, &input->padButton, padButton);
            addSignalListener(&pad->events.ring, &input->padRing, padRing);
            addSignalListener(&pad->events.strip, &input->padStrip, padStrip);
            refreshPadTablets(server);
        }
        break;
    }
    default:
        wlr_cursor_attach_input_device(server->cursor, device);
        break;
    }
    updateInputCapabilities(server);
    if (input->keyboard) {
        keyboardFocus(server, inputFocusSurface(server));
    }
}

static struct wlr_scene_surface *sceneSurfaceAt(
    struct Server *server,
    double x,
    double y,
    double *sx,
    double *sy) {
    struct wlr_scene_tree *tree = server->locked ? server->lockScene : server->desktopScene;
    struct wlr_scene_node *node = wlr_scene_node_at(&tree->node, x, y, sx, sy);
    if (!node || node->type != WLR_SCENE_NODE_BUFFER) {
        return NULL;
    }
    return wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
}

static struct View *focusSurface(
    struct Server *server,
    struct wlr_surface *surface) {
    surface = wlr_surface_get_root_surface(surface);
    if (server->locked) {
        if (wlr_session_lock_surface_v1_try_from_wlr_surface(surface)) {
            server->lockFocus = surface;
            keyboardFocus(server, surface);
            updateTabletPads(server, surface);
        }
        return NULL;
    }
    struct wlr_xdg_surface *xdg = wlr_xdg_surface_try_from_wlr_surface(surface);
    while (xdg && xdg->role == WLR_XDG_SURFACE_ROLE_POPUP && xdg->popup->parent) {
        surface = xdg->popup->parent;
        xdg = wlr_xdg_surface_try_from_wlr_surface(surface);
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->mapped && view->surface == surface && managedView(view)) {
            focus(server, view, NULL);
            return view;
        }
    }
    struct wlr_layer_surface_v1 *layer = wlr_layer_surface_v1_try_from_wlr_surface(surface);
    if (layer && layer->current.keyboard_interactive != ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
        focus(server, NULL, surface);
    }
    return NULL;
}

static void moveDragIcon(
    struct Server *server,
    double x,
    double y) {
    if (server->dragIcon) {
        wlr_scene_node_set_position(&server->dragIcon->node, x, y);
    }
}

static void touchDown(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, touchDown);
    notifyActivity(server);
    struct wlr_touch_down_event *event = data;
    if (findTouchContact(server, event->touch, event->touch_id) || !findOutput(server, NULL)) {
        return;
    }
    double x, y, sx, sy;
    wlr_cursor_absolute_to_layout_coords(server->cursor, &event->touch->base, event->x, event->y, &x, &y);
    struct wlr_scene_surface *target = sceneSurfaceAt(server, x, y, &sx, &sy);
    if (!target) {
        return;
    }
    struct TouchContact *contact = calloc(1, sizeof(*contact));
    if (!contact) {
        return;
    }
    int32_t id;
    do {
        id = (int32_t)(server->nextContactId++ & INT32_MAX);
    } while (wlr_seat_touch_get_point(server->seat, id));
    focusSurface(server, target->surface);
    wlr_seat_touch_notify_down(server->seat, target->surface, event->time_msec, id, sx, sy);
    contact->point = wlr_seat_touch_get_point(server->seat, id);
    if (!contact->point) {
        free(contact);
        return;
    }
    contact->touch = event->touch;
    contact->deviceId = event->touch_id;
    contact->x = x;
    contact->y = y;
    contact->node = &target->buffer->node;
    wl_list_insert(&server->contacts, &contact->link);
    addSignalListener(&contact->point->events.destroy, &contact->destroy, touchPointDestroy);
    addSignalListener(&contact->node->events.destroy, &contact->nodeDestroy, touchNodeDestroy);
}

static void touchMotion(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, touchMotion);
    notifyActivity(server);
    struct wlr_touch_motion_event *event = data;
    struct TouchContact *contact = findTouchContact(server, event->touch, event->touch_id);
    if (!contact || !findOutput(server, NULL)) {
        return;
    }
    const int32_t id = contact->point->touch_id;
    double x, y, sx = 0, sy = 0;
    wlr_cursor_absolute_to_layout_coords(server->cursor, &event->touch->base, event->x, event->y, &x, &y);
    contact->x = x;
    contact->y = y;
    struct wlr_drag *drag = server->seat->drag;
    if (drag && drag->grab_type == WLR_DRAG_GRAB_KEYBOARD_TOUCH && drag->grab_touch_id == id) {
        moveDragIcon(server, x, y);
        struct wlr_scene_surface *target = sceneSurfaceAt(server, x, y, &sx, &sy);
        if (target) {
            wlr_seat_touch_point_focus(server->seat, target->surface, event->time_msec, id, sx, sy);
        } else {
            wlr_seat_touch_point_clear_focus(server->seat, event->time_msec, id);
        }
    } else if (contact->node) {
        int left, top;
        wlr_scene_node_coords(contact->node, &left, &top);
        sx = x - left;
        sy = y - top;
    } else {
        return;
    }
    wlr_seat_touch_notify_motion(server->seat, event->time_msec, id, sx, sy);
}

static void touchUp(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, touchUp);
    notifyActivity(server);
    struct wlr_touch_up_event *event = data;
    struct TouchContact *contact = findTouchContact(server, event->touch, event->touch_id);
    if (contact) {
        wlr_seat_touch_notify_up(server->seat, event->time_msec, contact->point->touch_id);
    }
}

static void touchCancel(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, touchCancel);
    struct wlr_touch_cancel_event *event = data;
    struct TouchContact *contact = findTouchContact(server, event->touch, event->touch_id);
    if (contact) {
        clearTouchPoint(server, contact->point);
    }
}

static void touchFrame(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, touchFrame);
    wlr_seat_touch_notify_frame(server->seat);
}

static void tabletNodeDestroy(
    struct wl_listener *listener,
    void *data) {
    struct TabletTool *tool = wl_container_of(listener, tool, nodeDestroy);
    wl_list_remove(&tool->nodeDestroy.link);
    wl_list_init(&tool->nodeDestroy.link);
    tool->node = NULL;
}

static void tabletSetNode(
    struct TabletTool *tool,
    struct wlr_scene_node *node) {
    wl_list_remove(&tool->nodeDestroy.link);
    wl_list_init(&tool->nodeDestroy.link);
    tool->node = node;
    if (node) {
        addSignalListener(&node->events.destroy, &tool->nodeDestroy, tabletNodeDestroy);
    }
}

static void tabletToolDestroy(
    struct wl_listener *listener,
    void *data) {
    struct TabletTool *tool = wl_container_of(listener, tool, destroy);
    tabletSetNode(tool, NULL);
    wl_list_remove(&tool->cursor.link);
    wl_list_remove(&tool->destroy.link);
    wl_list_remove(&tool->link);
    free(tool);
}

static void tabletSetCursor(
    struct wl_listener *listener,
    void *data) {
    struct TabletTool *tool = wl_container_of(listener, tool, cursor);
    struct wlr_tablet_v2_event_cursor *event = data;
    if (tool->tool->focused_surface && event->seat_client &&
        wl_resource_get_client(tool->tool->focused_surface->resource) == event->seat_client->client) {
        tool->server->decorationCursorActive = false;
        wlr_cursor_set_surface(tool->server->cursor, event->surface, event->hotspot_x, event->hotspot_y);
    }
}

static void tabletPosition(
    struct TabletTool *tool,
    struct wlr_tablet *tablet,
    double x,
    double y) {
    struct Server *server = tool->server;
    if (!tablet->data || !findOutput(server, NULL)) {
        return;
    }
    wlr_cursor_warp_absolute(server->cursor, &tablet->base, x, y);
    const double layoutX = server->cursor->x;
    const double layoutY = server->cursor->y;
    if (tool->node && wlr_tablet_tool_v2_has_implicit_grab(tool->tool)) {
        int left, top;
        wlr_scene_node_coords(tool->node, &left, &top);
        wlr_tablet_v2_tablet_tool_notify_motion(tool->tool, layoutX - left, layoutY - top);
        return;
    }
    double sx, sy;
    struct wlr_scene_surface *target = sceneSurfaceAt(server, layoutX, layoutY, &sx, &sy);
    if (!target || !wlr_surface_accepts_tablet_v2(tablet->data, target->surface)) {
        wlr_tablet_v2_tablet_tool_notify_proximity_out(tool->tool);
        tabletSetNode(tool, NULL);
        setDefaultCursor(server);
        return;
    }
    if (tool->tool->focused_surface != target->surface) {
        setDefaultCursor(server);
        wlr_tablet_v2_tablet_tool_notify_proximity_in(tool->tool, tablet->data, target->surface);
    }
    if (tool->node != &target->buffer->node) {
        tabletSetNode(tool, &target->buffer->node);
    }
    wlr_tablet_v2_tablet_tool_notify_motion(tool->tool, sx, sy);
}

static void tabletProximity(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, tabletProximity);
    notifyActivity(server);
    struct wlr_tablet_tool_proximity_event *event = data;
    struct TabletTool *tool = event->tool->data;
    if (event->state == WLR_TABLET_TOOL_PROXIMITY_OUT) {
        if (tool) {
            wlr_tablet_v2_tablet_tool_notify_proximity_out(tool->tool);
            tabletSetNode(tool, NULL);
            setDefaultCursor(server);
        }
        return;
    }
    if (!tool && event->tablet->data) {
        tool = calloc(1, sizeof(*tool));
        if (!tool) {
            return;
        }
        tool->server = server;
        wl_list_init(&tool->nodeDestroy.link);
        addSignalListener(&event->tool->events.destroy, &tool->destroy, tabletToolDestroy);
        tool->tool = wlr_tablet_tool_create(server->tabletManager, server->seat, event->tool);
        if (!tool->tool) {
            wl_list_remove(&tool->destroy.link);
            free(tool);
            return;
        }
        event->tool->data = tool;
        wl_list_insert(&server->tabletTools, &tool->link);
        addSignalListener(&tool->tool->events.set_cursor, &tool->cursor, tabletSetCursor);
    }
    if (tool) {
        tabletPosition(tool, event->tablet, event->x, event->y);
    }
}

static void tabletAxis(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, tabletAxis);
    notifyActivity(server);
    struct wlr_tablet_tool_axis_event *event = data;
    struct TabletTool *tool = event->tool->data;
    if (!tool) {
        return;
    }
    const uint32_t axes = event->updated_axes;
    if (axes & (WLR_TABLET_TOOL_AXIS_X | WLR_TABLET_TOOL_AXIS_Y)) {
        tabletPosition(
            tool,
            event->tablet,
            axes & WLR_TABLET_TOOL_AXIS_X ? event->x : NAN,
            axes & WLR_TABLET_TOOL_AXIS_Y ? event->y : NAN);
    }
    if (axes & WLR_TABLET_TOOL_AXIS_PRESSURE) {
        wlr_tablet_v2_tablet_tool_notify_pressure(tool->tool, event->pressure);
    }
    if (axes & WLR_TABLET_TOOL_AXIS_DISTANCE) {
        wlr_tablet_v2_tablet_tool_notify_distance(tool->tool, event->distance);
    }
    if (axes & WLR_TABLET_TOOL_AXIS_TILT_X) {
        tool->tiltX = event->tilt_x;
    }
    if (axes & WLR_TABLET_TOOL_AXIS_TILT_Y) {
        tool->tiltY = event->tilt_y;
    }
    if (axes & (WLR_TABLET_TOOL_AXIS_TILT_X | WLR_TABLET_TOOL_AXIS_TILT_Y)) {
        wlr_tablet_v2_tablet_tool_notify_tilt(tool->tool, tool->tiltX, tool->tiltY);
    }
    if (axes & WLR_TABLET_TOOL_AXIS_ROTATION) {
        wlr_tablet_v2_tablet_tool_notify_rotation(tool->tool, event->rotation);
    }
    if (axes & WLR_TABLET_TOOL_AXIS_SLIDER) {
        wlr_tablet_v2_tablet_tool_notify_slider(tool->tool, event->slider);
    }
    if (axes & WLR_TABLET_TOOL_AXIS_WHEEL) {
        wlr_tablet_v2_tablet_tool_notify_wheel(tool->tool, event->wheel_delta, 0);
    }
}

static void tabletTip(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, tabletTip);
    notifyActivity(server);
    struct wlr_tablet_tool_tip_event *event = data;
    struct TabletTool *tool = event->tool->data;
    if (!tool) {
        return;
    }
    tabletPosition(tool, event->tablet, event->x, event->y);
    if (event->state == WLR_TABLET_TOOL_TIP_DOWN) {
        if (tool->tool->focused_surface) {
            focusSurface(tool->server, tool->tool->focused_surface);
            wlr_tablet_v2_tablet_tool_notify_down(tool->tool);
            wlr_tablet_tool_v2_start_implicit_grab(tool->tool);
        }
    } else {
        wlr_tablet_v2_tablet_tool_notify_up(tool->tool);
    }
}

static void tabletButton(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, tabletButton);
    notifyActivity(server);
    struct wlr_tablet_tool_button_event *event = data;
    struct TabletTool *tool = event->tool->data;
    if (tool) {
        wlr_tablet_v2_tablet_tool_notify_button(
            tool->tool,
            event->button,
            event->state == WLR_BUTTON_PRESSED ? ZWP_TABLET_PAD_V2_BUTTON_STATE_PRESSED
                                               : ZWP_TABLET_PAD_V2_BUTTON_STATE_RELEASED);
    }
}

static uint32_t resizeBarEdgesAt(
    struct View *view,
    struct wlr_scene_node *node,
    double x) {
    if (view->resizeBar && node == &view->resizeBar->node && x >= view->resizeBarWidth - etabli_resize_grip_width()) {
        return resizeGripEdges(view);
    }
    return 0;
}

static uint32_t decorationEdgesAt(
    struct View *view,
    struct wlr_scene_node *node,
    double x,
    double y) {
    if (view->maximized || view->fullscreen || viewHasFixedSize(view)) {
        return 0;
    }
    if (node == &view->resizeBar->node) {
        return resizeBarEdgesAt(view, node, x);
    }
    if (node == &view->titleBar->node) {
        return y < 1 && etabli_decoration_action(view->decorationWidth, x, y, view->decorationActions != NULL) ==
                            DECORATION_MOVE
                   ? WLR_EDGE_TOP
                   : 0;
    }
    if (node == &view->border[0]->node) {
        return WLR_EDGE_LEFT;
    }
    if (node == &view->border[1]->node) {
        return WLR_EDGE_RIGHT;
    }
    uint32_t edges = node == &view->border[3]->node ? WLR_EDGE_TOP : WLR_EDGE_BOTTOM;
    if (x < 6) {
        edges |= WLR_EDGE_LEFT;
    } else if (x >= view->border[2]->width - 6) {
        edges |= WLR_EDGE_RIGHT;
    }
    return edges;
}

static void cursorMoved(
    struct Server *server,
    uint32_t time) {
    if (server->locked) {
        double x, y;
        struct wlr_scene_surface *target = sceneSurfaceAt(server, server->cursor->x, server->cursor->y, &x, &y);
        if (target) {
            wlr_seat_pointer_notify_enter(server->seat, target->surface, x, y);
            wlr_seat_pointer_notify_motion(server->seat, time, x, y);
        } else {
            wlr_seat_pointer_notify_clear_focus(server->seat);
            setDefaultCursor(server);
        }
        return;
    }
    if (server->seat->drag && server->seat->drag->grab_type == WLR_DRAG_GRAB_KEYBOARD_POINTER) {
        moveDragIcon(server, server->cursor->x, server->cursor->y);
    }
    if (server->titleClickView && server->titleClickPressed) {
        const double dx = server->cursor->x - server->titleClickX;
        const double dy = server->cursor->y - server->titleClickY;
        if (dx <= -1 || dx >= 1 || dy <= -1 || dy >= 1) {
            server->titleClickView = NULL;
        }
    }
    if (server->menuView) {
        const int row = windowMenuRowAtCursor(server);
        if (row != server->menuHighlight) {
            drawWindowMenu(server, row);
        }
        if (!server->seat->pointer_state.button_count) {
            wlr_seat_pointer_notify_clear_focus(server->seat);
            setDefaultCursor(server);
        }
        return;
    }
    if (server->grabbed) {
        updateGrab(server);
        return;
    }
    if (server->pointerConstraint && server->pointerConstraint->type == WLR_POINTER_CONSTRAINT_V1_LOCKED) {
        return;
    }
    double x, y;
    struct wlr_scene_node
        *node = wlr_scene_node_at(&server->desktopScene->node, server->cursor->x, server->cursor->y, &x, &y);
    if (node && node->type == WLR_SCENE_NODE_BUFFER) {
        struct wlr_scene_surface *sceneSurface = wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
        if (sceneSurface) {
            server->decorationCursorActive = false;
            wlr_seat_pointer_notify_enter(server->seat, sceneSurface->surface, x, y);
            if (!server->pointerConstraint || server->pointerConstraint->type != WLR_POINTER_CONSTRAINT_V1_LOCKED) {
                wlr_seat_pointer_notify_motion(server->seat, time, x, y);
            }
            return;
        }
    }
    wlr_seat_pointer_notify_clear_focus(server->seat);
    if (node) {
        struct View *view;
        wl_list_for_each(view, &server->views, link) {
            if (view->decoration && node->parent == view->decoration) {
                setDecorationCursor(server, decorationEdgesAt(view, node, x, y));
                return;
            }
        }
    }
    setDefaultCursor(server);
}

static void cursorMotion(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, motion);
    notifyActivity(server);
    struct wlr_pointer_motion_event *event = data;
    if (!server->locked && !server->grabbed && !server->menuView && !server->seat->drag) {
        struct timespec time;
        clock_gettime(CLOCK_MONOTONIC, &time);
        const uint64_t usec = (uint64_t)time.tv_sec * 1000000 + time.tv_nsec / 1000;
        wlr_relative_pointer_manager_v1_send_relative_motion(
            server->relativePointer,
            server->seat,
            usec,
            event->delta_x,
            event->delta_y,
            event->unaccel_dx,
            event->unaccel_dy);
    }
    updatePointerConstraint(server);
    double x = server->cursor->x + event->delta_x;
    double y = server->cursor->y + event->delta_y;
    if (constrainPointerMotion(server, &x, &y)) {
        wlr_cursor_move(server->cursor, &event->pointer->base, x - server->cursor->x, y - server->cursor->y);
        cursorMoved(server, event->time_msec);
        updatePointerConstraint(server);
    }
}

static void cursorAbsoluteMotion(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, absoluteMotion);
    notifyActivity(server);
    struct wlr_pointer_motion_absolute_event *event = data;
    updatePointerConstraint(server);
    if (server->pointerConstraint) {
        double x, y;
        wlr_cursor_absolute_to_layout_coords(server->cursor, &event->pointer->base, event->x, event->y, &x, &y);
        x = isnan(x) ? server->cursor->x : x;
        y = isnan(y) ? server->cursor->y : y;
        if (!constrainPointerMotion(server, &x, &y)) {
            return;
        }
        wlr_cursor_warp_closest(server->cursor, &event->pointer->base, x, y);
    } else {
        wlr_cursor_warp_absolute(server->cursor, &event->pointer->base, event->x, event->y);
    }
    cursorMoved(server, event->time_msec);
    updatePointerConstraint(server);
}

static bool shortcutGrab(
    struct Server *server,
    struct View *view,
    uint32_t button) {
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    if (!keyboard || !(wlr_keyboard_get_modifiers(keyboard) & WLR_MODIFIER_ALT) ||
        (button != BTN_LEFT && button != BTN_RIGHT)) {
        return false;
    }
    uint32_t edges = 0;
    if (button == BTN_RIGHT) {
        struct wlr_box box = viewBox(view);
        edges = server->cursor->x < box.x + box.width / 2 ? WLR_EDGE_LEFT : WLR_EDGE_RIGHT;
        edges |= server->cursor->y < box.y + box.height / 2 ? WLR_EDGE_TOP : WLR_EDGE_BOTTOM;
    }
    beginGrab(view, edges, false);
    if (server->grabbed) {
        server->shortcutButton = button;
    }
    return server->grabbed != NULL;
}

static void finishGrab(
    struct Server *server,
    uint32_t time) {
    struct View *view = server->grabbed;
    if (server->edges && view->toplevel) {
        wlr_xdg_toplevel_set_resizing(view->toplevel, false);
    }
    struct wlr_output *output = wlr_output_layout_output_at(server->layout, server->cursor->x, server->cursor->y);
    if (output) {
        setViewOutput(view, output);
    }
    server->grabbed = NULL;
    server->menuGrab = false;
    cursorMoved(server, time);
}

static bool decorationButton(
    struct Server *server,
    uint32_t button,
    uint32_t time) {
    double x, y;
    struct wlr_scene_node
        *node = wlr_scene_node_at(&server->desktopScene->node, server->cursor->x, server->cursor->y, &x, &y);
    if (!node) {
        return false;
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (!view->decoration || node->parent != view->decoration) {
            continue;
        }
        server->shortcutButton = button;
        if (button != BTN_LEFT) {
            if (button == BTN_RIGHT && node == &view->titleBar->node) {
                openWindowMenu(view, server->cursor->x, server->cursor->y);
                cursorMoved(server, time);
            }
            server->titleClickView = NULL;
            return true;
        }
        focus(server, view, NULL);
        if (node != &view->titleBar->node) {
            server->titleClickView = NULL;
        }
        if (node == &view->resizeBar->node) {
            const int action = etabli_resize_bar_process_action(
                view->resizeBarWidth,
                resizeGripEdges(view) != 0,
                canKillViewProcess(view),
                server->killConfirmation == view,
                x);
            if (action != RESIZE_BAR_PROCESS_NONE) {
                handleResizeBarProcessAction(view, action);
            } else {
                const uint32_t edges = decorationEdgesAt(view, node, x, y);
                if (edges) {
                    beginGrab(view, edges, true);
                }
            }
        } else if (node == &view->titleBar->node) {
            const int action = etabli_decoration_action(view->decorationWidth, x, y, view->decorationActions != NULL);
            if (action != DECORATION_MOVE || y < 1) {
                server->titleClickView = NULL;
            } else {
                const uint32_t doubleClickInterval = 400;
                const double dx = server->cursor->x - server->titleClickX;
                const double dy = server->cursor->y - server->titleClickY;
                server->titleClickDouble = server->titleClickView == view && !server->titleClickPressed &&
                                           time - server->titleClickTime <= doubleClickInterval &&
                                           dx * dx + dy * dy <= 16;
                server->titleClickView = view;
                server->titleClickPressed = true;
                server->titleClickTime = time;
                server->titleClickX = server->cursor->x;
                server->titleClickY = server->cursor->y;
            }
            switch (action) {
            case DECORATION_CLOSE:
                closeView(view);
                break;
            case DECORATION_MAXIMIZE:
                toggleViewMode(view, false);
                break;
            case DECORATION_MINIMIZE:
                minimizeView(view, true);
                break;
            case DECORATION_PREFERENCES:
            case DECORATION_ZOOM:
            case DECORATION_TOGGLE_VIEW:
                etabli_window_actions_v1_send_activate(
                    view->decorationActions,
                    action - DECORATION_PREFERENCES,
                    etabli_decoration_button_x(view->decorationWidth, action) - 1);
                break;
            case DECORATION_MOVE:
                beginGrab(view, y < 1 ? WLR_EDGE_TOP : 0, true);
                break;
            }
        } else {
            const uint32_t edges = decorationEdgesAt(view, node, x, y);
            if (edges) {
                beginGrab(view, edges, true);
            }
        }
        return true;
    }
    return false;
}

static void cursorButton(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, button);
    notifyActivity(server);
    struct wlr_pointer_button_event *event = data;
    if (server->locked) {
        if (event->state == WL_POINTER_BUTTON_STATE_PRESSED) {
            cursorMoved(server, event->time_msec);
            struct wlr_surface *surface = server->seat->pointer_state.focused_surface;
            if (surface) {
                focusSurface(server, surface);
            }
        }
        wlr_seat_pointer_notify_button(server->seat, event->time_msec, event->button, event->state);
        return;
    }
    if (server->shortcutButton && event->button == server->shortcutButton &&
        event->state == WL_POINTER_BUTTON_STATE_RELEASED) {
        server->shortcutButton = 0;
        if (server->grabbed && !server->menuGrab) {
            finishGrab(server, event->time_msec);
        }
        if (event->button == BTN_LEFT && server->titleClickView && server->titleClickPressed) {
            struct View *view = server->titleClickView;
            server->titleClickPressed = false;
            if (server->titleClickDouble) {
                server->titleClickView = NULL;
                toggleViewMode(view, false);
                cursorMoved(server, event->time_msec);
            }
        }
        return;
    }
    if (event->state == WL_POINTER_BUTTON_STATE_PRESSED && !server->seat->pointer_state.button_count) {
        if (server->menuGrab) {
            server->shortcutButton = event->button;
            finishGrab(server, event->time_msec);
            return;
        }
        if (server->menuView) {
            server->shortcutButton = event->button;
            const int row = windowMenuRowAtCursor(server);
            if (event->button == BTN_LEFT && row >= 0) {
                runWindowMenuAction(server, row);
            } else if (!wlr_box_contains_point(&server->menuBox, server->cursor->x, server->cursor->y)) {
                closeWindowMenu(server);
            }
            cursorMoved(server, event->time_msec);
            return;
        }
    }
    if (event->state == WL_POINTER_BUTTON_STATE_PRESSED && !server->menuView && !server->grabbed &&
        !server->seat->drag) {
        cursorMoved(server, event->time_msec);
        if (decorationButton(server, event->button, event->time_msec)) {
            return;
        }
        server->titleClickView = NULL;
        struct wlr_surface *surface = server->seat->pointer_state.focused_surface;
        if (surface) {
            struct View *view = focusSurface(server, surface);
            if (view && shortcutGrab(server, view, event->button)) {
                return;
            }
        }
    }
    wlr_seat_pointer_notify_button(server->seat, event->time_msec, event->button, event->state);
    if (server->menuView && !server->seat->pointer_state.button_count) {
        cursorMoved(server, event->time_msec);
    }
    if (server->grabbed && !server->menuGrab && !server->shortcutButton &&
        event->state == WL_POINTER_BUTTON_STATE_RELEASED && !server->seat->pointer_state.button_count) {
        finishGrab(server, event->time_msec);
    }
}

static void cursorAxis(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, axis);
    notifyActivity(server);
    struct wlr_pointer_axis_event *event = data;
    if (server->menuView) {
        return;
    }
    wlr_seat_pointer_notify_axis(
        server->seat,
        event->time_msec,
        event->orientation,
        event->delta,
        event->delta_discrete,
        event->source,
        event->relative_direction);
}

static void cursorFrame(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, frame);
    wlr_seat_pointer_notify_frame(server->seat);
}

static void setCursor(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, cursorRequest);
    struct wlr_seat_pointer_request_set_cursor_event *event = data;
    if (server->seat->pointer_state.focused_client == event->seat_client) {
        server->decorationCursorActive = false;
        wlr_cursor_set_surface(server->cursor, event->surface, event->hotspot_x, event->hotspot_y);
    }
}

static void setSelection(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, selection);
    if (server->locked) {
        return;
    }
    struct wlr_seat_request_set_selection_event *event = data;
    wlr_seat_set_selection(server->seat, event->source, event->serial);
}

static void swipeBegin(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, swipeBegin);
    notifyActivity(server);
    struct wlr_pointer_swipe_begin_event *event = data;
    wlr_pointer_gestures_v1_send_swipe_begin(server->gestures, server->seat, event->time_msec, event->fingers);
}

static void swipeUpdate(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, swipeUpdate);
    notifyActivity(server);
    struct wlr_pointer_swipe_update_event *event = data;
    wlr_pointer_gestures_v1_send_swipe_update(server->gestures, server->seat, event->time_msec, event->dx, event->dy);
}

static void swipeEnd(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, swipeEnd);
    notifyActivity(server);
    struct wlr_pointer_swipe_end_event *event = data;
    wlr_pointer_gestures_v1_send_swipe_end(server->gestures, server->seat, event->time_msec, event->cancelled);
}

static void pinchBegin(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, pinchBegin);
    notifyActivity(server);
    struct wlr_pointer_pinch_begin_event *event = data;
    wlr_pointer_gestures_v1_send_pinch_begin(server->gestures, server->seat, event->time_msec, event->fingers);
}

static void pinchUpdate(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, pinchUpdate);
    notifyActivity(server);
    struct wlr_pointer_pinch_update_event *event = data;
    wlr_pointer_gestures_v1_send_pinch_update(
        server->gestures,
        server->seat,
        event->time_msec,
        event->dx,
        event->dy,
        event->scale,
        event->rotation);
}

static void pinchEnd(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, pinchEnd);
    notifyActivity(server);
    struct wlr_pointer_pinch_end_event *event = data;
    wlr_pointer_gestures_v1_send_pinch_end(server->gestures, server->seat, event->time_msec, event->cancelled);
}

static void holdBegin(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, holdBegin);
    notifyActivity(server);
    struct wlr_pointer_hold_begin_event *event = data;
    wlr_pointer_gestures_v1_send_hold_begin(server->gestures, server->seat, event->time_msec, event->fingers);
}

static void holdEnd(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, holdEnd);
    notifyActivity(server);
    struct wlr_pointer_hold_end_event *event = data;
    wlr_pointer_gestures_v1_send_hold_end(server->gestures, server->seat, event->time_msec, event->cancelled);
}

static void setPrimarySelection(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, primarySelection);
    if (server->locked) {
        return;
    }
    struct wlr_seat_request_set_primary_selection_event *event = data;
    wlr_seat_set_primary_selection(server->seat, event->source, event->serial);
}

static void requestStartDrag(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, dragRequest);
    struct wlr_seat_request_start_drag_event *event = data;
    struct wlr_touch_point *point = NULL;
    if (!server->locked && !server->grabbed &&
        wlr_seat_validate_pointer_grab_serial(server->seat, event->origin, event->serial)) {
        wlr_seat_start_pointer_drag(server->seat, event->drag, event->serial);
    } else if (
        !server->locked && wlr_seat_validate_touch_grab_serial(server->seat, event->origin, event->serial, &point)) {
        wlr_seat_start_touch_drag(server->seat, event->drag, event->serial, point);
    } else if (event->drag->source) {
        wlr_data_source_destroy(event->drag->source);
    }
}

static void dragIconDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, dragIconDestroy);
    wl_list_remove(&server->dragIconDestroy.link);
    server->dragIcon = NULL;
}

static void startDrag(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, dragStart);
    updatePointerConstraint(server);
    closeWindowMenu(server);
    struct wlr_drag *drag = data;
    if (!drag->icon) {
        return;
    }
    server->dragIcon = wlr_scene_drag_icon_create(&server->scene->tree, drag->icon);
    if (!server->dragIcon) {
        return;
    }
    addSignalListener(&server->dragIcon->node.events.destroy, &server->dragIconDestroy, dragIconDestroy);
    if (drag->grab_type == WLR_DRAG_GRAB_KEYBOARD_TOUCH) {
        struct TouchContact *contact;
        wl_list_for_each(contact, &server->contacts, link) {
            if (contact->point->touch_id == drag->grab_touch_id) {
                moveDragIcon(server, contact->x, contact->y);
                break;
            }
        }
    } else {
        moveDragIcon(server, server->cursor->x, server->cursor->y);
    }
}

#ifdef ETABLI_SESSION_LOCK
static void replyToLockRequest(
    struct Server *server,
    enum etabli_session_actions_v1_lock_status status) {
    if (server->lockRequest) {
        etabli_session_actions_v1_send_lock_result(server->lockRequest, status);
        server->lockRequest = NULL;
    }
}
#endif

static void maybeConfirmLock(struct Server *server) {
    if (!server->locked || !server->sessionLock || server->sessionLock->locked_sent) {
        return;
    }
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        if (output->device->enabled && !output->lockPresented) {
            return;
        }
    }
    wlr_session_lock_v1_send_locked(server->sessionLock);
#ifdef ETABLI_SESSION_LOCK
    replyToLockRequest(server, ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_LOCKED);
#endif
}

static void refreshLockFocus(struct Server *server) {
    if (!server->locked) {
        return;
    }
    struct wlr_surface *surface = NULL;
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        struct LockSurface *entry = output->lockSurface;
        if (!output->device->enabled || !entry || !entry->mapped || !entry->tree) {
            continue;
        }
        if (!surface || entry->surface->surface == server->lockFocus) {
            surface = entry->surface->surface;
        }
    }
    if (server->lockFocus != surface) {
        server->lockFocus = surface;
        keyboardFocus(server, surface);
        updateTabletPads(server, surface);
    }
}

static void updateLockLayout(struct Server *server) {
    if (!server->locked) {
        return;
    }
    struct wlr_box bounds;
    wlr_output_layout_get_box(server->layout, NULL, &bounds);
    wlr_scene_node_set_position(&server->lockBackground->node, bounds.x, bounds.y);
    wlr_scene_rect_set_size(server->lockBackground, bounds.width, bounds.height);
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        struct LockSurface *entry = output->lockSurface;
        if (!entry || !entry->tree) {
            continue;
        }
        struct wlr_box box;
        wlr_output_layout_get_box(server->layout, output->device, &box);
        const bool available = output->device->enabled && !wlr_box_empty(&box);
        wlr_scene_node_set_enabled(&entry->tree->node, available);
        if (!available) {
            continue;
        }
        wlr_scene_node_set_position(&entry->tree->node, box.x, box.y);
        if (entry->width != box.width || entry->height != box.height) {
            entry->width = box.width;
            entry->height = box.height;
            const struct wlr_box clip = {.width = box.width, .height = box.height};
            wlr_scene_subsurface_tree_set_clip(&entry->tree->node, &clip);
            wlr_session_lock_surface_v1_configure(entry->surface, box.width, box.height);
        }
    }
    refreshLockFocus(server);
    maybeConfirmLock(server);
}

static void lockTreeDestroy(
    struct wl_listener *listener,
    void *data) {
    struct LockSurface *entry = wl_container_of(listener, entry, treeDestroy);
    wl_list_remove(&entry->treeDestroy.link);
    entry->tree = NULL;
    refreshLockFocus(entry->output->server);
}

static void destroyLockSurface(struct LockSurface *entry) {
    struct Server *server = entry->output->server;
    entry->output->lockSurface = NULL;
    wl_list_remove(&entry->map.link);
    wl_list_remove(&entry->unmap.link);
    wl_list_remove(&entry->destroy.link);
    if (entry->tree) {
        wl_list_remove(&entry->treeDestroy.link);
        wlr_scene_node_destroy(&entry->tree->node);
    }
    free(entry);
    refreshLockFocus(server);
}

static void lockSurfaceMap(
    struct wl_listener *listener,
    void *data) {
    struct LockSurface *entry = wl_container_of(listener, entry, map);
    entry->mapped = true;
    refreshLockFocus(entry->output->server);
}

static void lockSurfaceUnmap(
    struct wl_listener *listener,
    void *data) {
    struct LockSurface *entry = wl_container_of(listener, entry, unmap);
    entry->mapped = false;
    refreshLockFocus(entry->output->server);
}

static void lockSurfaceDestroy(
    struct wl_listener *listener,
    void *data) {
    struct LockSurface *entry = wl_container_of(listener, entry, destroy);
    destroyLockSurface(entry);
}

static void newLockSurface(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, newLockSurface);
    struct wlr_session_lock_surface_v1 *surface = data;
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        if (output->device != surface->output || output->lockSurface) {
            continue;
        }
        struct LockSurface *entry = calloc(1, sizeof(*entry));
        if (!entry) {
            wl_resource_post_no_memory(surface->resource);
            return;
        }
        entry->tree = wlr_scene_subsurface_tree_create(server->lockScene, surface->surface);
        if (!entry->tree) {
            free(entry);
            wl_resource_post_no_memory(surface->resource);
            return;
        }
        entry->output = output;
        entry->surface = surface;
        output->lockSurface = entry;
        wlr_fractional_scale_v1_notify_scale(surface->surface, output->device->scale);
        addSignalListener(&entry->tree->node.events.destroy, &entry->treeDestroy, lockTreeDestroy);
        addSignalListener(&surface->surface->events.map, &entry->map, lockSurfaceMap);
        addSignalListener(&surface->surface->events.unmap, &entry->unmap, lockSurfaceUnmap);
        addSignalListener(&surface->events.destroy, &entry->destroy, lockSurfaceDestroy);
        updateLockLayout(server);
        return;
    }
}

static void resetLockInput(struct Server *server) {
    clearPointerConstraint(server, false);
    updateTextInputFocus(server, NULL);
    if (server->inputMethod && server->inputMethod->keyboard_grab) {
        wlr_input_method_keyboard_grab_v2_destroy(server->inputMethod->keyboard_grab);
    }
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const uint32_t time = now.tv_sec * 1000 + now.tv_nsec / 1000000;
    wlr_pointer_gestures_v1_send_swipe_end(server->gestures, server->seat, time, true);
    wlr_pointer_gestures_v1_send_pinch_end(server->gestures, server->seat, time, true);
    wlr_pointer_gestures_v1_send_hold_end(server->gestures, server->seat, time, true);
    wlr_seat_pointer_end_grab(server->seat);
    wlr_seat_keyboard_end_grab(server->seat);
    wlr_seat_touch_end_grab(server->seat);
    if (server->dragIcon) {
        wlr_scene_node_set_enabled(&server->dragIcon->node, false);
    }
    wlr_seat_pointer_notify_clear_focus(server->seat);
    wlr_seat_keyboard_notify_clear_focus(server->seat);
    updateTabletPads(server, NULL);
    while (server->seat->pointer_state.button_count) {
        wlr_seat_pointer_notify_button(
            server->seat,
            time,
            server->seat->pointer_state.buttons[0],
            WL_POINTER_BUTTON_STATE_RELEASED);
    }
    while (!wl_list_empty(&server->contacts)) {
        struct TouchContact *contact = wl_container_of(server->contacts.next, contact, link);
        struct wlr_touch_point *point = contact->point;
        destroyTouchContact(contact);
        clearTouchPoint(server, point);
    }
    struct InputDevice *input;
    wl_list_for_each(input, &server->inputs, link) {
        if (!input->keyboard) {
            continue;
        }
        for (size_t i = 0; i < input->keyboard->num_keycodes; ++i) {
            const uint32_t key = input->keyboard->keycodes[i];
            if (key <= KEY_MAX) {
                input->inputMethodKeys[key] = 0;
                input->consumedKeys[key] = true;
            }
        }
    }
    struct TabletTool *tool;
    wl_list_for_each(tool, &server->tabletTools, link) {
        wlr_tablet_tool_v2_end_grab(tool->tool);
        wlr_tablet_v2_tablet_tool_notify_proximity_out(tool->tool);
        tabletSetNode(tool, NULL);
    }
    setDefaultCursor(server);
    server->titleClickView = NULL;
    server->shortcutButton = 0;
}

static void clearLockSurfaces(struct Server *server) {
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        if (output->lockSurface) {
            destroyLockSurface(output->lockSurface);
        }
    }
}

static void unlockSession(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, unlock);
    if (!server->locked || !server->sessionLock->locked_sent) {
        return;
    }
    resetLockInput(server);
    server->locked = false;
#ifdef ETABLI_SESSION_LOCK
    server->managedLock = false;
#endif
    server->lockFocus = NULL;
    clearLockSurfaces(server);
    wlr_scene_node_set_enabled(&server->lockScene->node, false);
    wlr_scene_node_set_enabled(&server->desktopScene->node, true);
    if (server->focused && server->focused->mapped && !server->focused->minimized) {
        focus(server, server->focused, NULL);
    } else {
        focusNext(server);
    }
    cursorMoved(server, 0);
}

static void sessionLockDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, lockDestroy);
    server->sessionLock = NULL;
    wl_list_remove(&server->newLockSurface.link);
    wl_list_remove(&server->unlock.link);
    wl_list_remove(&server->lockDestroy.link);
    if (server->locked) {
        resetLockInput(server);
        server->lockFocus = NULL;
        wlr_scene_node_set_enabled(&server->lockScene->node, false);
        clearLockSurfaces(server);
        wlr_scene_node_set_enabled(&server->lockScene->node, true);
    }
}

static void newSessionLock(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, newLock);
    struct wlr_session_lock_v1 *lock = data;
#ifdef ETABLI_SESSION_LOCK
    const bool managed = server->locker &&
                         wl_resource_get_client(server->locker) == wl_resource_get_client(lock->resource);
    const bool canResume = server->managedLock && managed;
    if ((managed && !server->lockPending) || (server->lockPending && !managed)) {
        wlr_session_lock_v1_destroy(lock);
        return;
    }
#else
    const bool canResume = false;
#endif
    if (server->sessionLock || (server->locked && !canResume)) {
        wlr_session_lock_v1_destroy(lock);
        return;
    }
    server->sessionLock = lock;
#ifdef ETABLI_SESSION_LOCK
    server->managedLock = managed;
    server->lockPending = false;
#endif
    addSignalListener(&lock->events.new_surface, &server->newLockSurface, newLockSurface);
    addSignalListener(&lock->events.unlock, &server->unlock, unlockSession);
    addSignalListener(&lock->events.destroy, &server->lockDestroy, sessionLockDestroy);
    closeWindowMenu(server);
    endWindowCycle(server);
    if (server->grabbed) {
        finishGrab(server, 0);
    }
    finishDisplayPreview(server, true);
    clearDisplayIdentification(server);
    const bool enteringLock = !server->locked;
    server->locked = true;
    resetLockInput(server);
    if (enteringLock) {
        struct wlr_keyboard *activeKeyboard = wlr_seat_get_keyboard(server->seat);
        struct InputDevice *input;
        wl_list_for_each(input, &server->inputs, link) {
            if (input->keyboard) {
                enableNumLock(input->keyboard);
            }
        }
        wlr_seat_set_keyboard(server->seat, activeKeyboard);
    }
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        output->lockPresented = false;
        output->lockCommitPending = false;
        if (output->device->enabled) {
            wlr_output_schedule_frame(output->device);
        }
    }
    wlr_scene_node_set_enabled(&server->desktopScene->node, false);
    wlr_scene_node_set_enabled(&server->lockScene->node, true);
    updateLockLayout(server);
}

#ifdef ETABLI_SESSION_LOCK
static int watchLocker(void *data) {
    struct Server *server = data;
    if (server->lockPending || server->lockRequest) {
        enum etabli_session_actions_v1_lock_status status = ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_LOCKER_UNAVAILABLE;
        const char *reason = "desktop did not register a lock client";
        if (server->sessionLock) {
            status = ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_PRESENTATION_TIMEOUT;
            reason = "presentation was not confirmed on every enabled output";
        } else if (server->locker) {
            status = ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_SURFACE_UNAVAILABLE;
            reason = "desktop did not create a Wayland session lock";
        }
        wlr_log(WLR_ERROR, "Établi session lock timed out: %s", reason);
        replyToLockRequest(server, status);
    }
    server->lockPending = false;
    return 0;
}

static void startManagedLock(struct Server *server) {
    if (!server->locker || server->sessionLock || server->lockPending || (server->locked && !server->managedLock)) {
        return;
    }
    if (wl_event_source_timer_update(server->lockerTimer, 5000) < 0) {
        wlr_log_errno(WLR_ERROR, "Could not arm the Établi session lock timer");
        replyToLockRequest(server, ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_REJECTED);
        return;
    }
    server->lockPending = true;
    etabli_session_actions_v1_send_lock_requested(server->locker);
}

static bool desktopSessionClient(
    struct Server *server,
    struct wl_client *client) {
    pid_t pid = 0;
    wl_client_get_credentials(client, &pid, NULL, NULL);
    return pid > 0 && pid == server->desktopSession->pid;
}

static void registerLocker(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (!desktopSessionClient(server, client) || server->locker) {
        wlr_log(WLR_ERROR, "Rejected Établi lock client registration");
        return;
    }
    server->locker = resource;
    if (server->lockRequest || (server->managedLock && !server->sessionLock)) {
        startManagedLock(server);
    }
}

static void requestSessionLock(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (!desktopSessionClient(server, client) || server->lockRequest) {
        wlr_log(
            WLR_ERROR,
            "Rejected Établi session lock request from an unexpected client or while another request is pending");
        etabli_session_actions_v1_send_lock_result(resource, ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_REJECTED);
        return;
    }
    if (server->sessionLock && server->sessionLock->locked_sent) {
        etabli_session_actions_v1_send_lock_result(resource, ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_LOCKED);
        return;
    }
    server->lockRequest = resource;
    if (server->locker) {
        startManagedLock(server);
    } else if (wl_event_source_timer_update(server->lockerTimer, 2000) < 0) {
        wlr_log_errno(WLR_ERROR, "Could not wait for Établi lock client registration");
        replyToLockRequest(server, ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_REJECTED);
    }
}

static void lockRenderFailed(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (server->locker == resource && desktopSessionClient(server, client)) {
        replyToLockRequest(server, ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_RENDER_FAILED);
    }
}

static const struct etabli_session_actions_v1_interface sessionActionsImplementation = {
    .destroy = destroyWindowActions,
    .lock = requestSessionLock,
    .register_locker = registerLocker,
    .lock_render_failed = lockRenderFailed,
};

static void sessionActionsDestroyed(struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (server->lockRequest == resource) {
        server->lockRequest = NULL;
    }
    if (server->locker == resource) {
        if (server->lockRequest || server->lockPending || (server->locked && server->managedLock)) {
            wlr_log(WLR_ERROR, "Établi lock client disconnected while locking or locked");
        }
        server->locker = NULL;
        server->lockPending = false;
        replyToLockRequest(server, ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_LOCKER_DISCONNECTED);
    }
}

static void bindSessionActions(
    struct wl_client *client,
    void *data,
    uint32_t version,
    uint32_t id) {
    struct wl_resource *resource = wl_resource_create(client, &etabli_session_actions_v1_interface, version, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_resource_set_implementation(resource, &sessionActionsImplementation, data, sessionActionsDestroyed);
}

#endif

static bool screenshotClient(
    struct Server *server,
    struct wl_client *client) {
    pid_t pid = 0;
    wl_client_get_credentials(client, &pid, NULL, NULL);
    return pid > 0 && server->desktopSession && pid == server->desktopSession->pid;
}

static bool externalSessionView(struct View *view) {
    return view->mapped && view->tree && managedView(view) && !desktopView(view);
}

static void listExternalSessionWindows(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (server->locked || !screenshotClient(server, client)) {
        return;
    }
    struct View *view;
    wl_list_for_each_reverse(view, &server->views, link) {
        if (!externalSessionView(view)) {
            continue;
        }
        const bool hasNormalGeometry = view->restore.width > 0 && view->restore.height > 0;
        const struct wlr_box box = (view->maximized || view->fullscreen || view->snapSide) && hasNormalGeometry
                                       ? view->restore
                                       : viewBox(view);
        if (box.width <= 0 || box.height <= 0) {
            continue;
        }
        const pid_t pid = viewProcessId(view);
        const char *appId = NULL;
        const char *title = NULL;
        if (view->toplevel) {
            appId = view->toplevel->app_id;
            title = view->toplevel->title;
        }
#ifdef ETABLI_XWAYLAND
        else {
            appId = view->xsurface->class;
            title = view->xsurface->title;
        }
#endif
        if (!view->sessionWindowId) {
            view->sessionWindowId = ++server->nextSessionWindowId;
        }
        etabli_external_session_v1_send_window(
            resource,
            view->sessionWindowId,
            pid > 0 ? (uint32_t)pid : 0,
            appId ? appId : "",
            title ? title : "",
            box.x,
            box.y,
            box.width,
            box.height,
            view->maximized);
    }
}

static void placeExternalSessionWindow(
    struct wl_client *client,
    struct wl_resource *resource,
    uint32_t id,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    uint32_t maximized) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (server->locked || !screenshotClient(server, client) || !id || x < -100000000 || x > 100000000 ||
        y < -100000000 || y > 100000000 || width <= 0 || width > 65535 || height <= 0 || height > 65535) {
        return;
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->sessionWindowId != id || !externalSessionView(view)) {
            continue;
        }
        const struct wlr_box box = {.x = x, .y = y, .width = width, .height = height};
        if (maximized && !viewHasFixedSize(view)) {
            struct wlr_output *output = wlr_output_layout_output_at(server->layout, box.x, box.y);
            if (output) {
                setViewState(view, true, false, output);
                view->restore = box;
                return;
            }
        }
        if (view->maximized || view->fullscreen) {
            setViewState(view, false, false, NULL);
        }
        view->snapSide = SNAP_NONE;
        configureView(view, &box);
        recoverWindowPosition(view);
        if (maximized) {
            struct wlr_box normal = box;
            normal.x = view->tree->node.x;
            normal.y = view->tree->node.y;
            setViewState(view, true, false, view->output);
            if (view->maximized) {
                view->restore = normal;
            }
        }
        return;
    }
}

static const struct etabli_external_session_v1_interface externalSessionImplementation = {
    .destroy = destroyWindowActions,
    .list_windows = listExternalSessionWindows,
    .place_window = placeExternalSessionWindow,
};

static void getExternalSession(
    struct wl_client *client,
    struct wl_resource *manager,
    uint32_t id) {
    struct wl_resource *resource = wl_resource_create(client, &etabli_external_session_v1_interface, 1, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_resource_set_implementation(resource, &externalSessionImplementation, wl_resource_get_user_data(manager), NULL);
}

static void setScreenshotShortcut(
    struct wl_client *client,
    struct wl_resource *resource,
    uint32_t slot,
    uint32_t code,
    uint32_t symbol,
    uint32_t modifiers) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (slot >= sizeof(server->screenshotBindings) / sizeof(server->screenshotBindings[0]) ||
        !screenshotClient(server, client)) {
        return;
    }
    if (server->screenshotShortcuts != resource) {
        memset(server->screenshotBindings, 0, sizeof(server->screenshotBindings));
        server->screenshotShortcuts = resource;
    }
    server->screenshotBindings[slot].code = code;
    server->screenshotBindings[slot].symbol = symbol;
    server->screenshotBindings[slot].modifiers = modifiers;
}

static void listScreenshotWindows(
    struct wl_client *client,
    struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    uid_t uid = (uid_t)-1;
    wl_client_get_credentials(client, NULL, &uid, NULL);
    if (!server->locked && uid == getuid()) {
        struct View *view;
        wl_list_for_each(view, &server->views, link) {
            if (view->tree && view->mapped && !view->minimized && managedView(view)) {
                const struct wlr_box box = viewBox(view);
                if (box.width > 0 && box.height > 0) {
                    const int border = viewBorderSize(view);
                    const int title = viewTitleHeight(view);
                    const int bar = viewResizeBarHeight(view);
                    const int top = title ? title : border;
                    const int bottom = bar ? bar : border;
                    etabli_screenshot_v1_send_window(
                        resource,
                        box.x - border,
                        box.y - top,
                        box.width + 2 * border,
                        box.height + top + bottom);
                }
            }
        }
    }
    etabli_screenshot_v1_send_windows_done(resource);
}

static void destroyScreenshot(
    struct wl_client *client,
    struct wl_resource *resource) {
    (void)client;
    wl_resource_destroy(resource);
}

static void screenshotDestroyed(struct wl_resource *resource) {
    struct Server *server = wl_resource_get_user_data(resource);
    if (server->screenshotShortcuts == resource) {
        server->screenshotShortcuts = NULL;
    }
}

static const struct etabli_screenshot_v1_interface screenshotImplementation = {
    .destroy = destroyScreenshot,
    .set_shortcut = setScreenshotShortcut,
    .list_windows = listScreenshotWindows,
};

static void bindScreenshot(
    struct wl_client *client,
    void *data,
    uint32_t version,
    uint32_t id) {
    struct wl_resource *resource = wl_resource_create(client, &etabli_screenshot_v1_interface, version, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_resource_set_implementation(resource, &screenshotImplementation, data, screenshotDestroyed);
}

static int terminate(
    int signal,
    void *data) {
    wl_display_terminate(data);
    return 0;
}

static bool publishSocket(
    const char *path,
    const char *socket,
    const char *xDisplay) {
    FILE *file = fopen(path, "w");
    if (!file) {
        return false;
    }
    bool written = fprintf(file, "%s\n%s\n", socket, xDisplay) > 0;
    return fclose(file) == 0 && written;
}

static int spawnDesktop(struct DesktopSession *session) {
    posix_spawnattr_t attributes;
    int result = posix_spawnattr_init(&attributes);
    if (result != 0) {
        return result;
    }
    sigset_t signals;
    sigemptyset(&signals);
    result = posix_spawnattr_setsigmask(&attributes, &signals);
    if (result == 0) {
        result = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
    }
    if (result == 0) {
        char *const arguments[] = {(char *)session->launcher, "--start-desktop", NULL};
        result = posix_spawn(&session->pid, session->launcher, NULL, &attributes, arguments, environ);
    }
    posix_spawnattr_destroy(&attributes);
    return result;
}

static int watchDesktop(void *data) {
    struct DesktopSession *session = data;
    if (session->pid == 0 && findOutput(session->server, NULL)) {
        const int error = spawnDesktop(session);
        if (error != 0) {
            wlr_log(WLR_ERROR, "Could not launch the Établi desktop: %s", strerror(error));
            session->pid = 0;
            session->status = 1;
            wl_display_terminate(session->display);
            return 0;
        }
    }
    if (session->pid > 0) {
        int status;
        pid_t result = waitpid(session->pid, &status, WNOHANG);
        if (result == session->pid) {
            session->pid = 0;
            session->status = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
            wl_display_terminate(session->display);
            return 0;
        }
        if (result < 0 && errno != EINTR) {
            wlr_log_errno(WLR_ERROR, "Could not wait for the Établi desktop");
            session->pid = 0;
            session->status = 1;
            wl_display_terminate(session->display);
            return 0;
        }
    }
    if (wl_event_source_timer_update(session->watch, 250) < 0) {
        session->status = 1;
        wl_display_terminate(session->display);
    }
    return 0;
}

static void inputMethodClientDisconnected(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, inputMethodClientDestroy);
    server->inputMethodClient = NULL;
}

static int watchInputMethod(void *data) {
    struct Server *server = data;
    const pid_t result = waitpid(server->inputMethodPid, NULL, WNOHANG);
    if (result == server->inputMethodPid || (result < 0 && errno == ECHILD)) {
        server->inputMethodPid = 0;
    } else {
        wl_event_source_timer_update(server->inputMethodWatch, 1000);
    }
    return 0;
}

static int startInputMethod(struct Server *server) {
    if (server->inputMethodPath[0] != '/') {
        return EINVAL;
    }
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) != 0) {
        return errno;
    }
    struct wl_client *client = wl_client_create(server->display, sockets[0]);
    if (!client) {
        close(sockets[0]);
        close(sockets[1]);
        return ENOMEM;
    }

    char waylandSocket[48];
    snprintf(waylandSocket, sizeof(waylandSocket), "WAYLAND_SOCKET=%d", sockets[1]);
    size_t entries = 0;
    while (environ[entries]) {
        ++entries;
    }
    char **environment = calloc(entries + 2, sizeof(*environment));
    int result = ENOMEM;
    if (environment) {
        size_t used = 0;
        for (size_t i = 0; i < entries; ++i) {
            if (strncmp(environ[i], "WAYLAND_SOCKET=", sizeof("WAYLAND_SOCKET=") - 1) != 0) {
                environment[used++] = environ[i];
            }
        }
        environment[used] = waylandSocket;
        server->inputMethodWatch = wl_event_loop_add_timer(
            wl_display_get_event_loop(server->display),
            watchInputMethod,
            server);
        if (server->inputMethodWatch && wl_event_source_timer_update(server->inputMethodWatch, 1000) == 0) {
            posix_spawn_file_actions_t actions;
            result = posix_spawn_file_actions_init(&actions);
            if (result == 0) {
                result = posix_spawn_file_actions_adddup2(&actions, sockets[1], sockets[1]);
                if (result == 0) {
                    char *const arguments[] = {(char *)server->inputMethodPath, NULL};
                    result = posix_spawn(
                        &server->inputMethodPid,
                        server->inputMethodPath,
                        &actions,
                        NULL,
                        arguments,
                        environment);
                }
                posix_spawn_file_actions_destroy(&actions);
            }
        }
        free(environment);
    }
    close(sockets[1]);

    if (result != 0) {
        if (server->inputMethodWatch) {
            wl_event_source_remove(server->inputMethodWatch);
            server->inputMethodWatch = NULL;
        }
        wl_client_destroy(client);
        return result;
    }
    server->inputMethodClient = client;
    server->inputMethodClientDestroy.notify = inputMethodClientDisconnected;
    wl_client_add_destroy_listener(client, &server->inputMethodClientDestroy);
    return 0;
}

static void reapDesktop(pid_t pid) {
    for (int attempt = 0; attempt < 20; ++attempt) {
        pid_t result = waitpid(pid, NULL, WNOHANG);
        if (result == pid || (result < 0 && errno != EINTR)) {
            return;
        }
        struct timespec delay = {.tv_nsec = 25 * 1000 * 1000};
        nanosleep(&delay, NULL);
    }
    kill(pid, SIGKILL);
    while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
    }
}

static void matchIdleSurface(
    struct wlr_scene_buffer *buffer,
    int x,
    int y,
    void *data) {
    struct wlr_surface **target = data;
    struct wlr_scene_surface *surface = wlr_scene_surface_try_from_buffer(buffer);
    if (surface && buffer->buffer && buffer->primary_output && buffer->primary_output->output->enabled &&
        surface->surface == *target) {
        *target = NULL;
    }
}

static int updateIdle(void *data) {
    struct Server *server = data;
    bool inhibited = false;
    struct wlr_idle_inhibitor_v1 *inhibitor;
    wl_list_for_each(inhibitor, &server->idleInhibitors->inhibitors, link) {
        struct wlr_surface *target = inhibitor->surface;
        wlr_scene_node_for_each_buffer(&server->scene->tree.node, matchIdleSurface, &target);
        if (!target) {
            inhibited = true;
            break;
        }
    }
    if (inhibited != server->idleInhibited) {
        server->idleInhibited = inhibited;
        wlr_idle_notifier_v1_set_inhibited(server->idleNotifier, inhibited);
        notifyActivity(server);
    }
    if (server->desktopSession->launcher) {
        const int64_t now = idleClock();
        const int64_t elapsed = now - server->lastActivity;
#ifdef ETABLI_SESSION_LOCK
        const bool idleLockDue = !inhibited && server->idleSettings[0] && elapsed >= server->idleSettings[0] * 60000;
        if (server->locked || !server->idleSettings[2]) {
            server->lidLockPending = false;
        }
        if (!server->locked && (idleLockDue || server->lidLockPending) && now >= server->nextIdleLockAttempt) {
            server->nextIdleLockAttempt = now + 5000;
            startManagedLock(server);
        }
        const bool locking = idleLockDue && server->lockPending && !server->locked;
#else
        const bool locking = false;
#endif
        if (!inhibited && !locking && server->idleSettings[1] && elapsed >= server->idleSettings[1] * 60000) {
            server->idleBlanked = true;
        }
        updateOutputPower(server);
    }
    wl_event_source_timer_update(server->idleTimer, 250);
    return 0;
}

int etabli_run_wlroots(
    const char *displayFile,
    const char *sessionLauncher) {
    struct Server server = {
        .inputMethodPath = getenv("ETABLI_INPUT_METHOD"),
        .killProcessFd = -1,
        .idleSettings = {5, 10, 1, 1}};
    wl_list_init(&server.outputs);
    wl_list_init(&server.textInputs);
    wl_list_init(&server.inputPopups);
    wl_list_init(&server.displaySettingsResources);
    wl_list_init(&server.inputSettingsResources);
    wl_list_init(&server.idleSettingsResources);
    wl_list_init(&server.views);
    wl_list_init(&server.layerSurfaces);
    wl_list_init(&server.inputs);
    wl_list_init(&server.contacts);
    wl_list_init(&server.tabletTools);
    struct DesktopSession desktop = {.server = &server, .launcher = sessionLauncher};
    server.desktopSession = &desktop;
    int status = 1;
    struct wlr_backend *backend = NULL;
    wlr_log_init(WLR_INFO, NULL);
    server.display = wl_display_create();
    if (!server.display) {
        return status;
    }
    server.displayProfiles = etabli_display_profiles_create(!sessionLauncher);
    server.inputProfiles = etabli_input_profiles_create(!sessionLauncher);
    struct wl_event_loop *loop = wl_display_get_event_loop(server.display);
    for (uint32_t key = 0; key < 4 && server.displayProfiles; ++key) {
        const char *setting = etabli_display_profiles_find(server.displayProfiles, idleSettingKeys[key]);
        if (setting) {
            char *end = NULL;
            const unsigned long value = strtoul(setting, &end, 10);
            if (end != setting && !*end && value <= (key < 2 ? 1440u : 1u)) {
                server.idleSettings[key] = value;
            }
        }
    }
    server.lastActivity = idleClock();
    server.idleNotifier = wlr_idle_notifier_v1_create(server.display);
    server.idleInhibitors = wlr_idle_inhibit_v1_create(server.display);
    server.idleTimer = wl_event_loop_add_timer(loop, updateIdle, &server);
    if (!server.idleNotifier || !server.idleInhibitors || !server.idleTimer ||
        wl_event_source_timer_update(server.idleTimer, 250) < 0) {
        goto cleanup;
    }
    backend = wlr_backend_autocreate(loop, NULL);
    server.backend = backend;
    if (!backend) {
        goto cleanup;
    }
    server.renderer = wlr_renderer_autocreate(backend);
    if (!server.renderer || !wlr_renderer_init_wl_display(server.renderer, server.display)) {
        goto cleanup;
    }
    server.allocator = wlr_allocator_autocreate(backend, server.renderer);
    server.layout = wlr_output_layout_create(server.display);
    server.scene = wlr_scene_create();
    server.cursor = wlr_cursor_create();
    server.cursorTheme = wlr_xcursor_manager_create(NULL, 24);
    server.seat = wlr_seat_create(server.display, "seat0");
    if (!server.allocator || !server.layout || !server.scene || !server.cursor || !server.cursorTheme || !server.seat) {
        goto cleanup;
    }
    server.sceneLayout = wlr_scene_attach_output_layout(server.scene, server.layout);
    struct wlr_xdg_shell *shell = wlr_xdg_shell_create(server.display, 5);
    struct wlr_xdg_decoration_manager_v1 *decorations = wlr_xdg_decoration_manager_v1_create(server.display);
    struct wlr_server_decoration_manager *legacyDecorations = wlr_server_decoration_manager_create(server.display);
    struct wlr_layer_shell_v1 *layerShell = wlr_layer_shell_v1_create(server.display, 4);
    struct wlr_compositor *compositor = wlr_compositor_create(server.display, 5, server.renderer);
    struct wlr_xdg_activation_v1 *activation = wlr_xdg_activation_v1_create(server.display);
    server.foreign = wlr_foreign_toplevel_manager_v1_create(server.display);
    server.gestures = wlr_pointer_gestures_v1_create(server.display);
    server.relativePointer = wlr_relative_pointer_manager_v1_create(server.display);
    server.pointerConstraints = wlr_pointer_constraints_v1_create(server.display);
    struct wlr_text_input_manager_v3 *textInputs = wlr_text_input_manager_v3_create(server.display);
    struct wlr_input_method_manager_v2 *inputMethods = wlr_input_method_manager_v2_create(server.display);
    server.tabletManager = wlr_tablet_v2_create(server.display);
    server.outputManager = wlr_output_manager_v1_create(server.display);
    struct wlr_session_lock_manager_v1 *lockManager = wlr_session_lock_manager_v1_create(server.display);
    if (!server.sceneLayout || !shell || !decorations || !legacyDecorations || !layerShell || !compositor ||
        !activation || !server.foreign || !server.gestures || !server.tabletManager || !lockManager ||
        !server.outputManager || !server.relativePointer || !server.pointerConstraints || !textInputs ||
        !inputMethods || !wlr_fractional_scale_manager_v1_create(server.display, 1) ||
        !wlr_viewporter_create(server.display) || !wlr_screencopy_manager_v1_create(server.display) ||
        !wlr_xdg_output_manager_v1_create(server.display, server.layout) || !wlr_subcompositor_create(server.display) ||
        !wlr_data_device_manager_create(server.display) ||
        !wlr_primary_selection_v1_device_manager_create(server.display)) {
        goto cleanup;
    }
    wlr_server_decoration_manager_set_default_mode(legacyDecorations, WLR_SERVER_DECORATION_MANAGER_MODE_SERVER);
    server.desktopScene = wlr_scene_tree_create(&server.scene->tree);
    if (!server.desktopScene) {
        goto cleanup;
    }
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND] = wlr_scene_tree_create(server.desktopScene);
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM] = wlr_scene_tree_create(server.desktopScene);
    server.windows = wlr_scene_tree_create(server.desktopScene);
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_TOP] = wlr_scene_tree_create(server.desktopScene);
    server.fullscreen = wlr_scene_tree_create(server.desktopScene);
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY] = wlr_scene_tree_create(server.desktopScene);
    if (!server.layers[0] || !server.layers[1] || !server.layers[2] || !server.layers[3] || !server.windows ||
        !server.fullscreen) {
        goto cleanup;
    }
    server.inputPopupScene = wlr_scene_tree_create(server.desktopScene);
    if (!server.inputPopupScene) {
        goto cleanup;
    }
    server.lockScene = wlr_scene_tree_create(&server.scene->tree);
    if (!server.lockScene) {
        goto cleanup;
    }
    const float black[4] = {0, 0, 0, 1};
    server.lockBackground = wlr_scene_rect_create(server.lockScene, 1, 1, black);
    if (!server.lockBackground) {
        goto cleanup;
    }
    wlr_scene_node_set_enabled(&server.lockScene->node, false);
    addSignalListener(&lockManager->events.new_lock, &server.newLock, newSessionLock);
    addSignalListener(
        &server.pointerConstraints->events.new_constraint,
        &server.newPointerConstraint,
        newPointerConstraint);
    addSignalListener(&server.seat->pointer_state.events.focus_change, &server.pointerFocus, pointerFocusChanged);
    addSignalListener(
        &server.seat->keyboard_state.events.focus_change,
        &server.keyboardTextFocus,
        keyboardTextFocusChanged);
    addSignalListener(&textInputs->events.text_input, &server.textInput, newTextInput);
    addSignalListener(&inputMethods->events.input_method, &server.newInputMethod, newInputMethod);
    addSignalListener(&server.layout->events.change, &server.outputLayout, layoutChanged);
    addSignalListener(&server.outputManager->events.apply, &server.outputApply, outputApply);
    addSignalListener(&server.outputManager->events.test, &server.outputTest, outputTest);
    addSignalListener(&layerShell->events.new_surface, &server.layer, newLayer);
    addSignalListener(&activation->events.request_activate, &server.activation, requestActivation);
    wlr_cursor_attach_output_layout(server.cursor, server.layout);
    addSignalListener(&backend->events.new_output, &server.output, newOutput);
    addSignalListener(&backend->events.new_input, &server.input, newInput);
    addSignalListener(&shell->events.new_toplevel, &server.toplevel, newToplevel);
    addSignalListener(&decorations->events.new_toplevel_decoration, &server.decoration, newDecoration);
    if (!wl_global_create(server.display, &etabli_window_actions_manager_v1_interface, 4, &server, bindWindowActions)) {
        goto cleanup;
    }
    if (!wl_global_create(server.display, &etabli_input_settings_manager_v1_interface, 1, &server, bindInputSettings) ||
        !wl_global_create(
            server.display,
            &etabli_display_settings_manager_v1_interface,
            1,
            &server,
            bindDisplaySettings) ||
        (sessionLauncher &&
         !wl_global_create(server.display, &etabli_idle_settings_manager_v1_interface, 1, &server, bindIdleSettings))) {
        goto cleanup;
    }
    addSignalListener(&server.cursor->events.motion, &server.motion, cursorMotion);
    addSignalListener(&server.cursor->events.motion_absolute, &server.absoluteMotion, cursorAbsoluteMotion);
    addSignalListener(&server.cursor->events.button, &server.button, cursorButton);
    addSignalListener(&server.cursor->events.axis, &server.axis, cursorAxis);
    addSignalListener(&server.cursor->events.frame, &server.frame, cursorFrame);
    addSignalListener(&server.seat->events.request_set_cursor, &server.cursorRequest, setCursor);
    addSignalListener(&server.seat->events.request_set_selection, &server.selection, setSelection);
    addSignalListener(
        &server.seat->events.request_set_primary_selection,
        &server.primarySelection,
        setPrimarySelection);
    addSignalListener(&server.seat->events.request_start_drag, &server.dragRequest, requestStartDrag);
    addSignalListener(&server.seat->events.start_drag, &server.dragStart, startDrag);
    addSignalListener(&server.cursor->events.touch_down, &server.touchDown, touchDown);
    addSignalListener(&server.cursor->events.touch_up, &server.touchUp, touchUp);
    addSignalListener(&server.cursor->events.touch_motion, &server.touchMotion, touchMotion);
    addSignalListener(&server.cursor->events.touch_cancel, &server.touchCancel, touchCancel);
    addSignalListener(&server.cursor->events.touch_frame, &server.touchFrame, touchFrame);
    addSignalListener(&server.cursor->events.tablet_tool_axis, &server.tabletAxis, tabletAxis);
    addSignalListener(&server.cursor->events.tablet_tool_proximity, &server.tabletProximity, tabletProximity);
    addSignalListener(&server.cursor->events.tablet_tool_tip, &server.tabletTip, tabletTip);
    addSignalListener(&server.cursor->events.tablet_tool_button, &server.tabletButton, tabletButton);
    addSignalListener(&server.cursor->events.swipe_begin, &server.swipeBegin, swipeBegin);
    addSignalListener(&server.cursor->events.swipe_update, &server.swipeUpdate, swipeUpdate);
    addSignalListener(&server.cursor->events.swipe_end, &server.swipeEnd, swipeEnd);
    addSignalListener(&server.cursor->events.pinch_begin, &server.pinchBegin, pinchBegin);
    addSignalListener(&server.cursor->events.pinch_update, &server.pinchUpdate, pinchUpdate);
    addSignalListener(&server.cursor->events.pinch_end, &server.pinchEnd, pinchEnd);
    addSignalListener(&server.cursor->events.hold_begin, &server.holdBegin, holdBegin);
    addSignalListener(&server.cursor->events.hold_end, &server.holdEnd, holdEnd);

    const char *socket = wl_display_add_socket_auto(server.display);
    if (!socket || !wl_event_loop_add_signal(loop, SIGINT, terminate, server.display) ||
        !wl_event_loop_add_signal(loop, SIGTERM, terminate, server.display) || !wlr_backend_start(backend)) {
        goto cleanup;
    }
    wlr_cursor_set_xcursor(server.cursor, server.cursorTheme, "default");
    const char *xDisplay = "";
#ifdef ETABLI_XWAYLAND
    server.xwayland = wlr_xwayland_create(server.display, compositor, true);
    if (server.xwayland) {
        addSignalListener(&server.xwayland->events.new_surface, &server.xsurface, newXSurface);
        wlr_xwayland_set_seat(server.xwayland, server.seat);
        xDisplay = server.xwayland->display_name;
        wl_display_set_global_filter(server.display, xwaylandGlobalFilter, &server);
    } else {
        wlr_log(WLR_INFO, "XWayland unavailable for this Établi session");
    }
#endif
    if (!wl_global_create(server.display, &etabli_screenshot_v1_interface, 1, &server, bindScreenshot)) {
        goto cleanup;
    }
    if (sessionLauncher) {
#ifdef ETABLI_SESSION_LOCK
        server.lockerTimer = wl_event_loop_add_timer(loop, watchLocker, &server);
        if (!server.lockerTimer ||
            !wl_global_create(server.display, &etabli_session_actions_v1_interface, 1, &server, bindSessionActions)) {
            goto cleanup;
        }
#endif
        if (setenv("WAYLAND_DISPLAY", socket, 1) != 0 ||
            (*xDisplay ? setenv("DISPLAY", xDisplay, 1) : unsetenv("DISPLAY")) != 0) {
            goto cleanup;
        }
        desktop.display = server.display;
        desktop.watch = wl_event_loop_add_timer(loop, watchDesktop, &desktop);
        if (!desktop.watch || wl_event_source_timer_update(desktop.watch, 1) < 0) {
            goto cleanup;
        }
    } else if (!publishSocket(displayFile, socket, xDisplay)) {
        goto cleanup;
    }
    if (server.inputMethodPath && *server.inputMethodPath) {
        const int error = startInputMethod(&server);
        if (error != 0) {
            wlr_log(WLR_ERROR, "Could not start ETABLI_INPUT_METHOD: %s", strerror(error));
        }
    }
    server.processStatsTimer = wl_event_loop_add_timer(loop, refreshProcessStats, &server);
    if (!server.processStatsTimer || wl_event_source_timer_update(server.processStatsTimer, 1000) < 0) {
        wlr_log(WLR_ERROR, "Could not schedule window process statistics");
    }
    status = 0;
    wl_display_run(server.display);

cleanup:
    if (server.inputMethodWatch) {
        wl_event_source_remove(server.inputMethodWatch);
    }
    if (server.inputMethodPid > 0) {
        kill(server.inputMethodPid, SIGTERM);
    }
    if (server.idleTimer) {
        wl_event_source_remove(server.idleTimer);
    }
#ifdef ETABLI_SESSION_LOCK
    if (server.lockerTimer) {
        wl_event_source_remove(server.lockerTimer);
    }
#endif
    if (server.outputConfigurationIdle) {
        wl_event_source_remove(server.outputConfigurationIdle);
        server.outputConfigurationIdle = NULL;
    }
    server.outputManager = NULL;
    finishDisplayPreview(&server, false);
    clearDisplayIdentification(&server);
    etabli_display_profiles_destroy(server.inputProfiles);
    etabli_display_profiles_destroy(server.displayProfiles);
    server.displayProfiles = NULL;
    if (server.killConfirmation) {
        cancelKillConfirmation(server.killConfirmation);
    }
    if (status != 0) {
        wlr_log(WLR_ERROR, "Could not start the Établi compositor");
    }
    if (server.processStatsTimer) {
        wl_event_source_remove(server.processStatsTimer);
    }
    if (desktop.watch) {
        wl_event_source_remove(desktop.watch);
    }
    if (desktop.pid > 0) {
        kill(desktop.pid, SIGTERM);
    }
#ifdef ETABLI_XWAYLAND
    if (server.xwayland) {
        wl_display_set_global_filter(server.display, NULL, NULL);
        wl_list_remove(&server.xsurface.link);
        wlr_xwayland_destroy(server.xwayland);
    }
#endif
    wl_display_destroy_clients(server.display);
    if (server.inputMethodPid > 0) {
        reapDesktop(server.inputMethodPid);
    }
    if (backend) {
        wlr_backend_destroy(backend);
    }
    if (server.scene) {
        wlr_scene_node_destroy(&server.scene->tree.node);
    }
    if (server.cursor) {
        wlr_cursor_destroy(server.cursor);
    }
    if (server.cursorTheme) {
        wlr_xcursor_manager_destroy(server.cursorTheme);
    }
    if (server.layout) {
        wlr_output_layout_destroy(server.layout);
    }
    if (server.allocator) {
        wlr_allocator_destroy(server.allocator);
    }
    if (server.renderer) {
        wlr_renderer_destroy(server.renderer);
    }
    wl_display_destroy(server.display);
    if (desktop.pid > 0) {
        reapDesktop(desktop.pid);
    }
    return status != 0 ? status : desktop.status;
}

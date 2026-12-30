#include "etabli-window-actions-server-protocol.h"
#include <drm_fourcc.h>
#include <errno.h>
#include <linux/input-event-codes.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/interfaces/wlr_buffer.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_foreign_toplevel_management_v1.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_server_decoration.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_activation_v1.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/box.h>
#include <wlr/util/edges.h>
#include <wlr/util/log.h>
#ifdef ETABLI_XWAYLAND
#include <wlr/xwayland/server.h>
#include <wlr/xwayland/shell.h>
#include <wlr/xwayland/xwayland.h>
#include <xcb/xcb_icccm.h>
#endif
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

extern char **environ;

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

enum ResizeBarProcessAction {
    RESIZE_BAR_PROCESS_NONE,
    RESIZE_BAR_PROCESS_KILL,
    RESIZE_BAR_PROCESS_CONFIRM,
    RESIZE_BAR_PROCESS_CANCEL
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
    struct wl_list *outputs;
    struct wl_event_source *watch;
    const char *launcher;
    pid_t pid;
    int status;
};

struct Server {
    struct wl_display *display;
    struct wlr_scene *scene;
    struct wlr_output_layout *layout;
    struct wlr_scene_output_layout *sceneLayout;
    struct wlr_allocator *allocator;
    struct wlr_renderer *renderer;
    struct wlr_seat *seat;
    struct wlr_cursor *cursor;
    struct wlr_xcursor_manager *cursorTheme;
    struct wlr_foreign_toplevel_manager_v1 *foreign;
    struct wlr_scene_tree *layers[4], *windows, *fullscreen;
    struct wl_list outputs, views, layerSurfaces;
    bool recoverWindowPositions;
    struct View *focused, *grabbed, *killConfirmation;
    struct wlr_surface *focusedLayerSurface;
    bool exclusiveLayerFocus;
    struct View *titleClickView;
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
    struct wl_listener output, input, toplevel, decoration;
    struct wl_listener motion, absoluteMotion, button, axis, frame, selection, cursorRequest;
};

struct Output {
    struct Server *server;
    struct wlr_output *device;
    struct wl_list link;
    struct wlr_box usable;
    struct wlr_scene_output *sceneOutput;
    struct wl_listener frame, requestState, destroy;
};

struct Keyboard {
    struct Server *server;
    struct wlr_keyboard *keyboard;
    struct wl_listener key, modifiers, destroy;
    uint32_t shortcutKey;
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

struct View {
    struct Server *server;
    struct wlr_xdg_toplevel *toplevel;
    struct wlr_scene_tree *tree;
    struct wlr_scene_tree *decoration;
    struct wlr_scene_buffer *titleBar, *resizeBar;
    struct wl_resource *decorationActions;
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
    bool mapped, maximized, fullscreen, minimized;
    struct wl_listener map, unmap, commit, popup, destroy;
    struct wl_listener maximize, full, minimize, move, resize, title, appId;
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
    struct wl_list link;
    struct wl_listener map, unmap, commit, popup, destroy;
};

static void arrange(struct Server *server);
static bool managedView(struct View *view);
static void updateDecoration(struct View *view);
static void fitView(struct View *view);
static void createPopup(
    struct Server *server,
    struct wlr_xdg_popup *popup,
    struct wlr_scene_tree *parent);

static void listen(
    struct wl_signal *signal,
    struct wl_listener *listener,
    wl_notify_func_t handler) {
    listener->notify = handler;
    wl_signal_add(signal, listener);
}

static void outputFrame(
    struct wl_listener *listener,
    void *data) {
    struct Output *output = wl_container_of(listener, output, frame);
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (wlr_scene_output_commit(output->sceneOutput, NULL)) {
        wlr_scene_output_send_frame_done(output->sceneOutput, &now);
    }
}

static void outputRequestState(
    struct wl_listener *listener,
    void *data) {
    struct wlr_output_event_request_state *event = data;
    struct Output *output = wl_container_of(listener, output, requestState);
    if (wlr_output_commit_state(event->output, event->state)) {
        arrange(output->server);
    }
}

static void outputDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Output *output = wl_container_of(listener, output, destroy);
    struct Server *server = output->server;
    wl_list_remove(&output->link);
    struct Layer *layer, *next;
    wl_list_for_each_safe(layer, next, &server->layerSurfaces, link) {
        if (layer->output == output) {
            wlr_layer_surface_v1_destroy(layer->surface);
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
    wl_list_remove(&output->frame.link);
    wl_list_remove(&output->requestState.link);
    wl_list_remove(&output->destroy.link);
    free(output);
    server->recoverWindowPositions = true;
    arrange(server);
}

static void newOutput(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, output);
    struct wlr_output *device = data;
    if (!wlr_output_init_render(device, server->allocator, server->renderer)) {
        return;
    }
    struct wlr_output_state state;
    wlr_output_state_init(&state);
    wlr_output_state_set_enabled(&state, true);
    struct wlr_output_mode *mode = wlr_output_preferred_mode(device);
    if (mode) {
        wlr_output_state_set_mode(&state, mode);
    }
    bool enabled = wlr_output_commit_state(device, &state);
    wlr_output_state_finish(&state);
    if (!enabled) {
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
    struct wlr_output_layout_output *layoutOutput = wlr_output_layout_add_auto(server->layout, device);
    if (!layoutOutput) {
        wlr_scene_output_destroy(output->sceneOutput);
        free(output);
        return;
    }
    wlr_scene_output_layout_add_output(server->sceneLayout, layoutOutput, output->sceneOutput);
    listen(&device->events.frame, &output->frame, outputFrame);
    listen(&device->events.request_state, &output->requestState, outputRequestState);
    listen(&device->events.destroy, &output->destroy, outputDestroy);
    wl_list_insert(server->outputs.prev, &output->link);
    arrange(server);
}

static struct Output *findOutput(
    struct Server *server,
    struct wlr_output *preferred) {
    struct Output *output;
    wl_list_for_each(output, &server->outputs, link) {
        if (output->device == preferred) {
            return output;
        }
    }
    return wl_list_empty(&server->outputs) ? NULL : wl_container_of(server->outputs.next, output, link);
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

static bool showProcessStats(const struct View *view) {
    if (view->toplevel && view->toplevel->app_id && strcmp(view->toplevel->app_id, "etabli") == 0) {
        return false;
    }
    const pid_t desktopPid = view->server->desktopSession->pid;
    return desktopPid <= 0 || viewProcessId(view) != desktopPid;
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

static int refreshProcessStats(void *data) {
    struct Server *server = data;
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
    if (visibilityChanged && view->mapped && view->maximized && !view->fullscreen) {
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
            wl_resource_get_version(manager),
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

static const struct etabli_window_actions_manager_v1_interface windowActionsManagerImplementation = {
    .destroy = destroyWindowActions,
    .get_actions = getWindowActions,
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
    if (view->toplevel) {
        wlr_xdg_toplevel_set_size(view->toplevel, box->width, box->height);
    }
#ifdef ETABLI_XWAYLAND
    else {
        wlr_xwayland_surface_configure(view->xsurface, box->x, box->y, box->width, box->height);
    }
#endif
}

static void fitView(struct View *view) {
    struct Output *output = findOutput(view->server, view->output);
    if (!output) {
        return;
    }
    setViewOutput(view, output->device);
    struct wlr_box box = output->usable;
    if (view->fullscreen) {
        wlr_output_layout_get_box(view->server->layout, output->device, &box);
    }
    const int borderSize = viewBorderSize(view);
    const int titleHeight = viewTitleHeight(view);
    const int top = titleHeight ? titleHeight : borderSize;
    const int barHeight = viewResizeBarHeight(view);
    const int bottom = barHeight ? barHeight : borderSize;
    if (box.width > 2 * borderSize && box.height > top + bottom) {
        box.x += borderSize;
        box.y += top;
        box.width -= 2 * borderSize;
        box.height -= top + bottom;
    }
    if (box.width > 0 && box.height > 0) {
        configureView(view, &box);
    }
}

static void setViewState(
    struct View *view,
    bool maximized,
    bool fullscreen,
    struct wlr_output *output) {
    bool wasFixed = view->maximized || view->fullscreen;
    bool fixed = maximized || fullscreen;
    if (fixed && !wasFixed) {
        view->restore = viewBox(view);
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
    if (fixed) {
        fitView(view);
    } else if (wasFixed) {
        configureView(view, &view->restore);
    }
    updateDecoration(view);
}

static void keyboardFocus(
    struct Server *server,
    struct wlr_surface *surface) {
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    if (surface && keyboard) {
        wlr_seat_keyboard_notify_enter(
            server->seat,
            surface,
            keyboard->keycodes,
            keyboard->num_keycodes,
            &keyboard->modifiers);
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

static void setMinimized(
    struct View *view,
    bool minimized) {
    view->minimized = minimized;
    if (minimized) {
        cancelKillConfirmation(view);
    }
    wlr_scene_node_set_enabled(&view->tree->node, view->mapped && !minimized);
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

static void focus(
    struct Server *server,
    struct View *view,
    struct wlr_surface *surface) {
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
        if (view->minimized) {
            setMinimized(view, false);
        }
        activateView(view, true);
        updateDecoration(view);
        wlr_scene_node_raise_to_top(&view->tree->node);
        wl_list_remove(&view->link);
        wl_list_insert(&server->views, &view->link);
        surface = view->surface;
    }
    keyboardFocus(server, surface);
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
            focus(server, view, NULL);
            return;
        }
    }
    struct Layer *layer;
    wl_list_for_each(layer, &server->layerSurfaces, link) {
        if (layer->mapped && layer->surface->current.layer == ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND &&
            layer->surface->current.keyboard_interactive != ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
            focus(server, NULL, layer->surface->surface);
            return;
        }
    }
    focus(server, NULL, NULL);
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
    if (view->mapped && event->seat == view->server->seat) {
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
            focus(server, view, NULL);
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
    if (view->mapped && view->maximized && !view->fullscreen && managedView(view)) {
        fitView(view);
    }
    updateDecoration(view);
}

static void viewMap(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, map);
    view->mapped = true;
    wlr_scene_node_set_enabled(&view->tree->node, true);
#ifdef ETABLI_XWAYLAND
    if (view->xsurface && view->xsurface->override_redirect) {
        wlr_scene_node_set_position(&view->tree->node, view->xsurface->x, view->xsurface->y);
        wlr_scene_node_raise_to_top(&view->tree->node);
        return;
    }
#endif
    struct Output *output = findOutput(view->server, view->output);
    if (output && !view->fullscreen && !view->maximized) {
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
    view->handle = wlr_foreign_toplevel_handle_v1_create(view->server->foreign);
    if (view->handle) {
        updateMetadata(view);
        if (view->output) {
            wlr_foreign_toplevel_handle_v1_output_enter(view->handle, view->output);
        }
        wlr_foreign_toplevel_handle_v1_set_maximized(view->handle, view->maximized);
        wlr_foreign_toplevel_handle_v1_set_fullscreen(view->handle, view->fullscreen);
        listen(&view->handle->events.request_activate, &view->foreignActivate, foreignActivate);
        listen(&view->handle->events.request_maximize, &view->foreignMaximize, foreignMaximize);
        listen(&view->handle->events.request_fullscreen, &view->foreignFullscreen, foreignFullscreen);
        listen(&view->handle->events.request_minimize, &view->foreignMinimize, foreignMinimize);
        listen(&view->handle->events.request_close, &view->foreignClose, foreignClose);
    }
    focus(view->server, view, NULL);
}

static void hideView(struct View *view) {
    cancelKillConfirmation(view);
    if (view->server->titleClickView == view) {
        view->server->titleClickView = NULL;
    }
    view->mapped = false;
    view->minimized = false;
    view->processStats = (struct ProcessStats){0};
    view->resizeBarDirty = true;
    if (view->tree) {
        wlr_scene_node_set_enabled(&view->tree->node, false);
    }
    if (view->server->grabbed == view) {
        view->server->grabbed = NULL;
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
    if (!view->mapped || view->minimized || view->maximized || view->fullscreen ||
        (!fromDecoration && (!pointerSurface || wlr_surface_get_root_surface(pointerSurface) != view->surface))) {
        return;
    }
    server->grabbed = view;
    server->edges = edges;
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
    wl_list_remove(&view->map.link);
    wl_list_remove(&view->unmap.link);
    wl_list_remove(&view->commit.link);
    wl_list_remove(&view->popup.link);
    wl_list_remove(&view->maximize.link);
    wl_list_remove(&view->full.link);
    wl_list_remove(&view->minimize.link);
    wl_list_remove(&view->move.link);
    wl_list_remove(&view->resize.link);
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
    listen(&decoration->events.request_mode, &request->mode, decorationMode);
    listen(&decoration->events.destroy, &request->destroy, decorationDestroy);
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
    listen(&view->surface->events.map, &view->map, viewMap);
    listen(&view->surface->events.unmap, &view->unmap, viewUnmap);
    listen(&view->surface->events.commit, &view->commit, viewCommit);
    listen(&toplevel->base->events.new_popup, &view->popup, viewPopup);
    listen(&toplevel->events.request_maximize, &view->maximize, viewMaximize);
    listen(&toplevel->events.request_fullscreen, &view->full, viewFullscreen);
    listen(&toplevel->events.request_minimize, &view->minimize, viewMinimize);
    listen(&toplevel->events.request_move, &view->move, viewMove);
    listen(&toplevel->events.request_resize, &view->resize, viewResize);
    listen(&toplevel->events.set_title, &view->title, viewTitle);
    listen(&toplevel->events.set_app_id, &view->appId, viewAppId);
    listen(&toplevel->events.destroy, &view->destroy, viewDestroy);
}

struct Popup {
    struct Server *server;
    struct wlr_xdg_popup *popup;
    struct wlr_scene_tree *parent;
    struct wl_listener commit, child, reposition, destroy;
};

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

    struct wlr_box constraint = {0};
    double nearestDistance = 0;
    struct Output *output;
    wl_list_for_each(output, &entry->server->outputs, link) {
        struct wlr_box box;
        wlr_output_layout_get_box(entry->server->layout, output->device, &box);
        if (!output->device->enabled || wlr_box_empty(&box)) {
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
    listen(&popup->base->surface->events.commit, &entry->commit, popupCommit);
    listen(&popup->base->events.new_popup, &entry->child, childPopup);
    listen(&popup->events.reposition, &entry->reposition, popupReposition);
    listen(&popup->events.destroy, &entry->destroy, popupDestroy);
}

static int clampPosition(
    int position,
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
        if (!output->device->enabled || usable->width <= 0 || usable->height <= 0) {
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
    struct Output *output;
    bool hasUsableOutput = false;
    wl_list_for_each(output, &server->outputs, link) {
        struct wlr_box full;
        wlr_output_layout_get_box(server->layout, output->device, &full);
        output->usable = full;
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
        if (output->device->enabled && output->usable.width > 0 && output->usable.height > 0) {
            hasUsableOutput = true;
        }
    }
    const bool recover = server->recoverWindowPositions && hasUsableOutput;
    if (recover) {
        server->recoverWindowPositions = false;
    }
    struct View *view;
    wl_list_for_each(view, &server->views, link) {
        if (view->fullscreen || view->maximized) {
            fitView(view);
        } else if (recover && view->mapped && managedView(view)) {
            recoverWindowPosition(view);
        }
    }
}

static void layoutChanged(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, outputLayout);
    arrange(server);
}

static void layerMap(
    struct wl_listener *listener,
    void *data) {
    struct Layer *layer = wl_container_of(listener, layer, map);
    layer->mapped = true;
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
    if (server->focusedLayerSurface == layer->surface->surface) {
        focusNext(server);
    }
    free(layer);
    arrange(server);
}

static void newLayer(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, layer);
    struct wlr_layer_surface_v1 *surface = data;
    struct wlr_output *preferred = surface->output;
    if (!preferred) {
        preferred = wlr_output_layout_output_at(server->layout, server->cursor->x, server->cursor->y);
    }
    struct Output *output = findOutput(server, preferred);
    if (!output) {
        wlr_layer_surface_v1_destroy(surface);
        return;
    }
    struct Layer *layer = calloc(1, sizeof(*layer));
    if (!layer) {
        wl_resource_post_no_memory(surface->resource);
        return;
    }
    surface->output = output->device;
    layer->scene = wlr_scene_layer_surface_v1_create(server->layers[surface->pending.layer], surface);
    if (!layer->scene) {
        free(layer);
        wl_resource_post_no_memory(surface->resource);
        return;
    }
    layer->server = server;
    layer->output = output;
    layer->surface = surface;
    wl_list_insert(server->layerSurfaces.prev, &layer->link);
    listen(&surface->surface->events.map, &layer->map, layerMap);
    listen(&surface->surface->events.unmap, &layer->unmap, layerUnmap);
    listen(&surface->surface->events.commit, &layer->commit, layerCommit);
    listen(&surface->events.new_popup, &layer->popup, layerPopup);
    listen(&surface->events.destroy, &layer->destroy, layerDestroy);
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
    listen(&view->tree->node.events.destroy, &view->sceneDestroy, xSceneDestroy);
    wlr_scene_node_set_enabled(&view->tree->node, false);
    listen(&view->surface->events.map, &view->map, viewMap);
    listen(&view->surface->events.unmap, &view->unmap, viewUnmap);
    listen(&view->surface->events.commit, &view->commit, viewCommit);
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
    if (view->mapped && view->maximized && !view->fullscreen && managedView(view)) {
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
    if (view->tree && (view->fullscreen || view->maximized)) {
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
    listen(&surface->events.associate, &view->associate, xAssociate);
    listen(&surface->events.dissociate, &view->dissociate, xDissociate);
    listen(&surface->events.request_configure, &view->configure, xConfigure);
    listen(&surface->events.set_geometry, &view->geometry, xGeometry);
    listen(&surface->events.set_decorations, &view->decorations, xDecorations);
    listen(&surface->events.set_hints, &view->hints, xHints);
    listen(&surface->events.request_activate, &view->activate, xActivate);
    listen(&surface->events.request_maximize, &view->maximize, xMaximize);
    listen(&surface->events.request_fullscreen, &view->full, xFullscreen);
    listen(&surface->events.request_minimize, &view->minimize, xMinimize);
    listen(&surface->events.request_move, &view->move, xMove);
    listen(&surface->events.request_resize, &view->resize, xResize);
    listen(&surface->events.set_title, &view->title, viewTitle);
    listen(&surface->events.set_class, &view->appId, viewAppId);
    listen(&surface->events.destroy, &view->destroy, xDestroy);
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

static void keyboardKey(
    struct wl_listener *listener,
    void *data) {
    struct Keyboard *keyboard = wl_container_of(listener, keyboard, key);
    struct wlr_keyboard_key_event *event = data;
    wlr_seat_set_keyboard(keyboard->server->seat, keyboard->keyboard);
    if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED && keyboard->shortcutKey == event->keycode + 1) {
        keyboard->shortcutKey = 0;
        return;
    }
    struct View *view = keyboard->server->focused;
    if (view && event->state == WL_KEYBOARD_KEY_STATE_PRESSED &&
        (wlr_keyboard_get_modifiers(keyboard->keyboard) & WLR_MODIFIER_ALT)) {
        xkb_keysym_t symbol = xkb_state_key_get_one_sym(keyboard->keyboard->xkb_state, event->keycode + 8);
        switch (symbol) {
        case XKB_KEY_F4:
            closeView(view);
            break;
        case XKB_KEY_F9:
            minimizeView(view, true);
            break;
        case XKB_KEY_F10:
            setViewState(view, !view->maximized, false, NULL);
            break;
        case XKB_KEY_F11:
            setViewState(view, view->maximized, !view->fullscreen, NULL);
            break;
        default:
            break;
        }
        if (symbol == XKB_KEY_F4 || symbol == XKB_KEY_F9 || symbol == XKB_KEY_F10 || symbol == XKB_KEY_F11) {
            keyboard->shortcutKey = event->keycode + 1;
            return;
        }
    }
    wlr_seat_keyboard_notify_key(keyboard->server->seat, event->time_msec, event->keycode, event->state);
}

static void keyboardModifiers(
    struct wl_listener *listener,
    void *data) {
    struct Keyboard *keyboard = wl_container_of(listener, keyboard, modifiers);
    wlr_seat_set_keyboard(keyboard->server->seat, keyboard->keyboard);
    wlr_seat_keyboard_notify_modifiers(keyboard->server->seat, &keyboard->keyboard->modifiers);
}

static void keyboardDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Keyboard *keyboard = wl_container_of(listener, keyboard, destroy);
    wl_list_remove(&keyboard->key.link);
    wl_list_remove(&keyboard->modifiers.link);
    wl_list_remove(&keyboard->destroy.link);
    free(keyboard);
}

static void newInput(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, input);
    struct wlr_input_device *device = data;
    if (device->type == WLR_INPUT_DEVICE_POINTER) {
        wlr_cursor_attach_input_device(server->cursor, device);
    } else if (device->type == WLR_INPUT_DEVICE_KEYBOARD) {
        struct Keyboard *entry = calloc(1, sizeof(*entry));
        if (!entry) {
            return;
        }
        entry->server = server;
        entry->keyboard = wlr_keyboard_from_input_device(device);
        struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        struct xkb_keymap *keymap = context ? xkb_keymap_new_from_names(context, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS)
                                            : NULL;
        bool configured = keymap && wlr_keyboard_set_keymap(entry->keyboard, keymap);
        xkb_keymap_unref(keymap);
        xkb_context_unref(context);
        if (!configured) {
            free(entry);
            return;
        }
        wlr_keyboard_set_repeat_info(entry->keyboard, 25, 600);
        listen(&entry->keyboard->events.key, &entry->key, keyboardKey);
        listen(&entry->keyboard->events.modifiers, &entry->modifiers, keyboardModifiers);
        listen(&device->events.destroy, &entry->destroy, keyboardDestroy);
        wlr_seat_set_keyboard(server->seat, entry->keyboard);
        keyboardFocus(server, server->focused ? server->focused->surface : server->focusedLayerSurface);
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

static void cursorMoved(
    struct Server *server,
    uint32_t time) {
    if (server->titleClickView && server->titleClickPressed) {
        const double dx = server->cursor->x - server->titleClickX;
        const double dy = server->cursor->y - server->titleClickY;
        if (dx <= -1 || dx >= 1 || dy <= -1 || dy >= 1) {
            server->titleClickView = NULL;
        }
    }
    if (server->grabbed) {
        updateGrab(server);
        return;
    }
    double x, y;
    struct wlr_scene_node
        *node = wlr_scene_node_at(&server->scene->tree.node, server->cursor->x, server->cursor->y, &x, &y);
    if (node && node->type == WLR_SCENE_NODE_BUFFER) {
        struct wlr_scene_surface *sceneSurface = wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
        if (sceneSurface) {
            wlr_seat_pointer_notify_enter(server->seat, sceneSurface->surface, x, y);
            wlr_seat_pointer_notify_motion(server->seat, time, x, y);
            return;
        }
    }
    wlr_seat_pointer_notify_clear_focus(server->seat);
    const char *cursor = "default";
    if (node) {
        struct View *view;
        wl_list_for_each(view, &server->views, link) {
            if (node->parent != view->decoration) {
                continue;
            }
            const uint32_t edges = resizeBarEdgesAt(view, node, x);
            switch (edges) {
            case WLR_EDGE_RIGHT | WLR_EDGE_BOTTOM:
                cursor = "bottom_right_corner";
                break;
            case WLR_EDGE_RIGHT:
                cursor = "right_side";
                break;
            case WLR_EDGE_BOTTOM:
                cursor = "bottom_side";
                break;
            }
            break;
        }
    }
    wlr_cursor_set_xcursor(server->cursor, server->cursorTheme, cursor);
}

static void cursorMotion(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, motion);
    struct wlr_pointer_motion_event *event = data;
    wlr_cursor_move(server->cursor, &event->pointer->base, event->delta_x, event->delta_y);
    cursorMoved(server, event->time_msec);
}

static void cursorAbsoluteMotion(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, absoluteMotion);
    struct wlr_pointer_motion_absolute_event *event = data;
    wlr_cursor_warp_absolute(server->cursor, &event->pointer->base, event->x, event->y);
    cursorMoved(server, event->time_msec);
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
    cursorMoved(server, time);
}

static bool decorationButton(
    struct Server *server,
    uint32_t button,
    uint32_t time) {
    double x, y;
    struct wlr_scene_node
        *node = wlr_scene_node_at(&server->scene->tree.node, server->cursor->x, server->cursor->y, &x, &y);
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
                const uint32_t edges = resizeBarEdgesAt(view, node, x);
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
                setViewState(view, !view->maximized, false, NULL);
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
            uint32_t edges = WLR_EDGE_BOTTOM;
            if (node == &view->border[0]->node) {
                edges = WLR_EDGE_LEFT;
            } else if (node == &view->border[1]->node) {
                edges = WLR_EDGE_RIGHT;
            } else {
                if (node == &view->border[3]->node) {
                    edges = WLR_EDGE_TOP;
                }
                if (x < 6) {
                    edges |= WLR_EDGE_LEFT;
                } else if (x >= view->border[2]->width - 6) {
                    edges |= WLR_EDGE_RIGHT;
                }
            }
            beginGrab(view, edges, true);
        }
        return true;
    }
    return false;
}

static void cursorButton(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, button);
    struct wlr_pointer_button_event *event = data;
    if (server->shortcutButton && event->button == server->shortcutButton &&
        event->state == WL_POINTER_BUTTON_STATE_RELEASED) {
        server->shortcutButton = 0;
        if (server->grabbed) {
            finishGrab(server, event->time_msec);
        }
        if (event->button == BTN_LEFT && server->titleClickView && server->titleClickPressed) {
            struct View *view = server->titleClickView;
            server->titleClickPressed = false;
            if (server->titleClickDouble) {
                server->titleClickView = NULL;
                setViewState(view, !view->maximized, false, NULL);
                cursorMoved(server, event->time_msec);
            }
        }
        return;
    }
    if (event->state == WL_POINTER_BUTTON_STATE_PRESSED && !server->grabbed) {
        cursorMoved(server, event->time_msec);
        if (decorationButton(server, event->button, event->time_msec)) {
            return;
        }
        server->titleClickView = NULL;
        struct wlr_surface *surface = server->seat->pointer_state.focused_surface;
        if (surface) {
            surface = wlr_surface_get_root_surface(surface);
            struct wlr_xdg_surface *xdg = wlr_xdg_surface_try_from_wlr_surface(surface);
            while (xdg && xdg->role == WLR_XDG_SURFACE_ROLE_POPUP && xdg->popup->parent) {
                surface = xdg->popup->parent;
                xdg = wlr_xdg_surface_try_from_wlr_surface(surface);
            }
            struct View *view;
            wl_list_for_each(view, &server->views, link) {
                if (!view->mapped || view->surface != surface) {
                    continue;
                }
                if (!managedView(view)) {
                    break;
                }
                focus(server, view, NULL);
                if (shortcutGrab(server, view, event->button)) {
                    return;
                }
                break;
            }
            struct wlr_layer_surface_v1 *layer = wlr_layer_surface_v1_try_from_wlr_surface(surface);
            if (layer && layer->current.keyboard_interactive != ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
                focus(server, NULL, surface);
            }
        }
    }
    wlr_seat_pointer_notify_button(server->seat, event->time_msec, event->button, event->state);
    if (server->grabbed && !server->shortcutButton && event->state == WL_POINTER_BUTTON_STATE_RELEASED &&
        !server->seat->pointer_state.button_count) {
        finishGrab(server, event->time_msec);
    }
}

static void cursorAxis(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, axis);
    struct wlr_pointer_axis_event *event = data;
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
        wlr_cursor_set_surface(server->cursor, event->surface, event->hotspot_x, event->hotspot_y);
    }
}

static void setSelection(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, selection);
    struct wlr_seat_request_set_selection_event *event = data;
    wlr_seat_set_selection(server->seat, event->source, event->serial);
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
    if (session->pid == 0 && !wl_list_empty(session->outputs)) {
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

int etabli_run_wlroots(
    const char *displayFile,
    const char *sessionLauncher) {
    struct Server server = {.killProcessFd = -1};
    wl_list_init(&server.outputs);
    wl_list_init(&server.views);
    wl_list_init(&server.layerSurfaces);
    struct DesktopSession desktop = {.outputs = &server.outputs, .launcher = sessionLauncher};
    server.desktopSession = &desktop;
    int status = 1;
    struct wlr_backend *backend = NULL;
    wlr_log_init(WLR_INFO, NULL);
    server.display = wl_display_create();
    if (!server.display) {
        return status;
    }
    struct wl_event_loop *loop = wl_display_get_event_loop(server.display);
    backend = wlr_backend_autocreate(loop, NULL);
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
    if (!server.sceneLayout || !shell || !decorations || !legacyDecorations || !layerShell || !compositor ||
        !activation || !server.foreign || !wlr_subcompositor_create(server.display) ||
        !wlr_data_device_manager_create(server.display)) {
        goto cleanup;
    }
    wlr_server_decoration_manager_set_default_mode(legacyDecorations, WLR_SERVER_DECORATION_MANAGER_MODE_SERVER);
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND] = wlr_scene_tree_create(&server.scene->tree);
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM] = wlr_scene_tree_create(&server.scene->tree);
    server.windows = wlr_scene_tree_create(&server.scene->tree);
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_TOP] = wlr_scene_tree_create(&server.scene->tree);
    server.fullscreen = wlr_scene_tree_create(&server.scene->tree);
    server.layers[ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY] = wlr_scene_tree_create(&server.scene->tree);
    if (!server.layers[0] || !server.layers[1] || !server.layers[2] || !server.layers[3] || !server.windows ||
        !server.fullscreen) {
        goto cleanup;
    }
    listen(&server.layout->events.change, &server.outputLayout, layoutChanged);
    listen(&layerShell->events.new_surface, &server.layer, newLayer);
    listen(&activation->events.request_activate, &server.activation, requestActivation);
    wlr_cursor_attach_output_layout(server.cursor, server.layout);
    wlr_seat_set_capabilities(server.seat, WL_SEAT_CAPABILITY_POINTER | WL_SEAT_CAPABILITY_KEYBOARD);
    listen(&backend->events.new_output, &server.output, newOutput);
    listen(&backend->events.new_input, &server.input, newInput);
    listen(&shell->events.new_toplevel, &server.toplevel, newToplevel);
    listen(&decorations->events.new_toplevel_decoration, &server.decoration, newDecoration);
    if (!wl_global_create(server.display, &etabli_window_actions_manager_v1_interface, 2, &server, bindWindowActions)) {
        goto cleanup;
    }
    listen(&server.cursor->events.motion, &server.motion, cursorMotion);
    listen(&server.cursor->events.motion_absolute, &server.absoluteMotion, cursorAbsoluteMotion);
    listen(&server.cursor->events.button, &server.button, cursorButton);
    listen(&server.cursor->events.axis, &server.axis, cursorAxis);
    listen(&server.cursor->events.frame, &server.frame, cursorFrame);
    listen(&server.seat->events.request_set_cursor, &server.cursorRequest, setCursor);
    listen(&server.seat->events.request_set_selection, &server.selection, setSelection);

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
        listen(&server.xwayland->events.new_surface, &server.xsurface, newXSurface);
        wlr_xwayland_set_seat(server.xwayland, server.seat);
        xDisplay = server.xwayland->display_name;
        wl_display_set_global_filter(server.display, xwaylandGlobalFilter, &server);
    } else {
        wlr_log(WLR_INFO, "XWayland unavailable for this Établi session");
    }
#endif
    if (sessionLauncher) {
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
    server.processStatsTimer = wl_event_loop_add_timer(loop, refreshProcessStats, &server);
    if (!server.processStatsTimer || wl_event_source_timer_update(server.processStatsTimer, 1000) < 0) {
        wlr_log(WLR_ERROR, "Could not schedule window process statistics");
    }
    status = 0;
    wl_display_run(server.display);

cleanup:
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

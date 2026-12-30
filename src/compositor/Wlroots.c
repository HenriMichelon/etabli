#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/log.h>
#include <xkbcommon/xkbcommon.h>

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
    struct wlr_xdg_toplevel *focused;
    struct wl_listener output, input, toplevel;
    struct wl_listener motion, absoluteMotion, button, axis, frame, selection, cursorRequest;
};

struct Output {
    struct wlr_scene_output *sceneOutput;
    struct wl_listener frame, requestState, destroy;
};

struct Keyboard {
    struct Server *server;
    struct wlr_keyboard *keyboard;
    struct wl_listener key, modifiers, destroy;
};

struct View {
    struct Server *server;
    struct wlr_xdg_toplevel *toplevel;
    struct wlr_scene_tree *tree;
    struct wl_listener map, unmap, commit, popup, destroy;
};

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
    wlr_output_commit_state(event->output, event->state);
}

static void outputDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Output *output = wl_container_of(listener, output, destroy);
    wl_list_remove(&output->frame.link);
    wl_list_remove(&output->requestState.link);
    wl_list_remove(&output->destroy.link);
    free(output);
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
}

static void focus(
    struct Server *server,
    struct wlr_xdg_toplevel *toplevel) {
    if (server->focused && server->focused != toplevel) {
        wlr_xdg_toplevel_set_activated(server->focused, false);
    }
    server->focused = toplevel;
    wlr_xdg_toplevel_set_activated(toplevel, true);
    struct wlr_scene_tree *tree = toplevel->base->data;
    wlr_scene_node_raise_to_top(&tree->node);
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    if (keyboard) {
        wlr_seat_keyboard_notify_enter(
            server->seat,
            toplevel->base->surface,
            keyboard->keycodes,
            keyboard->num_keycodes,
            &keyboard->modifiers);
    }
}

static void viewMap(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, map);
    focus(view->server, view->toplevel);
}

static void viewUnmap(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, unmap);
    if (view->server->focused == view->toplevel) {
        view->server->focused = NULL;
        wlr_seat_keyboard_notify_clear_focus(view->server->seat);
    }
}

static void viewCommit(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, commit);
    if (view->toplevel->base->initial_commit) {
        wlr_xdg_toplevel_set_size(view->toplevel, 0, 0);
    }
}

static void newPopup(
    struct wl_listener *listener,
    void *data);

static void viewDestroy(
    struct wl_listener *listener,
    void *data) {
    struct View *view = wl_container_of(listener, view, destroy);
    wl_list_remove(&view->map.link);
    wl_list_remove(&view->unmap.link);
    wl_list_remove(&view->commit.link);
    wl_list_remove(&view->popup.link);
    wl_list_remove(&view->destroy.link);
    free(view);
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
    view->tree = wlr_scene_xdg_surface_create(&server->scene->tree, toplevel->base);
    if (!view->tree) {
        free(view);
        wl_resource_post_no_memory(toplevel->resource);
        return;
    }
    toplevel->base->data = view->tree;
    listen(&toplevel->base->surface->events.map, &view->map, viewMap);
    listen(&toplevel->base->surface->events.unmap, &view->unmap, viewUnmap);
    listen(&toplevel->base->surface->events.commit, &view->commit, viewCommit);
    listen(&toplevel->base->events.new_popup, &view->popup, newPopup);
    listen(&toplevel->events.destroy, &view->destroy, viewDestroy);
}

struct Popup {
    struct wlr_xdg_popup *popup;
    struct wl_listener commit, child, destroy;
};

static void popupCommit(
    struct wl_listener *listener,
    void *data) {
    struct Popup *popup = wl_container_of(listener, popup, commit);
    if (popup->popup->base->initial_commit) {
        wlr_xdg_surface_schedule_configure(popup->popup->base);
    }
}

static void popupDestroy(
    struct wl_listener *listener,
    void *data) {
    struct Popup *popup = wl_container_of(listener, popup, destroy);
    wl_list_remove(&popup->commit.link);
    wl_list_remove(&popup->child.link);
    wl_list_remove(&popup->destroy.link);
    free(popup);
}

static void newPopup(
    struct wl_listener *listener,
    void *data) {
    struct wlr_xdg_popup *popup = data;
    struct wlr_xdg_surface *parent = wlr_xdg_surface_try_from_wlr_surface(popup->parent);
    if (!parent || !parent->data) {
        wlr_xdg_popup_destroy(popup);
        return;
    }
    struct Popup *entry = calloc(1, sizeof(*entry));
    if (!entry) {
        wl_resource_post_no_memory(popup->resource);
        return;
    }
    popup->base->data = wlr_scene_xdg_surface_create(parent->data, popup->base);
    if (!popup->base->data) {
        free(entry);
        wl_resource_post_no_memory(popup->resource);
        return;
    }
    entry->popup = popup;
    listen(&popup->base->surface->events.commit, &entry->commit, popupCommit);
    listen(&popup->base->events.new_popup, &entry->child, newPopup);
    listen(&popup->events.destroy, &entry->destroy, popupDestroy);
}

static void keyboardKey(
    struct wl_listener *listener,
    void *data) {
    struct Keyboard *keyboard = wl_container_of(listener, keyboard, key);
    struct wlr_keyboard_key_event *event = data;
    wlr_seat_set_keyboard(keyboard->server->seat, keyboard->keyboard);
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
    }
}

static struct wlr_surface *surfaceAtCursor(
    struct Server *server,
    double *x,
    double *y) {
    struct wlr_scene_node
        *node = wlr_scene_node_at(&server->scene->tree.node, server->cursor->x, server->cursor->y, x, y);
    if (!node || node->type != WLR_SCENE_NODE_BUFFER) {
        return NULL;
    }
    struct wlr_scene_surface *surface = wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
    return surface ? surface->surface : NULL;
}

static void cursorMoved(
    struct Server *server,
    uint32_t time) {
    double x, y;
    struct wlr_surface *surface = surfaceAtCursor(server, &x, &y);
    if (surface) {
        wlr_seat_pointer_notify_enter(server->seat, surface, x, y);
        wlr_seat_pointer_notify_motion(server->seat, time, x, y);
    } else {
        wlr_seat_pointer_notify_clear_focus(server->seat);
        wlr_cursor_set_xcursor(server->cursor, server->cursorTheme, "default");
    }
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

static void cursorButton(
    struct wl_listener *listener,
    void *data) {
    struct Server *server = wl_container_of(listener, server, button);
    struct wlr_pointer_button_event *event = data;
    if (event->state == WLR_BUTTON_PRESSED) {
        cursorMoved(server, event->time_msec);
        struct wlr_surface *surface = server->seat->pointer_state.focused_surface;
        if (surface) {
            struct wlr_xdg_surface *xdg = wlr_xdg_surface_try_from_wlr_surface(wlr_surface_get_root_surface(surface));
            while (xdg && xdg->role == WLR_XDG_SURFACE_ROLE_POPUP && xdg->popup->parent) {
                xdg = wlr_xdg_surface_try_from_wlr_surface(xdg->popup->parent);
            }
            if (xdg && xdg->role == WLR_XDG_SURFACE_ROLE_TOPLEVEL) {
                focus(server, xdg->toplevel);
            }
        }
    }
    wlr_seat_pointer_notify_button(server->seat, event->time_msec, event->button, event->state);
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
    const char *socket) {
    FILE *file = fopen(path, "w");
    if (!file) {
        return false;
    }
    bool written = fprintf(file, "%s\n", socket) > 0;
    return fclose(file) == 0 && written;
}

int etabli_run_wlroots(const char *displayFile) {
    struct Server server = {0};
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
    struct wlr_xdg_shell *shell = wlr_xdg_shell_create(server.display, 3);
    if (!server.sceneLayout || !shell || !wlr_compositor_create(server.display, 5, server.renderer) ||
        !wlr_subcompositor_create(server.display) || !wlr_data_device_manager_create(server.display)) {
        goto cleanup;
    }
    wlr_cursor_attach_output_layout(server.cursor, server.layout);
    wlr_seat_set_capabilities(server.seat, WL_SEAT_CAPABILITY_POINTER | WL_SEAT_CAPABILITY_KEYBOARD);
    listen(&backend->events.new_output, &server.output, newOutput);
    listen(&backend->events.new_input, &server.input, newInput);
    listen(&shell->events.new_toplevel, &server.toplevel, newToplevel);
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
    if (!publishSocket(displayFile, socket)) {
        goto cleanup;
    }
    wl_display_run(server.display);
    status = 0;

cleanup:
    if (status != 0) {
        wlr_log(WLR_ERROR, "Could not start the Établi compositor");
    }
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
    return status;
}

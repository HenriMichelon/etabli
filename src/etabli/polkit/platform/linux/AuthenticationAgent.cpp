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

module;

#ifdef ETABLI_POLKIT_AGENT

#define POLKIT_AGENT_I_KNOW_API_IS_SUBJECT_TO_CHANGE
#include <polkitagent/polkitagent.h>
#include <unistd.h>
#endif

module etabli.app.authentication_agent;

#ifdef ETABLI_POLKIT_AGENT
import std;
import etabli.log;

namespace etabli {
    namespace {
        struct EtabliPolkitListener {
            PolkitAgentListener parent;
            gpointer owner;
            void (*begin)(
                gpointer,
                GTask *,
                const gchar *,
                const gchar *,
                GList *);
        };

        using EtabliPolkitListenerClass = PolkitAgentListenerClass;

        G_DEFINE_TYPE(
            EtabliPolkitListener,
            etabli_polkit_listener,
            POLKIT_AGENT_TYPE_LISTENER)

        void etabli_polkit_listener_init(EtabliPolkitListener *) {}

        void etabli_polkit_listener_class_init(EtabliPolkitListenerClass *klass) {
            klass->initiate_authentication = [](PolkitAgentListener *listener,
                                                const gchar *,
                                                const gchar *message,
                                                const gchar *,
                                                PolkitDetails *,
                                                const gchar *cookie,
                                                GList *identities,
                                                GCancellable *cancellable,
                                                GAsyncReadyCallback callback,
                                                gpointer data) {
                auto *self = reinterpret_cast<EtabliPolkitListener *>(listener);
                auto *task = g_task_new(listener, cancellable, callback, data);
                if (self->owner) {
                    self->begin(self->owner, task, message, cookie, identities);
                } else {
                    g_task_return_new_error(task, POLKIT_ERROR, POLKIT_ERROR_CANCELLED, "Authentication cancelled");
                    g_object_unref(task);
                }
            };
            klass->initiate_authentication_finish = [](PolkitAgentListener *, GAsyncResult *result, GError **error) {
                return g_task_propagate_boolean(G_TASK(result), error);
            };
        }

        struct PendingAuthentication {
            AuthenticationRequest view;
            std::string cookie;
            std::vector<PolkitIdentity *> identities;
            GTask *task{};
        };
    }

    struct AuthenticationAgent::Impl {
        GMainContext *context{g_main_context_new()};
        std::deque<PendingAuthentication> pending;
        EtabliPolkitListener *listener{};
        gpointer registration{};
        PolkitAgentSession *session{};
        std::optional<bool> completed;
        unsigned long nextId{};

        Impl() {
            GError *error{};
            auto *subject = polkit_unix_session_new_for_process_sync(getpid(), nullptr, &error);
            if (subject) {
                listener = reinterpret_cast<EtabliPolkitListener *>(
                    g_object_new(etabli_polkit_listener_get_type(), nullptr));
                listener->owner = this;
                listener->begin =
                    [](gpointer owner, GTask *task, const gchar *message, const gchar *cookie, GList *identities) {
                        static_cast<Impl *>(owner)->begin(task, message, cookie, identities);
                    };
                g_main_context_push_thread_default(context);
                registration = polkit_agent_listener_register(
                    POLKIT_AGENT_LISTENER(listener),
                    POLKIT_AGENT_REGISTER_FLAGS_NONE,
                    subject,
                    "/org/etabli/PolicyKit1/AuthenticationAgent",
                    nullptr,
                    &error);
                g_main_context_pop_thread_default(context);
                g_object_unref(subject);
            }
            if (error) {
                Log::warning("Could not register the Établi Polkit agent: ", error->message);
                g_error_free(error);
            }
        }

        ~Impl() {
            if (listener) {
                listener->owner = nullptr;
            }
            stopSession();
            for (auto &request : pending) {
                finish(request, false);
            }
            g_main_context_push_thread_default(context);
            while (g_main_context_iteration(context, FALSE)) {
            }
            g_main_context_pop_thread_default(context);
            if (registration) {
                polkit_agent_listener_unregister(registration);
            }
            if (listener) {
                g_object_unref(listener);
            }
            g_main_context_unref(context);
        }

        void begin(
            GTask *task,
            const char *message,
            const char *cookie,
            GList *identities) {
            auto &request = pending.emplace_back();
            request.task = task;
            request.cookie = cookie;
            request.view.id = ++nextId;
            request.view.message = message;
            for (auto *entry = identities; entry; entry = entry->next) {
                auto *identity = POLKIT_IDENTITY(entry->data);
                if (!POLKIT_IS_UNIX_USER(identity)) {
                    continue;
                }
                auto *label = polkit_identity_to_string(identity);
                constexpr std::string_view prefix{"unix-user:"};
                std::string_view name{label};
                if (name.starts_with(prefix)) {
                    name.remove_prefix(prefix.size());
                }
                request.view.identities.emplace_back(name);
                g_free(label);
                request.identities.push_back(POLKIT_IDENTITY(g_object_ref(identity)));
            }
        }

        void stopSession() {
            if (auto *active = std::exchange(session, nullptr)) {
                g_signal_handlers_disconnect_by_data(active, this);
                if (!completed) {
                    polkit_agent_session_cancel(active);
                }
                completed.reset();
                g_object_unref(active);
            }
        }

        static void finish(
            PendingAuthentication &request,
            bool authenticated) {
            if (authenticated) {
                g_task_return_boolean(request.task, TRUE);
            } else {
                g_task_return_new_error(request.task, POLKIT_ERROR, POLKIT_ERROR_CANCELLED, "Authentication cancelled");
            }
            g_object_unref(request.task);
            for (auto *identity : request.identities) {
                g_object_unref(identity);
            }
        }

        void cancelFront() {
            stopSession();
            finish(pending.front(), false);
            pending.pop_front();
        }

        void poll() {
            g_main_context_push_thread_default(context);
            for (int count = 0; count < 32 && g_main_context_iteration(context, FALSE); ++count) {
            }
            g_main_context_pop_thread_default(context);
            if (completed) {
                const auto authenticated = *completed;
                stopSession();
                auto &request = pending.front();
                if (authenticated) {
                    finish(request, true);
                    pending.pop_front();
                } else {
                    request.view.stage = AuthenticationRequest::Stage::FAILED;
                    request.view.prompt.clear();
                    ++request.view.revision;
                }
            }
            for (auto request = pending.begin(); request != pending.end();) {
                auto *cancellable = g_task_get_cancellable(request->task);
                if (request->identities.empty() || (cancellable && g_cancellable_is_cancelled(cancellable))) {
                    if (request == pending.begin()) {
                        stopSession();
                    }
                    finish(*request, false);
                    request = pending.erase(request);
                } else {
                    ++request;
                }
            }
        }

        void selectIdentity(std::size_t index) {
            auto &request = pending.front();
            if (session || index >= request.identities.size()) {
                return;
            }
            auto &view = request.view;
            view.stage = AuthenticationRequest::Stage::WAITING;
            view.prompt.clear();
            view.status.clear();
            ++view.revision;
            session = polkit_agent_session_new(request.identities[index], request.cookie.c_str());
            g_signal_connect(
                session,
                "request",
                G_CALLBACK(+[](PolkitAgentSession *, const gchar *prompt, gboolean echo, gpointer data) {
                    auto &view = static_cast<Impl *>(data)->pending.front().view;
                    view.stage = AuthenticationRequest::Stage::PROMPT;
                    view.prompt = prompt;
                    view.echo = echo;
                    ++view.revision;
                }),
                this);
            const auto updateStatus = +[](PolkitAgentSession *, const gchar *status, gpointer data) {
                auto &view = static_cast<Impl *>(data)->pending.front().view;
                view.status = status;
            };
            g_signal_connect(session, "show-info", G_CALLBACK(updateStatus), this);
            g_signal_connect(session, "show-error", G_CALLBACK(updateStatus), this);
            g_signal_connect(
                session,
                "completed",
                G_CALLBACK(+[](PolkitAgentSession *, gboolean authenticated, gpointer data) {
                    static_cast<Impl *>(data)->completed = authenticated != FALSE;
                }),
                this);
            g_main_context_push_thread_default(context);
            polkit_agent_session_initiate(session);
            g_main_context_pop_thread_default(context);
        }
    };

    AuthenticationAgent::AuthenticationAgent() : impl{std::make_unique<Impl>()} {}
    AuthenticationAgent::~AuthenticationAgent() = default;

    void AuthenticationAgent::poll() { impl->poll(); }

    const AuthenticationRequest *AuthenticationAgent::getRequest() const {
        return impl->pending.empty() ? nullptr : &impl->pending.front().view;
    }

    void AuthenticationAgent::selectIdentity(
        unsigned long id,
        std::size_t index) {
        if (const auto *request = getRequest(); request && request->id == id) {
            impl->selectIdentity(index);
        }
    }

    void AuthenticationAgent::respond(
        unsigned long id,
        unsigned long revision,
        const char *response) {
        const auto *request = getRequest();
        if (request && request->id == id && request->revision == revision &&
            request->stage == AuthenticationRequest::Stage::PROMPT) {
            auto &view = impl->pending.front().view;
            view.stage = AuthenticationRequest::Stage::WAITING;
            ++view.revision;
            polkit_agent_session_response(impl->session, response);
        }
    }

    void AuthenticationAgent::cancel(unsigned long id) {
        if (const auto *request = getRequest(); request && request->id == id) {
            impl->cancelFront();
        }
    }
}
#endif

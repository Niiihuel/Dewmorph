//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Authorization/AuthorizationService.h"
#include "Language/Language.h"
#include "Lock/FaceCheck.h"
#define POLKIT_AGENT_I_KNOW_API_IS_SUBJECT_TO_CHANGE
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <polkitagent/polkitagent.h>
#include <pwd.h>
#include <unistd.h>
#include <utility>

namespace dewmorph {
namespace {
constexpr const char *agentPath = "/io/github/niiihuel/Dewmorph/Agent";
constexpr unsigned retryInMilliseconds = 10000;

// The user of the session when it is an administrator, and otherwise the first one that is.
PolkitIdentity *chosen(GList *identities) {
    for (GList *each = identities; each; each = each->next) {
        if (POLKIT_IS_UNIX_USER(each->data) &&
            polkit_unix_user_get_uid(POLKIT_UNIX_USER(each->data)) == static_cast<gint>(getuid())) {
            return POLKIT_IDENTITY(each->data);
        }
    }
    return identities ? POLKIT_IDENTITY(identities->data) : nullptr;
}

std::string nameOf(PolkitIdentity *identity) {
    const passwd *user =
        POLKIT_IS_UNIX_USER(identity)
            ? getpwuid(static_cast<uid_t>(polkit_unix_user_get_uid(POLKIT_UNIX_USER(identity))))
            : nullptr;
    if (!user) {
        g_autofree char *text = polkit_identity_to_string(identity);
        return text;
    }
    // The name comes before the first comma, and the others are an office and telephones.
    const std::string name = user->pw_gecos ? user->pw_gecos : "";
    const std::string real = name.substr(0, name.find(','));
    return real.empty() ? user->pw_name : real;
}

} // namespace

struct AuthorizationService::Asking {
    AuthorizationService *service = nullptr;
    AuthorizationRequest request;
    std::string cookie;
    PolkitIdentity *identity = nullptr;
    GTask *task = nullptr;
    GCancellable *cancellable = nullptr;
    gulong cancelled = 0;
    // While a password is checked, or null.
    PolkitAgentSession *session = nullptr;
    std::string password;
    // Nothing but the face was given yet.
    bool isForFace = false;
    // The system wants the password, and there is none.
    bool isWaiting = false;
    // What the system has to say of it.
    std::string note;

    ~Asking() {
        forget();
        endSession();
        if (cancellable) {
            g_cancellable_disconnect(cancellable, cancelled);
            g_object_unref(cancellable);
        }
        g_clear_object(&identity);
        g_clear_object(&task);
    }

    void forget() {
        explicit_bzero(password.data(), password.size());
        password.clear();
    }

    void endSession() {
        if (session) {
            g_signal_handlers_disconnect_by_data(session, this);
            polkit_agent_session_cancel(session);
            g_clear_object(&session);
        }
    }
};

// What the library calls.
struct AuthorizationService::Agent {
    PolkitAgentListener parent;
    AuthorizationService *service;

    struct Class {
        PolkitAgentListenerClass parent;
    };

    static void initiate(
        PolkitAgentListener *listener,
        const char *,
        const char *message,
        const char *,
        PolkitDetails *,
        const char *cookie,
        GList *identities,
        GCancellable *cancellable,
        GAsyncReadyCallback callback,
        gpointer data
    ) {
        AuthorizationService &service = *reinterpret_cast<Agent *>(listener)->service;
        GTask *task = g_task_new(listener, cancellable, callback, data);
        PolkitIdentity *identity = chosen(identities);
        if (!identity) {
            g_task_return_new_error_literal(
                task, POLKIT_ERROR, POLKIT_ERROR_FAILED, tr("Nobody can grant it")
            );
            g_object_unref(task);
            return;
        }
        auto asking = std::make_unique<Asking>();
        asking->service = &service;
        asking->request = {++service.lastNumber_, message ? message : "", nameOf(identity)};
        asking->cookie = cookie;
        asking->identity = POLKIT_IDENTITY(g_object_ref(identity));
        asking->task = task;
        service.add(std::move(asking));
        if (cancellable) {
            struct Ended {
                AuthorizationService &service;
                uint32_t number;
            };

            // Later: it cannot be disconnected from within.
            const auto ended = [](GCancellable *, gpointer data) {
                const auto &[service, number] = *static_cast<Ended *>(data);
                service.loop_.perform([&service, number] { service.end(number, false); });
            };
            Asking &own = *service.askings_.back();
            own.cancellable = G_CANCELLABLE(g_object_ref(cancellable));
            own.cancelled = g_cancellable_connect(
                cancellable, G_CALLBACK(+ended), new Ended{service, own.request.number}, [](gpointer data) {
                    delete static_cast<Ended *>(data);
                }
            );
        }
    }

    static gboolean finish(PolkitAgentListener *, GAsyncResult *result, GError **error) {
        return g_task_propagate_boolean(G_TASK(result), error);
    }

    static GType type() {
        static const GType known = g_type_register_static_simple(
            POLKIT_AGENT_TYPE_LISTENER,
            "DewmorphAgent",
            sizeof(Class),
            [](gpointer data, gpointer) {
                auto *listener = static_cast<PolkitAgentListenerClass *>(data);
                listener->initiate_authentication = initiate;
                listener->initiate_authentication_finish = finish;
            },
            sizeof(Agent),
            nullptr,
            G_TYPE_FLAG_NONE
        );
        return known;
    }
};

AuthorizationService::AuthorizationService(Handlers handlers)
    : handlers_(std::make_shared<Handlers>(std::move(handlers))) {
    loop_.start(
        [this] {
            agent_ = static_cast<Agent *>(g_object_new(Agent::type(), nullptr));
            agent_->service = this;
            enroll();
            return true;
        },
        [this] { close(); }
    );
}

AuthorizationService::~AuthorizationService() {
    loop_.stop();
}

void AuthorizationService::enroll() {
    g_autoptr(GError) error = nullptr;
    PolkitSubject *session = polkit_unix_session_new_for_process_sync(getpid(), nullptr, &error);
    if (session) {
        enrollment_ = polkit_agent_listener_register(
            reinterpret_cast<PolkitAgentListener *>(agent_),
            POLKIT_AGENT_REGISTER_FLAGS_NONE,
            session,
            agentPath,
            nullptr,
            &error
        );
        g_object_unref(session);
    }
    if (enrollment_) {
        return;
    }
    if (!std::exchange(isTold_, true)) {
        std::fprintf(
            stderr,
            "Dewmorph: it cannot ask for the administrator's password yet: %s\n",
            error ? error->message : ""
        );
    }
    loop_.perform([this] { enroll(); }, retryInMilliseconds);
}

void AuthorizationService::close() {
    while (!askings_.empty()) {
        end(askings_.back()->request.number, false);
    }
    if (enrollment_) {
        polkit_agent_listener_unregister(std::exchange(enrollment_, nullptr));
    }
    g_clear_object(&agent_);
}

void AuthorizationService::add(std::unique_ptr<Asking> asking) {
    askings_.push_back(std::move(asking));
    if (askings_.size() == 1) {
        begin();
    }
}

void AuthorizationService::begin() {
    const bool looksForFace = !askings_.empty() && canCheckFace(administratorService);
    if (looksForFace) {
        askings_.front()->request.looksForFace = true;
    }
    tell();
    if (looksForFace) {
        // Its rules try the face first, and then ask for the password.
        askings_.front()->isForFace = true;
        check(askings_.front()->request.number, "");
    }
}

void AuthorizationService::tellFace(bool isKnown) const {
    performOnMainThread([handlers = std::weak_ptr(handlers_), isKnown] {
        if (const auto known = handlers.lock(); known && known->faced) {
            known->faced(isKnown);
        }
    });
}

void AuthorizationService::tell() const {
    performOnMainThread([handlers = std::weak_ptr(handlers_),
                         request =
                             askings_.empty() ? std::nullopt : std::optional(askings_.front()->request)] {
        if (const auto known = handlers.lock()) {
            known->asked(request);
        }
    });
}

void AuthorizationService::answer(uint32_t number, std::string password) {
    loop_.perform([this, number, password = std::move(password)]() mutable {
        check(number, std::move(password));
    });
}

void AuthorizationService::cancel(uint32_t number) {
    loop_.perform([this, number] { end(number, false); });
}

void AuthorizationService::check(uint32_t number, std::string password) {
    if (askings_.empty() || askings_.front()->request.number != number) {
        return;
    }
    Asking &asking = *askings_.front();
    asking.password = std::move(password);
    if (asking.session) {
        // Until it is asked for, it is kept: the camera is looking.
        if (std::exchange(asking.isWaiting, false)) {
            polkit_agent_session_response(asking.session, asking.password.c_str());
            asking.forget();
        }
        return;
    }
    asking.note.clear();
    asking.session = polkit_agent_session_new(asking.identity, asking.cookie.c_str());
    const auto requested = [](PolkitAgentSession *session, const char *, gboolean, gpointer data) {
        auto &asking = *static_cast<Asking *>(data);
        if (std::exchange(asking.isForFace, false)) {
            asking.service->tellFace(false);
            if (asking.password.empty()) {
                asking.isWaiting = true;
                return;
            }
        }
        if (asking.password.empty()) {
            polkit_agent_session_cancel(session);
            return;
        }
        polkit_agent_session_response(session, asking.password.c_str());
        asking.forget();
    };
    const auto said = [](PolkitAgentSession *, const char *text, gpointer data) {
        static_cast<Asking *>(data)->note = text;
    };
    g_signal_connect(asking.session, "request", G_CALLBACK(+requested), &asking);
    g_signal_connect(asking.session, "show-error", G_CALLBACK(+said), &asking);
    g_signal_connect(asking.session, "show-info", G_CALLBACK(+said), &asking);
    const auto completed = [](PolkitAgentSession *, gboolean isGranted, gpointer data) {
        auto &self = *static_cast<AuthorizationService *>(data);
        // It is the only one that is checked. Later: it ends the session that is calling.
        self.loop_.perform([&self, number = self.askings_.front()->request.number, isGranted] {
            if (self.askings_.empty() || self.askings_.front()->request.number != number) {
                return;
            }
            if (isGranted) {
                if (self.askings_.front()->isForFace) {
                    self.tellFace(true);
                }
                self.end(number, true);
                return;
            }
            Asking &asking = *self.askings_.front();
            g_signal_handlers_disconnect_by_data(asking.session, &self);
            asking.endSession();
            asking.forget();
            asking.isWaiting = false;
            if (std::exchange(asking.isForFace, false)) {
                self.tellFace(false);
            }
            performOnMainThread([handlers = std::weak_ptr(self.handlers_), note = asking.note] {
                if (const auto known = handlers.lock()) {
                    known->refused(note);
                }
            });
        });
    };
    g_signal_connect(asking.session, "completed", G_CALLBACK(+completed), this);
    polkit_agent_session_initiate(asking.session);
}

void AuthorizationService::end(uint32_t number, bool isGranted) {
    const auto place =
        std::ranges::find_if(askings_, [&](const auto &each) { return each->request.number == number; });
    if (place == askings_.end()) {
        return;
    }
    const bool isFirst = place == askings_.begin();
    const auto asking = std::move(*place);
    askings_.erase(place);
    if (asking->session) {
        g_signal_handlers_disconnect_by_data(asking->session, this);
    }
    if (isGranted) {
        g_task_return_boolean(asking->task, TRUE);
    } else {
        g_task_return_new_error_literal(
            asking->task, POLKIT_ERROR, POLKIT_ERROR_CANCELLED, tr("It was cancelled")
        );
    }
    if (isFirst) {
        begin();
    }
}

} // namespace dewmorph

//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Calls/Calls.h"
#include <algorithm>
#include <array>
#include <gio/gio.h>

namespace dewmorph {
namespace {

// How the words of their names begin.
constexpr std::array<std::string_view, 27> talkers{
    "discord", "vesktop", "equibop", "legcord",   "armcord", "webcord", "rustcord", "webrtc", "telegram",
    "signal",  "zoom",    "teams",   "slack",     "skype",   "element", "whatsapp", "zapzap", "wasistlos",
    "ferdium", "jitsi",   "mumble",  "teamspeak", "webex",   "viber",   "linphone", "calls",  "dino"
};
constexpr std::array<std::string_view, 13> browsers{
    "firefox",
    "zen",
    "librewolf",
    "floorp",
    "waterfox",
    "chrome",
    "chromium",
    "brave",
    "vivaldi",
    "opera",
    "edge",
    "msedge",
    "helium"
};
// Of a notification that says nothing else, in the languages of the shell.
constexpr std::array<std::string_view, 12> callingWords{
    "incoming call",
    "incoming voice call",
    "incoming video call",
    "incoming audio call",
    "is calling",
    "calling you",
    "llamada entrante",
    "llamada de voz entrante",
    "videollamada entrante",
    "llamada de video entrante",
    "te está llamando",
    "te esta llamando"
};
constexpr std::array<std::string_view, 7> acceptWords{
    "accept", "answer", "join", "aceptar", "contestar", "responder", "atender"
};
constexpr std::array<std::string_view, 7> declineWords{
    "decline", "reject", "hang", "dismiss", "rechazar", "colgar", "ignorar"
};
// A message that only mentions a call is longer.
constexpr size_t longestCallingText = 60;

std::string lowered(const std::string &text) {
    g_autofree char *result = g_utf8_strdown(text.c_str(), -1);
    return result;
}

bool hasWord(const std::string &text, const auto &words) {
    const std::string own = lowered(text);
    return std::ranges::any_of(words, [&](std::string_view word) {
        for (size_t at = own.find(word); at != std::string::npos; at = own.find(word, at + 1)) {
            if (at == 0 || !g_ascii_isalnum(own[at - 1])) {
                return true;
            }
        }
        return false;
    });
}

bool isAny(const std::vector<std::string> &names, const auto &words) {
    return std::ranges::any_of(names, [&](const std::string &name) { return hasWord(name, words); });
}

bool isTalk(const AudioPlayback &sound) {
    const std::string role = lowered(sound.role);
    return role == "communication" || role == "phone" || isAny(sound.names, talkers);
}

bool isOfSame(const AudioPlayback &one, const AudioPlayback &other) {
    // A browser may hear in one of its processes and sound in another.
    return one.program == other.program || (!one.processes.empty() && !other.processes.empty() &&
                                            one.processes.front() == other.processes.front());
}

} // namespace

std::optional<Call> callOf(const AudioState &audio, const std::optional<Call> &before) {
    std::optional<Call> found;
    for (const AudioPlayback &heard : audio.captures) {
        if (!isTalk(heard) && !isAny(heard.names, browsers)) {
            continue;
        }
        // The last that began: a browser may have a video since before.
        const AudioPlayback *voice = nullptr;
        for (const AudioPlayback &each : audio.playbacks) {
            if (each.isRunning && isOfSame(each, heard) && (!voice || each.order > voice->order)) {
                voice = &each;
            }
        }
        if (!voice) {
            continue;
        }
        const Call call{
            .program = heard.program, .names = heard.names, .processes = heard.processes, .node = voice->node
        };
        if (before && call.program == before->program) {
            return call;
        }
        found = found ? found : call;
    }
    if (!found && before && isAny(before->names, talkers)) {
        const auto voice = std::ranges::find(audio.playbacks, before->node, &AudioPlayback::node);
        if (voice != audio.playbacks.end() && voice->isRunning) {
            return before;
        }
    }
    return found;
}

std::optional<IncomingCall> incomingCallOf(const Notification &one) {
    const bool isSaid = one.category == "call" || one.category == "call.incoming";
    const auto tells = [](const std::string &text) {
        return text.size() <= longestCallingText && hasWord(text, callingWords);
    };
    // A browser puts the address of the page before it.
    const std::string text = one.text.substr(one.text.rfind('\n') + 1);
    const std::vector<std::string> names{one.application, one.entry};
    if (!isSaid && ((!isAny(names, talkers) && !isAny(names, browsers)) ||
                    (!tells(text) && !(one.text.empty() && tells(one.title))))) {
        return std::nullopt;
    }
    IncomingCall call{
        .notification = one.id,
        .arrival = one.arrival,
        .caller = one.title,
        .program = one.application,
        .entry = one.entry,
        .processes = one.processes,
        .picture = one.image
    };
    for (const auto &[key, title] : one.actions) {
        if (call.decline.empty() && (hasWord(key, declineWords) || hasWord(title, declineWords))) {
            call.decline = key;
        } else if (call.accept.empty() && (hasWord(key, acceptWords) || hasWord(title, acceptWords))) {
            call.accept = key;
        }
    }
    return call;
}

} // namespace dewmorph

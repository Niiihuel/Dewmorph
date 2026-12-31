//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Authorization/Pinentry.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Authorization/AuthorizationView.h"
#include "Language/Language.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "MorphglassSDLHost.h"
#include "Services/SystemBus.h"
#include "Windows/LayerWindow.h"
#include "Windows/ScreenPicture.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

namespace dewmorph {
namespace {

constexpr const char *done = "OK\n";
// Of libgpg-error, from pinentry.
constexpr const char *failed = "ERR 83886081 It cannot be asked\n";
constexpr const char *late = "ERR 83886142 Nobody answered\n";
constexpr const char *left = "ERR 83886179 The user left it\n";
constexpr const char *unknownOption = "ERR 83886254 Unknown option\n";
constexpr const char *unknownCommand = "ERR 83886355 Unknown command\n";

// A line of theirs has 1000 bytes at most.
constexpr size_t longestData = 900;

// "%0A" is a new line.
std::string unescaped(std::string_view text) {
    std::string plain;
    for (size_t index = 0; index < text.size(); ++index) {
        unsigned code = 0;
        if (text[index] == '%' && index + 2 < text.size()) {
            const char *digits = text.data() + index + 1;
            if (std::from_chars(digits, digits + 2, code, 16).ptr == digits + 2) {
                plain += static_cast<char>(code);
                index += 2;
                continue;
            }
        }
        plain += text[index];
    }
    return plain;
}

std::string escaped(char each, std::string_view special) {
    if (special.find(each) == std::string_view::npos) {
        return {each};
    }
    constexpr const char *digits = "0123456789ABCDEF";
    const auto code = static_cast<unsigned char>(each);
    return {'%', digits[code / 16], digits[code % 16]};
}

// Of a button, without what marks its key: "_OK", where "__" is one that is seen.
std::string labelOf(std::string_view text) {
    std::string label;
    for (size_t index = 0; index < text.size(); ++index) {
        if (text[index] != '_' || (++index < text.size())) {
            label += text[index];
        }
    }
    return label;
}

// Without what comes before a field.
std::string promptOf(std::string_view text) {
    std::string prompt = labelOf(text);
    while (!prompt.empty() && (prompt.back() == ':' || prompt.back() == ' ')) {
        prompt.pop_back();
    }
    return prompt;
}

// The two ends of what is talked. What was read of the input beyond a line waits here.
class Talk final {
    public:
    // Nothing else may write there: some libraries do.
    Talk() : output_(dup(STDOUT_FILENO)) {
        dup2(STDERR_FILENO, STDOUT_FILENO);
    }

    void say(std::string_view text) const {
        while (!text.empty()) {
            const ssize_t written = write(output_, text.data(), text.size());
            if (written < 0 && errno != EINTR) {
                return;
            }
            text.remove_prefix(static_cast<size_t>(std::max<ssize_t>(written, 0)));
        }
    }

    // Nothing at its end.
    std::optional<std::string> hear() {
        size_t end = 0;
        while ((end = heard_.find('\n')) == std::string::npos) {
            std::array<char, 1024> part{};
            const ssize_t size = read(STDIN_FILENO, part.data(), part.size());
            if (size < 0 && errno == EINTR) {
                continue;
            }
            if (size <= 0) {
                return std::nullopt;
            }
            heard_.append(part.data(), static_cast<size_t>(size));
        }
        std::string line = heard_.substr(0, end);
        heard_.erase(0, end + 1);
        return line;
    }

    private:
    const int output_;
    std::string heard_;
};

int rate(Talk &talk, const std::string &password) {
    std::string line = "INQUIRE QUALITY ";
    for (const char each : password) {
        line += each == ' ' ? "+" : escaped(each, "%+\r\n");
    }
    int quality = 0;
    if (password.empty() || line.size() > longestData) {
        return password.empty() ? 0 : 100;
    }
    talk.say(line + "\n");
    explicit_bzero(line.data(), line.size());
    for (auto heard = talk.hear(); heard && *heard != "END" && *heard != "CAN"; heard = talk.hear()) {
        if (heard->starts_with("D ")) {
            std::from_chars(heard->data() + 2, heard->data() + heard->size(), quality);
        }
    }
    return std::clamp(quality, -100, 100);
}

// In a program of its own, which has nothing else.
std::string askUser(Talk &talk, const PinQuestion &question) {
    const auto window = LayerWindow::create("dewmorph-pinentry", LayerWindow::Place::Cover, "", 1);
    if (!window) {
        return failed;
    }
    const auto picture = pictureOf(window->window(), {.part = {0, 0, 1 << 16, 1 << 16}});
    window->setCapturing(true);
    window->setTall(true);
    std::string answer = left;
    std::shared_ptr<morphglass::SDLHost> host;
    const auto controller = std::make_shared<PinController>(
        question,
        picture,
        PinController::Handlers{
            .answer =
                [&](const auto &password) {
                    answer = pinAnswer(question, password);
                    host->close();
                },
            .rate = [&talk](const std::string &password) { return rate(talk, password); }
        }
    );
    AppearanceService appearance([&](const Appearance &now) {
        setAccent(now.accent);
        const auto &view = controller->view();
        view->setTintColor(accentColor());
        view->window()->setOverrideUserInterfaceStyle(styleOf(now));
    });
    morphglass::SDLHost::Options options;
    options.window = window->window();
    host = morphglass::SDLHost::create(options, [&] { return controller; });
    if (!host) {
        return failed;
    }
    const auto session =
        std::make_unique<SystemBus>(std::vector<SystemService *>{&appearance}, G_BUS_TYPE_SESSION);
    host->run();
    return answer;
}

} // namespace

std::optional<std::string> PinDialogue::hear(std::string_view line) {
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    const size_t space = std::min(line.find(' '), line.size());
    std::string command(line.substr(0, space));
    std::ranges::transform(command, command.begin(), [](unsigned char each) { return std::toupper(each); });
    line.remove_prefix(std::min(space + 1, line.size()));
    const std::string text = unescaped(line);
    auto &request = question_.request;
    if (command.empty() || command.starts_with('#')) {
        return "";
    }
    if (command == "GETPIN" || command == "CONFIRM" || command == "MESSAGE") {
        if (command == "GETPIN") {
            request.prompt = prompt_.empty() ? tr("Password") : prompt_;
            request.takesEmpty = true;
        } else if (command == "MESSAGE" || text == "--one-button") {
            request.refuse.clear();
        }
        return std::nullopt;
    }
    if (command == "BYE") {
        isOver_ = true;
    } else if (command == "OPTION") {
        return set(line);
    } else if (command == "GETINFO") {
        const std::string info = text == "pid"       ? std::to_string(getpid())
                                 : text == "flavor"  ? "dewmorph"
                                 : text == "version" ? "1.3.0"
                                                     : "-";
        return "D " + info + "\n" + done;
    } else if (command == "SETDESC") {
        request.message = text.substr(0, text.find_last_not_of(" \n") + 1);
    } else if (command == "SETPROMPT") {
        prompt_ = promptOf(text);
    } else if (command == "SETTITLE") {
        request.title = text;
    } else if (command == "SETOK") {
        request.accept = labelOf(text);
    } else if (command == "SETCANCEL") {
        request.refuse = labelOf(text);
    } else if (command == "SETERROR") {
        question_.error = text;
    } else if (command == "SETREPEAT") {
        request.again = text.empty() ? tr("Again") : promptOf(text);
    } else if (command == "SETREPEATERROR") {
        request.different = text;
    } else if (command == "SETQUALITYBAR") {
        question_.isRated = true;
    } else if (command == "SETTIMEOUT") {
        question_.seconds = 0;
        std::from_chars(text.data(), text.data() + text.size(), question_.seconds);
    } else if (command == "RESET") {
        *this = {};
    } else if (
        command != "NOP" && command != "SETQUALITYBAR_TT" && command != "SETKEYINFO" &&
        command != "CLEARPASSPHRASE" && command != "SETREPEATOK"
    ) {
        // With a third button gpg does without it, once it knows.
        return unknownCommand;
    }
    return done;
}

std::string PinDialogue::set(std::string_view option) {
    const size_t end = std::min(option.find_first_of("= "), option.size());
    const std::string_view name = option.substr(0, end);
    const std::string value = unescaped(option.substr(std::min(end + 1, option.size())));
    auto &request = question_.request;
    if (name == "default-ok") {
        request.accept = labelOf(value);
    } else if (name == "default-cancel") {
        request.refuse = labelOf(value);
    } else if (name == "default-prompt") {
        prompt_ = promptOf(value);
    } else if (
        !name.starts_with("default-") && !name.starts_with("lc-") && !name.starts_with("tty") &&
        name != "grab" && name != "no-grab" && name != "parent-wid" && name != "owner" &&
        name != "touch-file" && name != "invisible-char"
    ) {
        return unknownOption;
    }
    return done;
}

PinQuestion PinDialogue::takeQuestion() {
    PinQuestion question = question_;
    auto &request = question.request;
    if (request.title.empty()) {
        request.title = request.prompt.empty() ? request.refuse.empty() ? tr("Message") : tr("Please Confirm")
                        : request.again.empty() ? tr("Enter the Password")
                                                : tr("Choose a Password");
    }
    question_.error.clear();
    question_.isRated = false;
    question_.request.prompt.clear();
    question_.request.again.clear();
    if (question_.request.refuse.empty()) {
        question_.request.refuse = AuthorizationRequest{}.refuse;
    }
    return question;
}

std::string pinAnswer(const PinQuestion &question, const std::optional<std::string> &password) {
    const auto &request = question.request;
    if (!password) {
        return request.refuse.empty() ? done : left;
    }
    if (request.prompt.empty()) {
        return done;
    }
    std::string answer = request.again.empty() ? "" : "S PIN_REPEATED\n";
    std::string data;
    for (size_t index = 0; index < password->size(); ++index) {
        data += escaped((*password)[index], "%\r\n");
        if (data.size() >= longestData || index + 1 == password->size()) {
            answer += "D " + std::exchange(data, {}) + "\n";
        }
    }
    return answer + done;
}

PinController::PinController(
    PinQuestion question, std::shared_ptr<const morphglass::Image> picture, Handlers handlers
)
    : question_(std::move(question)), picture_(std::move(picture)), handlers_(std::move(handlers)) {}

void PinController::viewDidLoad() {
    ViewController::viewDidLoad();
    AuthorizationView::Handlers handlers{
        .answer = [this](const std::string &password) { end(password); }, .cancel = [this] { end({}); }
    };
    if (question_.isRated) {
        handlers.rate = handlers_.rate;
    }
    const auto &root = view();
    asking_ = AuthorizationView::create(picture_, root, question_.request, std::move(handlers));
    root->addSubview(asking_);
    addKeyCommand({.key = morphglass::Key::Escape, .modifiers = 0, .handler = [this] { asking_->cancel(); }});
    if (question_.request.prompt.empty()) {
        addKeyCommand({.key = morphglass::Key::Return, .modifiers = 0, .handler = [this] { end(""); }});
    }
}

void PinController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    // The compositor gives it the height of the screen a moment later.
    if (size.height < 100 || hasEnded_) {
        return;
    }
    const bool isNew = !asking_->isIn();
    asking_->enter(size);
    if (isNew && !question_.error.empty()) {
        asking_->refuse(question_.error);
    }
}

void PinController::end(std::optional<std::string> password) {
    if (std::exchange(hasEnded_, true)) {
        return;
    }
    asking_->leave([this, password = std::move(password)] { handlers_.answer(password); });
}

bool canAskForPins() {
    return LayerWindow::isAvailable();
}

int runPinentry() {
    // A password is not left in a file if this falls.
    constexpr rlimit none{0, 0};
    setrlimit(RLIMIT_CORE, &none);
    std::signal(SIGPIPE, SIG_IGN);
    Talk talk;
    talk.say("OK Dewmorph asks\n");
    PinDialogue dialogue;
    while (!dialogue.isOver()) {
        const auto line = talk.hear();
        if (!line) {
            break;
        }
        if (const auto answer = dialogue.hear(*line)) {
            talk.say(*answer);
            continue;
        }
        // One for each question. If it falls, gpg is still answered.
        const PinQuestion question = dialogue.takeQuestion();
        const pid_t self = getpid();
        const pid_t asking = fork();
        if (asking == 0) {
            // gpg ends this one, and not that, when it no longer waits.
            prctl(PR_SET_PDEATHSIG, SIGTERM);
            if (getppid() != self) {
                std::_Exit(EXIT_FAILURE);
            }
            alarm(question.seconds);
            std::string answer = askUser(talk, question);
            alarm(0);
            talk.say(answer);
            explicit_bzero(answer.data(), answer.size());
            std::_Exit(EXIT_SUCCESS);
        }
        int status = 0;
        while (asking > 0 && waitpid(asking, &status, 0) < 0 && errno == EINTR) {
        }
        if (asking < 0) {
            talk.say(failed);
        } else if (WIFSIGNALED(status)) {
            talk.say(WTERMSIG(status) == SIGALRM ? late : failed);
        } else if (WEXITSTATUS(status) != EXIT_SUCCESS) {
            talk.say(failed);
        }
    }
    return EXIT_SUCCESS;
}

} // namespace dewmorph

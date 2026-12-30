//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Activity/NetworkReader.h"
#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/inet_diag.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <linux/sock_diag.h>
#include <linux/tcp.h>
#include <netinet/in.h>
#include <spawn.h>
#include <sstream>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace dewmorph {
namespace {

// As the kernel numbers the states, which its header does not tell with those of the connection.
constexpr unsigned listening = 10;
constexpr const char *watcher = "/usr/bin/nethogs";
constexpr std::string_view reportStart = "\nRefreshing:\n";

bool isLocal(const inet_diag_msg &connection) {
    const auto *address = reinterpret_cast<const uint8_t *>(connection.id.idiag_dst);
    if (connection.idiag_family == AF_INET) {
        return address[0] == 127;
    }
    in6_addr wide{};
    std::memcpy(&wide, address, sizeof(wide));
    return IN6_IS_ADDR_LOOPBACK(&wide) || (IN6_IS_ADDR_V4MAPPED(&wide) && address[12] == 127);
}

void readFamily(int link, uint8_t family, bool hasLocal, std::map<uint64_t, Traffic> &all) {
    struct {
        nlmsghdr header;
        inet_diag_req_v2 request;
    } question{};

    question.header.nlmsg_len = sizeof(question);
    question.header.nlmsg_type = SOCK_DIAG_BY_FAMILY;
    question.header.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
    question.request.sdiag_family = family;
    question.request.sdiag_protocol = IPPROTO_TCP;
    question.request.idiag_ext = 1 << (INET_DIAG_INFO - 1);
    // Not those that only listen.
    question.request.idiag_states = ~(1U << listening);
    if (send(link, &question, sizeof(question), 0) < 0) {
        return;
    }
    alignas(nlmsghdr) std::array<char, 32768> answer{};
    for (;;) {
        const ssize_t length = recv(link, answer.data(), answer.size(), 0);
        if (length <= 0) {
            return;
        }
        auto left = static_cast<unsigned>(length);
        for (auto *message = reinterpret_cast<nlmsghdr *>(answer.data()); NLMSG_OK(message, left);
             message = NLMSG_NEXT(message, left)) {
            if (message->nlmsg_type == NLMSG_DONE || message->nlmsg_type == NLMSG_ERROR) {
                return;
            }
            if (message->nlmsg_len < NLMSG_LENGTH(sizeof(inet_diag_msg))) {
                continue;
            }
            const auto *connection = static_cast<const inet_diag_msg *>(NLMSG_DATA(message));
            if (connection->idiag_inode == 0 || (!hasLocal && isLocal(*connection))) {
                continue;
            }
            auto room = static_cast<unsigned>(message->nlmsg_len - NLMSG_LENGTH(sizeof(inet_diag_msg)));
            for (auto *part = reinterpret_cast<const rtattr *>(connection + 1); RTA_OK(part, room);
                 part = RTA_NEXT(part, room)) {
                if (part->rta_type == INET_DIAG_INFO) {
                    // An older kernel tells less.
                    tcp_info info{};
                    std::memcpy(&info, RTA_DATA(part), std::min<size_t>(RTA_PAYLOAD(part), sizeof(info)));
                    all[connection->idiag_inode] = {info.tcpi_bytes_received, info.tcpi_bytes_acked};
                }
            }
        }
    }
}

} // namespace

std::map<uint64_t, Traffic> readConnections(bool hasLocal) {
    std::map<uint64_t, Traffic> all;
    const int link = socket(AF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_SOCK_DIAG);
    if (link < 0) {
        return all;
    }
    const timeval patience{.tv_sec = 1, .tv_usec = 0};
    setsockopt(link, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
    readFamily(link, AF_INET, hasLocal, all);
    readFamily(link, AF_INET6, hasLocal, all);
    close(link);
    return all;
}

PacketWatcher::PacketWatcher() {
    // Without the permission it only complains.
    if (getxattr(watcher, "security.capability", nullptr, 0) <= 0) {
        return;
    }
    std::array<int, 2> ends{};
    if (pipe2(ends.data(), O_CLOEXEC) != 0) {
        return;
    }
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_addopen(&files, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&files, ends[1], STDOUT_FILENO);
    posix_spawn_file_actions_addopen(&files, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    // Of TCP and UDP, every two seconds. If this program goes without a word, it ends when it next writes.
    std::array<const char *, 6> words{watcher, "-t", "-C", "-d", "2", nullptr};
    const int problem =
        posix_spawn(&process_, watcher, &files, nullptr, const_cast<char *const *>(words.data()), environ);
    posix_spawn_file_actions_destroy(&files);
    close(ends[1]);
    if (problem != 0) {
        process_ = -1;
        close(ends[0]);
        return;
    }
    output_ = ends[0];
    fcntl(output_, F_SETFL, O_NONBLOCK);
}

PacketWatcher::~PacketWatcher() {
    stop();
}

void PacketWatcher::stop() {
    if (output_ >= 0) {
        close(output_);
        output_ = -1;
    }
    if (process_ > 0) {
        kill(process_, SIGKILL);
        waitpid(process_, nullptr, 0);
        process_ = -1;
    }
    programs_.clear();
}

const std::map<int, double> &PacketWatcher::read() {
    std::array<char, 8192> part{};
    while (output_ >= 0) {
        const ssize_t length = ::read(output_, part.data(), part.size());
        if (length > 0) {
            text_.append(part.data(), static_cast<size_t>(length));
        } else if (length < 0 && errno == EINTR) {
            continue;
        } else if (length < 0 && errno == EAGAIN) {
            break;
        } else {
            stop();
        }
    }
    take(text_, programs_);
    return programs_;
}

void PacketWatcher::take(std::string &text, std::map<int, double> &programs) {
    // One is whole once the next one begins.
    const size_t next = text.rfind(reportStart);
    if (next == std::string::npos || next == 0) {
        return;
    }
    const size_t start = text.rfind(reportStart, next - 1);
    if (start != std::string::npos) {
        programs.clear();
        std::istringstream lines(text.substr(start + reportStart.size(), next - start - reportStart.size()));
        // "/usr/bin/name --with words/1234/1000	0.5	12.25", in KB: sent, and received.
        for (std::string line; std::getline(lines, line);) {
            const size_t received = line.rfind('\t');
            const size_t sent = received ? line.rfind('\t', received - 1) : std::string::npos;
            const size_t user = sent == std::string::npos || !sent ? sent : line.rfind('/', sent - 1);
            const size_t id = user == std::string::npos || !user ? user : line.rfind('/', user - 1);
            if (received == std::string::npos || sent == std::string::npos || user == std::string::npos ||
                id == std::string::npos) {
                continue;
            }
            int process = 0;
            std::from_chars(line.data() + id + 1, line.data() + user, process);
            if (process > 0) {
                programs[process] += (std::strtod(line.c_str() + sent, nullptr) +
                                      std::strtod(line.c_str() + received, nullptr)) *
                                     1024;
            }
        }
    }
    text.erase(0, next);
}

} // namespace dewmorph

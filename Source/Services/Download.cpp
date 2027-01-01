//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Services/Download.h"
#include <curl/curl.h>
#include <memory>

namespace dewmorph {
namespace {

struct Received {
    std::vector<uint8_t> bytes;
    size_t most;
};

} // namespace

std::vector<uint8_t>
download(const std::string &address, const std::stop_token &stop, const DownloadOptions &options) {
    const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> transfer(curl_easy_init(), curl_easy_cleanup);
    if (!transfer) {
        return {};
    }
    Received received{.bytes = {}, .most = options.mostBytes};
    const auto set = [&](CURLoption option, auto value) { curl_easy_setopt(transfer.get(), option, value); };
    set(CURLOPT_URL, address.c_str());
    // The address is the word of others: it does not reach files or other services with it.
    const char *protocols = options.isSecure ? "https" : "https,http";
    set(CURLOPT_PROTOCOLS_STR, protocols);
    set(CURLOPT_REDIR_PROTOCOLS_STR, protocols);
    set(CURLOPT_USERAGENT, options.program);
    set(CURLOPT_FOLLOWLOCATION, 1L);
    set(CURLOPT_MAXREDIRS, 3L);
    set(CURLOPT_CONNECTTIMEOUT, 5L);
    set(CURLOPT_TIMEOUT, options.seconds);
    set(CURLOPT_FAILONERROR, 1L);
    set(CURLOPT_NOSIGNAL, 1L);
    set(CURLOPT_WRITEDATA, &received);
    set(
        CURLOPT_WRITEFUNCTION, +[](char *data, size_t, size_t count, void *to) -> size_t {
            auto &[bytes, most] = *static_cast<Received *>(to);
            if (bytes.size() + count > most) {
                return 0;
            }
            bytes.insert(bytes.end(), data, data + count);
            return count;
        }
    );
    set(CURLOPT_NOPROGRESS, 0L);
    set(CURLOPT_XFERINFODATA, &stop);
    set(
        CURLOPT_XFERINFOFUNCTION, +[](void *stop, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
            return static_cast<const std::stop_token *>(stop)->stop_requested();
        }
    );
    return curl_easy_perform(transfer.get()) == CURLE_OK ? std::move(received.bytes) : std::vector<uint8_t>();
}

} // namespace dewmorph

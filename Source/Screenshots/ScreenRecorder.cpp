//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/ScreenRecorder.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Screenshots/SoundTrack.h"
#include "Screenshots/ThumbnailView.h"
#include <algorithm>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <span>
#include <unistd.h>
#include <utility>
#include <vector>
#include <wayland-client-protocol.h>

namespace dewmorph {
namespace {
using Clock = std::chrono::steady_clock;

// As a Mac's.
constexpr int framesPerSecond = 60;
constexpr std::chrono::nanoseconds frameTime{1'000'000'000 / framesPerSecond};
constexpr std::chrono::milliseconds firstPatience{2000};
// The most that one gets without asking for it, in bytes.
constexpr int pipeSize = 1 << 20;

// What ffmpeg calls a format of wl_shm. Null for the others, which ScreenSource does not take.
const char *nameOf(uint32_t format) {
    switch (format) {
        case WL_SHM_FORMAT_ARGB8888:
        case WL_SHM_FORMAT_XRGB8888:
            return "bgr0";
        case WL_SHM_FORMAT_ABGR8888:
        case WL_SHM_FORMAT_XBGR8888:
            return "rgb0";
        case WL_SHM_FORMAT_ARGB2101010:
        case WL_SHM_FORMAT_XRGB2101010:
            return "x2rgb10le";
        case WL_SHM_FORMAT_ABGR2101010:
        case WL_SHM_FORMAT_XBGR2101010:
            return "x2bgr10le";
        case WL_SHM_FORMAT_RGB888:
            return "bgr24";
        case WL_SHM_FORMAT_BGR888:
            return "rgb24";
        default:
            return nullptr;
    }
}

// Whether whoever reads it is still there.
bool writeAll(int file, std::span<const std::byte> bytes) {
    while (!bytes.empty()) {
        const ssize_t count = write(file, bytes.data(), bytes.size());
        if (count < 0 && errno != EINTR) {
            return false;
        }
        bytes = bytes.subspan(static_cast<size_t>(std::max<ssize_t>(count, 0)));
    }
    return true;
}

struct Pipe {
    int output = -1;
    int input = -1;

    Pipe() {
        int ends[2];
        if (pipe2(ends, O_CLOEXEC) == 0) {
            output = ends[0];
            input = ends[1];
            fcntl(input, F_SETPIPE_SZ, pipeSize);
        }
    }

    ~Pipe() {
        for (const int end : {output, input}) {
            if (end >= 0) {
                close(end);
            }
        }
    }

    Pipe(const Pipe &) = delete;

    Pipe &operator=(const Pipe &) = delete;

    // To give it to someone who closes it.
    static int take(int &end) {
        return std::exchange(end, -1);
    }
};

// All the pictures of a video are of one size, and a window that changes has black where it is smaller.
class Canvas final {
    public:
    explicit Canvas(const ScreenSource::Picture &first)
        : format_(first.format), stride_(size_t(first.width) * first.bytesPerPixel), height_(first.height),
          bytes_(stride_ * height_) {
        draw(first);
    }

    void draw(const ScreenSource::Picture &picture) {
        if (picture.format != format_) {
            return;
        }
        const size_t length = std::min(stride_, size_t(picture.width) * picture.bytesPerPixel);
        const size_t rows = std::min<size_t>(height_, picture.height);
        for (size_t y = 0; y < height_; ++y) {
            uint8_t *to = bytes_.data() + y * stride_;
            const size_t kept = y < rows ? length : 0;
            if (kept > 0) {
                std::memcpy(to, picture.firstRow + picture.stride * static_cast<ptrdiff_t>(y), kept);
            }
            std::memset(to + kept, 0, stride_ - kept);
        }
    }

    bool write(int file) const {
        return writeAll(file, std::as_bytes(std::span(bytes_)));
    }

    private:
    uint32_t format_;
    size_t stride_;
    size_t height_;
    std::vector<uint8_t> bytes_;
};

// Null when it does not start. It takes the ends that `launcher` has.
GSubprocess *start(GSubprocessLauncher *launcher, const std::vector<std::string> &arguments) {
    std::vector<const char *> words;
    for (const std::string &each : arguments) {
        words.push_back(each.c_str());
    }
    words.push_back(nullptr);
    g_autoptr(GError) error = nullptr;
    GSubprocess *program = g_subprocess_launcher_spawnv(launcher, words.data(), &error);
    if (!program) {
        std::fprintf(stderr, "Dewmorph: %s\n", error->message);
    }
    return program;
}

// ffmpeg, which writes what a microphone hears to `output`. It is not the one that writes the video, because
// an input that stops, as a microphone that is unplugged, stops all the others of the same ffmpeg.
GSubprocess *startMicrophone(const std::string &microphone, int output) {
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
    g_subprocess_launcher_take_stdout_fd(launcher, output);
    return start(
        launcher,
        {"ffmpeg",
         "-hide_banner",
         "-loglevel",
         "error",
         "-nostdin",
         "-f",
         "pulse",
         "-name",
         "Dewmorph",
         // In bytes: a fiftieth of a second. It would come in parts of two.
         "-fragment_size",
         "3840",
         "-i",
         microphone,
         "-ac",
         "2",
         "-ar",
         std::to_string(SoundTrack::rate),
         "-f",
         "s16le",
         "pipe:1"}
    );
}

// The sound of the video that begins at `start`, until it is told to stop. It needs a thread of its own: the
// encoder waits for whichever of the pictures and the sound is late.
void writeSound(const std::stop_token &stops, int microphone, int encoder, Clock::time_point start) {
    using Samples = std::chrono::duration<int64_t, std::ratio<1, SoundTrack::rate>>;
    const auto length = [start] {
        return static_cast<size_t>(std::chrono::duration_cast<Samples>(Clock::now() - start).count());
    };
    SoundTrack track;
    // All that waits is read at once, or what is old would seem new.
    std::vector<uint32_t> heard(pipeSize / sizeof(uint32_t));
    auto *bytes = reinterpret_cast<char *>(heard.data());
    size_t count = 0;
    while (!stops.stop_requested()) {
        pollfd ready{microphone, POLLIN, 0};
        if (poll(&ready, 1, 10) > 0) {
            const ssize_t more = read(microphone, bytes + count, pipeSize - count);
            if (more <= 0) {
                std::fprintf(stderr, "Dewmorph: the microphone has ended, and the video goes on\n");
                // Which poll() does not look at.
                microphone = -1;
            }
            count += static_cast<size_t>(std::max<ssize_t>(more, 0));
        }
        const size_t whole = count / sizeof(uint32_t);
        const auto samples = track.next(length(), std::span(heard).first(whole));
        if (!writeAll(encoder, std::as_bytes(std::span(samples)))) {
            return;
        }
        count %= sizeof(uint32_t);
        std::memmove(bytes, bytes + whole * sizeof(uint32_t), count);
    }
    const auto silence = track.end(length());
    writeAll(encoder, std::as_bytes(std::span(silence)));
}

// ffmpeg, which reads the pictures and the sound from the ends that are given to it and writes the video.
// There is no sound without an end for it. Null when it does not start.
// shortcut: the processor writes the video; use the graphics card, with h264_vaapi or h264_nvenc, if it is
// too much for a larger screen.
GSubprocess *startEncoder(
    const ScreenSource::Picture &picture, const std::filesystem::path &file, int pictures, int sound
) {
    const std::string size = std::to_string(picture.width) + "x" + std::to_string(picture.height);
    const std::string rate = std::to_string(framesPerSecond);
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_SILENCE);
    g_subprocess_launcher_take_stdin_fd(launcher, pictures);
    std::vector<std::string> arguments{
        "ffmpeg",
        "-hide_banner",
        "-loglevel",
        "error",
        "-y",
        "-f",
        "rawvideo",
        "-pixel_format",
        nameOf(picture.format),
        "-video_size",
        size,
        "-framerate",
        rate,
        // Each picture has the time when it is read.
        "-use_wallclock_as_timestamps",
        "1",
        "-i",
        "pipe:0"
    };
    const auto add = [&](std::initializer_list<std::string> more) {
        arguments.insert(arguments.end(), more);
    };
    if (sound >= 0) {
        g_subprocess_launcher_take_fd(launcher, sound, 3);
        add({"-f", "s16le", "-ar", std::to_string(SoundTrack::rate), "-ac", "2", "-i", "pipe:3"});
        add({"-c:a", "aac", "-b:a", "192k"});
    }
    // Colors as other programs expect them, and sides of an even number of pixels, that H.264 needs.
    add(
        {"-vf",
         "crop=trunc(iw/2)*2:trunc(ih/2)*2:0:0,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
         "-colorspace",
         "bt709",
         "-color_primaries",
         "bt709",
         "-color_trc",
         "bt709",
         "-color_range",
         "tv",
         "-fps_mode",
         "cfr",
         "-r",
         rate,
         "-c:v",
         "libx264",
         "-preset",
         "superfast",
         // Without it a large screen takes more than a gigabyte of memory.
         "-tune",
         "zerolatency",
         "-crf",
         "20",
         "-movflags",
         "+faststart",
         "-f",
         "mov",
         file.string()}
    );
    return start(launcher, arguments);
}

} // namespace

bool ScreenRecorder::isAvailable() {
    g_autofree char *program = g_find_program_in_path("ffmpeg");
    return program != nullptr;
}

ScreenRecorder::ScreenRecorder(
    SDL_Window *window,
    PictureSubject subject,
    std::filesystem::path folder,
    std::string microphone,
    ScreenshotService::Handler ended
)
    : source_(window, std::move(subject)),
      thread_([this,
               folder = folder.empty() ? screenshotFolder() : std::move(folder),
               microphone = std::move(microphone),
               ended = std::move(ended)](const std::stop_token &stops) {
          const auto file = screenshotFile(folder, screenshotTime(), tr("Screen Recording"), ".mov");
          std::error_code error;
          std::filesystem::create_directories(folder, error);
          // A file that is being written is not a video yet.
          const auto unfinished = folder / ("." + file.filename().string());
          auto thumbnail = record(stops, microphone, unfinished);
          if (thumbnail) {
              std::filesystem::rename(unfinished, file, error);
          }
          if (!thumbnail || error) {
              std::fprintf(stderr, "Dewmorph: the video is not kept in %s\n", folder.c_str());
              std::filesystem::remove(unfinished, error);
              thumbnail = nullptr;
          }
          performOnMainThread([ended, file, thumbnail] { ended(file, thumbnail); });
      }) {}

std::shared_ptr<const morphglass::Image> ScreenRecorder::record(
    const std::stop_token &stops, const std::string &microphone, const std::filesystem::path &file
) {
    using Answer = ScreenSource::Answer;
    if (source_.take(firstPatience) != Answer::Taken) {
        std::fprintf(stderr, "Dewmorph: the compositor gives no picture to record\n");
        return nullptr;
    }
    const auto thumbnail = shrunk(source_.image(), ThumbnailView::longestSide);
    Canvas canvas(source_.picture());
    // Writing to an encoder that has ended says so, and does not end the shell.
    sigset_t broken;
    sigemptyset(&broken);
    sigaddset(&broken, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &broken, nullptr);
    // Before the encoder, because it takes longer to begin.
    Pipe heard, pictures, sound;
    g_autoptr(GSubprocess) listener =
        microphone.empty() ? nullptr : startMicrophone(microphone, Pipe::take(heard.input));
    g_autoptr(GSubprocess) encoder = startEncoder(
        source_.picture(), file, Pipe::take(pictures.output), listener ? Pipe::take(sound.output) : -1
    );
    std::jthread soundThread;
    bool isRead = encoder != nullptr;
    auto next = Clock::now();
    while (isRead) {
        isRead = canvas.write(pictures.input);
        if (listener && !soundThread.joinable()) {
            soundThread = std::jthread(writeSound, heard.output, sound.input, Clock::now());
        }
        // One that is slow gets fewer pictures, and not later ones.
        next = std::max(next + frameTime, Clock::now());
        if (stops.stop_requested()) {
            break;
        }
        const auto left = std::chrono::ceil<std::chrono::milliseconds>(next - Clock::now());
        const Answer answer = source_.take(std::max(left, std::chrono::milliseconds(1)));
        if (answer == Answer::Taken) {
            canvas.draw(source_.picture());
        } else if (answer == Answer::Gone) {
            break;
        }
        std::this_thread::sleep_until(next);
    }
    close(Pipe::take(pictures.input));
    if (soundThread.joinable()) {
        soundThread.request_stop();
        soundThread.join();
    }
    close(Pipe::take(sound.input));
    if (listener) {
        // One that waits for its microphone does not hear anything else.
        g_subprocess_force_exit(listener);
    }
    g_autoptr(GError) error = nullptr;
    if (!encoder || !g_subprocess_wait_check(encoder, nullptr, &error)) {
        std::fprintf(stderr, "Dewmorph: ffmpeg: %s\n", error ? error->message : "it does not start");
        return nullptr;
    }
    return thumbnail;
}

} // namespace dewmorph

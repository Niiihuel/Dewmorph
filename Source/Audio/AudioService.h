//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Audio/SoundLevels.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dewmorph {

// The output, or an application that sounds.
struct AudioStream {
    // Its nodes in PipeWire. An application has one for each sound it plays.
    std::vector<uint32_t> nodes;
    std::string name;
    // What its icon may be called, the likeliest first.
    std::vector<std::string> iconNames;
    // As it is heard, from 0 to 1. Other mixers may go over it.
    double volume = 0;
    bool muted = false;

    bool operator==(const AudioStream &) const = default;
};

// As it is heard, from 0 to 1.
double heardVolume(const std::optional<AudioStream> &stream);

// Where the sound can go.
struct AudioOutput {
    uint32_t node = 0;
    std::string name{};
    // Of the icon naming specification, such as `audio-headphones`.
    std::string iconName{};
    bool isDefault = false;
    // Of a Bluetooth one, as BlueZ writes it.
    std::string address{};

    bool operator==(const AudioOutput &) const = default;
};

// The address in the name of a Bluetooth output, such as `bluez_output.38_18_4C_00_00_00.1`. Empty in others.
std::string bluetoothAddress(const std::string &node);

// What can be heard: a microphone, and not what sounds in an output.
struct AudioInput {
    // Its name in PipeWire, which is the same the next time.
    std::string node{};
    std::string name{};
    bool isDefault = false;

    bool operator==(const AudioInput &) const = default;
};

// One of the sounds that programs play, or hear.
struct AudioPlayback {
    uint32_t node = 0;
    // Greater in those that began later.
    uint64_t order = 0;
    // The program, and those that started it.
    std::vector<uint32_t> processes{};
    std::vector<std::string> names{};
    // As the menus have it.
    std::string program{};
    // What it is of, such as that of a tab, and what for, such as `Music`. Many do not say it.
    std::string title{};
    std::string role{};
    bool isRunning = false;

    bool operator==(const AudioPlayback &) const = default;
};

struct AudioState {
    // None while PipeWire is away.
    std::optional<AudioStream> output;
    // The microphone that programs hear unless they are told of another.
    std::optional<AudioStream> input{};
    std::vector<AudioStream> applications;
    std::vector<AudioOutput> outputs{};
    // The names of the programs that hear a microphone, and of those that see a camera through PipeWire. What
    // only hears an output, as a visualizer, is not one.
    std::vector<std::string> listeners{};
    std::vector<std::string> watchers{};
    std::vector<AudioInput> inputs{};
    std::vector<AudioPlayback> playbacks{};
    // Of those that hear a microphone now.
    std::vector<AudioPlayback> captures{};

    bool operator==(const AudioState &) const = default;
};

// The volume of the default output and of each application, through WirePlumber's mixer as `wpctl` does it,
// and who uses what comes in.
// It works on a thread of its own, and comes back when PipeWire does.
class AudioService final {
    public:
    // Called on the main thread, whoever makes the change.
    using Handler = std::function<void(const AudioState &)>;

    explicit AudioService(Handler changed);

    ~AudioService();

    AudioService(const AudioService &) = delete;

    AudioService &operator=(const AudioService &) = delete;

    // It also stops being muted.
    void setVolume(std::vector<uint32_t> nodes, double volume);

    void setMuted(std::vector<uint32_t> nodes, bool isMuted);

    // For everything that sounds, and from now on.
    void setOutput(uint32_t node);

    // For what hears a microphone and is not told of another, by its name in PipeWire.
    void setInput(std::string node);

    // Hears only what this sound of a program has, or nothing. The program does not notice.
    void listen(std::optional<uint32_t> node);

    // Of what it hears now, from any thread. Zero without a sound.
    SoundLevels::Levels levels() const;

    private:
    class Connection;

    std::unique_ptr<Connection> connection_;
};

} // namespace dewmorph

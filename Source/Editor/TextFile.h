//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace dewmorph {

// How a text was written in its file, for it to be written again in the same way.
struct TextForm {
    enum class Encoding : uint8_t { UTF8, UTF8Marked, UTF16Little, UTF16Big, Western };

    Encoding encoding = Encoding::UTF8;
    // Each line ends as those of Windows.
    bool hasReturns = false;

    bool operator==(const TextForm &) const = default;
};

struct OpenedText {
    // In UTF-8, with lines that end as here.
    std::string text;
    TextForm form;
    // Of the file, to know whether someone else changed it.
    std::string version;
    bool isLocked = false;
    // Why it was not opened, or empty.
    std::string problem;
    bool isMissing = false;
};

OpenedText openText(const std::filesystem::path &file);

struct SavedText {
    std::string version;
    std::string problem;
    // It is not the one that was opened: nothing was written.
    bool isChanged = false;
};

// Whole, or not at all. The form is another one afterwards if the text no longer fits in the one it had.
// Without a version, whatever there is there goes.
SavedText saveText(
    const std::filesystem::path &file, const std::string &text, TextForm &form, const std::string &version
);

// What is written without a file yet, or could not be, for it not to be lost with the program: the next one
// that begins without a file takes it.
class Draft final {
    public:
    explicit Draft(std::filesystem::path folder) : folder_(std::move(folder)) {}

    ~Draft();

    Draft(const Draft &) = delete;

    Draft &operator=(const Draft &) = delete;

    // That of a program that is no longer there, or nothing.
    std::optional<std::string> take();

    // False when it could not be.
    bool write(const std::string &text);

    void remove();

    private:
    bool open(const std::filesystem::path &file, bool isNew);

    const std::filesystem::path folder_;
    std::filesystem::path file_;
    int descriptor_ = -1;
};

} // namespace dewmorph

//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Calculator/PastCalculations.h"
#include "Language/Language.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include <charconv>
#include <ctime>
#include <fstream>

namespace dewmorph {
namespace {

constexpr size_t mostPast = 200;

} // namespace

std::vector<PastCalculation> readPast(const std::filesystem::path &file) {
    std::vector<PastCalculation> past;
    std::ifstream lines(file);
    for (std::string line; past.size() < mostPast && std::getline(lines, line);) {
        const size_t keys = line.find('\t');
        const size_t result = line.find('\t', keys + 1);
        PastCalculation each;
        if (keys == std::string::npos || keys == 0 || result == std::string::npos ||
            std::from_chars(line.data(), line.data() + keys, each.time).ptr != line.data() + keys) {
            continue;
        }
        each.record = {line.substr(keys + 1, result - keys - 1), line.substr(result + 1)};
        past.push_back(std::move(each));
    }
    return past;
}

void writePast(const std::filesystem::path &file, const std::vector<PastCalculation> &past) {
    std::error_code problem;
    std::filesystem::create_directories(file.parent_path(), problem);
    // Whole, or as it was.
    const std::filesystem::path made = file.string() + ".new";
    std::ofstream lines(made);
    for (size_t index = 0; index < std::min(past.size(), mostPast); ++index) {
        lines << past[index].time << '\t' << past[index].record.keys << '\t' << past[index].record.result
              << '\n';
    }
    lines.close();
    if (lines) {
        std::filesystem::rename(made, file, problem);
    }
}

std::string dayText(int64_t time, int64_t now) {
    const auto dayOf = [](int64_t seconds, int daysBefore = 0) {
        const std::time_t at = seconds;
        std::tm day{};
        localtime_r(&at, &day);
        day.tm_mday -= daysBefore;
        // At noon, for the hour that some days have not.
        day.tm_hour = 12;
        day.tm_isdst = -1;
        std::mktime(&day);
        return day;
    };
    const auto isSame = [](const std::tm &one, const std::tm &other) {
        return one.tm_yday == other.tm_yday && one.tm_year == other.tm_year;
    };
    const std::tm day = dayOf(time);
    if (isSame(day, dayOf(now))) {
        return tr("Today");
    }
    if (isSame(day, dayOf(now, 1))) {
        return tr("Yesterday");
    }
    const std::string month = morphglass::CalendarLocale::current().months.at(day.tm_mon);
    const std::string number = std::to_string(day.tm_mday);
    return day.tm_year == dayOf(now).tm_year
               ? tr("%1 %2", {month, number})
               : tr("%1 %2, %3", {month, number, std::to_string(1900 + day.tm_year)});
}

} // namespace dewmorph

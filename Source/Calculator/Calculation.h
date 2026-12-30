//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dewmorph {

// A part of what is shown, which may be raised, as a power, or lowered, as the base of a logarithm.
struct FormulaPiece {
    std::string text;
    int level = 0;
    // Not written yet, as the parentheses that are still to be closed.
    bool isDim = false;
    bool isItalic = false;

    bool operator==(const FormulaPiece &) const = default;
};

using Formula = std::vector<FormulaPiece>;

// Its words alone, one after another.
std::string textOf(const Formula &formula);

struct NumberLook {
    bool hasGroups = true;
    // After the point. Without a number, as many as there are.
    std::optional<int> places{};
};

// With a true minus sign, or "Undefined".
std::string numberText(std::optional<long double> value, const NumberLook &look = {});

// What a calculator does with each of its keys, by their names, in the order that they are pressed. The usual
// order of operations is followed. What is written is kept as it is written until the equal sign.
class Calculation final {
    public:
    struct Token {
        enum class Kind : uint8_t { Number, Constant, Operator, Function, Open, Close, Postfix };

        Kind kind;
        // A number as it is read, which has a point, or the name of the key.
        std::string text;

        bool operator==(const Token &) const = default;
    };

    using Tokens = std::vector<Token>;

    // One that ended, to be brought back.
    struct Record {
        std::string keys;
        std::string result;

        bool operator==(const Record &) const = default;
    };

    // Nothing happens with a key that makes no sense there.
    void press(std::string_view key);

    // The same with what someone wrote, as "2 * (3 + 4)". False when it is not a calculation, and then only a
    // part of it was taken.
    bool type(std::string_view text);

    // Whole numbers of 64 bits, with a sign when the base is 10. What there was goes on as one.
    void setProgrammer(bool isProgrammer);

    bool isProgrammer() const {
        return isProgrammer_;
    }

    void setBase(int base) {
        base_ = base;
    }

    int base() const {
        return base_;
    }

    void setRadians(bool isRadians) {
        isRadians_ = isRadians;
    }

    bool isRadians() const {
        return isRadians_;
    }

    void setLook(NumberLook look) {
        look_ = look;
    }

    const NumberLook &look() const {
        return look_;
    }

    // Of all that is written until now, or nothing when it has none.
    std::optional<long double> value() const;

    // Of which there are 64.
    uint64_t bits() const;

    void flipBit(int bit);

    // Another number, as if it had been written.
    void setValue(long double value);

    // What is written, or what came of it.
    Formula shown() const;

    // What it came of.
    Formula above() const;

    // For another program, without groups.
    std::string plainResult() const;

    // Whether the key that clears takes all of it, and not only the last number.
    bool clearsAll() const;

    bool hasMemory() const {
        return memory_ != 0;
    }

    // The one that ended with the last key, once.
    std::optional<Record> takeRecord() {
        return std::exchange(record_, std::nullopt);
    }

    // As it was before its equal sign.
    void restore(const Record &record);

    Formula formulaOf(const Record &record) const;

    // To be written somewhere else: "sqrt(9)+2".
    static std::string plainExpression(const Record &record);

    static std::string plainResult(const Record &record);

    private:
    struct Done {
        Tokens tokens;
        std::optional<long double> value;
    };

    bool endsWithOperand() const;

    // Where the last operand begins, with what is applied to it.
    size_t lastOperand() const;

    void startFromResult();

    // Before something that is an operand by itself: a product when there is another one before.
    void beginOperand();

    void addDigit(int digit);

    void addNumber(long double value);

    void wrap(const Tokens &before);

    void erase();

    void clear(bool isAll);

    void toggleSign();

    void finish();

    void change(std::string_view key);

    std::optional<long double> evaluate(const Tokens &tokens) const;

    std::string shownNumber(const std::string &text) const;

    Formula formulaOf(const Tokens &tokens) const;

    Tokens tokens_;
    std::optional<Done> done_;
    // The last operation and its number, which the equal sign does again.
    Tokens repeated_;
    std::optional<Record> record_;
    long double memory_ = 0;
    NumberLook look_;
    int base_ = 10;
    bool isRadians_ = false;
    bool isProgrammer_ = false;
};

// Of a text that is a calculation, and not only a number or a word: "12*4" is "48".
std::optional<std::string> calculated(std::string_view text);

} // namespace dewmorph

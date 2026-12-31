//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Calculator/Calculation.h"
#include "Language/Language.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <numbers>
#include <random>

namespace dewmorph {
namespace {

using Token = Calculation::Token;
using Tokens = Calculation::Tokens;
using Kind = Token::Kind;

constexpr long double pi = std::numbers::pi_v<long double>;
// That a number is shown with. One more, and what the machine rounds would be seen.
constexpr int mostDigits = 16;
constexpr long double largest = 1e16L;
constexpr long double smallest = 1e-9L;

// What a key writes: how it is seen, and how it is written elsewhere.
struct Word {
    const char *name;
    Kind kind;
    // Of an operator: the larger one goes first.
    int order;
    std::vector<FormulaPiece> look;
    const char *plain;
};

const std::vector<Word> &words() {
    static const std::vector<Word> all{
        {"or", Kind::Operator, 1, {{" OR "}}, " or "},
        {"nor", Kind::Operator, 1, {{" NOR "}}, " nor "},
        {"xor", Kind::Operator, 1, {{" XOR "}}, " xor "},
        {"and", Kind::Operator, 2, {{" AND "}}, " and "},
        {"shl", Kind::Operator, 3, {{" << "}}, " << "},
        {"shr", Kind::Operator, 3, {{" >> "}}, " >> "},
        {"+", Kind::Operator, 4, {{"+"}}, "+"},
        {"-", Kind::Operator, 4, {{"−"}}, "-"},
        {"*", Kind::Operator, 5, {{"×"}}, "*"},
        {"/", Kind::Operator, 5, {{"÷"}}, "/"},
        {"mod", Kind::Operator, 5, {{" mod "}}, " mod "},
        // The base of it comes after, as in the key.
        {"logy", Kind::Operator, 6, {{" log"}, {"y", -1}, {" "}}, " logy "},
        {"ypow", Kind::Operator, 6, {{" y"}, {"x", 1}, {" "}}, " ypow "},
        {"^", Kind::Operator, 6, {}, "^"},
        {"sin", Kind::Function, 0, {{"sin"}}, "sin"},
        {"cos", Kind::Function, 0, {{"cos"}}, "cos"},
        {"tan", Kind::Function, 0, {{"tan"}}, "tan"},
        {"asin", Kind::Function, 0, {{"sin"}, {"−1", 1}}, "asin"},
        {"acos", Kind::Function, 0, {{"cos"}, {"−1", 1}}, "acos"},
        {"atan", Kind::Function, 0, {{"tan"}, {"−1", 1}}, "atan"},
        {"sinh", Kind::Function, 0, {{"sinh"}}, "sinh"},
        {"cosh", Kind::Function, 0, {{"cosh"}}, "cosh"},
        {"tanh", Kind::Function, 0, {{"tanh"}}, "tanh"},
        {"asinh", Kind::Function, 0, {{"sinh"}, {"−1", 1}}, "asinh"},
        {"acosh", Kind::Function, 0, {{"cosh"}, {"−1", 1}}, "acosh"},
        {"atanh", Kind::Function, 0, {{"tanh"}, {"−1", 1}}, "atanh"},
        {"ln", Kind::Function, 0, {{"ln"}}, "ln"},
        {"log10", Kind::Function, 0, {{"log"}, {"10", -1}}, "log"},
        {"log2", Kind::Function, 0, {{"log"}, {"2", -1}}, "log2"},
        {"sqrt", Kind::Function, 0, {{"√"}}, "sqrt"},
        {"cbrt", Kind::Function, 0, {{"3", 1}, {"√"}}, "cbrt"},
        {"negative", Kind::Function, 0, {{"−"}}, "-"},
        {"(", Kind::Open, 0, {{"("}}, "("},
        {")", Kind::Close, 0, {{")"}}, ")"},
        {"pi", Kind::Constant, 0, {{"π"}}, "pi"},
        {"e", Kind::Constant, 0, {{.text = "e", .isItalic = true}}, "e"},
        {"!", Kind::Postfix, 0, {{"!"}}, "!"},
        {"%", Kind::Postfix, 0, {{"%"}}, "%"},
        {"sq", Kind::Postfix, 0, {{"2", 1}}, "^2"},
        {"cube", Kind::Postfix, 0, {{"3", 1}}, "^3"},
        {"inv", Kind::Postfix, 0, {{"−1", 1}}, "^-1"}
    };
    return all;
}

const Word *findWord(std::string_view name) {
    const auto found =
        std::ranges::find(words(), name, [](const Word &word) { return std::string_view(word.name); });
    return found == words().end() ? nullptr : &*found;
}

// Of a name, or of a number.
Token tokenOf(std::string_view text) {
    const Word *word = findWord(text);
    return {word ? word->kind : Kind::Number, std::string(text)};
}

// Whatever language the user has. "1." and "1e" are numbers too, while they are written.
long double read(const std::string &text) {
    long double value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc::result_out_of_range ? HUGE_VALL : value;
}

// All of it, for nothing to be lost as it goes on.
std::string write(long double value) {
    std::array<char, 64> text{};
    const auto end = std::to_chars(text.data(), text.data() + text.size(), value).ptr;
    return {text.data(), end};
}

int64_t whole(long double value) {
    // Those between the largest one with a sign and without it have the same bits as a negative one.
    return value >= 9223372036854775808.0L ? static_cast<int64_t>(static_cast<uint64_t>(value))
                                           : static_cast<int64_t>(value);
}

// "1234.5" is "1,234.5".
std::string grouped(const std::string &text) {
    const size_t begin = text.starts_with('-') ? 1 : 0;
    size_t end = begin;
    while (end < text.size() && std::isdigit(static_cast<unsigned char>(text[end]))) {
        ++end;
    }
    std::string made = text;
    for (size_t at = end; at > begin + 3; at -= 3) {
        made.insert(at - 3, ",");
    }
    return made;
}

std::string withMinus(std::string text) {
    for (size_t at = 0; (at = text.find('-', at)) != std::string::npos;) {
        text.replace(at, 1, "−");
    }
    return text;
}

// What a value looks like, with a plain minus sign.
std::string plainNumber(long double value, const NumberLook &look) {
    const long double size = std::fabs(value);
    if (size == 0) {
        return "0";
    }
    std::array<char, 80> text{};
    if (size >= largest || (size < smallest && !look.places)) {
        const auto end = std::to_chars(
            text.data(), text.data() + text.size(), value, std::chars_format::scientific, mostDigits - 1
        );
        std::string all(text.data(), end.ptr);
        const size_t mark = all.find('e');
        std::string digits = all.substr(0, mark);
        digits.erase(digits.find_last_not_of('0') + 1);
        if (digits.ends_with('.')) {
            digits.pop_back();
        }
        return digits + "e" + std::to_string(std::stoi(all.substr(mark + 1)));
    }
    const int before = static_cast<int>(std::floor(std::log10(size))) + 1;
    const int places = std::clamp(mostDigits - before, 0, 26);
    const auto end = std::to_chars(
        text.data(),
        text.data() + text.size(),
        value,
        std::chars_format::fixed,
        look.places ? std::min(places, *look.places) : places
    );
    std::string all(text.data(), end.ptr);
    if (all.find('.') != std::string::npos) {
        all.erase(all.find_last_not_of('0') + 1);
        if (all.ends_with('.')) {
            all.pop_back();
        }
    }
    all = all == "-0" ? "0" : all;
    return look.hasGroups ? grouped(all) : all;
}

// MARK: Values

long double factorial(long double value) {
    if (value < 0 && value == std::floor(value)) {
        return NAN;
    }
    if (value != std::floor(value)) {
        return std::tgamma(value + 1);
    }
    // Past it there is no number that large.
    if (value > 1754) {
        return HUGE_VALL;
    }
    long double product = 1;
    for (long double each = 2; each <= value; ++each) {
        product *= each;
    }
    return product;
}

long double power(long double base, long double exponent) {
    // The third root of a negative number is one, although a third is never written whole.
    if (base < 0 && exponent != 0 && exponent != std::floor(exponent)) {
        const long double root = std::round(1 / exponent);
        if (std::fabs(1 / exponent - root) < 1e-12L && std::fmod(root, 2.0L) != 0) {
            return -std::pow(-base, exponent);
        }
    }
    return std::pow(base, exponent);
}

struct RealNumbers {
    using Number = long double;

    bool isRadians;

    static Number number(const std::string &text) {
        return read(text);
    }

    static Number constant(const std::string &name) {
        return name == "pi" ? pi : std::numbers::e_v<long double>;
    }

    static Number apply(const std::string &name, Number left, Number right) {
        switch (name[0]) {
            case '+':
                return left + right;
            case '-':
                return left - right;
            case '*':
                return left * right;
            case '/':
                return left / right;
            case '^':
                return power(left, right);
            case 'y':
                return power(right, left);
            case 'l':
                return std::log(left) / std::log(right);
            default:
                return name == "mod" ? std::fmod(left, right) : NAN;
        }
    }

    // In degrees those that everyone knows are exact.
    Number turn(const std::string &name, Number value) const {
        if (isRadians) {
            const Number made = name == "sin"   ? std::sin(value)
                                : name == "cos" ? std::cos(value)
                                                : std::tan(value);
            // What is left of a number that is not whole, as pi.
            return std::fabs(made) < 1e-18L * std::max(1.0L, std::fabs(value)) ? 0
                   : std::fabs(made) > 1e18L                                   ? NAN
                                                                               : made;
        }
        const Number angle = std::fmod(value, 360.0L);
        const Number quarter = angle / 90;
        if (quarter == std::floor(quarter)) {
            const int at = (static_cast<int>(quarter) + 4) % 4;
            constexpr std::array<int, 4> sines{0, 1, 0, -1};
            const int sine = sines[static_cast<size_t>(at)];
            const int cosine = sines[static_cast<size_t>((at + 1) % 4)];
            return name == "sin" ? sine : name == "cos" ? cosine : cosine ? 0 : NAN;
        }
        const Number radians = angle * pi / 180;
        return name == "sin" ? std::sin(radians) : name == "cos" ? std::cos(radians) : std::tan(radians);
    }

    Number call(const std::string &name, Number value) const {
        if (name == "sin" || name == "cos" || name == "tan") {
            return turn(name, value);
        }
        if (name == "asin" || name == "acos" || name == "atan") {
            const Number angle = name == "asin"   ? std::asin(value)
                                 : name == "acos" ? std::acos(value)
                                                  : std::atan(value);
            return isRadians ? angle : angle * 180 / pi;
        }
        return name == "sinh"       ? std::sinh(value)
               : name == "cosh"     ? std::cosh(value)
               : name == "tanh"     ? std::tanh(value)
               : name == "asinh"    ? std::asinh(value)
               : name == "acosh"    ? std::acosh(value)
               : name == "atanh"    ? std::atanh(value)
               : name == "ln"       ? std::log(value)
               : name == "log10"    ? std::log10(value)
               : name == "log2"     ? std::log2(value)
               : name == "sqrt"     ? std::sqrt(value)
               : name == "cbrt"     ? std::cbrt(value)
               : name == "negative" ? -value
                                    : NAN;
    }

    static Number after(const std::string &name, Number value) {
        return name == "!"      ? factorial(value)
               : name == "%"    ? value / 100
               : name == "sq"   ? value * value
               : name == "cube" ? value * value * value
                                : 1 / value;
    }

    static bool isNumber(Number value) {
        return std::isfinite(value);
    }
};

// Of 64 bits. What does not fit goes around, as in a processor.
struct WholeNumbers {
    using Number = uint64_t;

    mutable bool isUndefined = false;

    static Number number(const std::string &text) {
        return static_cast<Number>(whole(read(text)));
    }

    static Number constant(const std::string &) {
        return 0;
    }

    Number apply(const std::string &name, Number left, Number right) const {
        const auto first = static_cast<int64_t>(left);
        const auto second = static_cast<int64_t>(right);
        if (name == "/" || name == "mod") {
            isUndefined = isUndefined || right == 0;
            // The only one that does not fit, for which the processor would stop the program.
            if (right == 0 || second == -1) {
                return name == "/" ? -left : 0;
            }
            return static_cast<Number>(name == "/" ? first / second : first % second);
        }
        return name == "+"     ? left + right
               : name == "-"   ? left - right
               : name == "*"   ? left * right
               : name == "and" ? left & right
               : name == "or"  ? left | right
               : name == "xor" ? left ^ right
               : name == "nor" ? ~(left | right)
               : name == "shl" ? (right > 63 ? 0 : left << right)
               : name == "shr" ? (right > 63 ? 0 : left >> right)
                               : 0;
    }

    static Number call(const std::string &, Number value) {
        return -value;
    }

    static Number after(const std::string &, Number value) {
        return value;
    }

    bool isNumber(Number) const {
        return !isUndefined;
    }
};

template <class Numbers> class Evaluation final {
    public:
    using Number = Numbers::Number;

    Evaluation(const Tokens &tokens, Numbers numbers) : tokens_(tokens), numbers_(numbers) {}

    std::optional<Number> run() {
        const Number value = expression(0).value;
        return isBroken_ || at_ < tokens_.size() || !numbers_.isNumber(value) ? std::nullopt
                                                                              : std::optional(value);
    }

    private:
    struct Operand {
        Number value;
        // "15%" alone, which is a part of what it is added to.
        bool isPart = false;
    };

    Operand expression(int least) {
        Operand left = operand();
        while (at_ < tokens_.size() && tokens_[at_].kind == Kind::Operator && !isBroken_) {
            const std::string &name = tokens_[at_].text;
            const int order = findWord(name)->order;
            if (order < least) {
                break;
            }
            ++at_;
            // A power of a power begins with the last one.
            const Operand right = expression(name == "^" ? order : order + 1);
            const bool isPart = right.isPart && (name == "+" || name == "-");
            left = {numbers_.apply(name, left.value, isPart ? left.value * right.value : right.value)};
        }
        return left;
    }

    Operand operand() {
        if (at_ >= tokens_.size()) {
            isBroken_ = true;
            return {};
        }
        const Token &token = tokens_[at_++];
        Operand made{};
        switch (token.kind) {
            case Kind::Number:
                made.value = numbers_.number(token.text);
                break;
            case Kind::Constant:
                made.value = numbers_.constant(token.text);
                break;
            case Kind::Function:
                // Its parentheses, always.
                ++at_;
                made.value = numbers_.call(token.text, inside());
                break;
            case Kind::Open:
                made.value = inside();
                break;
            default:
                isBroken_ = true;
        }
        for (; at_ < tokens_.size() && tokens_[at_].kind == Kind::Postfix; ++at_) {
            made = {numbers_.after(tokens_[at_].text, made.value), tokens_[at_].text == "%"};
        }
        return made;
    }

    Number inside() {
        const Number value = expression(0).value;
        // The end closes them all.
        if (at_ < tokens_.size()) {
            isBroken_ = isBroken_ || tokens_[at_].kind != Kind::Close;
            ++at_;
        }
        return value;
    }

    const Tokens &tokens_;
    const Numbers numbers_;
    size_t at_ = 0;
    bool isBroken_ = false;
};

bool isOperandEnd(const Token &token) {
    return token.kind == Kind::Number || token.kind == Kind::Constant || token.kind == Kind::Close ||
           token.kind == Kind::Postfix;
}

int openCount(const Tokens &tokens) {
    int count = 0;
    for (const Token &token : tokens) {
        count += token.kind == Kind::Open ? 1 : token.kind == Kind::Close ? -1 : 0;
    }
    return count;
}

// Without what is still waiting for a number, and closed.
Tokens ended(Tokens tokens) {
    while (!tokens.empty() && !isOperandEnd(tokens.back())) {
        tokens.pop_back();
    }
    for (int left = openCount(tokens); left > 0; --left) {
        tokens.push_back({Kind::Close, ")"});
    }
    return tokens;
}

// And not only a number.
bool isExpression(const Tokens &tokens) {
    return tokens.size() > 1 || (!tokens.empty() && tokens.front().kind != Kind::Number);
}

std::string keysOf(const Tokens &tokens) {
    std::string keys;
    for (const Token &token : tokens) {
        keys += (keys.empty() ? "" : " ") + token.text;
    }
    return keys;
}

Tokens tokensOf(std::string_view keys) {
    Tokens tokens;
    while (!keys.empty()) {
        const size_t end = std::min(keys.find(' '), keys.size());
        if (end > 0) {
            tokens.push_back(tokenOf(keys.substr(0, end)));
        }
        keys.remove_prefix(std::min(end + 1, keys.size()));
    }
    return tokens;
}

// Those of what is typed, the longest first.
constexpr std::array<std::pair<std::string_view, std::string_view>, 41> typedWords{
    {{"asinh", "asinh"}, {"acosh", "acosh"}, {"atanh", "atanh"}, {"log10", "log10"}, {"asin", "asin"},
     {"acos", "acos"},   {"atan", "atan"},   {"sinh", "sinh"},   {"cosh", "cosh"},   {"tanh", "tanh"},
     {"log2", "log2"},   {"sqrt", "sqrt"},   {"cbrt", "cbrt"},   {"sin", "sin"},     {"cos", "cos"},
     {"tan", "tan"},     {"log", "log10"},   {"mod", "mod"},     {"ln", "ln"},       {"pi", "pi"},
     {"**", "^"},        {"√", "sqrt"},      {"π", "pi"},        {"×", "*"},         {"÷", "/"},
     {"−", "-"},         {"²", "sq"},        {"³", "cube"},      {"·", "*"},         {"x", "*"},
     {"e", "e"},         {"+", "+"},         {"-", "-"},         {"*", "*"},         {"/", "/"},
     {"^", "^"},         {"(", "("},         {")", ")"},         {"%", "%"},         {"!", "!"},
     {":", "/"}}
};

} // namespace

std::string textOf(const Formula &formula) {
    std::string text;
    for (const FormulaPiece &piece : formula) {
        text += piece.text;
    }
    return text;
}

std::string numberText(std::optional<long double> value, const NumberLook &look) {
    return value && std::isfinite(*value) ? withMinus(plainNumber(*value, look)) : tr("Undefined");
}

// MARK: Writing

bool Calculation::endsWithOperand() const {
    return !tokens_.empty() && isOperandEnd(tokens_.back());
}

size_t Calculation::lastOperand() const {
    size_t at = tokens_.size() - 1;
    while (at > 0 && tokens_[at].kind == Kind::Postfix) {
        --at;
    }
    if (tokens_[at].kind == Kind::Close) {
        for (int depth = 1; depth > 0 && at > 0;) {
            --at;
            depth += tokens_[at].kind == Kind::Close ? 1 : tokens_[at].kind == Kind::Open ? -1 : 0;
        }
        if (at > 0 && tokens_[at - 1].kind == Kind::Function) {
            --at;
        }
    }
    // A power is one with what it is of.
    if (at > 1 && tokens_[at - 1].text == "^") {
        Calculation before;
        before.tokens_.assign(tokens_.begin(), tokens_.begin() + static_cast<ptrdiff_t>(at) - 1);
        return before.lastOperand();
    }
    return at;
}

void Calculation::startFromResult() {
    if (const auto done = std::exchange(done_, std::nullopt)) {
        tokens_.clear();
        addNumber(done->value.value_or(0));
    }
}

void Calculation::beginOperand() {
    if (std::exchange(done_, std::nullopt)) {
        tokens_.clear();
    }
    if (endsWithOperand()) {
        tokens_.push_back(tokenOf("*"));
    }
}

void Calculation::addNumber(long double value) {
    tokens_.push_back({Kind::Number, isProgrammer_ ? std::to_string(whole(value)) : write(value)});
}

void Calculation::addDigit(int digit) {
    if (done_ || tokens_.empty() || tokens_.back().kind != Kind::Number) {
        beginOperand();
        tokens_.push_back({Kind::Number, "0"});
    }
    std::string &text = tokens_.back().text;
    if (isProgrammer_) {
        const auto base = static_cast<uint64_t>(base_);
        const auto value = static_cast<uint64_t>(whole(read(text)));
        const auto more = static_cast<uint64_t>(digit);
        const uint64_t limit = base_ == 10 ? INT64_MAX : UINT64_MAX;
        if (digit < base_ && value <= (limit - more) / base) {
            text = std::to_string(static_cast<int64_t>(value * base + more));
        }
        return;
    }
    if (text == "0" || text == "-0") {
        text.pop_back();
    }
    const size_t mark = text.find('e');
    const auto digits = std::count_if(
        text.begin() + static_cast<ptrdiff_t>(mark == std::string::npos ? 0 : mark),
        text.end(),
        [](unsigned char one) { return std::isdigit(one); }
    );
    if (digits < (mark == std::string::npos ? mostDigits : 4)) {
        text += static_cast<char>('0' + digit);
    }
}

void Calculation::wrap(const Tokens &before) {
    startFromResult();
    if (!endsWithOperand()) {
        tokens_.insert(tokens_.end(), before.begin(), before.end());
        return;
    }
    const auto start = static_cast<ptrdiff_t>(lastOperand());
    // One in parentheses has its own already.
    const bool isClosed =
        tokens_[static_cast<size_t>(start)].kind == Kind::Open && tokens_.back().kind == Kind::Close;
    if (!isClosed) {
        tokens_.push_back(tokenOf(")"));
    }
    tokens_.insert(tokens_.begin() + start, before.begin(), before.end() - (isClosed ? 1 : 0));
}

void Calculation::erase() {
    if (const auto done = std::exchange(done_, std::nullopt)) {
        // To be written on.
        tokens_ = done->tokens;
        return;
    }
    if (tokens_.empty()) {
        return;
    }
    Token &last = tokens_.back();
    if (last.kind != Kind::Number) {
        tokens_.pop_back();
        if (!tokens_.empty() && tokens_.back().kind == Kind::Function) {
            tokens_.pop_back();
        }
        return;
    }
    if (isProgrammer_) {
        const auto value = base_ == 10
                               ? static_cast<uint64_t>(whole(read(last.text)) / 10)
                               : static_cast<uint64_t>(whole(read(last.text))) / static_cast<uint64_t>(base_);
        last.text = value ? std::to_string(static_cast<int64_t>(value)) : "";
    } else if (last.text.size() > mostDigits + 3) {
        // What came of another one has more than what is seen.
        last.text.clear();
    } else {
        last.text.pop_back();
        if (last.text.ends_with("e-")) {
            last.text.pop_back();
        }
    }
    if (last.text.empty() || last.text == "-") {
        tokens_.pop_back();
    }
}

bool Calculation::clearsAll() const {
    return done_ || tokens_.empty() || tokens_.back().kind != Kind::Number;
}

void Calculation::clear(bool isAll) {
    if (!isAll && !clearsAll()) {
        tokens_.pop_back();
        return;
    }
    tokens_.clear();
    done_.reset();
    repeated_.clear();
}

void Calculation::toggleSign() {
    startFromResult();
    if (!tokens_.empty() && tokens_.back().kind == Kind::Number) {
        std::string &text = tokens_.back().text;
        const size_t mark = text.find('e');
        const size_t at = mark == std::string::npos ? 0 : mark + 1;
        text.substr(at, 1) == "-" ? text.erase(at, 1) : text.insert(at, "-");
    } else if (endsWithOperand()) {
        wrap({tokenOf("negative"), tokenOf("(")});
    } else {
        tokens_.push_back({Kind::Number, "-0"});
    }
}

void Calculation::finish() {
    if (done_) {
        if (repeated_.empty()) {
            return;
        }
        startFromResult();
        tokens_.insert(tokens_.end(), repeated_.begin(), repeated_.end());
    } else if (tokens_.size() == 1 && endsWithOperand()) {
        tokens_.insert(tokens_.end(), repeated_.begin(), repeated_.end());
    }
    Tokens all = ended(std::exchange(tokens_, {}));
    if (all.empty()) {
        return;
    }
    repeated_.clear();
    int depth = 0;
    for (size_t at = all.size(); at-- > 0;) {
        depth += all[at].kind == Kind::Close ? 1 : all[at].kind == Kind::Open ? -1 : 0;
        if (depth == 0 && all[at].kind == Kind::Operator) {
            repeated_.assign(all.begin() + static_cast<ptrdiff_t>(at), all.end());
            break;
        }
    }
    done_ = Done{all, evaluate(all)};
    if (isExpression(all) && done_->value && !isProgrammer_) {
        record_ = Record{keysOf(all), numberText(done_->value, look_)};
    }
}

// What a programmer does with a number at once, without another one.
void Calculation::change(std::string_view key) {
    const uint64_t now = bits();
    const uint64_t made = key == "not"      ? ~now
                          : key == "neg"    ? -now
                          : key == "lsh1"   ? now << 1
                          : key == "rsh1"   ? now >> 1
                          : key == "rol"    ? std::rotl(now, 1)
                          : key == "ror"    ? std::rotr(now, 1)
                          : key == "flip16" ? __builtin_bswap64(now)
                                            : 0;
    if (key == "flip8") {
        // Of each pair of them.
        setValue(
            static_cast<int64_t>(((now & 0x00FF00FF00FF00FFU) << 8) | ((now >> 8) & 0x00FF00FF00FF00FFU))
        );
        return;
    }
    setValue(static_cast<int64_t>(made));
}

void Calculation::setValue(long double value) {
    if (done_ || (endsWithOperand() && tokens_.back().kind != Kind::Number)) {
        done_.reset();
        tokens_.clear();
    }
    if (!tokens_.empty() && tokens_.back().kind == Kind::Number) {
        tokens_.pop_back();
    }
    addNumber(value);
}

void Calculation::press(std::string_view key) {
    static constexpr std::string_view digits = "0123456789ABCDEF";
    if (key == "00" || key == "FF") {
        press(key.substr(1));
        press(key.substr(1));
        return;
    }
    if (const size_t digit = key.size() == 1 ? digits.find(key[0]) : std::string_view::npos;
        digit != std::string_view::npos) {
        if (static_cast<int>(digit) < (isProgrammer_ ? base_ : 10)) {
            addDigit(static_cast<int>(digit));
        }
        return;
    }
    const Tokens open{tokenOf("(")};
    if (key == "=") {
        finish();
    } else if (key == "clear" || key == "allclear") {
        clear(key == "allclear");
    } else if (key == "back") {
        erase();
    } else if (key == "sign") {
        isProgrammer_ ? change("neg") : toggleSign();
    } else if (key == ".") {
        if (isProgrammer_) {
            return;
        }
        if (done_ || tokens_.empty() || tokens_.back().kind != Kind::Number) {
            addDigit(0);
        }
        if (std::string &text = tokens_.back().text; text.find_first_of(".e") == std::string::npos) {
            text += '.';
        }
    } else if (key == "ee") {
        startFromResult();
        if (!endsWithOperand()) {
            addDigit(1);
        }
        if (Token &last = tokens_.back();
            last.kind == Kind::Number && last.text.find('e') == std::string::npos) {
            last.text += last.text.ends_with('.') ? "0e" : "e";
        }
    } else if (key == "rand") {
        static std::mt19937_64 engine{std::random_device{}()};
        if (!done_ && !tokens_.empty() && tokens_.back().kind == Kind::Number) {
            tokens_.pop_back();
        }
        beginOperand();
        const double random = std::uniform_real_distribution<double>(0, 1)(engine);
        tokens_.push_back({Kind::Number, plainNumber(random, {.hasGroups = false, .places = 15})});
    } else if (key == "m+" || key == "m-") {
        memory_ += (key == "m+" ? 1 : -1) * value().value_or(0);
    } else if (key == "mc") {
        memory_ = 0;
    } else if (key == "mr") {
        if (!done_ && !tokens_.empty() && tokens_.back().kind == Kind::Number) {
            tokens_.pop_back();
        }
        beginOperand();
        addNumber(memory_);
    } else if (key == "rad") {
        isRadians_ = !isRadians_;
    } else if (key == "exp" || key == "tenpow" || key == "twopow") {
        wrap({tokenOf(key == "exp" ? "e" : key == "tenpow" ? "10" : "2"), tokenOf("^"), tokenOf("(")});
    } else if (key == "root") {
        // One of any order is a power too.
        startFromResult();
        if (endsWithOperand()) {
            for (const char *each : {"^", "(", "1", "/"}) {
                tokens_.push_back(tokenOf(each));
            }
        }
    } else if (key == "(") {
        beginOperand();
        tokens_.push_back(open.front());
    } else if (key == ")") {
        if (endsWithOperand() && openCount(tokens_) > 0) {
            tokens_.push_back(tokenOf(")"));
        }
    } else if (const Word *word = findWord(key)) {
        switch (word->kind) {
            case Kind::Function:
                wrap({tokenOf(key), open.front()});
                break;
            case Kind::Constant:
                if (!done_ && tokens_.size() == 1 && tokens_.back().text == "0") {
                    tokens_.clear();
                }
                beginOperand();
                tokens_.push_back(tokenOf(key));
                break;
            case Kind::Operator:
            case Kind::Postfix:
                startFromResult();
                if (tokens_.empty()) {
                    addDigit(0);
                }
                if (tokens_.back().kind == Kind::Operator && word->kind == Kind::Operator) {
                    tokens_.back() = tokenOf(key);
                } else if (endsWithOperand()) {
                    tokens_.push_back(tokenOf(key));
                } else if (key == "-") {
                    toggleSign();
                }
                break;
            default:
                break;
        }
    } else if (isProgrammer_) {
        static constexpr std::array changes{"not", "neg", "lsh1", "rsh1", "rol", "ror", "flip8", "flip16"};
        if (std::ranges::find(changes, key) != changes.end()) {
            change(key);
        }
    }
}

bool Calculation::type(std::string_view text) {
    const auto isDigit = [](char one) { return one >= '0' && one <= '9'; };
    while (!text.empty()) {
        if (text[0] == ' ' || text[0] == '\t' || text[0] == '\n' || text[0] == '=') {
            text.remove_prefix(1);
            continue;
        }
        if (isDigit(text[0]) || text[0] == '.' || text[0] == ',') {
            // Of thousands, when there are three after it, or before the rest of the number.
            const bool isGroup = text[0] == ',' && text.size() > 3 &&
                                 std::ranges::all_of(text.substr(1, 3), isDigit) &&
                                 (text.size() == 4 || !isDigit(text[4]));
            if (!isGroup) {
                if (isDigit(text[0]) && endsWithOperand() && tokens_.back().kind != Kind::Number) {
                    press("*");
                }
                press(isDigit(text[0]) ? text.substr(0, 1) : ".");
            }
            text.remove_prefix(1);
            continue;
        }
        const auto word = std::ranges::find_if(typedWords, [&](const auto &each) {
            const auto begins = text.substr(0, each.first.size());
            return std::ranges::equal(begins, each.first, [](char one, char other) {
                return std::tolower(static_cast<unsigned char>(one)) == static_cast<unsigned char>(other) ||
                       one == other;
            });
        });
        if (word == typedWords.end()) {
            return false;
        }
        text.remove_prefix(word->first.size());
        const Word *written = findWord(word->second);
        const bool isFunction = written && written->kind == Kind::Function;
        if (isFunction && endsWithOperand()) {
            press("*");
        }
        if (word->second == "-" && !done_ && !tokens_.empty() && tokens_.back().kind == Kind::Operator) {
            // The sign of the next one.
            press("sign");
            continue;
        }
        press(word->second);
        if (isFunction) {
            // It comes with its own.
            const size_t next = text.find_first_not_of(' ');
            if (next != std::string_view::npos && text[next] == '(') {
                text.remove_prefix(next + 1);
            }
        }
    }
    return true;
}

// MARK: Reading

std::optional<long double> Calculation::evaluate(const Tokens &tokens) const {
    const Tokens all = ended(tokens);
    if (all.empty()) {
        return 0;
    }
    if (isProgrammer_) {
        const auto value = Evaluation(all, WholeNumbers{}).run();
        return value ? std::optional<long double>(static_cast<int64_t>(*value)) : std::nullopt;
    }
    return Evaluation(all, RealNumbers{isRadians_}).run();
}

std::optional<long double> Calculation::value() const {
    return done_ ? done_->value : evaluate(tokens_);
}

uint64_t Calculation::bits() const {
    // Of the number that is written, and not of what it is a part of.
    if (!done_ && !tokens_.empty() && tokens_.back().kind == Kind::Number) {
        return static_cast<uint64_t>(whole(read(tokens_.back().text)));
    }
    return static_cast<uint64_t>(whole(value().value_or(0)));
}

void Calculation::flipBit(int bit) {
    setValue(static_cast<int64_t>(bits() ^ (uint64_t{1} << bit)));
}

void Calculation::setProgrammer(bool isProgrammer) {
    if (isProgrammer == isProgrammer_) {
        return;
    }
    const long double now = value().value_or(0);
    isProgrammer_ = isProgrammer;
    clear(true);
    // One that does not fit is none.
    if (const long double kept = isProgrammer ? std::trunc(now) : now;
        kept != 0 && std::fabs(kept) < 0x1p63L) {
        done_ = Done{{{Kind::Number, write(kept)}}, kept};
    }
}

std::string Calculation::shownNumber(const std::string &text) const {
    if (isProgrammer_ && base_ != 10) {
        std::array<char, 24> made{};
        const auto end = std::to_chars(
            made.data(), made.data() + made.size(), static_cast<uint64_t>(whole(read(text))), base_
        );
        std::string shown(made.data(), end.ptr);
        std::ranges::transform(shown, shown.begin(), [](unsigned char one) {
            return static_cast<char>(std::toupper(one));
        });
        return shown;
    }
    // What came of another one is shown as such, and what is written as it is written.
    const bool isWritten = isProgrammer_ || text.size() <= mostDigits + 3;
    return withMinus(!isWritten ? plainNumber(read(text), look_) : look_.hasGroups ? grouped(text) : text);
}

Formula Calculation::formulaOf(const Tokens &tokens) const {
    Formula all;
    // Until where what comes is raised, by how many are open there. Negative while nothing is.
    int raisedAt = -1;
    int depth = 0;
    bool isAwaited = false;
    for (size_t at = 0; at < tokens.size(); ++at) {
        const Token &token = tokens[at];
        const int level = raisedAt >= 0 || isAwaited ? 1 : 0;
        if (isAwaited && token.kind != Kind::Function) {
            isAwaited = false;
            if (token.kind == Kind::Open) {
                raisedAt = depth;
            }
        }
        if (token.kind == Kind::Number) {
            const bool isBase = at + 1 < tokens.size() &&
                                (tokens[at + 1].kind == Kind::Postfix || tokens[at + 1].text == "^") &&
                                token.text.starts_with('-');
            const std::string text = shownNumber(token.text);
            all.push_back({isBase ? "(" + text + ")" : text, level});
        } else if (token.text == "^") {
            isAwaited = true;
        } else {
            for (FormulaPiece piece : findWord(token.text)->look) {
                piece.level = piece.level ? piece.level : level;
                all.push_back(std::move(piece));
            }
        }
        depth += token.kind == Kind::Open ? 1 : token.kind == Kind::Close ? -1 : 0;
        if (token.kind == Kind::Close && depth == raisedAt) {
            raisedAt = -1;
        }
    }
    if (isAwaited) {
        all.push_back({"□", 1, true});
    }
    for (; depth > 0; --depth) {
        all.push_back({")", raisedAt >= 0 && depth > raisedAt ? 1 : 0, true});
    }
    return all;
}

Formula Calculation::shown() const {
    Formula all;
    if (done_) {
        all.push_back(
            {done_->value && isProgrammer_ ? shownNumber(std::to_string(whole(*done_->value)))
                                           : numberText(done_->value, look_)}
        );
    } else if (tokens_.empty()) {
        all.push_back({"0"});
    } else {
        all = formulaOf(tokens_);
    }
    if (isProgrammer_ && base_ != 10) {
        all.push_back({std::to_string(base_), -1});
    }
    return all;
}

Formula Calculation::above() const {
    return done_ && isExpression(done_->tokens) ? formulaOf(done_->tokens) : Formula();
}

std::string Calculation::plainResult() const {
    const auto now = value();
    if (!now) {
        return "";
    }
    return isProgrammer_ ? shownNumber(std::to_string(whole(*now)))
                         : plainNumber(*now, {.hasGroups = false, .places = look_.places});
}

void Calculation::restore(const Record &record) {
    clear(true);
    tokens_ = tokensOf(record.keys);
    done_ = Done{std::exchange(tokens_, {}), {}};
    done_->value = evaluate(done_->tokens);
}

Formula Calculation::formulaOf(const Record &record) const {
    return formulaOf(tokensOf(record.keys));
}

std::string Calculation::plainExpression(const Record &record) {
    std::string text;
    for (const Token &token : tokensOf(record.keys)) {
        const Word *word = findWord(token.text);
        text += word ? word->plain : token.text;
    }
    return text;
}

std::string Calculation::plainResult(const Record &record) {
    std::string text = record.result;
    std::erase(text, ',');
    for (size_t at = 0; (at = text.find("−", at)) != std::string::npos;) {
        text.replace(at, std::string_view("−").size(), "-");
    }
    return text;
}

std::optional<std::string> calculated(std::string_view text) {
    // Something to do with a number, or it is a name that has one.
    constexpr std::array<std::string_view, 12> signs{
        "+", "-", "*", "/", "^", "%", "!", "(", "x", "×", "÷", "√"
    };
    const bool isAsked = std::ranges::any_of(signs, [&](std::string_view sign) {
        return text.find(sign) != std::string_view::npos;
    });
    if (!isAsked || text.find_first_of("0123456789") == std::string_view::npos || text.size() > 200) {
        return std::nullopt;
    }
    Calculation calculation;
    if (!calculation.type(text)) {
        return std::nullopt;
    }
    calculation.press("=");
    const auto record = calculation.takeRecord();
    const std::string result = calculation.plainResult();
    // "-5" is what it is already.
    return record && result != text ? std::optional(result) : std::nullopt;
}

} // namespace dewmorph

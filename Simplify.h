#pragma once

#include "Engine.h"
#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace Engine {

struct Simplification {
    String value;
    String domain;
    bool supported = false;
};

namespace Symbolic {

using Monomial = std::string;

struct TermOrder {
    bool operator()(const Monomial& left, const Monomial& right) const {
        if (left.size() != right.size()) return left.size() < right.size();
        return left > right;
    }
};

using Terms = std::map<Monomial, double, TermOrder>;

inline Terms constant(double value) {
    Terms result;
    if (value) result[""] = value;
    return result;
}

inline bool isConstant(const Terms& value) {
    return value.empty() || value.rbegin()->first.empty();
}

inline double scalar(const Terms& value) {
    return value.empty() ? 0 : value.begin()->second;
}

inline void addTerm(Terms& value, const Monomial& factor, double amount) {
    if (!amount) return;
    double& coefficient = value[factor];
    coefficient += amount;
    if (!coefficient) value.erase(factor);
}

inline bool valid(const Terms& value) {
    if (value.size() > 64) return false;
    if (!value.empty() && value.rbegin()->first.size() > Polynomial::limit) return false;
    for (const auto& term : value)
        if (!isfinite(term.second)) return false;
    return true;
}

inline Terms product(const Terms& left, const Terms& right) {
    Terms result;
    for (const auto& a : left) {
        for (const auto& b : right) {
            Monomial factor;
            std::merge(a.first.begin(), a.first.end(), b.first.begin(), b.first.end(),
                       std::back_inserter(factor));
            addTerm(result, factor, a.second * b.second);
            if (result.size() > 64) return constant(NAN);
            if (result.size() > 64 || factor.size() > Polynomial::limit)
                return constant(NAN);
        }
    }
    return result;
}

inline bool divideMonomial(const Monomial& dividend, const Monomial& divisor, Monomial& rest) {
    size_t matched = 0;
    rest.clear();
    for (char symbol : dividend) {
        if (matched < divisor.size() && symbol == divisor[matched]) ++matched;
        else rest += symbol;
    }
    return matched == divisor.size();
}

inline bool divide(const Terms& dividend, const Terms& divisor, Terms& quotient, Terms& remainder) {
    if (divisor.empty()) return false;
    quotient.clear();
    remainder = dividend;
    const auto& leading = *divisor.rbegin();
    while (!remainder.empty()) {
        const auto last = *remainder.rbegin();
        Monomial power;
        if (!divideMonomial(last.first, leading.first, power)) break;
        const double factor = last.second / leading.second;
        if (!isfinite(factor) || factor * leading.second != last.second) return false;
        quotient[power] = factor;
        for (const auto& term : divisor) {
            Monomial monomial;
            std::merge(term.first.begin(), term.first.end(), power.begin(), power.end(),
                       std::back_inserter(monomial));
            addTerm(remainder, monomial, -factor * term.second);
        }
        if (!valid(remainder)) return false;
    }
    return true;
}

inline bool univariate(const Terms& a, const Terms& b) {
    char symbol = 0;
    for (const Terms* value : {&a, &b}) {
        for (const auto& term : *value) {
            for (char letter : term.first) {
                if (symbol && letter != symbol) return false;
                symbol = letter;
            }
        }
    }
    return true;
}

struct Fraction {
    Terms numerator;
    Terms denominator = constant(1);
};

inline unsigned long long integerContent(const Terms& value, unsigned long long divisor) {
    for (const auto& term : value) {
        const double magnitude = fabs(term.second);
        if (magnitude > 9007199254740991.0 || trunc(magnitude) != magnitude) return 1;
        unsigned long long coefficient = static_cast<unsigned long long>(magnitude);
        while (coefficient) {
            const unsigned long long remainder = divisor % coefficient;
            divisor = coefficient;
            coefficient = remainder;
        }
        if (divisor == 1) break;
    }
    return divisor;
}

inline void reduce(Fraction& value) {
    if (value.numerator.empty()) {
        value.denominator = constant(1);
        return;
    }
    Terms quotient, remainder;
    if (!isConstant(value.denominator) &&
        divide(value.numerator, value.denominator, quotient, remainder) && remainder.empty() &&
        product(quotient, value.denominator) == value.numerator) {
        value.numerator = quotient;
        value.denominator = constant(1);
        return;
    }

    Monomial common = value.numerator.begin()->first;
    for (const Terms* part : {&value.numerator, &value.denominator}) {
        for (const auto& term : *part) {
            Monomial intersection;
            std::set_intersection(common.begin(), common.end(), term.first.begin(), term.first.end(),
                                  std::back_inserter(intersection));
            common.swap(intersection);
        }
    }
    Terms factor;
    if (!common.empty()) factor[common] = 1;
    if (univariate(value.numerator, value.denominator)) {
        Terms a = value.numerator, b = value.denominator;
        if (a.rbegin()->first.size() < b.rbegin()->first.size()) a.swap(b);
        while (!isConstant(b) && divide(a, b, quotient, remainder)) {
            if (remainder.empty()) {
                factor = b;
                break;
            }
            a.swap(b);
            b.swap(remainder);
        }
    }
    if (!factor.empty()) {
        Terms numerator, denominator;
        if (divide(value.numerator, factor, numerator, remainder) && remainder.empty() &&
            divide(value.denominator, factor, denominator, remainder) && remainder.empty() &&
            product(numerator, factor) == value.numerator &&
            product(denominator, factor) == value.denominator) {
            value.numerator.swap(numerator);
            value.denominator.swap(denominator);
        }
    }

    const auto content = integerContent(value.denominator, integerContent(value.numerator, 0));
    if (content > 1) {
        for (auto& term : value.numerator) term.second /= content;
        for (auto& term : value.denominator) term.second /= content;
    }

    if (value.denominator.rbegin()->second < 0) {
        for (auto& term : value.numerator) term.second = -term.second;
        for (auto& term : value.denominator) term.second = -term.second;
    }
}

inline String format(const Terms& value) {
    if (value.empty()) return "0";
    String result;
    for (auto current = value.rbegin(); current != value.rend(); ++current) {
        const double coefficient = current->second;
        if (result.length()) result += coefficient < 0 ? " - " : " + ";
        else if (coefficient < 0) result += '-';
        if (current->first.empty() || fabs(coefficient) != 1) {
            char number[32];
            snprintf(number, sizeof(number), "%.10g", fabs(coefficient));
            result += number;
        }
        const Monomial& power = current->first;
        for (size_t start = 0; start < power.size();) {
            size_t end = start + 1;
            while (end < power.size() && power[end] == power[start]) ++end;
            result += power[start];
            if (end - start > 1) {
                result += '^';
                result += char('0' + end - start);
            }
            start = end;
        }
    }
    return result;
}

class Reader {
    const char* source;
    bool degrees;
    double ans;
    bool hasAns;
    bool failed = false;
    bool sawVariable = false;
    int depth = 0;
    std::vector<Terms> restrictions;

    char peek() {
        while (*source == ' ') ++source;
        return *source;
    }

    Fraction fail() {
        failed = true;
        return {};
    }

    Fraction checked(Fraction value) {
        if (!valid(value.numerator) || !valid(value.denominator) || value.denominator.empty())
            return fail();
        reduce(value);
        return value;
    }

    void exclude(const Terms& value) {
        if (value.empty()) failed = true;
        if (isConstant(value)) return;
        if (std::find(restrictions.begin(), restrictions.end(), value) == restrictions.end()) {
            if (restrictions.size() == 12) failed = true;
            else restrictions.push_back(value);
        }
    }

    Fraction primary() {
        char next = peek();
        const char* start = source;
        if (next == '(') {
            ++source;
            Fraction value = expression();
            if (peek() != ')') return fail();
            ++source;
            return value;
        }

        const char* identifier = Parser::identifier(start);
        if (identifier) {
            source += strlen(identifier);
            if (strcmp(identifier, "Pi") && strcmp(identifier, "E") && strcmp(identifier, "Ans")) {
                if (peek() != '(') return fail();
                int nesting = 0;
                do {
                    if (*source == '(') ++nesting;
                    if (*source == ')') --nesting;
                    ++source;
                } while (*source && nesting);
                if (nesting) return fail();
            }
            const std::string token(start, source - start);
            const String atom(token.c_str());
            const Result result = evaluate(atom, degrees, ans, hasAns);
            if (result.error >= 0) return fail();
            return {constant(result.value), constant(1)};
        }
        if (next >= 'a' && next <= 'z') {
            ++source;
            sawVariable = true;
            return {{{Monomial(1, next), 1}}, constant(1)};
        }
        if (!isdigit(next) && next != '.') return fail();
        char* end = nullptr;
        const double value = strtod(source, &end);
        if (end == source || !isfinite(value)) return fail();
        source = end;
        return {constant(value), constant(1)};
    }

    Fraction unary() {
        if (++depth > 16) return fail();
        bool negative = false;
        while (peek() == '+' || peek() == '-') negative ^= *source++ == '-';
        Fraction value = primary();
        while (!failed && peek() == '!') {
            ++source;
            if (!isConstant(value.numerator) || !isConstant(value.denominator)) return fail();
            const double operand = scalar(value.numerator) / scalar(value.denominator);
            if (operand < 0 || operand > 170 || trunc(operand) != operand) return fail();
            double factorial = 1;
            for (int i = 2; i <= operand; ++i) factorial *= i;
            value = {constant(factorial), constant(1)};
        }
        if (!failed && peek() == '^') {
            ++source;
            const Fraction exponent = unary();
            if (failed || !isConstant(exponent.numerator) || !isConstant(exponent.denominator))
                return fail();
            const double power = scalar(exponent.numerator) / scalar(exponent.denominator);
            if (!isfinite(power)) return fail();
            if (isConstant(value.numerator) && isConstant(value.denominator)) {
                const double base = scalar(value.numerator) / scalar(value.denominator);
                if (base == 0 && power <= 0) return fail();
                const double result = pow(base, power);
                if (!isfinite(result)) return fail();
                value = {constant(result), constant(1)};
            } else {
                if (trunc(power) != power || fabs(power) > Polynomial::limit) return fail();
                if (power <= 0) exclude(value.numerator);
                if (power < 0) value.numerator.swap(value.denominator);
                const Fraction factor = value;
                value = {constant(1), constant(1)};
                for (int i = 0; i < fabs(power) && !failed; ++i)
                    value = checked({product(value.numerator, factor.numerator),
                                     product(value.denominator, factor.denominator)});
            }
        }
        if (negative)
            for (auto& term : value.numerator) term.second = -term.second;
        --depth;
        return value;
    }

    Fraction term() {
        Fraction value = unary();
        while (!failed) {
            const char operation = peek();
            if (operation == '*' || operation == '/') ++source;
            else if (operation != '(' && !isalpha(operation) && !isdigit(operation)) break;
            Fraction right = unary();
            if (failed) return {};
            if (operation == '/') {
                exclude(right.numerator);
                right.numerator.swap(right.denominator);
            }
            value = checked({product(value.numerator, right.numerator),
                             product(value.denominator, right.denominator)});
        }
        return value;
    }

    Fraction expression() {
        Fraction value = term();
        while (!failed && (peek() == '+' || peek() == '-')) {
            bool subtract = *source++ == '-';
            const Fraction right = term();
            if (failed) return {};
            const bool sameDenominator = value.denominator == right.denominator;
            Terms numerator = sameDenominator ? value.numerator : product(value.numerator, right.denominator);
            const Terms addend = sameDenominator ? right.numerator : product(right.numerator, value.denominator);
            for (const auto& entry : addend)
                addTerm(numerator, entry.first, subtract ? -entry.second : entry.second);
            value = checked({numerator, sameDenominator ? value.denominator
                                                        : product(value.denominator, right.denominator)});
        }
        return value;
    }

public:
    Reader(const char* text, bool deg, double last, bool available)
        : source(text), degrees{deg}, ans(last), hasAns(available) {}

    Simplification run() {
        const Fraction value = expression();
        if (failed || peek() || !sawVariable) return {};

        String display = format(value.numerator);
        if (value.denominator != constant(1)) {
            if (value.numerator.size() > 1) display = String("(") + display + ")";
            const String denominator = format(value.denominator);
            display += '/';
            if (isConstant(value.denominator) ||
                (value.denominator.size() == 1 && value.denominator.begin()->first.size() == 1 &&
                 value.denominator.begin()->second == 1)) display += denominator;
            else display += String("(") + denominator + ")";
        }

        String domain;
        for (const Terms& condition : restrictions) {
            if (domain.length()) domain += ", ";
            if (condition.rbegin()->first.size() == 1 &&
                (condition.size() == 1 || (condition.size() == 2 && condition.begin()->first.empty()))) {
                const double coefficient = condition.rbegin()->second;
                const double constantTerm = condition.size() == 1 ? 0 : condition.begin()->second;
                const double root = -constantTerm / coefficient;
                if (isfinite(root) && root * coefficient == -constantTerm) {
                    domain += condition.rbegin()->first.front();
                    domain += " != ";
                    domain += format(constant(root));
                    continue;
                }
            }
            domain += format(condition);
            domain += " != 0";
        }
        return {display, domain, true};
    }
};

} // namespace Symbolic

inline Simplification simplify(const char* text, bool degrees, double ans, bool hasAns) {
    return Symbolic::Reader(text, degrees, ans, hasAns).run();
}

} // namespace Engine



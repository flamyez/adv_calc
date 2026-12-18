#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "Polynomial.h"
#include "NumericRoots.h"
#include "Inverse.h"

namespace Engine {

struct Result {
    double value;
    int error;
    bool overflow = false;
};

struct Solutions {
    char variable = 0;
    int count = 0;
    double values[16] = {};
    bool approximate = false;
    bool more = false;
    double lower = 0;
    double upper = 0;
};

class Parser {
    const char* text;
    const bool degrees;
    const double ans;
    const bool hasAns;
    int pos = 0;
    int error = -1;
    bool overflow = false;
    int depth = 0;
    char variable = 0;
    bool equation = false;
    bool numeric = false;
    bool grammarOnly = false;
    bool affineMode = false;
    char firstSymbol = 0, secondSymbol = 0;
    double sample = 0;
    Inverse inverse;
    const Inverse* substitution = nullptr;

    char peek() {
        while (text[pos] == ' ') ++pos;
        return text[pos];
    }

    double fail(int at) {
        while (at > 0 && (!text[at] || text[at] == ' ')) --at;
        if (error < 0) error = at;
        return NAN;
    }

    double checked(double value, int at) {
        if (isinf(value) && error < 0) overflow = true;
        return isfinite(value) ? value : fail(at);
    }

    Polynomial checked(const Polynomial& value, int at) {
        for (int i = 0; i <= value.degree; ++i)
            if (!isfinite(value.coefficients[i])) return checked(value.coefficients[i], at);
        return value;
    }

public:
    bool hasOverflow() const { return overflow; }

    static const char* identifier(const char* source) {
        static const char* const names[] = {
            "Ans", "Pi", "E", "Sin", "Cos", "Tan", "Rad", "Sqrt",
            "Log", "Ln", "Abs", "Floor", "Ceil", "Round", "Gcd", "Lcm"
        };
        for (const char* name : names)
            if (!strncmp(source, name, strlen(name))) return name;
        return nullptr;
    }

private:
    Polynomial function(const char* name, int start) {
        const bool two = !strcmp(name, "Gcd") || !strcmp(name, "Lcm");
        if (peek() != '(') return fail(start);
        ++pos;
        Polynomial first = expression();

        if (error >= 0) return NAN;
        Polynomial second;
        if (two) {
            if (peek() != ',') return fail(pos);
            ++pos;
            second = expression();
    
            if (error >= 0) return NAN;
        }
        if (peek() != ')') return fail(text[pos] ? pos : start);
        ++pos;
        if (grammarOnly) return 1;
        if (first.dependsOnVariable() || second.dependsOnVariable()) {
            if (equation && !numeric && !affineMode && !substitution) {
                if (!strcmp(name, "Sqrt")) inverse.capture(Inverse::SquareRoot, start, pos, first);
                if (!strcmp(name, "Abs")) inverse.capture(Inverse::Absolute, start, pos, first);
                if (!strcmp(name, "Ln")) inverse.capture(Inverse::NaturalLog, start, pos, first);
                if (!strcmp(name, "Log")) inverse.capture(Inverse::CommonLog, start, pos, first);
            }
            return Polynomial::unsupported();
        }
        const double a = first.coefficients[0], b = second.coefficients[0];
        if (two) {
            if (fabs(a) > 2e9 || fabs(b) > 2e9 || trunc(a) != a || trunc(b) != b)
                return fail(start);
            long long x = (long long)fabs(a), y = (long long)fabs(b);
            while (y) {
                long long remainder = x % y;
                x = y;
                y = remainder;
            }
            if (!strcmp(name, "Gcd") || !x) return x;
            double multiple = fabs((a / x) * b);
            return multiple <= 9e15 ? multiple : fail(start);
        }
        double angle = degrees ? a * (M_PI / 180.0) : a;
        if (!strcmp(name, "Sin")) return sin(angle);
        if (!strcmp(name, "Cos")) return cos(angle);
        if (!strcmp(name, "Tan")) return fabs(cos(angle)) < 1e-12 ? fail(start) : tan(angle);
        if (!strcmp(name, "Rad")) return a * (M_PI / 180.0);
        if (!strcmp(name, "Sqrt")) return a < 0 ? fail(start) : sqrt(a);
        if (!strcmp(name, "Log")) return a <= 0 ? fail(start) : log10(a);
        if (!strcmp(name, "Ln")) return a <= 0 ? fail(start) : log(a);
        if (!strcmp(name, "Abs")) return fabs(a);
        if (!strcmp(name, "Floor")) return floor(a);
        if (!strcmp(name, "Ceil")) return ceil(a);
        if (!strcmp(name, "Round")) return round(a);
        return fail(start);
    }

    Polynomial primary() {
        char c = peek();
        int start = pos;

        if (substitution && start == substitution->start) {
            pos = substitution->end;
            Polynomial symbol;
            symbol.degree = 1;
            symbol.coefficients[1] = 1;
            return symbol;
        }
        if (equation && islower(c)) {
            if (substitution) return fail(pos);
            if (affineMode) {
                if (c != firstSymbol && c != secondSymbol) return fail(pos);
                ++pos;
                Polynomial symbol;
                symbol.degree = c == firstSymbol ? 1 : 2;
                symbol.coefficients[symbol.degree] = 1;
                return symbol;
            }
            if (variable && variable != c) return fail(pos);
            variable = c;
            ++pos;
            if (numeric) return sample;
            Polynomial symbol;
            symbol.degree = 1;
            symbol.coefficients[1] = 1;
            return symbol;
        }
        if (c == '(') {
            ++pos;
            Polynomial value = expression();
            if (peek() != ')') return fail(text[pos] ? pos : start);
            ++pos;
            return value;
        }
        if (isalpha(c)) {
            const char* name = identifier(text + start);
            if (!name) return fail(start);
            pos += strlen(name);
            if (!strcmp(name, "Pi")) return M_PI;
            if (!strcmp(name, "E")) return M_E;
            if (!strcmp(name, "Ans")) return hasAns ? ans : fail(start);
            return function(name, start);
        }
        if (!isdigit(c) && c != '.') return fail(pos);
        char* end = nullptr;
        double value = strtod(text + start, &end);
        if (end == text + start) return fail(start);
        pos = end - text;
        if (text[pos] == '.') return fail(pos);
        return checked(value, start);
    }

    Polynomial unary() {
        if (depth >= 24) return fail(pos);
        ++depth;
        bool negative = false;
        while (peek() == '+' || peek() == '-') {
            if (text[pos++] == '-') negative = !negative;
        }
        const int start = pos;
        Polynomial value = primary();
        while (error < 0 && peek() == '!') {
            const int op = pos++;
            if (grammarOnly) continue;
            if (value.dependsOnVariable()) {
                value = Polynomial::unsupported();
                continue;
            }
            const double operand = value.coefficients[0];
            if (operand > 170 && trunc(operand) == operand) overflow = true;
            if (operand < 0 || operand > 170 || trunc(operand) != operand) {
                value = fail(op);
                break;
            }
            double factorial = 1;
            for (int i = 2; i <= (int)operand; ++i) factorial *= i;
            value = factorial;
        }
        if (error < 0 && peek() == '^') {
            const int op = pos++;
            Polynomial exponent = unary();
            if (grammarOnly) { --depth; return 1; }
            const double power = exponent.coefficients[0];
            const double base = value.coefficients[0];
            if (error < 0 && equation && !numeric && !affineMode && !substitution) {
                if (!exponent.dependsOnVariable() && power != 0)
                    inverse.capture(Inverse::Power, start, pos, value, power);
                if (!value.dependsOnVariable() && base > 0 && base != 1)
                    inverse.capture(Inverse::Exponential, start, pos, exponent, base);
            }
            if (affineMode && value.dependsOnVariable() && !exponent.dependsOnVariable() && power == 1) {
                // First powers preserve affine coefficients.
            } else if (affineMode && (exponent.dependsOnVariable() || value.dependsOnVariable())) {
                value = fail(op);
            } else if (exponent.dependsOnVariable()) {
                value = Polynomial::unsupported();
            } else if (!value.dependsOnVariable()) {
                value = base == 0 && power <= 0 ? fail(op) : checked(pow(base, power), op);
            } else if (!value.nonlinear && power > 0 && trunc(power) == power &&
                       power <= Polynomial::limit / value.degree) {
                const Polynomial factor = value;
                for (int i = 1; i < (int)power && error < 0; ++i)
                    value = checked(value.multiplied(factor), op);
            } else {
                value = Polynomial::unsupported();
            }
        }
        --depth;
        return negative ? value.scaled(-1) : value;
    }

    Polynomial term() {
        peek();
        const int start = pos;
        Polynomial value = unary();
        while (error < 0) {
            const char c = peek();
            const int op = pos;
            if (c == '*' || c == '/') ++pos;
            else if (c != '(' && !isalpha(c) && !isdigit(c)) break;
            const Polynomial right = unary();
            if (grammarOnly) { value = 1; continue; }
            if (affineMode && value.dependsOnVariable() && right.dependsOnVariable()) return fail(op);
            if (c != '/') {
                value = checked(value.multiplied(right), op);
            } else if (right.dependsOnVariable()) {
                if (equation && !numeric && !affineMode && !substitution &&
                    !value.dependsOnVariable() && value.coefficients[0] != 0 && text[start] != '-' && text[start] != '+')
                    inverse.capture(Inverse::Reciprocal, start, pos, right, value.coefficients[0]);
                value = Polynomial::unsupported();
            } else if (right.coefficients[0] == 0) {
                return fail(op);
            } else {
                for (int i = 0; i <= value.degree; ++i) value.coefficients[i] /= right.coefficients[0];
                value.trim();
                value = checked(value, op);
            }
        }
        return value;
    }

    Polynomial expression() {
        Polynomial value = term();
        while (error < 0) {
            const char c = peek();
            if (c == '%') {
                ++pos;
                value = value.scaled(0.01);
                continue;
            }
            if (c != '+' && c != '-') break;
            const int op = pos++;
            Polynomial right = term();
            if (peek() == '%') {
                ++pos;
                if (affineMode && value.dependsOnVariable() && right.dependsOnVariable()) return fail(op);
                right = value.multiplied(right.scaled(0.01));
            }
            if (grammarOnly) { value = 1; continue; }
            value = checked(value.added(right, c == '+' ? 1 : -1), op);
        }
        return value;
    }

    Polynomial difference(Polynomial lhs) {
        if (peek() != '=') return fail(pos);
        const int op = pos++;
        const Polynomial rhs = expression();
        return checked(lhs.added(rhs, -1), op);
    }

    double residual(double x, double* magnitude = nullptr) const {
        Parser parser(text, degrees, ans, hasAns);
        parser.equation = parser.numeric = true;
        parser.sample = x;
        const Polynomial lhs = parser.expression();
        const Polynomial result = parser.difference(lhs);
        if (magnitude)
            *magnitude = fmax(fabs(lhs.coefficients[0]),
                              fabs(lhs.coefficients[0] - result.coefficients[0]));
        return parser.error >= 0 ? NAN : result.coefficients[0];
    }

    bool invert(Solutions& roots) const {
        if (inverse.operation == Inverse::None) return false;
        Parser parser(text, degrees, ans, hasAns);
        parser.equation = true;
        parser.substitution = &inverse;
        const Polynomial lhs = parser.expression();
        const Polynomial p = parser.difference(lhs);
        if (parser.error >= 0 || parser.peek() || p.nonlinear || p.degree != 1) return false;
        const double target = -p.coefficients[0] / p.coefficients[1];
        if (!isfinite(target)) return false;
        const int count = inverse.candidates(target, roots.values);
        for (int i = 0; i < count; ++i) {
            if (!isfinite(roots.values[i])) return false;
            double magnitude;
            const double errorAtRoot = residual(roots.values[i], &magnitude);
            magnitude = fmax(magnitude, fabs(p.coefficients[0]));
            if (!isfinite(errorAtRoot) || fabs(errorAtRoot) > 1e-10 * magnitude)
                return false;
            if (roots.values[i] == 0) roots.values[i] = 0;
        }
        roots.count = count;
        return true;
    }

    static String searchRange(const Solutions& roots) {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), " (sampled %.4g to %.4g)", roots.lower, roots.upper);
        return buffer;
    }

    static String formatRoots(const Solutions& roots) {
        String text(roots.variable);
        text += roots.approximate ? " ~ " : " = ";
        for (int i = 0; i < roots.count; ++i) {
            if (i) text += ", ";
            char number[28];
            snprintf(number, sizeof(number), "%.10g", roots.values[i]);
            text += number;
        }
        if (roots.more) text += ", ...";
        if (roots.approximate) text += searchRange(roots);
        return text;
    }

public:
    Parser(const char* source, bool deg, double last, bool available)
        : text(source), degrees{deg}, ans(last), hasAns(available) {}

    // In affine mode slots 1 and 2 hold independent variable coefficients.
    // Variable products and powers are rejected before those slots can mix.
    int affine(char first, char second, double& ax, double& by, double& rhs) {
        affineMode = equation = true;
        firstSymbol = first;
        secondSymbol = second;
        Polynomial left = expression();
        int equals = pos;
        Polynomial row = difference(left);
        if (peek()) fail(pos);
        if (row.nonlinear) fail(equals);
        ax = row.coefficients[1];
        by = row.coefficients[2];
        rhs = -row.coefficients[0];
        return error;
    }


    Result graphSample(double x) {
        equation = numeric = true;
        variable = 'x';
        sample = x;
        const Polynomial y = expression();
        if (peek()) fail(pos);
        return {error < 0 ? y.coefficients[0] : NAN, error, overflow};
    }

    Result graphCheck() {
        grammarOnly = true;
        return graphSample(1);
    }

    Result run(String* label = nullptr, Solutions* solutions = nullptr) {
        Solutions roots;
        if (solutions) *solutions = roots;
        equation = label && strchr(text, '=');
        Polynomial lhs = expression();
        if (!equation || error >= 0) {
            if (peek()) fail(pos);
            return {error < 0 ? lhs.coefficients[0] : NAN, error, overflow};
        }

        int equals = pos;
        const Polynomial p = difference(lhs);
        if (peek()) fail(pos);
        if (error >= 0) return {NAN, error, overflow};

        roots.variable = variable;
        if (p.nonlinear && invert(roots)) {
            if (!roots.count) *label = "No real roots";
        } else if (p.nonlinear) {
            const auto found = NumericRoots::solve([this](double x) { return residual(x); });
            roots.approximate = true;
            roots.lower = found.lower;
            roots.upper = found.upper;
            roots.more = found.more;
            if (found.zeroInterval) {
                *label = String("Possible solution interval") + searchRange(roots);
            } else {
                roots.count = found.count;
                for (int i = 0; i < roots.count; ++i) roots.values[i] = found.values[i];
                if (!roots.count) {
                    *label = String(found.sampledFinite ? "No roots found" : "No valid samples") +
                             searchRange(roots);
                }
            }
        } else if (!p.degree) {
            const bool equal = p.coefficients[0] == 0;
            *label = variable ? (equal ? "All real numbers" : "No solution")
                              : (equal ? "True" : "False");
        } else {
            roots.count = polynomialRoots(p, roots.values);
            if (!roots.count && p.degree == 1) return {fail(equals), error};
            if (!roots.count) *label = "No real roots";
        }

        if (roots.count) {
            *label = !solutions && !roots.approximate && roots.count == 1
                ? String(variable) + " " : formatRoots(roots);
        }
        if (solutions) *solutions = roots;
        return {roots.count ? roots.values[0] : NAN, -1};
    }
};

inline Result evaluate(const String& input, bool degrees, double ans, bool hasAns) {
    return Parser(input.c_str(), degrees, ans, hasAns).run();
}

} // namespace Engine


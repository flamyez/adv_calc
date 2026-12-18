#pragma once

#include "Engine.h"
#include <float.h>

namespace Engine {

inline int systemSeparator(const String& input, int start = 0) {
    int depth = 0;
    for (int i = start; i < (int)input.length(); ++i) {
        if (input[i] == '(') ++depth;
        else if (input[i] == ')' && depth > 0) --depth;
        else if (input[i] == ',' && depth == 0) return i;
    }
    return -1;
}

namespace SystemDetail {

struct Row {
    double first;
    double second;
    double rhs;
};

inline int collectVariables(const String& input, char (&variables)[2]) {
    const char* source = input.c_str();
    int count = 0;
    for (int i = 0; source[i];) {
        if (isdigit(source[i]) || source[i] == '.') {
            char* end = nullptr;
            strtod(source + i, &end);
            if (end > source + i) {
                i = end - source;
                continue;
            }
        }
        char token = source[i];
        if (isupper(token)) {
            const char* name = Parser::identifier(source + i);
            i += name ? strlen(name) : 1;
            continue;
        }
        if (islower(token) && token != variables[0] && token != variables[1]) {
            variables[count++] = token;
            if (count == 2) break;
        }
        ++i;
    }
    return count;
}

inline void normalize(Row& row) {
    double scale = fmax(fabs(row.first), fabs(row.second));
    if (scale == 0) return;
    row.first /= scale;
    row.second /= scale;
    row.rhs /= scale;
}

inline bool equalProducts(double left, double right) {
    return left == right || fabs(left - right) <= 8 * DBL_EPSILON * fmax(fabs(left), fabs(right));
}

inline Result solveRows(Row left, Row right, char firstVariable, String& label, double& secondValue) {
    normalize(left);
    normalize(right);
    if (!isfinite(left.rhs) || !isfinite(right.rhs)) {
        label = "Overflow";
        return {NAN, -1};
    }
    const double diagonal = left.first * right.second;
    const double antidiagonal = right.first * left.second;
    if (equalProducts(diagonal, antidiagonal)) {
        const bool contradiction =
            (left.first == 0 && left.second == 0 && left.rhs != 0) ||
            (right.first == 0 && right.second == 0 && right.rhs != 0) ||
            !equalProducts(left.rhs * right.second, right.rhs * left.second) ||
            !equalProducts(left.first * right.rhs, right.first * left.rhs);
        label = contradiction ? "No solution" : "No unique solution";
        return {NAN, -1};
    }

    const double determinant = diagonal - antidiagonal;
    double firstValue = (left.rhs * right.second - right.rhs * left.second) / determinant;
    secondValue = (left.first * right.rhs - right.first * left.rhs) / determinant;
    if (!isfinite(firstValue) || !isfinite(secondValue)) {
        label = "Overflow";
        return {NAN, -1};
    }
    if (firstValue == 0) firstValue = 0;
    if (secondValue == 0) secondValue = 0;
    label = String(firstVariable) + " ";
    return {firstValue, -1};
}

} // namespace SystemDetail

inline Result solveSystem(const String& input, bool degrees, double ans, bool hasAns,
                          String& label, char& secondVariable, double& secondValue) {
    int separator = systemSeparator(input);
    if (separator < 0) return {NAN, 0};
    int extra = systemSeparator(input, separator + 1);
    if (extra >= 0) return {NAN, extra};

    char variables[2] = {};
    int count = SystemDetail::collectVariables(input, variables);

    SystemDetail::Row rows[2];
    const int starts[] = {0, separator + 1};
    const int ends[] = {separator, (int)input.length()};
    for (int i = 0; i < 2; ++i) {
        const String equation = input.substring(starts[i], ends[i]);
        SystemDetail::Row& row = rows[i];
        Parser parser(equation.c_str(), degrees, ans, hasAns);
        int at = parser.affine(variables[0], variables[1], row.first, row.second, row.rhs);
        if (at >= 0) return {NAN, starts[i] + at, parser.hasOverflow()};
    }
    if (count != 2) {
        label = "Need two variables";
        return {NAN, -1};
    }
    secondVariable = variables[1];
    return SystemDetail::solveRows(rows[0], rows[1], variables[0], label, secondValue);
}

} // namespace Engine

#pragma once

// Recover short fractions only within floating-point roundoff.
inline String fractionLabel(const String& input, double value) {
    const double magnitude = fabs(value);
    if (magnitude >= 1e9 || magnitude == floor(magnitude)) return "";
    double remainder = magnitude;
    int64_t prevNum = 0, num = 1, prevDen = 1, den = 0;
    constexpr int maxDen = 10000;
    while (remainder <= maxDen || den == 0) {
        const int64_t whole = int64_t(remainder);
        const int64_t nextDen = whole * den + prevDen;
        if (nextDen > maxDen) break;
        const int64_t nextNum = whole * num + prevNum;
        prevNum = num;
        prevDen = den;
        num = nextNum;
        den = nextDen;
        const double difference = fabs(magnitude - double(num) / den);
        if (difference <= fmin(1e-12, magnitude * 8 * __DBL_EPSILON__)) {
            if (den == 1) break;
            char fraction[32];
            snprintf(fraction, sizeof(fraction), "%lld/%lld",
                     (long long)(value < 0 ? -num : num), (long long)den);
            String compact = input;
            compact.replace(" ", "");
            compact.replace("(", "");
            compact.replace(")", "");
            if (compact == fraction) break;
            return String(fraction);
        }
        if (remainder == whole) break;
        remainder = 1.0 / (remainder - whole);
    }
    return "";
}

inline Engine::Result evaluateFormula(const String& expression, bool degrees,
                                      double answer, bool hasAnswer, String& label) {
    Engine::Result value;
    if (Engine::systemSeparator(expression) >= 0) {
        char secondVariable = 0;
        double secondValue = 0;
        value = Engine::solveSystem(expression, degrees, answer, hasAnswer, label, secondVariable, secondValue);
        if (value.error < 0 && isfinite(value.value)) {
            char pair[64];
            snprintf(pair, sizeof(pair), "= %.10g, %c = %.10g", value.value, secondVariable, secondValue);
            label += pair;
        }
    } else {
        Engine::Solutions solutions{};
        value = Engine::Parser(expression.c_str(), degrees, answer, hasAnswer).run(&label, &solutions);
        if (value.error >= 0 && !value.overflow && expression.indexOf('=') < 0) {
            auto simplified = Engine::simplify(expression.c_str(), degrees, answer, hasAnswer);
            if (simplified.supported) {
                label = simplified.value;
                if (simplified.domain.length()) {
                    label += "   ";
                    label += simplified.domain;
                }
                value = {NAN, -1};
            }
        }
    }
    if (value.error < 0 && isfinite(value.value) && !label.length()) {
        char decimal[32];
        snprintf(decimal, sizeof(decimal), "= %.10g", value.value);
        String fraction = fractionLabel(expression, value.value);
        label = fraction.length() ? "= " + fraction + " " + decimal : String(decimal);
    }
    return value;
}

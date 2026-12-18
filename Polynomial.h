#pragma once

#include <float.h>
#include <math.h>

namespace Engine {

struct Polynomial {
    static constexpr int limit = 8;
    double coefficients[limit + 1] = {};
    int degree = 0;
    bool nonlinear = false;

    Polynomial(double constant = 0) { coefficients[0] = constant; }

    static Polynomial unsupported() {
        Polynomial result;
        result.nonlinear = true;
        return result;
    }

    bool dependsOnVariable() const { return degree || nonlinear; }

    void trim() {
        while (degree && coefficients[degree] == 0) --degree;
    }

    Polynomial scaled(double scale) const {
        Polynomial result = *this;
        for (int i = 0; i <= degree; ++i) result.coefficients[i] *= scale;
        result.trim();
        return result;
    }

    Polynomial added(const Polynomial& other, double sign = 1) const {
        if (nonlinear || other.nonlinear) return unsupported();
        Polynomial result = *this;
        if (other.degree > degree) result.degree = other.degree;
        for (int i = 0; i <= other.degree; ++i)
            result.coefficients[i] += sign * other.coefficients[i];
        result.trim();
        return result;
    }

    Polynomial multiplied(const Polynomial& other) const {
        if (nonlinear || other.nonlinear || degree + other.degree > limit)
            return unsupported();
        Polynomial result;
        result.degree = degree + other.degree;
        for (int i = 0; i <= degree; ++i)
            for (int j = 0; j <= other.degree; ++j)
                result.coefficients[i + j] += coefficients[i] * other.coefficients[j];
        result.trim();
        return result;
    }
};

inline double polynomialValue(const Polynomial& p, double x, double& magnitude) {
    // Evaluate p(x) / |x|^degree when |x| > 1 to keep large search bounds finite.
    double value;
    if (fabs(x) <= 1) {
        value = p.coefficients[p.degree];
        magnitude = fabs(value);
        for (int i = p.degree - 1; i >= 0; --i) {
            value = fma(value, x, p.coefficients[i]);
            magnitude = magnitude * fabs(x) + fabs(p.coefficients[i]);
        }
    } else {
        double inv = 1 / x;
        value = p.coefficients[0];
        magnitude = fabs(value);
        for (int i = 1; i <= p.degree; ++i) {
            value = fma(value, inv, p.coefficients[i]);
            magnitude = magnitude * fabs(inv) + fabs(p.coefficients[i]);
        }
        if (x < 0 && p.degree % 2) value = -value;
    }
    return value;
}

inline int polynomialRoots(const Polynomial& p, double* roots) {
    const double leading = p.coefficients[p.degree];
    if (p.degree == 1) {
        double root = -p.coefficients[0] / leading;
        if (!isfinite(root)) return 0;
        roots[0] = root == 0 ? 0 : root;
        return 1;
    }
    if (p.degree == 2) {
        const double scale = fmax(fabs(leading),
            fmax(fabs(p.coefficients[1]), fabs(p.coefficients[0])));
        int exponent;
        frexp(scale, &exponent);
        const double a = scalbn(leading, -exponent), b = scalbn(p.coefficients[1], -exponent);
        const double c = scalbn(p.coefficients[0], -exponent);
        if (a != 0) {
            const double product = 4 * a * c;
            const double discriminant = fma(b, b, -product) - fma(4 * a, c, -product);
            if (discriminant < 0) return 0;
            if (discriminant == 0) {
                roots[0] = -b / (2 * a);
                if (roots[0] == 0) roots[0] = 0;
                return isfinite(roots[0]) ? 1 : 0;
            }
            const double q = -0.5 * (b + copysign(sqrt(discriminant), b));
            const double first = q / a, second = c / q;
            int count = 0;
            if (isfinite(fmin(first, second))) roots[count++] = fmin(first, second);
            if (first != second && isfinite(fmax(first, second))) roots[count++] = fmax(first, second);
            return count;
        }
    }

    Polynomial derivative;
    derivative.degree = p.degree - 1;
    for (int i = 1; i <= p.degree; ++i) derivative.coefficients[i - 1] = p.coefficients[i] * (double(i) / p.degree);
    double critical[Polynomial::limit];
    int criticalCount = polynomialRoots(derivative, critical);
    double bound = 1;
    for (int i = 0; i < p.degree; ++i)
        bound = fmax(bound, 1 + fabs(p.coefficients[i] / leading));
    if (!isfinite(bound)) bound = DBL_MAX;

    int count = 0;
    double magnitude;
    double left = -bound;
    double leftValue = polynomialValue(p, left, magnitude);
    for (int i = 0; i <= criticalCount; ++i) {
        const double right = i == criticalCount ? bound : critical[i];
        if (right <= left) continue;
        if (right > bound) break;
        const double rightValue = polynomialValue(p, right, magnitude);
        const bool tangent = i < criticalCount && fabs(rightValue) <= 16 * DBL_EPSILON * magnitude;
        if (leftValue && rightValue && !tangent && signbit(leftValue) != signbit(rightValue)) {
            double lo = left, hi = right;
            for (int j = 0; j < 2100; ++j) {
                double middle = lo * 0.5 + hi * 0.5;
                if (middle == lo || middle == hi) break;
                double value = polynomialValue(p, middle, magnitude);
                if (!value) { lo = hi = middle; break; }
                if (signbit(value) == signbit(leftValue)) lo = middle;
                else hi = middle;
            }
            roots[count++] = lo * 0.5 + hi * 0.5;
        }
        if (tangent || !rightValue) roots[count++] = right;
        left = right;
        leftValue = tangent ? 0 : rightValue;
    }
    return count;
}

} // namespace Engine

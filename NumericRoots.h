#pragma once

#include <float.h>
#include <math.h>

namespace NumericRoots {

constexpr int Capacity = 16;
constexpr int ScanSteps = 800;
constexpr int EvaluationLimit = 12000;

struct Result {
    double values[Capacity] = {};
    int count = 0;
    bool more = false;
    bool zeroInterval = false;
    bool sampledFinite = false;
    bool sampledNonzero = false;
    bool budgetExhausted = false;
    double lower;
    double upper;

    Result(double start, double end) : lower(start), upper(end) {}

    void add(double x) {
        int index = 0;
        while (index < count && values[index] < x) ++index;
        double tolerance = 1e-7 + 1e-12 * fabs(x);
        if ((index < count && fabs(values[index] - x) <= tolerance) ||
            (index && fabs(values[index - 1] - x) <= tolerance)) return;
        if (count == Capacity) {
            more = true;
            return;
        }
        ++count;
        for (int i = count - 1; i > index; --i) values[i] = values[i - 1];
        values[index] = x;
    }
};

struct Sample {
    double x;
    double y;
};

template<typename Evaluate>
struct EvaluationBudget {
    const Evaluate& evaluate;
    int remaining = EvaluationLimit;
    bool exhausted = false;

    explicit EvaluationBudget(const Evaluate& function) : evaluate(function) {}

    double operator()(double x) {
        if (!remaining) {
            exhausted = true;
            return NAN;
        }
        --remaining;
        return evaluate(x);
    }
};

template<typename Evaluate>
void accept(Result& result, Evaluate& evaluate, Sample best,
            double scale, double tolerance) {
    if (!isfinite(best.y) || (best.y != 0 && fabs(best.y) > scale * tolerance)) return;
    if (best.y == 0) {
        double offset = 1e-5 * (1 + fabs(best.x));
        if ((best.x - offset >= result.lower && evaluate(best.x - offset) == 0) ||
            (best.x + offset <= result.upper && evaluate(best.x + offset) == 0)) {
            result.zeroInterval = true;
        }
    }
    result.add(best.x);
}

template<typename Evaluate>
void bracket(Result& result, Evaluate& evaluate, Sample left, Sample right) {
    if (!left.y || !right.y || ((left.y < 0) == (right.y < 0))) return;
    double scale = fmin(fabs(left.y), fabs(right.y));
    Sample best = fabs(left.y) < fabs(right.y) ? left : right;
    for (int iteration = 0; iteration < 56; ++iteration) {
        double x = left.x + (right.x - left.x) * 0.5;
        if (x == left.x || x == right.x) break;
        Sample middle = {x, evaluate(x)};
        if (!isfinite(middle.y)) return;
        if (fabs(middle.y) < fabs(best.y)) best = middle;
        if (middle.y == 0) break;
        if ((middle.y < 0) == (left.y < 0)) left = middle;
        else right = middle;
    }
    accept(result, evaluate, best, scale, 1e-8);
}

template<typename Evaluate>
void minimum(Result& result, Evaluate& evaluate,
             Sample left, Sample center, Sample right) {
    double scale = fmin(fabs(left.y), fabs(right.y));
    double centerMagnitude = fabs(center.y);
    if (centerMagnitude == 0 || centerMagnitude > scale ||
        centerMagnitude == fmax(fabs(left.y), fabs(right.y))) return;
    Sample best = center;
    for (int iteration = 0; iteration < 56; ++iteration) {
        double roomLeft = best.x - left.x;
        double roomRight = right.x - best.x;
        bool sampleLeft = roomLeft > roomRight;
        double x = best.x + (sampleLeft ? -roomLeft : roomRight) * 0.5;
        if (x == best.x) break;
        Sample probe = {x, evaluate(x)};
        if (isfinite(probe.y) && fabs(probe.y) < fabs(best.y)) {
            if (sampleLeft) right = best;
            else left = best;
            best = probe;
            if (best.y == 0) break;
        } else if (sampleLeft) {
            left = probe;
        } else {
            right = probe;
        }
    }
    accept(result, evaluate, best, scale, 1e-8);
}

template<typename Evaluate>
void domainBoundary(Result& result, Evaluate& evaluate, Sample finite,
                    Sample invalid) {
    double scale = fabs(finite.y);
    if (scale == 0) return;
    for (int iteration = 0; iteration < 56; ++iteration) {
        double x = finite.x + (invalid.x - finite.x) * 0.5;
        if (x == finite.x || x == invalid.x) break;
        Sample probe = {x, evaluate(x)};
        if (isfinite(probe.y)) {
            bracket(result, evaluate, finite, probe);
            finite = probe;
        } else {
            invalid = probe;
        }
    }
    // At a square-root boundary, an ulp in x can become its square root in y.
    accept(result, evaluate, finite, scale, 1e-6);
}

struct Scan {
    Sample previous = {0, NAN};
    Sample older = {0, NAN};
    bool started = false;

    template<typename Evaluate>
    void append(Result& result, Evaluate& evaluate, Sample current) {
        bool hasPrevious = started && isfinite(previous.y);
        if (isfinite(current.y)) {
            result.sampledFinite = true;
            if (current.y == 0) {
                if (hasPrevious && previous.y == 0) result.zeroInterval = true;
                else accept(result, evaluate, current, 0, 0);
            } else {
                result.sampledNonzero = true;
            }
            if (hasPrevious) {
                bracket(result, evaluate, previous, current);
                if (isfinite(older.y)) {
                    if (older.x < current.x) minimum(result, evaluate, older, previous, current);
                    else minimum(result, evaluate, current, previous, older);
                }
            } else if (started) {
                domainBoundary(result, evaluate, current, previous);
            }
        } else if (hasPrevious) {
            domainBoundary(result, evaluate, previous, current);
        }
        older = previous;
        previous = current;
        started = true;
    }
};

template<typename Evaluate>
Result solve(const Evaluate& evaluate, double lower, double upper) {
    Result result(lower, lower);
    EvaluationBudget<Evaluate> budget(evaluate);
    Scan scan;
    for (int i = 0; i <= ScanSteps && budget.remaining; ++i) {
        double fraction = double(i) / ScanSteps;
        double x = i == ScanSteps ? upper : lower * (1 - fraction) + upper * fraction;
        result.upper = x;
        scan.append(result, budget, {x, budget(x)});
    }
    result.budgetExhausted = budget.exhausted || result.upper < upper;
    return result;
}

template<typename Evaluate>
Result solve(const Evaluate& evaluate) {
    Result result(0, 0);
    EvaluationBudget<Evaluate> budget(evaluate);
    Scan positive;
    Scan negative;
    Sample origin = {0, budget(0)};
    positive.append(result, budget, origin);
    negative = positive;

    // Preserve the central sampling density and sample wider shells as x grows.
    double start = 0;
    double end = 100;
    int steps = ScanSteps / 2;
    while (budget.remaining && !result.more) {
        for (int i = 1; i <= steps && budget.remaining && !result.more; ++i) {
            double x = i == steps ? end : start + (end - start) * (double(i) / steps);
            result.upper = x;
            positive.append(result, budget, {x, budget(x)});
            if (!budget.remaining || result.more) break;
            result.lower = -x;
            negative.append(result, budget, {-x, budget(-x)});
        }
        if (end == DBL_MAX) break;
        start = end;
        end = end <= DBL_MAX / 4 ? end * 4 : DBL_MAX;
        steps = 8;
    }
    result.budgetExhausted = budget.exhausted || (!budget.remaining && result.lower > -DBL_MAX);
    return result;
}

}  // namespace NumericRoots

#pragma once

#include <math.h>
#include "Polynomial.h"

namespace Engine {

struct Inverse {
    enum Operation { None, SquareRoot, Absolute, NaturalLog, CommonLog, Power, Exponential, Reciprocal };
    Operation operation = None;
    int start = -1, end = -1;
    double slope = 0, offset = 0, constant = 0;

    void capture(Operation op, int begin, int finish, const Polynomial& affine, double parameter = 0) {
        if (operation != None || affine.nonlinear || affine.degree != 1) return;
        operation = op;
        start = begin;
        end = finish;
        slope = affine.coefficients[1];
        offset = affine.coefficients[0];
        constant = parameter;
    }

    int candidates(double target, double* values) const {
        double first = 0, second = 0;
        int count = 1;
        switch (operation) {
            case None: return 0;
            case SquareRoot:
                if (target < 0) return 0;
                first = target * target;
                break;
            case Reciprocal:
                if (target == 0) return 0;
                first = constant / target;
                break;
            case Absolute:
                if (target < 0) return 0;
                first = -target;
                second = target;
                count = target == 0 ? 1 : 2;
                break;
            case NaturalLog: first = exp(target); break;
            case CommonLog: first = pow(10, target); break;
            case Exponential:
                if (target <= 0 || constant <= 0 || constant == 1) return 0;
                first = log(target) / log(constant);
                break;
            case Power: {
                if (constant == 0 || (constant < 0 && target == 0)) return 0;
                const bool integer = trunc(constant) == constant;
                const bool odd = integer && fmod(fabs(constant), 2) == 1;
                if (target < 0 && !odd) return 0;
                first = pow(fabs(target), 1 / constant);
                if (target < 0) first = -first;
                if (integer && !odd && first > 0) {
                    second = first;
                    first = -first;
                    count = 2;
                }
                break;
            }
        }

        values[0] = (first - offset) / slope;
        if (count == 2) {
            values[1] = (second - offset) / slope;
            if (values[0] == values[1]) return 1;
            if (values[0] > values[1]) {
                const double temp = values[0];
                values[0] = values[1];
                values[1] = temp;
            }
        }
        return count;
    }
};

} // namespace Engine

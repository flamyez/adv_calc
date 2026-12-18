#pragma once

#include "Engine.h"

namespace Graph {

struct Segment {
    int16_t x0, y0, x1, y1;
};

class State {
    static constexpr double radianHalfX = 6.283185307179586;
    static constexpr double degreeHalfX = 360;
    static constexpr double defaultHalfY = 1.5;
    static constexpr int maxWidth = 240;
    static constexpr int maxSubdivisionDepth = 3;
    // The finest midpoint probe is at 1/16 of a pixel. Cache world-space
    // ordinates, including undefined samples, independently of vertical clipping.
    static constexpr int subdivisions = 2 << maxSubdivisionDepth;
    struct Samples { uint32_t known = 0; double y[subdivisions]; };
    Samples columns[maxWidth];
    int head = 0;
    bool rebuild = true;
    static constexpr double zoomFactor = 1.5;
    bool degrees = false;
    double ans = 0;
    bool hasAns = false;
    bool contextSet = false;
    bool dirty = true;
    int cachedWidth = 0;
    int cachedHeight = 0;
    int cachedCount = 0;
    Segment cachedSegments[(maxWidth - 1) * (1 << maxSubdivisionDepth)];

    double sampleScreenY(double left, double step, double pixel, int height) {
        const int tick = int(pixel * subdivisions);
        const int column = tick / subdivisions, index = tick % subdivisions;
        Samples& slot = columns[(head + column) % cachedWidth];
        const uint32_t bit = 1u << index;
        if (!(slot.known & bit)) {
            double y;
            slot.y[index] = sampleAt(left + pixel * step, y) ? y : NAN;
            slot.known |= bit;
        }
        return (0.5 - (slot.y[index] - centerY) / halfY * 0.5) * (height - 1);
    }

    static bool clip(double x0, double x1, int height, double y0, double y1,
                     Segment& segment) {
        const double bottom = height - 1;
        if ((y0 < 0 && y1 < 0) || (y0 > bottom && y1 > bottom)) return false;

        // Keep intersection arithmetic bounded even for very large finite values.
        y0 = fmax(-1e12, fmin(1e12, y0));
        y1 = fmax(-1e12, fmin(1e12, y1));
        const double clippedY0 = fmax(0, fmin(bottom, y0));
        const double clippedY1 = fmax(0, fmin(bottom, y1));
        const double dy = y1 - y0;
        const double clippedX0 = dy == 0 ? x0 : x0 + (x1 - x0) * ((clippedY0 - y0) / dy);
        const double clippedX1 = dy == 0 ? x1 : x0 + (x1 - x0) * ((clippedY1 - y0) / dy);
        segment = {(int16_t)lround(clippedX0), (int16_t)lround(clippedY0),
                   (int16_t)lround(clippedX1), (int16_t)lround(clippedY1)};
        return true;
    }

    void trace(double left, double step, int height, double x0, double x1,
               double y0, double y1, int depth) {
        const double middleX = (x0 + x1) * 0.5;
        const double middleY = sampleScreenY(left, step, middleX, height);
        const bool valid0 = isfinite(y0);
        const bool valid1 = isfinite(y1);
        const bool validMiddle = isfinite(middleY);
        if (valid0 && valid1 && validMiddle) {
            const double chordMiddle = y0 * 0.5 + y1 * 0.5;
            const double tolerance = fmax(1.5, fmin(0.1 * fabs(y1 - y0), height * 0.125));
            if (fabs(middleY - chordMiddle) <= tolerance) {
                Segment segment;
                if (clip(x0, x1, height, y0, y1, segment)) {
                    cachedSegments[cachedCount++] = segment;
                }
                return;
            }
        }

        // Resolve curvature and domain boundaries locally, leaving any
        // unresolved jump or pole disconnected at the finest scale.
        if (depth == maxSubdivisionDepth || (!valid0 && !valid1 && !validMiddle)) return;
        trace(left, step, height, x0, middleX, y0, middleY, depth + 1);
        trace(left, step, height, middleX, x1, middleY, y1, depth + 1);
    }

public:
    String formula = "Sin(x)";
    int error = -1;
    double centerX = 0;
    double centerY = 0;
    double halfX = radianHalfX;
    double halfY = defaultHalfY;

    void setContext(bool deg, double last, bool available) {
        if (!contextSet) {
            contextSet = true;
            if (halfX == radianHalfX && deg) halfX = degreeHalfX;
        }
        if (degrees != deg || hasAns != available || (available && ans != last))
            dirty = true;
        degrees = deg;
        ans = last;
        hasAns = available;
    }

    bool submit(const String& input, bool deg, double last, bool available) {
        setContext(deg, last, available);
        error = Engine::Parser(input.c_str(), degrees, ans, hasAns).graphCheck().error;
        if (error >= 0) return false;
        if (formula != input) {
            formula = input;
            dirty = true;
        }
        return true;
    }

    void panPixels(int dx, int dy, int width, int height) {
        if (width < 2 || height < 2 || (!dx && !dy)) return;
        centerX += dx * (2 * halfX / (width - 1));
        centerY += dy * (2 * halfY / (height - 1));
        rebuild = true;
        if (dirty || width != cachedWidth || abs(dx) >= width) {
            dirty = true;
            return;
        }
        head = (head + dx + width) % width;
        const int first = dx > 0 ? width - dx : 0;
        for (int i = first; i < first + abs(dx); ++i)
            columns[(head + i) % width].known = 0;
    }

    void zoom(bool in) {
        const double factor = in ? 1 / zoomFactor : zoomFactor;
        const double nextHalfX = halfX * factor;
        if (nextHalfX < 1e-4 || nextHalfX > 1e6) return;
        halfX = nextHalfX;
        halfY *= factor;
        dirty = true;
    }

    void resetView() {
        centerX = centerY = 0;
        halfX = degrees ? degreeHalfX : radianHalfX;
        halfY = defaultHalfY;
        dirty = true;
    }

    bool sampleAt(double x, double& y) const {
        const Engine::Result result = Engine::Parser(formula.c_str(), degrees, ans, hasAns).graphSample(x);
        if (result.error >= 0 || !isfinite(result.value)) return false;
        y = result.value;
        return true;
    }

    const Segment* segments(int width, int height, int& count) {
        count = 0;
        if (width < 2 || width > maxWidth || height < 2) return cachedSegments;
        if (dirty || rebuild || width != cachedWidth || height != cachedHeight) {
            if (dirty || width != cachedWidth) {
                head = 0;
                for (int i = 0; i < width; ++i) columns[i].known = 0;
            }
            rebuild = false;
            cachedWidth = width;
            cachedHeight = height;
            cachedCount = 0;
            dirty = false;

            const double left = centerX - halfX;
            const double step = 2 * halfX / (width - 1);
            double y0 = sampleScreenY(left, step, 0, height);
            for (int column = 0; column < width - 1; ++column) {
                const double y1 = sampleScreenY(left, step, column + 1, height);
                trace(left, step, height, column, column + 1, y0, y1, 0);
                y0 = y1;
            }
        }
        count = cachedCount;
        return cachedSegments;
    }
};

}

#pragma once
#include "src/re/shared/peds/Ragdoll.h"
#include <algorithm>
#include <cmath>

namespace StorylandRagdoll {

inline Point add(Point a, Point b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Point subtract(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Point multiply(Point a, float value) { return {a.x * value, a.y * value, a.z * value}; }
inline float dot(Point a, Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Point cross(Point a, Point b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Point a) { return std::hypot(a.x, a.y, a.z); }
inline bool finite(Point a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
inline Point normalized(Point a, Point fallback = {0, 0, 1}) {
    const float size = length(a);
    return std::isfinite(size) && size > .000001f ? multiply(a, 1.0f / size) : fallback;
}
inline Point limited(Point a, float maximum) {
    const float size = length(a);
    if (!std::isfinite(size)) return {};
    return size > maximum && size > 0 ? multiply(a, maximum / size) : a;
}
inline Point position(const Matrix& matrix) { return {matrix[12], matrix[13], matrix[14]}; }
inline Matrix identity() { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }
inline bool finite(const Matrix& matrix) {
    return std::all_of(matrix.begin(), matrix.end(), [](float value) { return std::isfinite(value); });
}
inline Matrix product(const Matrix& first, const Matrix& second) {
    Matrix result{};
    for (unsigned column = 0; column < 4; ++column)
        for (unsigned row = 0; row < 4; ++row)
            for (unsigned index = 0; index < 4; ++index)
                result[column * 4 + row] += first[index * 4 + row] * second[column * 4 + index];
    return result;
}
inline Point vector(const Matrix& matrix, Point point) {
    return {matrix[0] * point.x + matrix[4] * point.y + matrix[8] * point.z,
        matrix[1] * point.x + matrix[5] * point.y + matrix[9] * point.z,
        matrix[2] * point.x + matrix[6] * point.y + matrix[10] * point.z};
}
inline Point transform(const Matrix& matrix, Point point) { return add(vector(matrix, point), position(matrix)); }
inline bool inverse(const Matrix& matrix, Matrix& result) {
    const Point x{matrix[0], matrix[1], matrix[2]};
    const Point y{matrix[4], matrix[5], matrix[6]};
    const Point z{matrix[8], matrix[9], matrix[10]};
    const auto first = cross(y, z), second = cross(z, x), third = cross(x, y);
    const float determinant = dot(x, first);
    if (!finite(matrix) || !std::isfinite(determinant) || std::abs(determinant) < .0000001f) return false;
    const float scale = 1.0f / determinant;
    result = {first.x * scale, second.x * scale, third.x * scale, 0,
        first.y * scale, second.y * scale, third.y * scale, 0,
        first.z * scale, second.z * scale, third.z * scale, 0, 0, 0, 0, 1};
    const auto origin = multiply(vector(result, position(matrix)), -1);
    result[12] = origin.x; result[13] = origin.y; result[14] = origin.z;
    return finite(result);
}
inline Matrix basis(Point right, Point up) {
    up = normalized(up);
    right = normalized(subtract(right, multiply(up, dot(right, up))),
        normalized(cross(std::abs(up.z) < .9f ? Point{0, 0, 1} : Point{0, 1, 0}, up), {1, 0, 0}));
    const auto forward = normalized(cross(up, right), {0, 1, 0});
    return {right.x, right.y, right.z, 0, forward.x, forward.y, forward.z, 0,
        up.x, up.y, up.z, 0, 0, 0, 0, 1};
}
inline Matrix rotationBetween(Point from, Point to) {
    from = normalized(from); to = normalized(to);
    const float cosine = std::clamp(dot(from, to), -1.0f, 1.0f);
    if (cosine > .999999f) return identity();
    Point axis = cross(from, to);
    if (cosine < -.99999f)
        axis = cross(from, std::abs(from.x) < .8f ? Point{1, 0, 0} : Point{0, 1, 0});
    axis = normalized(axis, {1, 0, 0});
    const float sine = cosine < -.99999f ? 0 : std::sqrt(std::max(0.0f, 1 - cosine * cosine));
    const float remaining = 1 - cosine;
    const float x = axis.x, y = axis.y, z = axis.z;
    return {cosine + x*x*remaining, y*x*remaining + z*sine, z*x*remaining - y*sine, 0,
        x*y*remaining - z*sine, cosine + y*y*remaining, z*y*remaining + x*sine, 0,
        x*z*remaining + y*sine, y*z*remaining - x*sine, cosine + z*z*remaining, 0,
        0, 0, 0, 1};
}
inline Matrix axisStretch(Point axis, float axial, float radial) {
    axis = normalized(axis);
    Matrix result = identity();
    const float components[]{axis.x, axis.y, axis.z};
    for (unsigned column = 0; column < 3; ++column)
        for (unsigned row = 0; row < 3; ++row)
            result[column*4+row] = (column == row ? radial : 0) +
                (axial - radial) * components[column] * components[row];
    return result;
}

using Quaternion = std::array<float, 4>;
inline Quaternion quaternion(const Matrix& matrix) {
    const auto x = normalized({matrix[0], matrix[1], matrix[2]}, {1, 0, 0});
    const auto y = normalized(subtract({matrix[4], matrix[5], matrix[6]},
        multiply(x, dot(x, {matrix[4], matrix[5], matrix[6]}))), {0, 1, 0});
    const auto z = normalized(cross(x, y));
    const float trace = x.x + y.y + z.z;
    Quaternion result{};
    if (trace > 0) {
        const float scale = std::sqrt(trace + 1.0f) * 2;
        result = {(y.z-z.y)/scale, (z.x-x.z)/scale, (x.y-y.x)/scale, scale*.25f};
    } else if (x.x > y.y && x.x > z.z) {
        const float scale = std::sqrt(std::max(.000001f, 1+x.x-y.y-z.z)) * 2;
        result = {scale*.25f, (y.x+x.y)/scale, (z.x+x.z)/scale, (y.z-z.y)/scale};
    } else if (y.y > z.z) {
        const float scale = std::sqrt(std::max(.000001f, 1+y.y-x.x-z.z)) * 2;
        result = {(y.x+x.y)/scale, scale*.25f, (z.y+y.z)/scale, (z.x-x.z)/scale};
    } else {
        const float scale = std::sqrt(std::max(.000001f, 1+z.z-x.x-y.y)) * 2;
        result = {(z.x+x.z)/scale, (z.y+y.z)/scale, scale*.25f, (x.y-y.x)/scale};
    }
    const float magnitude = std::sqrt(result[0]*result[0]+result[1]*result[1]+result[2]*result[2]+result[3]*result[3]);
    if (!(magnitude > .000001f)) return {0, 0, 0, 1};
    for (auto& value : result) value /= magnitude;
    return result;
}
inline Matrix blendFrame(const Matrix& first, const Matrix& second, float weight) {
    auto a = quaternion(first), b = quaternion(second);
    float cosine = 0;
    for (unsigned index = 0; index < 4; ++index) cosine += a[index] * b[index];
    if (cosine < 0) for (auto& value : b) value = -value;
    Quaternion q{};
    float magnitude = 0;
    for (unsigned index = 0; index < 4; ++index) {
        q[index] = a[index] + (b[index]-a[index])*weight;
        magnitude += q[index]*q[index];
    }
    magnitude = std::sqrt(std::max(.000001f, magnitude));
    for (auto& value : q) value /= magnitude;
    const float x=q[0], y=q[1], z=q[2], w=q[3];
    Matrix result{1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w), 0,
        2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w), 0,
        2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y), 0, 0, 0, 0, 1};
    for (unsigned column = 0; column < 3; ++column) {
        const size_t offset = column*4;
        const float oldScale = std::hypot(first[offset], first[offset+1], first[offset+2]);
        const float newScale = std::hypot(second[offset], second[offset+1], second[offset+2]);
        const float scale = oldScale + (newScale-oldScale)*weight;
        for (unsigned row = 0; row < 3; ++row) result[offset+row] *= scale;
    }
    for (unsigned row = 12; row < 15; ++row) result[row] = first[row]+(second[row]-first[row])*weight;
    return result;
}

}

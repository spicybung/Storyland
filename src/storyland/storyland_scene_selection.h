#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace StorylandSceneSelection {

using Point = std::array<double, 3>;
using Matrix = std::array<double, 16>;

struct Ray {
    Point origin{};
    Point direction{};
    double length = 0;
};

inline Matrix multiply(const Matrix& left, const Matrix& right) {
    Matrix result{};
    for (size_t column = 0; column < 4; ++column)
        for (size_t row = 0; row < 4; ++row)
            for (size_t index = 0; index < 4; ++index)
                result[column * 4 + row] += left[index * 4 + row] * right[column * 4 + index];
    return result;
}

inline bool inverse(const Matrix& matrix, Matrix& result) {
    double rows[4][8]{};
    for (size_t row = 0; row < 4; ++row) {
        for (size_t column = 0; column < 4; ++column) {
            const double value = matrix[column * 4 + row];
            if (!std::isfinite(value)) return false;
            rows[row][column] = value;
        }
        rows[row][row + 4] = 1;
    }
    for (size_t column = 0; column < 4; ++column) {
        size_t pivot = column;
        for (size_t row = column + 1; row < 4; ++row)
            if (std::abs(rows[row][column]) > std::abs(rows[pivot][column])) pivot = row;
        if (std::abs(rows[pivot][column]) < 1e-14) return false;
        if (pivot != column)
            for (size_t index = 0; index < 8; ++index) std::swap(rows[pivot][index], rows[column][index]);
        const double divisor = rows[column][column];
        for (double& value : rows[column]) value /= divisor;
        for (size_t row = 0; row < 4; ++row) {
            if (row == column) continue;
            const double factor = rows[row][column];
            for (size_t index = 0; index < 8; ++index) rows[row][index] -= factor * rows[column][index];
        }
    }
    for (size_t row = 0; row < 4; ++row)
        for (size_t column = 0; column < 4; ++column) {
            const double value = rows[row][column + 4];
            if (!std::isfinite(value)) return false;
            result[column * 4 + row] = value;
        }
    return true;
}

inline bool transformPoint(const Matrix& matrix, const Point& point, Point& result) {
    const double w = matrix[3] * point[0] + matrix[7] * point[1] + matrix[11] * point[2] + matrix[15];
    if (!std::isfinite(w) || std::abs(w) < 1e-14) return false;
    for (size_t axis = 0; axis < 3; ++axis) {
        result[axis] = (matrix[axis] * point[0] + matrix[4 + axis] * point[1] +
            matrix[8 + axis] * point[2] + matrix[12 + axis]) / w;
        if (!std::isfinite(result[axis])) return false;
    }
    return true;
}

inline bool screenRay(double x, double y, int clientHeight, const std::array<int, 4>& viewport,
    const Matrix& view, const Matrix& projection, Ray& result) {
    const double openGlY = double(clientHeight) - y - 0.5;
    const double openGlX = x + 0.5;
    if (clientHeight <= 0 || viewport[2] <= 0 || viewport[3] <= 0 ||
        openGlX < viewport[0] || openGlX >= viewport[0] + viewport[2] ||
        openGlY < viewport[1] || openGlY >= viewport[1] + viewport[3]) return false;
    Matrix unproject{};
    if (!inverse(multiply(projection, view), unproject)) return false;
    const double ndcX = 2 * (openGlX - viewport[0]) / viewport[2] - 1;
    const double ndcY = 2 * (openGlY - viewport[1]) / viewport[3] - 1;
    Point farPoint{};
    if (!transformPoint(unproject, {ndcX, ndcY, -1}, result.origin) ||
        !transformPoint(unproject, {ndcX, ndcY, 1}, farPoint)) return false;
    double lengthSquared = 0;
    for (size_t axis = 0; axis < 3; ++axis) {
        result.direction[axis] = farPoint[axis] - result.origin[axis];
        lengthSquared += result.direction[axis] * result.direction[axis];
    }
    result.length = std::sqrt(lengthSquared);
    if (!std::isfinite(result.length) || result.length < 1e-12) return false;
    for (double& value : result.direction) value /= result.length;
    return true;
}

inline bool localRay(const Ray& world, const Matrix& transform, Ray& local) {
    Matrix undo{};
    if (!inverse(transform, undo) || !transformPoint(undo, world.origin, local.origin)) return false;
    for (size_t axis = 0; axis < 3; ++axis) {
        local.direction[axis] = undo[axis] * world.direction[0] +
            undo[4 + axis] * world.direction[1] + undo[8 + axis] * world.direction[2];
        if (!std::isfinite(local.direction[axis])) return false;
    }
    // Retain the world-distance parameter when an instance has nonuniform scale.
    local.length = world.length;
    return true;
}

inline bool boundsHit(const Ray& ray, const Point& minimum, const Point& maximum,
    double nearest = std::numeric_limits<double>::max()) {
    double begin = 0, end = std::min(ray.length, nearest);
    for (size_t axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(minimum[axis]) || !std::isfinite(maximum[axis]) || minimum[axis] > maximum[axis]) return false;
        if (std::abs(ray.direction[axis]) < 1e-14) {
            if (ray.origin[axis] < minimum[axis] || ray.origin[axis] > maximum[axis]) return false;
            continue;
        }
        double first = (minimum[axis] - ray.origin[axis]) / ray.direction[axis];
        double last = (maximum[axis] - ray.origin[axis]) / ray.direction[axis];
        if (first > last) std::swap(first, last);
        begin = std::max(begin, first);
        end = std::min(end, last);
        if (begin > end) return false;
    }
    return true;
}

inline Point subtract(const Point& left, const Point& right) {
    return {left[0] - right[0], left[1] - right[1], left[2] - right[2]};
}

inline Point cross(const Point& left, const Point& right) {
    return {left[1] * right[2] - left[2] * right[1], left[2] * right[0] - left[0] * right[2],
        left[0] * right[1] - left[1] * right[0]};
}

inline double dot(const Point& left, const Point& right) {
    return left[0] * right[0] + left[1] * right[1] + left[2] * right[2];
}

inline bool triangleHit(const Ray& ray, const Point& a, const Point& b, const Point& c, double& nearest) {
    const auto first = subtract(b, a), second = subtract(c, a);
    const auto perpendicular = cross(ray.direction, second);
    const double determinant = dot(first, perpendicular);
    if (!std::isfinite(determinant) || std::abs(determinant) < 1e-12) return false;
    const auto offset = subtract(ray.origin, a);
    const double u = dot(offset, perpendicular) / determinant;
    if (u < -1e-9 || u > 1 + 1e-9) return false;
    const auto perpendicularOffset = cross(offset, first);
    const double v = dot(ray.direction, perpendicularOffset) / determinant;
    if (v < -1e-9 || u + v > 1 + 1e-9) return false;
    const double distance = dot(second, perpendicularOffset) / determinant;
    if (!std::isfinite(distance) || distance < 0 || distance > ray.length || distance >= nearest) return false;
    nearest = distance;
    return true;
}

template<class Vertices, class Triangles>
bool meshHit(const Ray& world, const Matrix& transform, const Point& minimum, const Point& maximum,
    const Vertices& vertices, const Triangles& triangles, double& nearest) {
    Ray ray;
    if (!localRay(world, transform, ray) || !boundsHit(ray, minimum, maximum, nearest)) return false;
    bool found = false;
    for (const auto& triangle : triangles) {
        if (triangle.a >= vertices.size() || triangle.b >= vertices.size() || triangle.c >= vertices.size()) continue;
        const auto& a = vertices[triangle.a];
        const auto& b = vertices[triangle.b];
        const auto& c = vertices[triangle.c];
        found = triangleHit(ray, {a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}, nearest) || found;
    }
    return found;
}

}

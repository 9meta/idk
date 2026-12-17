#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace vnc::game {

struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    [[nodiscard]] float length() const noexcept { return std::sqrt(x * x + y * y + z * z); }
    [[nodiscard]] float distance_to(const Vector3& other) const noexcept {
        return (*this - other).length();
    }
    [[nodiscard]] Vector3 operator-(const Vector3& other) const noexcept {
        return {x - other.x, y - other.y, z - other.z};
    }
};

struct Point2 {
    float x = 0.0f;
    float y = 0.0f;

    [[nodiscard]] float distance_to(const Point2& other) const noexcept {
        return std::sqrt((x - other.x) * (x - other.x) + (y - other.y) * (y - other.y));
    }
};

struct Size2 {
    float width = 0.0f;
    float height = 0.0f;
};

struct Box2 {
    Point2 min;
    Point2 max;

    [[nodiscard]] bool valid() const noexcept { return max.x > min.x && max.y > min.y; }
    [[nodiscard]] Point2 center() const noexcept {
        return {(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f};
    }
    [[nodiscard]] Size2 size() const noexcept { return {max.x - min.x, max.y - min.y}; }
    [[nodiscard]] bool contains(const Point2& point) const noexcept {
        return point.x >= min.x && point.x <= max.x && point.y >= min.y && point.y <= max.y;
    }
};

struct InstanceRef {
    std::uint64_t address = 0;

    [[nodiscard]] explicit operator bool() const noexcept { return address != 0; }
};

struct RigSnapshot {
    InstanceRef character;
    InstanceRef humanoid;
    InstanceRef root_part;
    InstanceRef head;
    Vector3 origin;
    Vector3 head_position;
    float health = 0.0f;
    float max_health = 0.0f;

    [[nodiscard]] float health_ratio() const noexcept {
        return max_health > 0.0f ? health / max_health : 0.0f;
    }
    [[nodiscard]] bool alive() const noexcept { return health > 0.0f && root_part.address != 0; }
    [[nodiscard]] Box2 box() const noexcept {
        return {{head_position.x - 1.0f, head_position.y - 2.0f},
                {head_position.x + 1.0f, head_position.y}};
    }
};

struct PlayerSnapshot {
    InstanceRef player;
    std::string name;
    RigSnapshot rig;
    float distance = 0.0f;
    bool local = false;
    bool visible = false;
};

using PlayerList = std::vector<PlayerSnapshot>;

}

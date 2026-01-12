#pragma once

#include <cstdint>
#include <compare>

#include <entt/entt.hpp>

namespace ecs
{

// Lightweight entity handle.
// Wraps entt::entity to avoid leaking EnTT types through most of the codebase.
class Entity
{
public:
    // Constructs a null/invalid handle.
    constexpr Entity() = default;

    explicit constexpr Entity(entt::entity handle) noexcept : handle_(handle) {}

    // Only checks for a non-null handle. It does not guarantee the entity
    // is still alive in a particular registry. Use World::alive() for that.
    [[nodiscard]] constexpr bool isValid() const noexcept { return handle_ != entt::null; }

    [[nodiscard]] constexpr entt::entity handle() const noexcept { return handle_; }

    // For debugging / logging only, do not persist or use for gameplay logic.
    [[nodiscard]] constexpr std::uint32_t id() const noexcept
    {
        return entt::to_integral(handle_);
    }

    // Explicit conversion prevents unintended implicit conversions, while still allowing
    // "contextual bool" use (if/while/for/! etc.).
    [[nodiscard]] explicit constexpr operator bool() const noexcept { return isValid(); }

    // These are not defined by default.
    // By defining these two we get all comparisons.
    constexpr bool operator==(const Entity&) const noexcept = default;
    constexpr auto operator<=>(const Entity&) const noexcept = default;

private:
    entt::entity handle_{ entt::null };
};

// Named null sentinel for readability.
inline constexpr Entity NullEntity{};

} // namespace ecs

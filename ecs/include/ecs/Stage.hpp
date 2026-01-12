#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ecs
{

// Stages define the order in which systems run each frame.
// Systems are grouped by stage and all systems in a stage complete
// before the next stage begins.
enum class Stage : uint8_t
{
    Input, // process user input
    Update, // main game logic, physics     
    PostUpdate, // post-update reactions (transform propagation)     
    PreRender, // prepare for rendering (culling, visibility, GPU uploads)        
    Render, // actual rendering       
    Count // number of stages (must be last)
};

constexpr size_t StageCount = static_cast<size_t>(Stage::Count); // as compile-time constant

// Get human-readable name for a stage for debugging/logging.
[[nodiscard]] constexpr std::string_view to_string(Stage stage) noexcept
{
    switch (stage)
    {
    case Stage::Input:
        return "Input";
    case Stage::Update:
        return "Update";
    case Stage::PostUpdate:
        return "PostUpdate";
    case Stage::PreRender:
        return "PreRender";
    case Stage::Render:
        return "Render";
    default:
        return "Unknown";
    }
}

// Convert stage to its index in the enum.
[[nodiscard]] constexpr size_t to_index(Stage stage) noexcept
{
    return static_cast<size_t>(stage);
}

} // namespace ecs

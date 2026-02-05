#pragma once

#include <string>
#include <string_view>

namespace renderer
{

class Device;

} // namespace renderer

namespace engine
{

struct RendererConfig;
struct RendererSharedResources;

// Base class for all passes (render and compute).
// Provides common infrastructure: device, name, shared resources.
class Pass
{
public:
	virtual ~Pass() = default;

	// Non-copyable.
	Pass(const Pass&) = delete;
	Pass& operator=(const Pass&) = delete;

	// Non-moveable.
	Pass(Pass&&) = delete;
	Pass& operator=(Pass&&) = delete;

	// One-time setup called before execute().
	// Creates and stores pipeline, layouts, etc.
	virtual void init(const RendererConfig& config) = 0;

	[[nodiscard]] const std::string& name() const { return name_; }

protected:
	Pass(renderer::Device& device, const RendererSharedResources& shared, std::string_view name)
		: device_(device), shared_(shared), name_(name)
	{
	}

	[[nodiscard]] renderer::Device& device() { return device_; }
	[[nodiscard]] const RendererSharedResources& shared() const { return shared_; }

private:
	renderer::Device& device_;
	const RendererSharedResources& shared_;
	std::string name_;
};

} // namespace engine

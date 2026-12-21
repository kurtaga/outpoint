#include "graphics/WgpuInstance.hpp"

#include <webgpu/webgpu_cpp.h>

#include <utility>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "graphics/Surface.hpp"

namespace graphics
{

WgpuInstance::WgpuInstance()
{
	wgpu::InstanceFeatureName requiredFeatures[] = {
		wgpu::InstanceFeatureName::TimedWaitAny, // see WgpuInstance::await
	};

	wgpu::InstanceDescriptor instanceDesc{};
	instanceDesc.requiredFeatureCount = 1;
	instanceDesc.requiredFeatures = requiredFeatures;

	instance_ = wgpu::CreateInstance(&instanceDesc);
	OP_CHECK(instance_);

	OP_LOG_INFO(
		"Created Wgpu instance ({})", static_cast<void*>(instance_.Get()));
}

Surface WgpuInstance::createSurface(SurfaceWindowHandle handle)
{
	wgpu::SurfaceDescriptor desc{};

#if defined(_WIN32)
	wgpu::SurfaceSourceWindowsHWND surfaceSource{};
	surfaceSource.hwnd = handle.window;
	surfaceSource.hinstance = handle.display;
	desc.nextInChain = &surfaceSource;
#elif defined(__linux__)
	const wgpu::SurfaceSourceXlibWindow surfaceSource{
		wgpu::SurfaceSourceXlibWindow::Init{
			.display = handle.display,
			.window = reinterpret_cast<std::uint64_t>(handle.window),
		},
	};

	desc.nextInChain = &surfaceSource;
#elif defined(__EMSCRIPTEN__)
	wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector surfaceSource{};
	surfaceSource.selector = handle.canvasSelector;
	desc.nextInChain = &surfaceSource;
#else
	OP_CHECK(false && "Unsupported platform");
#endif // _WIN32

	wgpu::Surface surface = instance_.CreateSurface(&desc);
	OP_CHECK(surface && "Failed to create Wgpu surface");

	OP_LOG_INFO("created Wgpu surface");

	return Surface(std::move(surface));
}

wgpu::Adapter WgpuInstance::requestAdapter()
{
	wgpu::RequestAdapterOptions options{};
	// FIXME: currently ignoring compatible surface hints.
	// This is not problematic for single Gpu environments.
	options.compatibleSurface = nullptr;
	options.powerPreference = wgpu::PowerPreference::HighPerformance;

	wgpu::Adapter adapter;
	wgpu::Future future =
		instance_.RequestAdapter(&options, wgpu::CallbackMode::WaitAnyOnly,
			[&](wgpu::RequestAdapterStatus status, wgpu::Adapter result,
				wgpu::StringView message)
			{
				OP_CHECK(status == wgpu::RequestAdapterStatus::Success);

				adapter = std::move(result);
			});

	await(future);

	OP_CHECK(adapter && "Failed to acquire Wgpu adapter");

	OP_LOG_INFO("acquired Wgpu adapter");

	return adapter;
}

void WgpuInstance::await(wgpu::Future future) const
{
	// NOTE: second parameter is timeout in nanoseconds (UINT64_MAX ~584 years).
	// This non-zero timeout needs the wgpu::InstanceFeatureName::TimedWaitAny
	// required feature, which may be unavailable on Emscripten/web builds.
	// FIXME: for this to work with Emscripten we use Asyncify
	// which apparently increases binary size by a lot.
	// Also Asyncify requires new WASM exceptions to be disables
	// but cesium-native requires them to be enabled.
	wgpu::WaitStatus status = instance_.WaitAny(future, UINT64_MAX);

	OP_CHECK(status == wgpu::WaitStatus::Success && "Future await failed");
}

void WgpuInstance::processEvents() const
{
	instance_.ProcessEvents();
}

} // namespace graphics

#pragma once

#include "rrc/Resource.hpp"
#include "renderer/Buffer.hpp"

#include "app/rrc/Representations.hpp"

namespace app
{
	using enum FileType;
	using namespace renderer;
	using enum renderer::BufferUsage;

	class Transform : public rrc::Resource<Trs, Matrix, Buffer<BufferUsage::Storage>>
	{
	};

	class Camera : public rrc::Resource<CameraUniform, Buffer<BufferUsage::Uniform>>
	{
	};

	class PointCloud : public rrc::Resource<File<Las>, CopcChunk,
		Vector<Point>, VramArray<BufferUsage::Vertex>>
	{
	public:
		std::size_t hash()
		{
			auto& file = get<File<Las>>();
			return std::hash<std::string>{}(file.path.string());
		}
	};

	class Mesh : public rrc::Resource<CpuMesh, GpuMesh>
	{
	};
}

namespace rrc
{
	using namespace app;

	template<>
	struct ResourcePolicy<PointCloud>
	{
		using cache = No; // TODO: set to yes and add reference counting to streaming system
	};
}
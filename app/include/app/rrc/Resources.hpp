#pragma once

#include "rrc/Resource.hpp"
#include "renderer/Buffer.hpp"

#include "app/rrc/Representations.hpp"

namespace app
{
	using enum renderer::BufferUsage;
	using enum FileType;

	class Transform : public rrc::Resource<Trs, Matrix, Buffer<Storage>>
	{
	};

	class Camera : public rrc::Resource<CameraState, Buffer<Uniform>>
	{
	};

	class PointCloud : public rrc::Resource<File<Las>, Vector<Point>, VramArray, ArrayBuffer<Vertex>>
	{
	public:
		std::size_t hash()
		{
			auto& file = get<File<Las>>();
			return std::hash<std::string>{}(file.path.string());
		}
	};

	class GaussianSplat : public rrc::Resource<File<Splat>, File<Ply>, Vector<Gaussian>, GaussianSplatGpu>
	{
	public:
		std::size_t hash()
		{
			if (has<File<Splat>>())
			{
				auto& file = get<File<Splat>>();
				return std::hash<std::string>{}(file.path.string());
			}
			else if (has<File<Ply>>())
			{
				auto& file = get<File<Ply>>();
				return std::hash<std::string>{}(file.path.string());
			}
		}
	};
}

namespace rrc
{
	template<>
	struct ResourcePolicy<app::PointCloud>
	{
		using cache = No; // TODO: set to yes and add reference counting to streaming system
	};

	template<>
	struct ResourcePolicy<app::GaussianSplat>
	{
		using cache = Yes;
	};
}
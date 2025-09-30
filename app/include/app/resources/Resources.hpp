#pragma once

#include "rrc/Resource.hpp"
#include "renderer/Buffer.hpp"

#include "app/resources/Representations.hpp"

namespace app
{
	using enum renderer::BufferUsage;
	using enum FileType;

	class Transform : public rrc::Resource<Trs, Matrix, Buffer<Storage>>
	{
	public:
		Transform(Trs trs = {})
		{
			add<Trs>(std::move(trs));
		}
	};

	class Camera : public rrc::Resource<CameraState, Buffer<Uniform>>
	{
	public:
		Camera()
		{
			add<CameraState>();
		}
	};

	class PointCloud : public rrc::Resource<File<Las>, Vector<Point>, ArrayBuffer<Vertex>>
	{
	public:
		using Geometry = Point;

		PointCloud(File<Las> file)
		{
			add<File<Las>>(std::move(file));
		};

		std::size_t hash()
		{
			auto& file = get<File<Las>>();
			return std::hash<std::string>{}(file.path.string());
		}
	};

	class GaussianSplat : public rrc::Resource<File<Splat>, File<Ply>, Vector<Gaussian>, GaussianSplatGpu>
	{
	public:
		using Geometry = Gaussian;

		GaussianSplat(File<Splat> file)
		{
			add<File<Splat>>(std::move(file));
		};

		GaussianSplat(File<Ply> file)
		{
			add<File<Ply>>(std::move(file));
		};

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
		using cache = Yes;
	};

	template<>
	struct ResourcePolicy<app::GaussianSplat>
	{
		using cache = Yes; // TODO: yes
	};
}
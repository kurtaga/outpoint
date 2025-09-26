#pragma once

#include "rrc/Resource.hpp"
#include "renderer/Buffer.hpp"

#include "app/resources/Representations.hpp"

namespace app
{
	using enum renderer::BufferUsage;

	class Transform : public rrc::Resource<Trs, Matrix, Buffer<Storage>>
	{
	public:
		Transform(Trs trs = {})
		{
			add<Trs>(std::move(trs));
		}
	};

	class Camera : public rrc::Resource<CameraUniform, Buffer<Uniform>>
	{
	public:
		Camera()
		{
			add<CameraUniform>();
		}
	};

	class PointCloud : public rrc::Resource<File, Vector<Point>, ArrayBuffer<Vertex>>
	{
	public:
		PointCloud(std::filesystem::path path)
		{
			auto& file = add<File>();
			file.path = std::move(path);
		};

		std::size_t hash()
		{
			auto& file = get<File>();
			return std::hash<std::string>{}(file.path.string());
		}
	};

	class GaussianSplat : public rrc::Resource<File, Vector<Gaussian>, GaussianSplatGpu>
	{
	public:
		GaussianSplat(std::filesystem::path path)
		{
			auto& file = add<File>();
			file.path = std::move(path);
		};

		std::size_t hash()
		{
			auto& file = get<File>();
			return std::hash<std::string>{}(file.path.string());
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
		using cache = Yes;
	};
}
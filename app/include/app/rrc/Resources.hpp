#pragma once

#include "rrc/Resource.hpp"
#include "renderer/Buffer.hpp"

#include "app/rrc/Representations.hpp"

namespace app
{
	using enum FileType;
	using namespace renderer;
	using enum renderer::BufferUsage;

	class Transform : public rrc::Resource<Trs, Matrix4, Buffer<BufferUsage::Storage>>
	{
	};

	class Camera : public rrc::Resource<CameraUniform, Buffer<BufferUsage::Uniform>>
	{
	};

	class Points : public rrc::Resource<File<Las>, CopcChunk,
		Vector<Point>, VramArray<BufferUsage::Vertex>>
	{
	public:
		std::size_t hash()
		{
			auto& file = get<File<Las>>();
			return std::hash<std::string>{}(file.path.string());
		}
	};

	class Indices : public rrc::Resource<Vector<uint32_t>, VramArray<BufferUsage::Index>>
	{
	};

	class Vertices : public rrc::Resource<Vector<MeshVertex>, VramArray<BufferUsage::Vertex>>
	{
	};

	class Image : public rrc::Resource<Pixels, Texture<TextureUsage::Binding>>
	{
	};
}

namespace rrc
{
	using namespace app;

	template<>
	struct ResourcePolicy<Points>
	{
		using cache = No; // TODO: set to yes and add reference counting to streaming system
	};
}
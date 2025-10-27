#pragma once

#include <filesystem>
#include <memory>
#include <unordered_map>

#include "core/CopcReader.hpp"
#include "core/AABB.hpp"
#include "core/Frustum.hpp"

namespace core
{
	struct CopcNode
	{
		CopcEntry entry;

		core::AABB bbox;
		double halfSize = 0.0;
		double spacing = 0.0;
	};

	class CopcLoader
	{
	public:
		explicit CopcLoader(std::filesystem::path path)
			: reader_(CopcReader(path, CopcReaderOptions{ false }))
		{
		}

		void init()
		{
			reader_.open();

			CopcPage rootPage = reader_.readPage(
				reader_.info().rootPageOffset,
				reader_.info().rootPageSize
			);

			center_ = {
				reader_.info().centerX,
				reader_.info().centerY,
				reader_.info().centerZ
			};

			buildHierarchy(rootPage);
		}

		void buildHierarchy(const core::CopcPage& page)
		{
			const auto& info = reader_.info();

			for (const auto& entry : page.entries)
			{
				core::CopcNode node{};
				node.entry = entry;

				uint32_t level = entry.key.level;

				node.halfSize = info.halfSize / static_cast<double>(1ull << level);
				node.spacing = info.spacing / static_cast<double>(1ull << level);

				double fullSize = info.halfSize * 2.0;
				double nodeSize = fullSize / static_cast<double>(1ull << level);

				// Compute min corner of the root cube (global coordinates)
				glm::dvec3 minRoot = {
					info.centerX - info.halfSize,
					info.centerY - info.halfSize,
					info.centerZ - info.halfSize
				};

				// Compute offset for this node's key
				glm::dvec3 offset(
					entry.key.x * nodeSize,
					entry.key.y * nodeSize,
					entry.key.z * nodeSize
				);

				glm::dvec3 min = minRoot + offset;
				glm::dvec3 max = min + glm::dvec3(nodeSize);

				node.bbox = core::AABB(min, max);

				// Insert into hierarchy
				hierarchy_[entry.key] = std::move(node);
			}
		}

		void read(const CopcVoxelKey& key, AABB& bbox, size_t& count, 
			std::vector<float>& positions, std::vector<uint16_t>& r,
			std::vector<uint16_t>& g, std::vector<uint16_t>& b, std::vector<uint16_t>& a)
		{
			const CopcNode& node = toNode(key);

			if (node.entry.pointCount == static_cast<uint32_t>(-1))
			{
				CopcPage newPage = reader_.readPage(node.entry.offset, node.entry.byteSize);

				buildHierarchy(newPage);
			}

			bbox = node.bbox;
			count = node.entry.pointCount;

			reader_.readChunk(node.entry, positions, r, g, b, a);
		}

		const std::unordered_map<CopcVoxelKey, CopcNode>& hierarchy() const noexcept
		{
			return hierarchy_;
		}

		const glm::dvec3& center() const noexcept
		{
			return center_;
		}

	private:

		CopcVoxelKey parentKey(const CopcVoxelKey& k) noexcept
		{
			return { k.level - 1, k.x / 2, k.y / 2, k.z / 2 };
		}

		std::array<CopcVoxelKey, 8> childrenKeys(const CopcVoxelKey& k) noexcept
		{
			std::array<CopcVoxelKey, 8> out;

			for (int i = 0; i < 8; i++)
			{
				out[i] = {
					k.level + 1,
					k.x * 2 + (i & 1),
					k.y * 2 + ((i >> 1) & 1),
					k.z * 2 + ((i >> 2) & 1)
				};
			}

			return out;
		}

		const CopcNode& root()
		{
			return toNode(CopcVoxelKey{ 0, 0, 0, 0 });
		}

		const CopcNode& parentNode(const CopcVoxelKey& key)
		{
			return toNode(parentKey(key));
		}

		const CopcNode& toNode(const CopcVoxelKey& key)
		{
			auto it = hierarchy_.find(key);

			if (it == hierarchy_.end())
			{
				throw std::runtime_error("Requested CopcNode does not exist in hierarchy");
			}

			return it->second;
		}

		bool hasNode(const CopcVoxelKey& key) const noexcept
		{
			return hierarchy_.find(key) != hierarchy_.end();
		}

		CopcReader reader_;

		//CopcHierarchyNode rootNode_;

		std::unordered_map<CopcVoxelKey, CopcNode> hierarchy_; // octree

		glm::dvec3 center_ = { 0.0, 0.0, 0.0 };
	};
}
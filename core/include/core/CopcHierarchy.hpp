#pragma once

#include <unordered_map>
#include <variant>

#include <glm/glm.hpp>

#include "core/CopcReader.hpp"
#include "core/AABB.hpp"

namespace core
{
	// Node inside the COPC hierarchy (octree)
	struct CopcNode
	{
		CopcEntry entry;

		core::AABB bbox;

		double halfSize = 0.0;
		double spacing = 0.0;

		static constexpr uint32_t kPagePointCount = std::numeric_limits<uint32_t>::max();

		bool refersToPage()  const noexcept
		{
			return entry.pointCount == static_cast<uint32_t>(kPagePointCount);
		}

		bool refersToChunk() const noexcept
		{
			return entry.pointCount != static_cast<uint32_t>(kPagePointCount);
		}

		// Might refer to either a chunk in the file or a page in EVLR metadata
		const uint32_t& offset() const noexcept { return entry.offset; }
		const uint32_t& byteSize() const noexcept { return entry.byteSize; }
	};

	class CopcHierarchy
	{
	public:
		//using Node = std::variant<CopcHierarchyEntry, CopcHierarchyPage>;

		CopcHierarchy() = default;

		CopcHierarchy(glm::dvec3 center, double halfSize, double spacing)
			: center_(center), halfSize_(halfSize), spacing_(spacing)
		{
		}

		void addPageEntries(const CopcPage& page)
		{
			for (const CopcEntry& entry : page.entries)
			{
				
				CopcNode node{};
				node.entry = entry;

				const uint32_t level = entry.key.level;
				node.halfSize = halfSize_ / static_cast<double>(1ull << level);
				node.spacing = spacing_ / static_cast<double>(1ull << level);

				const double fullSize = halfSize_ * 2.0;
				const double nodeSize = fullSize / static_cast<double>(1ull << level);

				const glm::dvec3 minRoot = center_ - glm::dvec3(halfSize_);

				const glm::dvec3 offset(
					entry.key.x * nodeSize,
					entry.key.y * nodeSize,
					entry.key.z * nodeSize
				);

				node.bbox = core::AABB(minRoot + offset, minRoot + offset + glm::dvec3(nodeSize));
				
				nodes_[entry.key] = std::move(node); // replace if exists
			}
		}

		const CopcNode* findNode(const CopcVoxelKey& key)
		{
			auto it = nodes_.find(key);

			if (it == nodes_.end())
			{
				return nullptr;
			}

			return &it->second;
		}

		core::AABB computeBbox(const CopcVoxelKey& key) const noexcept
		{
			double scale = 1.0 / static_cast<double>(1ull << key.level);
			double fullSize = halfSize_ * 2.0 * scale;

			glm::dvec3 minRoot = center_ - glm::dvec3(halfSize_);
			glm::dvec3 offset(key.x * fullSize, key.y * fullSize, key.z * fullSize);

			return core::AABB(
				minRoot + offset,
				minRoot + offset + glm::dvec3(fullSize)
			);
		}

	private:
		glm::dvec3 center_;
		double halfSize_;
		double spacing_;

		std::unordered_map<CopcVoxelKey, CopcNode> nodes_;
	};
}

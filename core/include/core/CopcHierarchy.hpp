#pragma once

#include <unordered_map>
#include <variant>

#include <glm/glm.hpp>

#include "core/CopcReader.hpp"
#include "core/AABB.hpp"

namespace core
{
	enum class CopcOctant : uint8_t
	{
		X0_Y0_Z0 = 0,
		X1_Y0_Z0 = 1,
		X0_Y1_Z0 = 2,
		X1_Y1_Z0 = 3,
		X0_Y0_Z1 = 4,
		X1_Y0_Z1 = 5,
		X0_Y1_Z1 = 6,
		X1_Y1_Z1 = 7
	};

	inline CopcKey makeChildKey(const CopcKey& parent, CopcOctant octant) noexcept
	{
		const uint8_t dir = static_cast<uint8_t>(octant);
		return {
			parent.depth + 1,
			(parent.x << 1) | (dir & 1),
			(parent.y << 1) | ((dir >> 1) & 1),
			(parent.z << 1) | ((dir >> 2) & 1)
		};
	}

	class CopcHierarchy
	{
	public:
		CopcHierarchy() = default;

		CopcHierarchy(glm::dvec3 center, double halfSize, double spacing)
			: rootCenter_(center), rootHalfSize_(halfSize), rootSpacing_(spacing)
		{
		}

		void addEntries(const CopcPage& page)
		{
			for (const CopcEntry& entry : page.entries)
			{	
				entries_[entry.key] = entry; // replace if exists
			}
		}

		const core::CopcEntry* find(const CopcKey& key)
		{
			auto it = entries_.find(key);

			if (it == entries_.end())
			{
				return nullptr;
			}

			return &it->second;
		}

		// Known (already indexed) children keys
		std::vector<CopcKey> childrenOf(const CopcKey& parent) const
		{
			std::vector<CopcKey> out;
			
			out.reserve(8);
			for (int i = 0; i < 8; i++)
			{
				const auto childKey = makeChildKey(parent, static_cast<CopcOctant>(i));
				if (entries_.find(childKey) != entries_.end())
				{
					out.push_back(childKey);
				}
			}

			return out;
		}

		bool isChunk(const CopcKey& key)
		{
			const CopcEntry* entry = find(key);

			if (entry)
			{
				return entry->isChunkEntry();
			}

			return false; // TODO: throw?
		}

		bool isPage(const CopcKey& key)
		{
			const CopcEntry* entry = find(key);

			if (entry)
			{
				return !entry->isChunkEntry();
			}

			return false; // TODO: throw?
		}

		core::AABB computeBbox(const CopcKey& key) const noexcept
		{
			double scale = 1.0 / static_cast<double>(1ull << key.depth);
			double fullSize = rootHalfSize_ * 2.0 * scale;

			glm::dvec3 minRoot = rootCenter_ - glm::dvec3(rootHalfSize_);
			glm::dvec3 offset(key.x * fullSize, key.y * fullSize, key.z * fullSize);

			return core::AABB(
				minRoot + offset,
				minRoot + offset + glm::dvec3(fullSize)
			);
		}

		double computeHalfSize(const CopcKey& key) const noexcept
		{
			return rootHalfSize_ / std::pow(2.0, static_cast<double>(key.depth));
		}

		double computeSpacing(const CopcKey& key) const noexcept
		{
			return rootSpacing_ / std::pow(2.0, static_cast<double>(key.depth));
		}

		glm::dvec3 rootCenter() const { return rootCenter_; }
		double rootHalfSize() const { return rootHalfSize_; }
		double rootSpacing() const { return rootSpacing_; }

	private:
		// Root node values
		glm::dvec3 rootCenter_;
		double rootHalfSize_;
		double rootSpacing_;

		std::unordered_map<CopcKey, CopcEntry> entries_;
	};
}

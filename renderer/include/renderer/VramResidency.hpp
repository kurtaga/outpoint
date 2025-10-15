#pragma once

#include <cstdint>
#include <vector>
#include <unordered_map>

#include "renderer/Buffer.hpp"

namespace renderer
{
	using VramResidencyId = size_t;

	struct VramResidentSegment
	{
		VramSegment segment;
		size_t lastAccessTick = 0; // for Lru
	};

	struct VramResidentSegmentSnapshot
	{
		BufferUsage usage;
		size_t pageIndex;

		VramResidencyId id;
		uint64_t offset;
		uint64_t size;
		
		float lastAccessNorm; // 0..1 normalized recency
	};

	struct VramResidencySnapshot
	{
		size_t residents = 0;
		size_t currentTick = 0;

		std::vector<VramResidentSegmentSnapshot> residentSegments;
	};


	// NOTE: VramResidency owns and tracks all segments currently resident in Vram.
	// It maps handle IDs to VramSegments, updates access timestamps, and applies
	// LRU eviction when memory pressure occurs.
	class VramResidency
	{
	public:
		VramResidency() = default;

		// Returns the currently resident segment for the given handle, or nullptr if not resident.
		// Updates last-access tick if found.
		VramSegment* find(BufferUsage usage, VramResidencyId id)
		{
			auto poolIt = pools_.find(usage);
			if (poolIt == pools_.end())
			{
				return nullptr;
			}

			auto idIt = poolIt->second.find(id);
			if (idIt == poolIt->second.end())
			{
				return nullptr;
			}

			idIt->second.lastAccessTick = currentTick_;

			return &idIt->second.segment;
		}

		// Adds a new resident segment (takes ownership)
		void add(BufferUsage usage, VramResidencyId id, VramSegment&& segment)
		{
			pools_[usage][id] = { segment, currentTick_ }; // [] automatically inserts if not found
		}

		// Removes a resident segment (no longer resident).
		void remove(BufferUsage usage, VramResidencyId id)
		{
			auto poolIt = pools_.find(usage);
			if (poolIt == pools_.end())
			{
				return;
			}

			poolIt->second.erase(id);
		}

		// Evicts the least recently used segment and returns its ID and segment for freeing.
		std::optional<std::pair<VramResidencyId, VramSegment>> evict(BufferUsage usage)
		{
			auto poolIt = pools_.find(usage);
			if (poolIt == pools_.end() || poolIt->second.empty())
			{
				return std::nullopt;
			}

			auto& pool = poolIt->second;
			auto it = std::min_element(pool.begin(), pool.end(),
				[](const auto& a, const auto& b)
				{
					return a.second.lastAccessTick < b.second.lastAccessTick;
				});

			VramResidencyId evictedId = it->first;
			VramSegment evictedSegment = std::move(it->second.segment);

			pool.erase(it);

			return std::make_pair(evictedId, std::move(evictedSegment));
		}

		// NOTE: Advances the residency clock, should be called once per frame
		void tick()
		{
			currentTick_++;
		}

		VramResidencySnapshot snapshot() const
		{
			VramResidencySnapshot snap{};
			snap.currentTick = currentTick_;

			for (const auto& [usage, pool] : pools_)
			{
				if (pool.empty())
					continue;

				size_t oldest = SIZE_MAX;
				size_t newest = 0;

				for (const auto& [_, entry] : pool)
				{
					oldest = std::min(oldest, entry.lastAccessTick);
					newest = std::max(newest, entry.lastAccessTick);
				}

				const float range = static_cast<float>(std::max<size_t>(1, newest - oldest));

				for (const auto& [id, entry] : pool)
				{
					const auto& seg = entry.segment;
					VramResidentSegmentSnapshot e{};
					e.usage = usage;
					e.pageIndex = seg.page->index();
					e.id = id;
					//e.pageIndex = seg.page->index;  // assuming VramPage knows its index
					e.offset = seg.offset;
					e.size = seg.size;
					e.lastAccessNorm = 1.0f - (static_cast<float>(entry.lastAccessTick) - oldest) / range;
					snap.residentSegments.push_back(e);
				}

				snap.residents += pool.size();
			}

			return snap;
		}


	private:
		size_t currentTick_ = 0;

		std::unordered_map<BufferUsage, std::unordered_map<VramResidencyId, VramResidentSegment>> pools_;
	};
}
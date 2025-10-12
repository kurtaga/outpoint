#pragma once

#include <cstdint>
#include <vector>
#include <unordered_map>

namespace renderer
{
	using VramId = size_t;

	struct VramCacheLine
	{
		VramSegment* segment = nullptr;
		size_t lastAccessTick = 0;
	};

	struct VramCacheSnapshot
	{
		size_t entries = 0;
		size_t currentTick = 0;
		std::vector<std::pair<BufferUsage, std::vector<float>>> lastAccesses; // normalized 0...1
	};

	class VramCache
	{
	public:
		VramCache() = default;

		VramSegment* get(BufferUsage usage, VramId id)
		{
			// If it does not exist, it inserts a new default-constructed value automatically
			auto& pool = cache_[usage];

			auto it = pool.find(id);
			if (it == pool.end())
			{
				return nullptr;
			}

			it->second.lastAccessTick = currentTick_;

			return it->second.segment;
		}

		void insert(BufferUsage usage, VramId id, VramSegment* segment)
		{
			cache_[usage][id] = { segment, currentTick_ }; // inserts if does not exist
		}

		void remove(BufferUsage usage, VramId id)
		{
			auto poolIt = cache_.find(usage);

			if (poolIt == cache_.end())
			{
				return;
			}

			poolIt->second.erase(id);
		}

		// Least recently used
		std::optional<VramId> evict(BufferUsage usage)
		{
			auto poolIt = cache_.find(usage);
			if (poolIt == cache_.end() || poolIt->second.empty())
			{
				return std::nullopt;
			}

			auto& pool = poolIt->second;
			auto it = std::min_element(pool.begin(), pool.end(),
				[](auto& a, auto& b)
				{
					return a.second.lastAccessTick < b.second.lastAccessTick;
				}
			);

			VramId id = it->first;

			remove(usage, id);

			return id;
		}

		void tick()
		{
			currentTick_++;
		}

		VramCacheSnapshot snapshot() const
		{
			VramCacheSnapshot snap{};
			snap.currentTick = currentTick_;

			for (const auto& [usage, pool] : cache_)
			{
				if (pool.empty())
				{
					continue;
				}

				size_t oldest = SIZE_MAX;
				size_t newest = 0;

				// Find range for this usage
				for (const auto& [id, line] : pool)
				{
					oldest = std::min(oldest, line.lastAccessTick);
					newest = std::max(newest, line.lastAccessTick);
				}

				const float range = static_cast<float>(std::max<size_t>(1, newest - oldest));

				std::vector<float> normalized;
				normalized.reserve(pool.size());

				for (const auto& [id, line] : pool)
				{
					// 0.0 = coldest (oldest), 1.0 = hottest (newest)
					float norm = 1.0f - (static_cast<float>(line.lastAccessTick) - static_cast<float>(oldest)) / range;

					normalized.push_back(norm);
				}

				snap.lastAccesses.emplace_back(usage, std::move(normalized));
				snap.entries += pool.size();
			}

			return snap;
		}


	private:
		size_t currentTick_ = 0;

		std::unordered_map<BufferUsage, std::unordered_map<VramId, VramCacheLine>> cache_;
	};
}
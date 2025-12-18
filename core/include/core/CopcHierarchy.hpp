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

	inline CopcKey make_root_key()
	{
		return CopcKey{ 0, 0, 0, 0 };
	}

	inline CopcKey make_child_key(const CopcKey& parent, CopcOctant octant) noexcept
	{
		const uint8_t dir = static_cast<uint8_t>(octant);

		return CopcKey{
			parent.depth + 1,
			(parent.x << 1) | (dir & 1),
			(parent.y << 1) | ((dir >> 1) & 1),
			(parent.z << 1) | ((dir >> 2) & 1)
		};
	}

	// The parent node (if any) is passed as a pointer for efficiency — this function
	// may be called thousands of times per frame.
	// Returning true continues traversal into the node’s children;
	// returning false skips them.
	using CopcTraverseFunc =
		std::function<bool(const CopcEntry&, std::optional<CopcKey>)>;

	class CopcHierarchy
	{
	public:
		CopcHierarchy() = default;

		CopcHierarchy(glm::dvec3 center, double halfSize, double spacing)
			: rootCenter_(center), rootHalfSize_(halfSize), rootSpacing_(spacing)
		{
		}

		void expand(const CopcKey& key, const std::vector<CopcEntry>& entries)
		{
			pendingExpansion_.erase(key);

			for (const CopcEntry& entry : entries)
			{
				if (!entry.isChunk())
				{
					pendingExpansion_.insert(entry.key);
				}
				
				entries_.insert_or_assign(entry.key, entry); // replace (assign) if exists
				
			}

			recentlyExpanded_.insert(key);
		}
		
		core::CopcEntry* findEntry(const CopcKey& key)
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
				const auto childKey = make_child_key(parent, static_cast<CopcOctant>(i));
				if (entries_.find(childKey) != entries_.end())
				{
					out.push_back(childKey);
				}
			}
			out.shrink_to_fit();

			return out;
		}

		inline std::optional<CopcKey> parentOf(const CopcKey& child)
		{
			if (child.depth == 0)
			{
				return std::nullopt;
			}

			return CopcKey{
				child.depth - 1,
				child.x >> 1,
				child.y >> 1,
				child.z >> 1
			};
		}

		// Breadth-first search (BFS) subtree traversal.
		// NOTE: BFS ensures nodes are evaluated equally, before
		// refining even deeper ones, providing balanced streaming behavior.
		void traverse(const CopcKey& root, const CopcTraverseFunc& func)
		{
			struct ParentChild
			{
				CopcKey child;
				std::optional<CopcKey> parent; // nullopt for root node
			};

			// Stack is for dfs, queue is for bfs
			std::queue<ParentChild> queue;
			queue.push({ root, parentOf(root) });

			while (!queue.empty())
			{
				ParentChild pair = queue.front();
				queue.pop();

				const CopcEntry* entry = findEntry(pair.child);
				if (!entry || !entry->isChunk()) // don't traverse page entries
				{
					continue;
				}

				if (func(*entry, pair.parent))
				{
					for (const auto& child : childrenOf(pair.child))
					{
						queue.push({ child, pair.child}); // store parent by value
					}
				}
			}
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

		double computePointSpacing(const CopcKey& key) const noexcept
		{
			return rootSpacing_ / std::pow(2.0, static_cast<double>(key.depth));
		}

		// Resets the newEntries_ set
		std::unordered_set<CopcKey> consumeRecentlyExpanded()
		{
			// TODO: dive deeper into unordered_set and move
			// semantics of the code below
			//std::cout << "but it is: " << recentlyExpanded_.size();
			auto copy = std::move(recentlyExpanded_); // O(1) move

			recentlyExpanded_ = {}; // O(1) reset

			return copy;
		}

		// Getters
		glm::dvec3 rootCenter() const { return rootCenter_; }
		double rootHalfSize() const { return rootHalfSize_; }
		double rootSpacing() const { return rootSpacing_; }
		std::unordered_set<CopcKey> pendingExpansion() { return pendingExpansion_; }

	private:
		// Root node values
		glm::dvec3 rootCenter_;
		double rootHalfSize_;
		double rootSpacing_;

		std::unordered_set<CopcKey> pendingExpansion_; // pages to be expanded
		std::unordered_set<CopcKey> recentlyExpanded_; // roots of the expanded subtrees

		// TODO: think about flat_hash_map optimization
		std::unordered_map<CopcKey, CopcEntry> entries_;
	};
}

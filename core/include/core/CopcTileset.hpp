#pragma once

#include <filesystem>
#include <vector>
#include <optional>

#include <glm/glm.hpp>

#include "core/CopcReader.hpp"
#include "core/CopcHierarchy.hpp"

namespace core
{
    struct CopcNode
    {
        const CopcEntry& entry;
        std::optional<CopcKey> parentKey;
        AABB bbox; // local bbox, as in file
        double spacing; // point spacing

        CopcKey key() const { return entry.key; }
        bool isChunk() const { return entry.isChunk(); }
    };

    using CopcTryExpandPredicateFunc =
        std::function<bool(const CopcNode&)>;

    using CopcForEachNewFunc =
        std::function<void(const CopcNode&)>;

	class CopcTileset
	{
	public:
		explicit CopcTileset(const std::filesystem::path& path)
			: reader_(path, CopcReadOptions{})
		{
			reader_.open();

			const auto& info = reader_.copcInfo();

			hierarchy_ = CopcHierarchy(
                glm::dvec3{ info.centerX, info.centerY, info.centerZ },
				info.halfSize,
				info.spacing
			);
            
            loadRootPage();
		}
		
        void tryExpand(const CopcTryExpandPredicateFunc& predicate)
        {
            // Copy because hierarchy may mutate the pending pages
            std::unordered_set<CopcKey> pageKeys = hierarchy_.pendingExpansion();

            // Elements in unordered_set are const-qualified by definition
            for (const CopcKey& pageKey : pageKeys) 
            {
                const CopcEntry* entry = hierarchy_.findEntry(pageKey);
                if (!entry)
                {
                    continue;
                }

                CopcNode node{
                    *entry,
                    hierarchy_.parentOf(pageKey), // could be nullopt in this use case
                    hierarchy_.computeBbox(pageKey),
                    hierarchy_.computePointSpacing(pageKey)
                };

                if (predicate(node))
                {
                    loadPage(pageKey);
                }
            }
        }

        void forEachNew(const CopcForEachNewFunc& integrate)
        {
            std::unordered_set<CopcKey> subtreeRoots =
                hierarchy_.consumeRecentlyExpanded();

            int added = 0;
            // Elements in unordered_set are const-qualified by definition
            for (const CopcKey& root : subtreeRoots)
            {
                hierarchy_.traverse(root,
                    [&](const CopcEntry& entry, std::optional<CopcKey> parent)
                    {
                        CopcNode node{
                            entry,
                            parent,
                            hierarchy_.computeBbox(entry.key),
                            hierarchy_.computePointSpacing(entry.key)
                        };

                        integrate(node);
                        added++;
                        return true; // when integrating always traverse all
                    }
                );
            }

            if (added > 0)
                std::cout << "added: " << added << std::endl;
        }

		void readChunk(const CopcKey& key, size_t& pointCount,
            std::vector<float>& positions, std::vector<uint16_t>& r,
            std::vector<uint16_t>& g, std::vector<uint16_t>& b,
            std::vector<uint16_t>& a)
		{
			const CopcEntry* entry = hierarchy_.findEntry(key);
            if (!entry)
			{
				throw std::runtime_error("Invalid COPC node");
			}

			if (!entry->isChunk())
			{
				throw std::runtime_error("Attempted to read COPC page as chunk");
			}

            pointCount = entry->pointCount;
			reader_.readChunk(entry->offset, entry->byteSize, entry->pointCount,
                positions, r, g, b, a);
		}

        CopcEntry& entry(const CopcKey& key)
        {
            CopcEntry* entry = hierarchy_.findEntry(key);

            if (!entry)
            {
                throw std::runtime_error("No entry for that key");
            }

            return *entry;
        }

        glm::dvec3 rootCenter() const { return hierarchy_.rootCenter(); }

	private:
        void loadRootPage()
        {
            const auto& info = reader_.copcInfo();

            std::vector<CopcEntry> entries;
            reader_.readPage(info.rootPageOffset, info.rootPageSize, entries);

            hierarchy_.expand(make_root_key(), entries);
        }

        // Expand specific node, if it is a page
        void loadPage(const CopcKey& pageKey)
        {
            const CopcEntry* entry = hierarchy_.findEntry(pageKey);

            if (!entry || entry->isChunk())
            {
                return; // not a page
            }

            std::vector<CopcEntry> entries;
            reader_.readPage(entry->offset, entry->byteSize, entries);

            // Semantically removes existing page node and replaces it
            // with entry nodes (subtree)
            hierarchy_.expand(pageKey, entries);
        }

		CopcReader reader_;
		CopcHierarchy hierarchy_;
	};
}

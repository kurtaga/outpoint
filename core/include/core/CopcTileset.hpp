#pragma once

#include <filesystem>
#include <vector>
#include <optional>

#include <glm/glm.hpp>

#include "core/CopcReader.hpp"
#include "core/CopcHierarchy.hpp"

namespace core
{
	class CopcTileset
	{
	public:
		explicit CopcTileset(const std::filesystem::path& path)
			: reader_(path, CopcReaderOptions{})
		{
			reader_.open();

			const auto& info = reader_.copcInfo();

			hierarchy_ = CopcHierarchy(
                glm::dvec3{ info.centerX, info.centerY, info.centerZ },
				info.halfSize,
				info.spacing
			);
		}
		
		// Expand root node (must be called first)
		std::vector<CopcKey> loadRootPage()
		{
			std::vector<CopcKey> addedKeys;

			const auto& info = reader_.copcInfo();

			CopcPage rootPage = reader_.readPage(info.rootPageOffset, info.rootPageSize);

			addedKeys.reserve(rootPage.entries.size());
			for (const auto& entry : rootPage.entries)
			{
				addedKeys.push_back(entry.key);
			}

			hierarchy_->addEntries(rootPage);

			return addedKeys;
		}

		// Expand specific node, if it is a page
		std::vector<CopcKey> loadPage(const CopcKey& key)
		{
			//std::cout << "loading new page" << std::endl;
			std::vector<CopcKey> addedKeys;

			const CopcEntry* entry = hierarchy_->find(key);
			if (!entry || !entry->isChunkEntry())
			{
				return addedKeys;
			}

			CopcPage newPage = reader_.readPage(entry->offset, entry->byteSize);

			addedKeys.reserve(newPage.entries.size());
			for (const auto& entry : newPage.entries)
			{
				addedKeys.push_back(entry.key);
			}

			// Semantically removes existing page node and replaces it
			// with entry nodes (subtree)
			hierarchy_->addEntries(newPage);

			return addedKeys;
		}

		void readChunk(const CopcKey& key, std::vector<float>& positions,
			std::vector<uint16_t>& r, std::vector<uint16_t>& g,
			std::vector<uint16_t>& b, std::vector<uint16_t>& a)
		{
			const CopcEntry* entry = hierarchy_->find(key);
            if (!entry)
			{
				throw std::runtime_error("Invalid COPC node");
			}

			if (!entry->isChunkEntry())
			{
				throw std::runtime_error("Attempted to read COPC page as chunk");
			}

			reader_.readChunk(*entry, positions, r, g, b, a);
		}

		// Accessors
        bool isChunk(const CopcKey& key)
        {
            return hierarchy_->isChunk(key);
        }

        bool isPage(const CopcKey& key)
        {
            return hierarchy_->isPage(key);
        }

		core::AABB bbox(const CopcKey& key) const noexcept
		{
			return hierarchy_->computeBbox(key);
		}

        size_t pointCount(const CopcKey& key)
        {
            const CopcEntry* e = hierarchy_->find(key);
            return e ? e->pointCount : 0;
        }

        double spacing(const CopcKey& key) const noexcept
        {
            return hierarchy_->computeSpacing(key);
        }

        glm::dvec3 rootCenter() { return hierarchy_->rootCenter(); }

	private:
		CopcReader reader_;

		// Optional because it is constructed after reader is opened
		std::optional<CopcHierarchy> hierarchy_;
	};
	
    struct CopcTile
    {
        size_t tilesetId;
        CopcKey key;
    };

    class Copc
    {
    public:
        size_t open(const std::filesystem::path& path)
        {
            const std::string normalizedPath = normalize(path);

            auto it = pathToId_.find(normalizedPath);

            if (it != pathToId_.end())
            {
                return it->second;
            }
            
            size_t id = nextId_++;

            auto tileset = std::make_unique<CopcTileset>(path);
            pathToId_[normalizedPath] = id;
            tilesets_[id] = std::move(tileset);
            
            return id;
        }

        void close(const std::filesystem::path& path)
        {
            const std::string normalizedPath = normalize(path);

            auto it = pathToId_.find(normalizedPath);
            if (it == pathToId_.end())
            {
                return;
            }

            tilesets_.erase(it->second);
            pathToId_.erase(it);
        }


        void closeAll()
        {
            tilesets_.clear();
            pathToId_.clear();
            nextId_ = 1;
        }

        std::vector<CopcTile> loadRootPage(size_t tilesetId)
        {
            CopcTileset& ts = tileset(tilesetId);
            
            std::vector<CopcTile> out;

            std::vector<CopcKey> addedKeys = ts.loadRootPage();

            out.reserve(addedKeys.size());
            for (CopcKey addedKey : addedKeys)
            {
                out.push_back(CopcTile{ tilesetId, addedKey });
            }

            return out;
        }

        std::vector<CopcTile> loadPage(const CopcTile& tile)
        {
            CopcTileset& ts = tileset(tile.tilesetId);

            std::vector<CopcTile> out;

            std::vector<CopcKey> addedKeys = ts.loadPage(tile.key);

            out.reserve(addedKeys.size());
            for (CopcKey addedKey : addedKeys)
            {
                out.push_back(CopcTile{ tile.tilesetId, addedKey });
            }

            return out;
        }

        void readChunk(const CopcTile& tile, size_t& count, std::vector<float>& positions,
            std::vector<uint16_t>& r, std::vector<uint16_t>& g,
            std::vector<uint16_t>& b, std::vector<uint16_t>& a)
        {
            CopcTileset& ts = tileset(tile.tilesetId);

            count = ts.pointCount(tile.key);
            ts.readChunk(tile.key, positions, r, g, b, a);
        }

        core::AABB bbox(const CopcTile& tile)
        {
            return tileset(tile.tilesetId).bbox(tile.key);
        }

        bool isPage(const CopcTile& tile)
        {
            return tileset(tile.tilesetId).isPage(tile.key);
        }

        glm::dvec3 rootCenter(size_t tilesetId)
        {
            return tileset(tilesetId).rootCenter();
        }

    private:
        CopcTileset& tileset(size_t id)
        {
            auto it = tilesets_.find(id);
            assert(it != tilesets_.end() && "Invalid COPC tileset handle");
            return *it->second;
        }

        std::string normalize(const std::filesystem::path& path)
        {
            // Canonical path, the one true, fully resolved absolute path.
            // Weakly canonical does not require full path.
            // For example ./apple/../test to /test
            return std::filesystem::weakly_canonical(path).string();
        }

        std::unordered_map<size_t, std::unique_ptr<CopcTileset>> tilesets_;
        std::unordered_map<std::string, size_t> pathToId_;
        size_t nextId_ = 1;
    };
}

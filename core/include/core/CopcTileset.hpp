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

			const auto& info = reader_.info();

			center_ = glm::dvec3{ info.centerX, info.centerY, info.centerZ };
			
			hierarchy_ = CopcHierarchy(
				center_,
				info.halfSize,
				info.spacing
			);
		}
		
		// Expand root node (must be called first)
		std::vector<CopcVoxelKey> loadRootPage()
		{
			std::vector<CopcVoxelKey> addedKeys;

			const auto& info = reader_.info();

			CopcPage rootPage = reader_.readPage(info.rootPageOffset, info.rootPageSize);

			addedKeys.reserve(rootPage.entries.size());
			for (const auto& entry : rootPage.entries)
			{
				addedKeys.push_back(entry.key);
			}

			hierarchy_->addPageEntries(rootPage);

			return addedKeys;
		}

		// Expand specific node, if it is a page
		std::vector<CopcVoxelKey> loadPage(const CopcVoxelKey& key)
		{
			//std::cout << "loading new page" << std::endl;
			std::vector<CopcVoxelKey> addedKeys;

			const CopcNode* node = hierarchy_->findNode(key);
			if (!node || !node->refersToPage())
			{
				return addedKeys;
			}

			CopcPage newPage = reader_.readPage(node->offset(), node->byteSize());

			addedKeys.reserve(newPage.entries.size());
			for (const auto& entry : newPage.entries)
			{
				addedKeys.push_back(entry.key);
			}

			// Semantically removes existing page node and replaces it
			// with entry nodes (subtree)
			hierarchy_->addPageEntries(newPage);

			return addedKeys;
		}

		void read(const CopcVoxelKey& key, std::vector<float>& positions,
			std::vector<uint16_t>& r, std::vector<uint16_t>& g,
			std::vector<uint16_t>& b, std::vector<uint16_t>& a)
		{
			const CopcNode* node = hierarchy_->findNode(key);
			if (!node)
			{
				throw std::runtime_error("Invalid COPC node");
			}

			if (node->refersToPage())
			{
				throw std::runtime_error("Attempted to read COPC page as chunk");
			}

			reader_.readChunk(node->entry, positions, r, g, b, a);
		}

		// Accessors
		core::AABB bbox(const CopcVoxelKey& key) const noexcept
		{
			return hierarchy_->computeBbox(key);
		}

		bool isPage(const CopcVoxelKey& key)
		{
			const CopcNode* node = hierarchy_->findNode(key);

			return node && node->refersToPage();
		}

		// Getters
		const glm::dvec3& center() const noexcept { return center_; }
		CopcHierarchy& hierarchy() noexcept { return *hierarchy_; }

	private:
		CopcReader reader_;

		glm::dvec3 center_{ 0.0, 0.0, 0.0 };

		// Optional because it is constructed after reader is opened
		std::optional<CopcHierarchy> hierarchy_;
	};

	class CopcTilesets
	{
	public:
		CopcTileset& getOrCreate(const std::filesystem::path& path)
		{
			std::string normalizedPath = normalize(path);

			auto it = tilesets_.find(normalizedPath);
			if (it != tilesets_.end())
			{
				return *(it->second);
			}

			auto tileset = std::make_unique<CopcTileset>(normalizedPath);
			CopcTileset& ref = *tileset;
			tilesets_[normalizedPath] = std::move(tileset);

			return ref;
		}

		void remove(const std::filesystem::path& path)
		{
			tilesets_.erase(normalize(path));
		}

		void clear()
		{
			tilesets_.clear();
		}

	private:
		std::string normalize(const std::filesystem::path& path)
		{
			return std::filesystem::weakly_canonical(path).string();
		}

		// TODO: think about shared_ptr
		std::unordered_map<std::string, std::unique_ptr<CopcTileset>> tilesets_;
	};
}

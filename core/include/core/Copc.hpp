#pragma once

#include <filesystem>
#include <memory>
#include <unordered_map>
#include <unordered_set>

#include "core/CopcTileset.hpp"

namespace core
{
    using CopcTilesetId = size_t;

    class Copc
    {
    public:
        size_t load(const std::filesystem::path& path)
        {
            const std::string normalizedPath = normalize(path);

            auto it = pathToId_.find(normalizedPath);

            if (it != pathToId_.end())
            {
                return it->second;
            }

            CopcTilesetId id = nextId_++;

            auto tileset = std::make_unique<CopcTileset>(path);
            pathToId_[normalizedPath] = id;
            tilesets_[id] = std::move(tileset);

            return id;
        }

        void unload(const std::filesystem::path& path)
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

        void unloadAll()
        {
            tilesets_.clear();
            pathToId_.clear();
            nextId_ = 1;
        }

        CopcTileset& tileset(CopcTilesetId id)
        {
            auto it = tilesets_.find(id);
            if (it == tilesets_.end())
            {
                throw std::runtime_error("Invalid COPC tileset id");
            }

            return *it->second;
        }

    private:
        std::string normalize(const std::filesystem::path& path)
        {
            // TODO: this goes through filesystem, may be slow
            // and also dangerous and less portable?
            // Use lexically_normal instead?
            
            // Canonical path, the one true, fully resolved absolute path.
            // Weakly canonical does not require full path.
            // For example ./apple/../test to /test
            return std::filesystem::weakly_canonical(path).string();
        }

        std::unordered_map<CopcTilesetId, std::unique_ptr<CopcTileset>> tilesets_;
        std::unordered_map<std::string, size_t> pathToId_;
        size_t nextId_ = 1;
    };
}
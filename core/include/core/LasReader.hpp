#pragma once

#include <vector>
#include <filesystem>
#include <cstdint>

#include "core/AABB.hpp"
#include "core/Utils.hpp"

struct LASreadOpener;
struct LASreader;
struct LASheader;

namespace core
{
	class LasReader
	{
	public:


		struct Options
		{
			bool centerOnZero = true;
		};

		LasReader(Options options);
		~LasReader();

		static void read(const std::filesystem::path& path, size_t& count, std::vector<float>& positions, std::vector<uint32_t>& colors, Options options);

		void openFile(const std::filesystem::path& path);
		void closeFile();
		void readFile(size_t& count, std::vector<float>& positions, std::vector<uint32_t>& colors);

		size_t pointCount() const;
		AABB bounds() const;
		bool hasNext() const;

	private:
		std::filesystem::path path_;
		Options options_;

		LASreadOpener* opener_;
		LASreader* reader_ = nullptr;
		const LASheader* header_ = nullptr; // const before type means you can not modify the object through p
	};
}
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
	struct LasReaderOptions
	{
		bool centerOnZero = true;
	};

	class LasReader
	{
	public:
		// Static read with in-place parameters
		static void read(const std::filesystem::path& path, const LasReaderOptions& options,
			size_t& count, std::vector<float>& positions, std::vector<uint16_t>& r,
			std::vector<uint16_t>& g, std::vector<uint16_t>& b, std::vector<uint16_t>& a);
	
	private:
		LasReader(LasReaderOptions options);
		~LasReader();

		void openFile(const std::filesystem::path& path);
		void closeFile();
		void readFile(size_t& count, std::vector<float>& positions,
			std::vector<uint16_t>& r, std::vector<uint16_t>& g, std::vector<uint16_t>& b,
			std::vector<uint16_t>& a);

		size_t pointCount() const;
		AABB bounds() const;
		bool hasNext() const;

		std::filesystem::path path_;
		LasReaderOptions options_;

		LASreadOpener* opener_ = nullptr;
		LASreader* reader_ = nullptr;
		const LASheader* header_ = nullptr; // const before pointer type means you can not modify the object through pointer
	};
}
#pragma once

#include <vector>
#include <filesystem>
#include <cstdint>
#include <memory>

#include "core/Aabb.hpp"
#include "core/Utils.hpp"

struct LASreadOpener;
struct LASreader;
struct LASheader;

namespace core
{
	struct LasReaderOptions
	{
		bool centerOnZero = false;
		bool zUpToYUp = false;
		//bool normalize = false;
		//size_t subsample = 2;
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
		Aabb bbox() const;
		bool hasNext() const;

		std::filesystem::path path_;
		LasReaderOptions options_;

		std::unique_ptr<LASreadOpener> opener_;
		std::unique_ptr<LASreader> reader_;
		// Const before pointer type means you can not modify the object through pointer
		//const LASheader* header_ = nullptr; // owned by internal LASreader
	};
}
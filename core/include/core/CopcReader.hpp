#pragma once

#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <stdexcept>

#include <lazperf/readers.hpp>
#include <lazperf/header.hpp>
#include <lazperf/filestream.hpp>
#include <lazperf/readers.hpp>

#include "core/AABB.hpp"

namespace core
{
	struct LasHeader
	{
		uint8_t pointFormat;
		uint16_t pointLength;

		double xScale;
		double yScale;
		double zScale;

		double xOffset;
		double yOffset;
		double zOffset;

		double xMax;
		double xMin;

		double yMax;
		double yMin;

		double zMax;
		double zMin;
	};

	struct LasPointFormat6
	{
		int32_t x;
		int32_t y;
		int32_t z;
		uint16_t intensity;
		uint8_t returnNumber : 4;
		uint8_t numberOfReturns : 4;
		uint8_t classificationFlags : 4;
		uint8_t scannerChannel : 2;
		uint8_t scanDirectionFlag : 1;
		uint8_t edgeOfFlightLine : 1;
		uint8_t classification;
		uint8_t userData;
		int16_t scanAngle;
		uint16_t pointSourceId;
		double gpsTime;
	};

	struct LasPointFormat7 : public LasPointFormat6
	{
		uint16_t red;
		uint16_t green;
		uint16_t blue;
	};

	struct VlrHeader
	{
		uint16_t reserved; // must be zero
		char userId[16];

		// NOTE: 2 bytes, not 8
		uint16_t recordId;
		uint16_t recordLengthAfterHeader;

		char description[32];
	};

	struct EvlrHeader
	{
		uint16_t reserved; // must be zero
		char userId[16];
		uint16_t recordId;
		uint64_t recordLengthAfterHeader;
		char description[32];
	};

	struct CopcInfo
	{
		double centerX;
		double centerY;
		double centerZ;

		double halfSize;
		double spacing;

		uint64_t rootPageOffset;
		uint64_t rootPageSize;

		double gpsTimeMin;
		double gpsTimeMax;

		uint64_t reserved[11]; // must be zero
	};

	// Voxel key
	struct CopcVoxelKey
	{
		int32_t level;
		int32_t x;
		int32_t y;
		int32_t z;

		bool operator==(const CopcVoxelKey& other) const noexcept
		{
			return
				level == other.level &&
				x == other.x &&
				y == other.y &&
				z == other.z;
		}
	};
}
namespace std
{
	template <>
	struct hash<core::CopcVoxelKey>
	{
		size_t operator()(const core::CopcVoxelKey& k) const noexcept
		{
			uint64_t h = 1469598103934665603ull;
			auto mix = 
				[&](int32_t v)
				{
				h ^= static_cast<uint64_t>(v) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
				};
			mix(k.level);
			mix(k.x);
			mix(k.y);
			mix(k.z);
			return static_cast<size_t>(h);
		}
	};
}
namespace core
{
	struct CopcEntry
	{
		CopcVoxelKey key;
		uint64_t offset = 0;
		uint32_t byteSize = 0;
		uint32_t pointCount = 0;
	};

	struct CopcPage
	{
		std::vector<CopcEntry> entries;
	};

	struct CopcReaderOptions
	{
		bool centerOnZero = false;
	};

	class CopcReader
	{
	public:
		explicit CopcReader(const std::filesystem::path& path,
			const CopcReaderOptions& opts = {})
			: path_(path), options_(opts)
		{
		}

		void open()
		{
			std::ifstream file(path_, std::ios::binary);
			if (!file)
			{
				throw std::runtime_error("Failed to open COPC file: " + path_.string());
			}

			// Verify LAS version and signature
			verifyLasHeader(file);

			// Read LAS header
			readLasHeader(file);
			
			// Read COPC info, which is in VLR
			readVlrs(file);	
		}

		CopcPage readPage(uint64_t offset, uint64_t size)
		{
			std::ifstream file(path_, std::ios::binary);
			file.seekg(offset, std::ios::beg);
			if (!file)
			{
				throw std::runtime_error("Failed to seek to COPC page offset.");
			}

			const size_t entrySize = sizeof(CopcEntry);
			size_t numEntries = size / entrySize;

			CopcPage page;
			page.entries.resize(numEntries);
			file.read(reinterpret_cast<char*>(page.entries.data()), numEntries * entrySize);

			if (!file)
			{
				throw std::runtime_error("Failed to read COPC hierarchy page.");
			}

			return page;
		}

		void readChunk(const CopcEntry& entry, std::vector<float>& positions,
			std::vector<uint16_t>& r, std::vector<uint16_t>& g,
			std::vector<uint16_t>& b, std::vector<uint16_t>& a)
		{
			std::ifstream file(path_, std::ios::binary);
			if (!file)
			{
				throw std::runtime_error("Failed to open COPC file for chunk read");
			}

			file.seekg(entry.offset, std::ios::beg);

			std::vector<char> compressed(entry.byteSize);
			file.read(compressed.data(), entry.byteSize);
			if (!file)
			{
				throw std::runtime_error("Failed to read LAZ chunk");
			}

			int pointFormat = lasHeader_.pointFormat;
			int pointLength = lasHeader_.pointLength;
			int extraBytes = 0;

			lazperf::reader::chunk_decompressor dec(pointFormat, extraBytes, compressed.data());
			std::vector<char> pointBuf(pointLength);

			positions.reserve(entry.pointCount * 3);
			r.reserve(entry.pointCount);
			g.reserve(entry.pointCount);
			b.reserve(entry.pointCount);
			a.reserve(entry.pointCount);

			glm::vec3 center = {
				(lasHeader_.xMin + lasHeader_.xMax) / 2.0,
				(lasHeader_.yMin + lasHeader_.yMax) / 2.0,
				(lasHeader_.zMin + lasHeader_.zMax) / 2.0
			};

			auto pushPoint = [&](int32_t xi, int32_t yi, int32_t zi,
				uint16_t rValue, uint16_t gValue, uint16_t bValue)
				{
					double x = xi * lasHeader_.xScale + lasHeader_.xOffset;
					double y = yi * lasHeader_.yScale + lasHeader_.yOffset;
					double z = zi * lasHeader_.zScale + lasHeader_.zOffset;

					glm::vec3 point(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
					if (options_.centerOnZero)
					{
						point -= center;
					}

					positions.push_back(point.x);
					positions.push_back(point.y);
					positions.push_back(point.z);

					r.push_back(rValue);
					g.push_back(gValue);
					b.push_back(bValue);
					a.push_back(65535);
				};


			for (uint32_t i = 0; i < entry.pointCount; ++i)
			{
				dec.decompress(pointBuf.data());

				if (pointFormat == 6)
				{
					const auto* p = reinterpret_cast<const LasPointFormat6*>(pointBuf.data());
					pushPoint(p->x, p->y, p->z, 65535, 65535, 65535);
				}
				else if (pointFormat == 7)
				{
					const auto* p = reinterpret_cast<const LasPointFormat7*>(pointBuf.data());
					pushPoint(p->x, p->y, p->z, p->red, p->green, p->blue);
				}
			}

		}


		const CopcInfo& info() const { return copcInfo_; }
		const LasHeader& header() const { return lasHeader_; }

		//void readRootPoints(size_t& count, std::vector<float>& positions,
		//	std::vector<uint16_t>& r, std::vector<uint16_t>& g, std::vector<uint16_t>& b,
		//	std::vector<uint16_t>& a)
		//{
		//	std::ifstream file(path_, std::ios::binary);
		//	if (!file)
		//		throw std::runtime_error("Failed to open file");

		//	// Find root entry (usually L0 (0,0,0))
		//	const CopcEntry& root = entries_[0];

		//	file.seekg(root.offset, std::ios::beg);

		//	std::vector<char> compressed(root.byteSize);
		//	file.read(compressed.data(), root.byteSize);
		//	if (!file)
		//		throw std::runtime_error("Failed to read root LAZ chunk");

		//	// You must know the point format and extra bytes count
		//	// (both come from LAS header you parsed earlier)
		//	int pointFormat = lasHeader_.pointFormat;  // or whatever your COPC LAS header says
		//	int pointLength = lasHeader_.pointLength;
		//	int ebCount = 0;      // extra byte count if any

		//	lazperf::reader::chunk_decompressor dec(pointFormat, ebCount, compressed.data());

		//	std::vector<char> pointBuf(pointLength);

		//	positions.reserve(root.pointCount * 3);
		//	r.reserve(root.pointCount);
		//	g.reserve(root.pointCount);
		//	b.reserve(root.pointCount);
		//	a.reserve(root.pointCount);

		//	glm::vec3 center = {
		//			(lasHeader_.xMin + lasHeader_.xMax) / 2.0,
		//			(lasHeader_.yMin + lasHeader_.yMax) / 2.0,
		//			(lasHeader_.zMin + lasHeader_.zMax) / 2.0
		//	};

		//	for (uint32_t i = 0; i < root.pointCount; i++)
		//	{
		//		dec.decompress(pointBuf.data());

		//		const int32_t* xi = reinterpret_cast<const int32_t*>(&pointBuf[0]);
		//		const int32_t* yi = reinterpret_cast<const int32_t*>(&pointBuf[4]);
		//		const int32_t* zi = reinterpret_cast<const int32_t*>(&pointBuf[8]);

		//		double x = *xi * lasHeader_.xScale + lasHeader_.xOffset;
		//		double y = *yi * lasHeader_.yScale + lasHeader_.yOffset;
		//		double z = *zi * lasHeader_.zScale + lasHeader_.zOffset;

		//		glm::vec3 point(
		//			static_cast<float>(x),
		//			static_cast<float>(y),
		//			static_cast<float>(z)
		//		);

		//		if (options_.centerOnZero)
		//		{
		//			point -= glm::vec3(center);
		//		}

		//		positions.push_back(point.x);
		//		positions.push_back(point.y);
		//		positions.push_back(point.z);

		//		// Hardcode color to black + opaque alpha
		//		r.push_back(0);
		//		g.push_back(0);
		//		b.push_back(0);
		//		a.push_back(65535);
		//	}

		//	count = root.pointCount;
		//	std::cout << "Decompressed " << root.pointCount << " points from root chunk.\n";
		//}


	private:
		void verifyLasHeader(std::ifstream& file)
		{
			// Check LAS signature
			char signature[4];
			file.read(signature, 4);

			if (strncmp(signature, "LASF", 4) != 0)
			{
				throw std::runtime_error("Invalid LAS signature.");
			}

			// Check LAS version is 1.4 (COPC requires 1.4)
			file.seekg(24);

			uint8_t majorVersion;
			uint8_t minorVersion;
			file.read(reinterpret_cast<char*>(&majorVersion), 1);
			file.read(reinterpret_cast<char*>(&minorVersion), 1);

			if (majorVersion != 1 || minorVersion != 4)
			{
				throw std::runtime_error("COPC requires LAS version 1.4.");
			}
		}

		void readLasHeader(std::ifstream& file)
		{
			file.seekg(104);

			file.read(reinterpret_cast<char*>(&lasHeader_.pointFormat), sizeof(uint8_t));
			// Strip LAZ compression flag bits
			lasHeader_.pointFormat &= 0b00111111;

			file.read(reinterpret_cast<char*>(&lasHeader_.pointLength), sizeof(uint16_t));

			file.seekg(131);

			file.read(reinterpret_cast<char*>(&lasHeader_.xScale), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.yScale), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.zScale), sizeof(double));

			file.read(reinterpret_cast<char*>(&lasHeader_.xOffset), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.yOffset), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.zOffset), sizeof(double));

			file.read(reinterpret_cast<char*>(&lasHeader_.xMax), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.xMin), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.yMax), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.yMin), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.zMax), sizeof(double));
			file.read(reinterpret_cast<char*>(&lasHeader_.zMin), sizeof(double));

			/*std::cout << "LAS Point Format: " << int(lasHeader_.pointFormat)
				<< ", Point Length: " << lasHeader_.pointLength << std::endl;*/

			//std::cout << "LAS Scale: ("
			//	<< lasHeader_.xScale << ", "
			//	<< lasHeader_.yScale << ", "
			//	<< lasHeader_.zScale << ")\n";

			//std::cout << "LAS Offset: ("
			//	<< lasHeader_.xOffset << ", "
			//	<< lasHeader_.yOffset << ", "
			//	<< lasHeader_.zOffset << ")\n";

			//std::cout << "LAS Bounds: X[" << lasHeader_.xMin << ", " << lasHeader_.xMax << "] "
			//	<< "Y[" << lasHeader_.yMin << ", " << lasHeader_.yMax << "] "
			//	<< "Z[" << lasHeader_.zMin << ", " << lasHeader_.zMax << "]\n";
		}

		void readVlrs(std::ifstream& file)
		{
			file.seekg(100);

			uint16_t vlrCount = 0;
			file.read(reinterpret_cast<char*>(&vlrCount), sizeof(uint16_t));

			std::cout << "VLR count: " << vlrCount << std::endl;

			file.seekg(375); // first VLR always at offset 375

			for (uint16_t i = 0; i < vlrCount; ++i)
			{
				VlrHeader header{};
				file.read(reinterpret_cast<char*>(&header), sizeof(header));

				std::string userId(header.userId, 16);
				if (userId.find("copc") != std::string::npos && header.recordId == 1)
				{
					readCopcInfo(file);
				}
				else
				{
					// Increment position from current
					file.seekg(header.recordLengthAfterHeader, std::ios::cur);
				}
			}
		}

		/*void readEvlrs(std::ifstream& file)
		{
			uint64_t evlrOffset;
			uint32_t evlrCount;

			file.seekg(235);
			file.read(reinterpret_cast<char*>(&evlrOffset), 8);
			file.read(reinterpret_cast<char*>(&evlrCount), 4);

			std::cout << "EVLR count: " << evlrCount
				<< " at offset: " << evlrOffset << std::endl;

			if (evlrCount == 0) return;

			file.seekg(evlrOffset);
			for (uint32_t i = 0; i < evlrCount; ++i)
			{
				EvlrHeader header{};
				file.read(reinterpret_cast<char*>(&header), sizeof(header));

				std::string userId(header.userId, 16);
				if (userId.find("copc") != std::string::npos && header.recordId == 1000)
				{
					std::cout << "Found COPC Hierarchy EVLR at " << file.tellg() << std::endl;
					readHierarchy(file, header);
				}
				else
				{
					file.seekg(header.recordLengthAfterHeader, std::ios::cur);
				}
			}
		}*/

		void readCopcInfo(std::ifstream& file)
		{
			std::streampos offset = file.tellg();

			file.read(reinterpret_cast<char*>(&copcInfo_), sizeof(CopcInfo));

			if (!file)
			{
				throw std::runtime_error("Failed to read COPC Info VLR data.");
			}
		}

		//void readHierarchy(std::ifstream& file, const EvlrHeader& header)
		//{
		//	// Go to root page offset specified in CopcInfo
		//	file.seekg(copcInfo_.rootPageOffset, std::ios::beg);

		//	uint64_t bytesRemaining = copcInfo_.rootPageSize;
		//	const size_t entrySize = sizeof(Entry);
		//	const size_t numEntries = bytesRemaining / entrySize;

		//	std::cout << "Reading hierarchy page: "
		//		<< numEntries << " entries at offset "
		//		<< copcInfo_.rootPageOffset << std::endl;

		//	for (size_t i = 0; i < numEntries; ++i)
		//	{
		//		Entry entry{};
		//		file.read(reinterpret_cast<char*>(&entry), sizeof(Entry));

		//		if (!file)
		//		{
		//			throw std::runtime_error("Failed reading Entry from hierarchy page");
		//		}

		//		entries_.push_back(entry);
		//		// Interpret the entry
		//		std::cout << "Entry[" << i << "] "
		//			<< " L" << entry.key.level
		//			<< " (" << entry.key.x << ", "
		//			<< entry.key.y << ", "
		//			<< entry.key.z << ")"
		//			<< " offset=" << entry.offset
		//			<< " size=" << entry.byteSize
		//			<< " points=" << entry.pointCount << std::endl;

		//		// TODO: If pointCount == -1, that means this entry points to another hierarchy page
		//		// You can recursively load it later
		//	}
		//}

		std::filesystem::path path_;
		CopcReaderOptions options_;
		LasHeader lasHeader_;
		CopcInfo copcInfo_;
	};
}

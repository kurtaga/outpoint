#pragma once

#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <stdexcept>

#include <lazperf/readers.hpp>
#include <lazperf/header.hpp>
#include <lazperf/filestream.hpp>

#include "core/AABB.hpp"

namespace core
{
	// Normally, C++ adds invisible "padding" bytes between struct
	// members to align data in memory (for faster CPU access).
	// 1 byte field followed by an 8 - byte double will
	// cause the compiler to insert 7 unused bytes of padding.
	// When reading raw binary data that padding would make all
	// the offsets wrong. 
#pragma pack(push, 1) // We tell the compiler to not insert any padding
	struct LasHeader
	{
		char signature[4];

		uint8_t versionMajor;
		uint8_t versionMinor;

		uint16_t headerByteSize;
		uint32_t vlrCount;

		uint8_t pointFormat;
		uint16_t pointRecordByteSize;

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

		bool copcVerify()
		{
			if (strncmp(signature, "LASF", 4) != 0)
			{
				return false;
			}

			if (versionMajor != 1 || versionMinor != 4)
			{
				return false;
			}

			if (pointFormat < 6 || pointFormat > 8)
			{
				return false;
			}

			return true;
		}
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
	
	struct LasPointFormat8 : public LasPointFormat7
	{
		uint16_t nir; // near-infrared channel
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
	struct CopcKey
	{
		int32_t depth;
		int32_t x;
		int32_t y;
		int32_t z;

		bool operator==(const CopcKey& other) const noexcept
		{
			return
				depth == other.depth &&
				x == other.x &&
				y == other.y &&
				z == other.z;
		}
	};
}

namespace std
{
	template<>
	struct hash<core::CopcKey>
	{
		std::size_t operator()(core::CopcKey const& k) const noexcept
		{
			std::hash<uint64_t> h;

			uint64_t k1 = ((uint64_t)k.depth << 32) | k.x;
			uint64_t k2 = ((uint64_t)k.y << 32) | k.z;
			return h(k1) ^ (h(k2) << 1);
		}
	};
}

namespace core
{
	struct CopcEntry
	{
		CopcKey key;
		uint64_t offset = 0;
		uint32_t byteSize = 0;
		uint32_t pointCount = 0; // if -1 it is a page

		bool isChunk() const
		{
			return pointCount != -1;
		}
	};

	//  Below this point, normal memory alignment is restored.
	//  Classes that use STL types, so they should not be packed.
#pragma pack(pop)

	struct CopcPage
	{
		std::vector<CopcEntry> entries;
	};

	struct CopcReadOptions
	{
	};

	class CopcReader
	{
	public:
		CopcReader(const std::filesystem::path& path,
			const CopcReadOptions& options = {})
			: path_(path), options_(options)
		{
		}

		void open()
		{
			std::ifstream file(path_, std::ios::binary);
			if (!file)
			{
				throw std::runtime_error("Failed to open COPC file: " + path_.string());
			}

			// Read LAS header
			readLasHeader(file);

			// Verify it is COPC valid
			if (!lasHeader_.copcVerify())
			{
				throw std::runtime_error("LAS file is not COPC valid");
			}
			
			// Read COPC info, which is in VLR (usually the first)
			readLasVlrs(file);	
		}

		void readPage(uint64_t offset, uint64_t size, std::vector<CopcEntry>& entries)
		{
			std::ifstream file(path_, std::ios::binary);
			file.seekg(offset, std::ios::beg);
			if (!file)
			{
				throw std::runtime_error("Failed to seek to COPC page offset.");
			}

			const size_t entrySize = sizeof(CopcEntry);
			size_t numEntries = size / entrySize;

			entries.resize(numEntries);
			for (size_t i = 0; i < numEntries; i++)
			{
				CopcEntry entry;
				file.read(reinterpret_cast<char*>(&entry.key.depth), 4);
				file.read(reinterpret_cast<char*>(&entry.key.x), 4);
				file.read(reinterpret_cast<char*>(&entry.key.y), 4);
				file.read(reinterpret_cast<char*>(&entry.key.z), 4);
				file.read(reinterpret_cast<char*>(&entry.offset), 8);
				file.read(reinterpret_cast<char*>(&entry.byteSize), 4);
				file.read(reinterpret_cast<char*>(&entry.pointCount), 4);

				if (!file)
				{
					throw std::runtime_error("Failed to read COPC hierarchy page.");
				}

				entries[i] = entry;
			}
		}

		void readChunk(uint64_t offset, uint64_t byteSize, uint32_t pointCount,
			std::vector<float>& positions, std::vector<uint16_t>& r,
			std::vector<uint16_t>& g, std::vector<uint16_t>& b,
			std::vector<uint16_t>& a)
		{
			std::ifstream file(path_, std::ios::binary);
			if (!file)
			{
				throw std::runtime_error("Failed to open COPC file for chunk read");
			}

			file.seekg(offset, std::ios::beg);

			std::vector<char> compressed(byteSize);
			file.read(compressed.data(), byteSize);
			if (!file)
			{
				throw std::runtime_error("Failed to read LAZ chunk");
			}

			int pointFormat = lasHeader_.pointFormat;
			int pointRecordByteSize = lasHeader_.pointRecordByteSize;
			int extraBytes = 0;

			lazperf::reader::chunk_decompressor decompressor{
				pointFormat,
				extraBytes,
				compressed.data()
			};

			std::vector<char> pointBuffer(lasHeader_.pointRecordByteSize);

			auto pushPoint = [&](uint32_t i, int32_t xi, int32_t yi, int32_t zi,
				uint16_t rValue, uint16_t gValue, uint16_t bValue)
				{
					double x = xi * lasHeader_.xScale + lasHeader_.xOffset;
					double y = yi * lasHeader_.yScale + lasHeader_.yOffset;
					double z = zi * lasHeader_.zScale + lasHeader_.zOffset;

					glm::vec3 point(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));

					size_t base = static_cast<size_t>(i) * 3;
					positions[base + 0] = point.x;
					positions[base + 1] = point.y;
					positions[base + 2] = point.z;

					r[i] = rValue;
					g[i] = gValue;
					b[i] = bValue;
					a[i] = 65535;
				};

			positions.resize(pointCount * 3);
			r.resize(pointCount);
			g.resize(pointCount);
			b.resize(pointCount);
			a.resize(pointCount);

			for (uint32_t i = 0; i < pointCount; i++)
			{
				decompressor.decompress(pointBuffer.data());

				switch (pointFormat)
				{
				case 6:
				{
					const auto* point =
						reinterpret_cast<const LasPointFormat6*>(pointBuffer.data());
					pushPoint(i, point->x, point->y, point->z, 65535, 65535, 65535);
					
					break;
				}
				case 7:
				{
					const auto* point =
						reinterpret_cast<const LasPointFormat7*>(pointBuffer.data());
					pushPoint(i, point->x, point->y, point->z, point->red, point->green, point->blue);
					
					break;
				}
				case 8:
				{
					const auto* point =
						reinterpret_cast<const LasPointFormat8*>(pointBuffer.data());
					pushPoint(i, point->x, point->y, point->z, point->red, point->green, point->blue);
					
					break; // nir ignored for now
				}
				default:
					throw std::runtime_error("Unsupported LAS point format: " + std::to_string(pointFormat));
				}
			}
		}

		const LasHeader& lasHeader() const { return lasHeader_; }
		const CopcInfo& copcInfo() const { return copcInfo_; }

	private:
		void readLasHeader(std::ifstream& file)
		{
			// Signature
			file.read(reinterpret_cast<char*>(&lasHeader_.signature), 4);

			// Version
			file.seekg(24);

			file.read(reinterpret_cast<char*>(&lasHeader_.versionMajor), 1);
			file.read(reinterpret_cast<char*>(&lasHeader_.versionMinor), 1);

			// Header byte size
			file.seekg(94);

			file.read(reinterpret_cast<char*>(&lasHeader_.headerByteSize), sizeof(uint16_t));

			// Number of VLRs
			file.seekg(100);

			file.read(reinterpret_cast<char*>(&lasHeader_.vlrCount), sizeof(uint32_t));

			// Point format and record length (byte size)
			file.seekg(104);

			file.read(reinterpret_cast<char*>(&lasHeader_.pointFormat), sizeof(uint8_t));
			
			// Strip LAZ compression flag bits
			lasHeader_.pointFormat &= 0b00111111;

			file.read(reinterpret_cast<char*>(&lasHeader_.pointRecordByteSize), sizeof(uint16_t));

			// Scales, offsets and bbox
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
		}

		void readLasVlrs(std::ifstream& file)
		{
			// VLRs start after the header
			file.seekg(lasHeader_.headerByteSize);

			// Try to find COPC info in one of the VLRs
			for (uint16_t i = 0; i < lasHeader_.vlrCount; ++i)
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

		void readCopcInfo(std::ifstream& file)
		{
			file.read(reinterpret_cast<char*>(&copcInfo_), sizeof(CopcInfo));

			if (!file)
			{
				throw std::runtime_error("Failed to read COPC Info VLR data.");
			}
		}

		std::filesystem::path path_;
		CopcReadOptions options_;
		LasHeader lasHeader_;
		CopcInfo copcInfo_;
	};
}

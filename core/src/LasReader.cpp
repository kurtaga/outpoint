#include "core/LasReader.hpp"

#include <string>
#include <vector>
#include <filesystem>
#include <stdexcept>

#include <LASlib/lasreader.hpp>

#include "core/AABB.hpp"
#include "core/Utils.hpp"


namespace core
{
	void LasReader::read(const std::filesystem::path& path, const LasReaderOptions& options,
		size_t& count, std::vector<float>& positions, std::vector<uint16_t>& r,
		std::vector<uint16_t>& g, std::vector<uint16_t>& b, std::vector<uint16_t>& a)
	{
		LasReader reader{ options };

		reader.openFile(path);
		reader.readFile(count, positions, r, g, b, a);
		reader.closeFile();
	}

	LasReader::LasReader(LasReaderOptions options)
		: options_(options)
	{
	}

	LasReader::~LasReader()
	{
		closeFile();
	}

	void LasReader::openFile(const std::filesystem::path& path)
	{
		closeFile();

		opener_ = std::make_unique<LASreadOpener>();

		// TODO: don't understand this quite
		//opener_->set_buffer_size(50.0f);

		// Selective decompression optimization. Choose what to decompress
		// and ignore the rest
		constexpr U32 decompress_mask =
			LASZIP_DECOMPRESS_SELECTIVE_CHANNEL_RETURNS_XY |
			LASZIP_DECOMPRESS_SELECTIVE_Z |
			LASZIP_DECOMPRESS_SELECTIVE_RGB;
			LASZIP_DECOMPRESS_SELECTIVE_INTENSITY;
		opener_->set_decompress_selective(decompress_mask);

		opener_->set_file_name(path.string().c_str());

		reader_ = std::unique_ptr<LASreader>(opener_->open());

		if (!reader_)
		{
			throw std::runtime_error("Failed to open LAS/LAZ: " + path.string());
		}

		path_ = path;
	}

	void LasReader::closeFile()
	{
		if (reader_)
		{
			reader_->close();
			reader_.reset();
		}

		if (opener_)
		{
			opener_.reset();
		}
	}

	//void LasReader::readFile(size_t& count, std::vector<float>& positions,
	//	std::vector<uint16_t>& r, std::vector<uint16_t>& g, std::vector<uint16_t>& b,
	//	std::vector<uint16_t>& a)
	//{
	//	positions.clear();
	//	r.clear();
	//	g.clear();
	//	b.clear();
	//	a.clear();

	//	float centerX = 0, centerY = 0, centerZ = 0;
	//	if (options_.centerOnZero)
	//	{
	//		auto center = bounds().center();
	//		centerX = center.x;
	//		centerY = center.y;
	//		centerZ = center.z;
	//	}

	//	size_t i = 0;
	//	while (reader_->read_point())
	//	{
	//		if (i % options_.subsample == 0) // subsample
	//		{
	//			const LASpoint& point = reader_->point;

	//			float x = point.get_x() - centerX;
	//			float y = point.get_y() - centerY;
	//			float z = point.get_z() - centerZ;

	//			if (options_.zUpToYUp)
	//			{
	//				 Convert from LAS Z-up to engine Y-up
	//				positions.push_back(x);
	//				positions.push_back(-z);
	//				positions.push_back(y);
	//			}
	//			else
	//			{
	//				positions.push_back(x);
	//				positions.push_back(y);
	//				positions.push_back(z);
	//			}

	//			r.push_back(point.get_R());
	//			g.push_back(point.get_G());
	//			b.push_back(point.get_B());
	//			a.push_back(point.get_intensity());
	//		}
	//		++i;
	//	}

	//	count = positions.size() / 3;
	//}

	void LasReader::readFile(size_t& count, std::vector<float>& positions,
		std::vector<uint16_t>& r, std::vector<uint16_t>& g, std::vector<uint16_t>& b,
		std::vector<uint16_t>& a)
	{
		positions.clear();
		r.clear();
		g.clear();
		b.clear();
		a.clear();

		const size_t n = pointCount() / 4;

		positions.resize(3 * n);
		r.resize(n);
		g.resize(n);
		b.resize(n);
		a.resize(n);

		count = n;

		float centerX = 0, centerY = 0, centerZ = 0;
		if (options_.centerOnZero)
		{
			auto center = bbox().center();
			centerX = center.x;
			centerY = center.y;
			//centerZ = center.z;
			centerZ = 280.0f;
		}
		
		//for (size_t i = 0; reader_->read_point(); i++)
		for (size_t i = 0; i < n; i++)
		{
			reader_->read_point();
			const LASpoint& point = reader_->point;

			positions[3 * i + 0] = point.get_x() - centerX;

			if (options_.zUpToYUp)
			{
				// Convert from LAS Z-up to engine Y-up
				positions[3 * i + 1] = -point.get_z() - centerY;
				positions[3 * i + 2] = point.get_y() - centerZ;
			}
			else
			{
				positions[3 * i + 1] = point.get_y() - centerY;
				positions[3 * i + 2] = point.get_z() - centerZ;
			}
			/*positions[3 * i + 1] = point.get_z() - centerZ;
			positions[3 * i + 2] = point.get_y() - centerY;*/

			r[i] = point.get_R();
			g[i] = point.get_G();
			b[i] = point.get_B();
			a[i] = point.get_intensity();
		}

		AABB bou = bbox();
		std::cout << "Read " << n << " points from " << path_.string() << "\n";
		std::cout << "Header bounds:\n"
			<< "  X: [" << bou.min.x << ", " << bou.max.x << "] delta=" << (bou.max.x - bou.min.x) << "\n"
			<< "  Y: [" << bou.min.y << ", " << bou.max.y << "] delta=" << (bou.max.y - bou.min.y) << "\n"
			<< "  Z: [" << bou.min.z << ", " << bou.max.z << "] delta=" << (bou.max.z - bou.min.z) << "\n";

	}

	size_t LasReader::pointCount() const
	{
		return reader_ ? static_cast<size_t>(reader_->npoints) : 0;
	}

	AABB LasReader::bbox() const
	{
		if (!reader_)
		{
			return AABB{};
		}

		const LASheader& h = reader_->header;

		return AABB{
		  { static_cast<float>(h.min_x), static_cast<float>(h.min_y), static_cast<float>(h.min_z) },
		  { static_cast<float>(h.max_x), static_cast<float>(h.max_y), static_cast<float>(h.max_z) }
		};
	}

	bool LasReader::hasNext() const
	{
		return reader_ && reader_->p_count < reader_->npoints;
	}
}
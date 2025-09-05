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
	LasReader::LasReader(Options options)
		: options_(options)
	{
	}

	LasReader::~LasReader()
	{
		closeFile();
	}

	void LasReader::read(const std::filesystem::path& path, size_t& count, std::vector<float>& positions,
		std::vector<uint32_t>& colors, LasReader::Options options)
	{
		LasReader reader{ options };
		reader.openFile(path);
		reader.readFile(count, positions, colors);
	}

	void LasReader::openFile(const std::filesystem::path& path)
	{
		closeFile();

		opener_ = new LASreadOpener();
		opener_->set_file_name(path.string().c_str());
		reader_ = opener_->open();

		if (!reader_)
		{
			throw std::runtime_error("Failed to open LAS/LAZ: " + path.string());
		}

		path_ = path;
		header_ = &reader_->header;
	}

	void LasReader::closeFile()
	{
		if (reader_)
		{
			reader_->close();
			delete reader_;
			reader_ = nullptr;
		}

		if (opener_)
		{
			delete opener_;
			opener_ = nullptr;
		}

		header_ = nullptr;
	}

	void LasReader::readFile(size_t& count, std::vector<float>& positions, std::vector<uint32_t>& colors)
	{
		positions.clear();
		colors.clear();

		const size_t n = pointCount();

		positions.reserve(3 * n);
		colors.reserve(n);

		count = n;

		float centerX = 0, centerY = 0, centerZ = 0;
		if (options_.centerOnZero)
		{
			auto center = bounds().center();
			centerX = center.x;
			centerY = center.y;
			centerZ = center.z;
		}

		while (reader_->read_point())
		{
			const LASpoint& point = reader_->point;

			positions.push_back(point.get_x() - centerX);
			positions.push_back(point.get_y() - centerY);
			positions.push_back(point.get_z() - centerZ);

			uint32_t packedRgba = utils::pack_rgba8(
				utils::u16_to_u8(point.get_R()),
				utils::u16_to_u8(point.get_G()),
				utils::u16_to_u8(point.get_B())
			);

			colors.push_back(packedRgba);
		}

	}

	size_t LasReader::pointCount() const
	{
		return reader_ ? static_cast<size_t>(reader_->npoints) : 0;
	}

	AABB LasReader::bounds() const
	{
		if (!reader_)
		{
			return AABB{};
		}

		const LASheader& h = *header_;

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
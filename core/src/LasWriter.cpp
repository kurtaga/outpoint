//#include "core/LasWriter.hpp"
//
//#include <iostream>
//#include <LASlib/laswriter.hpp>
//
//#include "core/AABB.hpp"
//
//namespace core
//{
//	PointWriter::PointWriter() {
//		m_header = new LASheader{};
//		m_opener = new LASwriteOpener{};
//	}
//
//	PointWriter::~PointWriter()
//	{
//		closeFile();
//	}
//
//	bool PointWriter::openFile(const std::string& filename)
//	{
//		m_filename = filename;
//
//		m_opener->set_file_name(filename.c_str());
//
//		// Create a LASheader
//		m_header->point_data_format = 2;
//		m_header->point_data_record_length = 26   ; // Format 3 defines data length of 34 bytes 
//
//		// Centimeters
//		//m_header.x_scale_factor = 0.01;
//		//m_header.y_scale_factor = 0.01;
//		//m_header.z_scale_factor = 0.01;
//
//		//m_header.x_offset = 0.0;
//		//m_header.y_offset = 0.0;
//		//m_header.z_offset = 0.0;
//
//		m_writer = m_opener->open(&*m_header);
//
//		if (!m_writer)
//		{
//			std::cerr << "Failed to open LAS writer for: " << filename << std::endl;
//			return false;
//		}
//
//		return true;
//	}
//
//	void PointWriter::writePoint(const Point& point)
//	{
//		if (!m_writer) return;
//
//		LASpoint lasp;
//		lasp.init(&*m_header, m_header->point_data_format, m_header->point_data_record_length, 0);
//
//		lasp.set_X(m_header->get_X(point.position.x));
//		lasp.set_Y(m_header->get_Z(point.position.y));
//		lasp.set_Z(m_header->get_Y(point.position.z));
//
//		lasp.set_R(point.color.r * 65535);
//		lasp.set_G(point.color.g * 65535);
//		lasp.set_B(point.color.b * 65535);
//
//		m_writer->write_point(&lasp);
//		m_writer->update_inventory(&lasp);  // updates bounds/statistics
//	}
//
//	void PointWriter::writePoints(const std::vector<Point>& points)
//	{
//		if (!m_writer) return;
//
//		LASpoint lasp;
//		lasp.init(&*m_header, m_header->point_data_format, m_header->point_data_record_length, 0);
//
//		int i = 0;
//		for (const auto& point : points)
//		{
//			i++;
//			lasp.set_X(m_header->get_X(point.position.x));
//			lasp.set_Y(m_header->get_Y(point.position.z));
//			lasp.set_Z(m_header->get_Z(point.position.y));
//
//			lasp.set_R(point.color.r * 65535);
//			lasp.set_G(point.color.g * 65535);
//			lasp.set_B(point.color.b * 65535);
//
//			m_writer->write_point(&lasp);
//			m_writer->update_inventory(&lasp);
//		}
//
//		m_writer->update_header(&*m_header, true); // Update header after writing all points
//
//		std::cout << "points: " << i << std::endl;
//	}
//
//	void PointWriter::changeBounds(const AABB& bounds)
//	{
//		if (!m_writer) return;
//
//		m_header->min_x = bounds.min.x;
//		m_header->min_y = bounds.min.y;
//		m_header->min_z = bounds.min.z;
//
//		m_header->max_x = bounds.max.x;
//		m_header->max_y = bounds.max.y;
//		m_header->max_z = bounds.max.z;
//	}			
//
//	void PointWriter::closeFile()
//	{
//		if (m_writer)
//		{
//			m_writer->update_header(&*m_header, true);
//			m_writer->close();
//			delete m_writer;
//			m_writer = nullptr;
//		}
//	}
//}
//#pragma once
//
//#include <string>
//#include <vector>
//#include <iostream>
//
//#include <glm/glm.hpp>
//
//struct LASwriteOpener;
//struct LASwriter;
//struct LASheader;
//
//namespace core
//{
//	struct AABB;
//
//
//
//	//struct Point
//	//{
//	//public:
//	//	glm::vec3 position;
//	//	glm::vec3 color;
//	//	glm::vec3 normal;
//	//	float pointSize; // In centimeters // byte
//
//	//	// Default constructor
//	//	Point()
//	//		: position(0.0f), normal(0.0f), color(1.0f), pointSize(1.0f) {
//	//	}
//
//	//	Point(const glm::vec3& position, const glm::vec3& normal, const glm::vec3& color, float pointSize)
//	//		: position(position), normal(normal), color(color), pointSize(pointSize)
//	//	{
//	//	}
//
//	//};
//
//	class PointWriter
//	{
//	public:
//		PointWriter();
//		~PointWriter();
//
//		// Management
//		bool openFile(const std::string& filename);
//		void closeFile();
//
//		// Headers
//		void changeBounds(const AABB& bounds);
//
//		// Data
//		void writePoint(const Point& point);
//		void writePoints(const std::vector<Point>& points);
//		LASheader& getHeader() { return *m_header; }
//
//	private:
//		LASwriteOpener* m_opener;
//		LASwriter* m_writer = nullptr;
//		LASheader* m_header;
//		std::string m_filename;
//	};
//}
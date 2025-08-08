#pragma once

#include <string>
#include <utility>
#include <concepts>

namespace rrc
{
	class Representation
	{
	public:
		virtual ~Representation() = default;

		//  instead of std::string to avoid heap allocations
		virtual const char* name() const { return "Representation"; } 
	};

	template<typename R>
	concept IsRepresentation = std::derived_from<R, Representation>;










	class IntRepresentation : public Representation
	{
	public:
		explicit IntRepresentation(int d) : data(d) {}

		void set(int d) { data = std::move(d); }
		int get() const { return data; }

	private:
		int data;
	};

	class StringRepresentation : public Representation
	{
	public:
		explicit StringRepresentation(std::string d) : data(d) {}

		void set(std::string d) { data = std::move(d); }
		std::string get() const { return data; }

	private:
		std::string data;
	};
}
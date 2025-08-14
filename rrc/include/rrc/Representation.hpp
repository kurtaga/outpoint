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

		virtual void materialze()
		{

		}


		//  char* instead of std::string to avoid heap allocations
		virtual const char* name() const { return "Representation"; } 
	};

	template<typename R>
	concept IsRepresentation = std::derived_from<R, Representation>;
}
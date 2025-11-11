#pragma once

#include <concepts>

// Include services, so derived systems get the include automatically
#include "ecs/Services.hpp"

namespace ecs
{
	//class Services;

	template<typename ContextT>
	class System
	{
	public:
		virtual ~System() = default;
		
		// Default to no-op
		virtual void init(Services& services)
		{
		}

		virtual void run(Services& services, ContextT& context) = 0;

		virtual std::string name() { return "Unnamed System"; }
	};

	template<typename T, typename ContextT>
	concept SystemType = std::derived_from<T, System<ContextT>>;
}
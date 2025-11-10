#pragma once

#include <concepts>

namespace ecs
{
	template<typename StateT>
	class System
	{
	public:
		virtual ~System() = default;
		
		virtual void run(StateT& state) = 0;

		virtual std::string name() { return "UnknownSystem"; }
	};

	template<typename T, typename StateT>
	concept SystemType = std::derived_from<T, System<StateT>>;
}
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <entt/entt.hpp>

#include "engine/System.hpp"

namespace engine
{

class Schedule
{
public:
	explicit Schedule(std::string label)
		: label_(std::move(label))
	{
	}

	SystemBuilder addSystem(RunFn run);

	void run(entt::registry& registry);

	std::string_view label() { return label_; }

private:
	void sort();

	std::string label_ = "unlabeled";
	std::vector<System> systems_;
	std::vector<std::size_t> sorted_;
	bool isDirty_ = true;
};

} // namespace engine

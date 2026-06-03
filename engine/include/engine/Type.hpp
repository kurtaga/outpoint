#pragma once

#include <string_view>

#include <entt/entt.hpp>

namespace engine::type
{

template <typename T>
constexpr entt::id_type id()
{
	return entt::type_hash<T>::value();
}

template <typename T>
constexpr std::string_view label()
{
	return entt::type_name<T>::value();
}

} // namespace engine::type
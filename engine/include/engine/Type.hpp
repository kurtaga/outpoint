#pragma once

#include <string_view>

#include <entt/entt.hpp>

namespace engine::type
{

// TODO: waiting for C++26 reflection...

template <typename Type>
constexpr entt::id_type id()
{
	return entt::type_hash<Type>::value();
}

template <typename Type>
constexpr std::string_view label()
{
	return entt::type_name<Type>::value();
}

} // namespace engine::type
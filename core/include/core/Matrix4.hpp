#pragma once

#include <glm/mat4x4.hpp>

namespace core
{

struct Matrix4
{
	// TODO: support double precision.
	glm::mat4 data{ 1.0f };

	// TODO: (understand) constexpr allows Matrix4 values (e.g. identity) to be constructed at compile-time
	// when the underlying glm::mat4 supports constexpr (depends on GLM configuration).
	// This keeps Matrix4 a pure value type and enables use in constexpr contexts.
	constexpr Matrix4() noexcept = default;
		
	constexpr explicit Matrix4(const glm::mat4& data_) noexcept
		: data(data_)
	{
	}
		
	constexpr explicit Matrix4(glm::mat4&& data_) noexcept
		: data(std::move(data_))
	{
	}

	static Matrix4 identity()
	{
		return {};
	}

	static Matrix4 inverse(const Matrix4& m) noexcept
	{
		return Matrix4{ glm::inverse(m.data) };
	}

	static Matrix4 transpose(const Matrix4& m) noexcept
	{
		return Matrix4{ glm::transpose(m.data) };
	}

	constexpr operator glm::mat4& () noexcept
	{
		return data;
	}
		
	constexpr operator const glm::mat4& () const noexcept
	{
		return data;
	}

	Matrix4 operator*(const Matrix4& rhs) const
	{
		return Matrix4{ data * rhs.data };
	}

	constexpr Matrix4& operator*=(const Matrix4& rhs) noexcept
	{
		data *= rhs.data;
		
		return *this;
	}
};

} // namespace core
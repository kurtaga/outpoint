#pragma once

#include <glm/matrix.hpp>
#include <glm/gtc/matrix_inverse.hpp>

namespace core
{

// TODO: around the codebase sometimes glm::dmat sometimes 
// Matrix4 are used. Think about consistency.

template<int C,/*olumns*/ int R/*ows*/, typename P/*recision*/>
struct Matrix
{
	glm::mat<C, R, P> data{ static_cast<P>(1) };

	constexpr Matrix() noexcept = default;

	constexpr explicit Matrix(const glm::mat<C, R, P>& data_) noexcept
		: data(data_)
	{
	}

	constexpr explicit Matrix(glm::mat<C, R, P>&& data_) noexcept
		: data(std::move(data_))
	{
	}

	// Converting constructor from different precision
	// (e.g., Matrix4d to Matrix4f).
	template<typename OtherP>
	constexpr explicit Matrix(const Matrix<C, R, OtherP>& other) noexcept
		: data(other.data)
	{
	}

	static Matrix identity()
	{
		return {};
	}

	static Matrix inverse(const Matrix& m) noexcept
	{
		return Matrix{ glm::inverse(m.data) };
	}

	static Matrix transpose(const Matrix& m) noexcept
	{
		return Matrix{ glm::transpose(m.data) };
	}

	constexpr operator glm::mat<C, R, P>& () noexcept
	{
		return data;
	}

	constexpr operator const glm::mat<C, R, P>& () const noexcept
	{
		return data;
	}

	Matrix operator*(const Matrix& rhs) const
	{
		return Matrix{ data * rhs.data };
	}

	constexpr Matrix& operator*=(const Matrix& rhs) noexcept
	{
		data *= rhs.data;

		return *this;
	}
};

using Matrix4f = Matrix<4, 4, float>;
using Matrix4d = Matrix<4, 4, double>;
using Matrix3f = Matrix<3, 3, float>;
using Matrix3d = Matrix<3, 3, double>;

} // namespace core

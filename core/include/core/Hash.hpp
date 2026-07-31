#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <string>
#include <string_view>

namespace core
{

// NOTE: the annoying thing is that std::hash returns std::size_t, which
// can be 32-bit on some targets (like WASM).
// 32-bit hash width causes collisions earlier and the annoying part
// is that it's not standardized.
// This file works on std::uint64_t explicitly, preventing that.

template<typename Type>
struct Hasher; // intentionally not implemented

// Types with Hasher<Type> specialization.
template<typename Type>
concept Hashable = requires(const Type& value)
{
	{ Hasher<Type>{}(value) } -> std::convertible_to<std::uint64_t>;
};

// "FNV" stands for Fowler–Noll–Vo hash function.
constexpr std::uint64_t FNV1A_64_OFFSET_BASIS = 0xcbf29ce484222325ULL;
constexpr std::uint64_t FNV1A_64_PRIME = 0x00000100000001b3ULL;

namespace hash
{

// The FNV-1a algorithm explained:
// https://en.wikipedia.org/wiki/Fowler%E2%80%93Noll%E2%80%93Vo_hash_function.
constexpr std::uint64_t fnv1a_64(const std::uint64_t hash, const std::uint8_t byte)
{
	return (hash ^ byte) * FNV1A_64_PRIME;
}

} // namespace hash

// FNV-1a 64-bit hash builder.
class HashBuilder
{
public:
	HashBuilder() = default;

	void combine(float value)
	{
		if (value == 0.0f)
		{
			value = 0.0f; // maps -0.0f to +0.0f
		}

		combine(std::bit_cast<std::uint32_t>(value));
	}

	void combine(double value)
	{
		if (value == 0.0)
		{
			value = 0.0; // maps -0.0 to +0.0
		}

		combine(std::bit_cast<std::uint64_t>(value));
	}

	void combine(const std::string_view value)
	{
		for (const unsigned char c : value)
		{
			hash_ = hash::fnv1a_64(hash_, c);
		}
	}

	template <typename T>
		  requires (std::is_arithmetic_v<T> || std::is_enum_v<T>)
	void combine(const T& value)
	{
		const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
		for (std::size_t i = 0; i < sizeof(value); i++)
		{
			hash_ = hash::fnv1a_64(hash_, bytes[i]);
		}
	}

	// NOTE: finalize accessor is mostly for future-proofing.
	// Fnv-1a needs no finalization, so it just returns raw hash.
	// But some other hash algorithms have this final "avalanche" step.
	std::uint64_t finalize() const
	{
		return hash_;
	}

private:
	std::uint64_t hash_ = FNV1A_64_OFFSET_BASIS;
};

} // namespace core
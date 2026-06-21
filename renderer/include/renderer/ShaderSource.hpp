#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace renderer
{

class ShaderSource
{
public:
	explicit ShaderSource(std::string code, std::string_view label = {})
		: code_(std::move(code)), hash_(std::hash<std::string_view>()(code_)),
		label_(label)
	{
	}

	[[nodiscard]] std::string_view code() const { return code_; }
	[[nodiscard]] size_t hash() const { return hash_; }
	[[nodiscard]] std::string_view label() const { return label_; }

private:
	std::string code_;
	size_t hash_;
	std::string_view label_;
};

namespace shader
{

[[nodiscard]] ShaderSource loadFromFile(const std::filesystem::path& path);

} // namespace shader

} // namespace renderer

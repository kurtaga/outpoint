#include "graphics/ShaderPreprocessor.hpp"

#include <cctype>
#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "core/Assert.hpp"

namespace graphics::shader
{

namespace // anonymous
{

struct Conditional
{
	bool isParentSkipping = false;
	bool isConditionMet = false;
	bool isInElse = false;

	bool isSkipping() const
	{
		if (isParentSkipping)
		{
			return true;
		}

		return isInElse
			? isConditionMet
			: !isConditionMet;
	}
};

class ConditionalStack
{
public:
	bool skipping() const
	{
		return !stack_.empty() && stack_.back().isSkipping();
	}

	void enterIf(bool isConditionMet)
	{
		stack_.push_back(Conditional{
			.isParentSkipping = skipping(),
			.isConditionMet = isConditionMet,
			.isInElse = false
			});
	}

	void enterElse()
	{
		OP_CHECK(!stack_.empty() && "#else without matching #ifdef");

		stack_.back().isInElse = true;
	}

	void endIf()
	{
		OP_CHECK(!stack_.empty() && "#endif without matching #ifdef");

		stack_.pop_back();
	}

	bool isBalanced() const
	{
		return stack_.empty();
	}

private:
	std::vector<Conditional> stack_;
};

std::vector<std::string> tokenize(std::string_view line)
{
	std::vector<std::string> tokens;

	size_t i = 0;
	while (i < line.size())
	{
		while (i < line.size() &&
			std::isspace(static_cast<unsigned char>(line[i])))
		{
			i++; // skip whitespace
		}

		const size_t start = i;
		while (i < line.size() &&
			!std::isspace(static_cast<unsigned char>(line[i])))
		{
			i++; // read word
		}

		if (i > start)
		{
			tokens.emplace_back(line.substr(start, i - start));
		}
	}

	return tokens;
}

const std::string& token(const std::vector<std::string>& tokens,
	  size_t index)
{
	OP_CHECK(index < tokens.size() && "Token does not exist");

	return tokens[index];
}

std::string include_path(const std::string& token)
{
	OP_CHECK(token.size() >= 2 && token.front() == '"' &&
		token.back() == '"' && "#include path must be in quotes");

	return token.substr(1, token.size() - 2);
}

// Inlines the shader's #includes recursively (each resolved via "assets").
// "activeShaderIds" are in-progress shader ids (for cycle detection).
// "includedShaderIds" are all included shader ids (for deduplication).
std::string inline_includes(const core::Asset<Shader>& shader,
	core::Assets<ShaderLoader>& assets,
	const std::unordered_set<std::string>& defines,
	std::unordered_set<size_t>& activeShaderIds,
	std::unordered_set<size_t>& includedShaderIds)
{
	OP_CHECK(!activeShaderIds.contains(shader.id) &&
		"Circular shader include");

	if (includedShaderIds.contains(shader.id))
	{
		return {}; // skip, already included
	}

	activeShaderIds.insert(shader.id);
	includedShaderIds.insert(shader.id);

	std::stringstream input{ shader->source };
	std::stringstream output;

	ConditionalStack conditionalStack;

	std::string line;
	while (std::getline(input, line))
	{
		const std::vector<std::string> tokens = tokenize(line);

		if (tokens.empty() || !tokens.front().starts_with("#"))
		{
			if (!conditionalStack.skipping())
			{
				output << line << "\n";
			}

			continue;
		}

		const std::string& directive = token(tokens, 0);

		// TODO: #define directive.

		if (directive == "#ifdef")
		{
			conditionalStack.enterIf(defines.contains(token(tokens, 1)));
		}
		else if (directive == "#ifndef")
		{
			conditionalStack.enterIf(!defines.contains(token(tokens, 1)));
		}
		else if (directive == "#else")
		{
			conditionalStack.enterElse();
		}
		else if (directive == "#endif")
		{
			conditionalStack.endIf();
		}
		else if (directive == "#include")
		{
			if (!conditionalStack.skipping())
			{
				const std::string& includePath =
					include_path(token(tokens, 1));

				output << inline_includes(assets.loadPersistent(includePath),
					assets, defines, activeShaderIds, includedShaderIds) << "\n";
			}
		}
		else
		{
			OP_CHECK(false && "Unknown preprocessor directive");
		}
	}

	OP_CHECK(conditionalStack.isBalanced() &&
		"Missing #endif");

	activeShaderIds.erase(shader.id);

	return output.str();
}

} // anonymous namespace

std::string preprocess(const core::Asset<Shader>& shader,
	core::Assets<ShaderLoader>& assets,
	const std::unordered_set<std::string>& defines)
{
	std::unordered_set<size_t> activeShaderIds;
	std::unordered_set<size_t> includedShaderIds;

	return inline_includes(shader, assets, defines, activeShaderIds,
		includedShaderIds);
}

} // namespace graphics::shader

#include "graphics/ShaderSourcePreprocessor.hpp"

#include <cctype>
#include <cstddef>
#include <functional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "core/Assert.hpp"

namespace graphics::shader_source
{

namespace // anonymous
{

struct Conditional
{
	bool isParentBranchSkipping = false;
	bool isBranchSkipping = false;
	bool isAlreadyMet = false;

	bool isSkipping() const
	{
		return isParentBranchSkipping || isBranchSkipping;
	}
};

class ConditionalStack
{
public:
	[[nodiscard]] bool skipping() const
	{
		return !stack_.empty() && stack_.back().isSkipping();
	}

	void enterIf(bool isConditionMet)
	{
		stack_.push_back(Conditional{
			.isParentBranchSkipping = skipping(),
			.isBranchSkipping = !isConditionMet,
			.isAlreadyMet = isConditionMet,
		});
	}

	void enterElif(bool isConditionMet)
	{
		OP_CHECK(!stack_.empty() && "#elif without matching #if");

		Conditional& current = stack_.back();

		// Skip this branch if any earlier branch met.
		current.isBranchSkipping = current.isAlreadyMet || !isConditionMet;
		current.isAlreadyMet = current.isAlreadyMet || isConditionMet;
	}

	void enterElse()
	{
		OP_CHECK(!stack_.empty() && "#else without matching #if");

		Conditional& current = stack_.back();

		current.isBranchSkipping = current.isAlreadyMet;
		current.isAlreadyMet = true;
	}

	void endIf()
	{
		OP_CHECK(!stack_.empty() && "#endif without matching #if");

		stack_.pop_back();
	}

	[[nodiscard]] bool isBalanced() const { return stack_.empty(); }

private:
	std::vector<Conditional> stack_;
};

std::vector<std::string> tokenize(std::string_view line)
{
	std::vector<std::string> tokens;

	std::size_t i = 0;
	while (i < line.size())
	{
		while (i < line.size() &&
			std::isspace(static_cast<unsigned char>(line[i])))
		{
			i++; // skip whitespace
		}

		const std::size_t start = i;
		while (i < line.size() &&
			!std::isspace(static_cast<unsigned char>(line[i])))
		{
			i++; // read the token
		}

		if (i > start)
		{
			tokens.emplace_back(line.substr(start, i - start));
		}
	}

	return tokens;
}

const std::string& token(
	const std::vector<std::string>& tokens, std::size_t index)
{
	OP_CHECK(index < tokens.size() && "Token does not exist");

	return tokens[index];
}

bool is_defined(
	const std::string& name, const std::unordered_set<std::string>& defines)
{
	return defines.contains(name);
}

// TODO: grow into full boolean expressions with && and ||.
bool evaluate(const std::vector<std::string>& tokens,
	const std::unordered_set<std::string>& defines)
{
	const std::string& operatorToken = token(tokens, 1);

	if (operatorToken == "defined")
	{
		return is_defined(token(tokens, 2), defines);
	}
	if (operatorToken == "!defined")
	{
		return !is_defined(token(tokens, 2), defines);
	}

	OP_CHECK(false && "#if/#elif expects: defined VALUE or !defined NAME");

	return false;
}

std::string include_path(const std::string& token)
{
	OP_CHECK(token.size() >= 2 && token.front() == '"' && token.back() == '"' &&
		"#include path must be in quotes");

	return token.substr(1, token.size() - 2);
}

// Every #include target, one level deep.
// It is conservative, it collects every #include regardless of #if,
// since defines are not known at this stage.
std::vector<std::string> scan_includes(std::string_view code)
{
	std::vector<std::string> includes;

	std::stringstream input{std::string{code}};

	std::string line;
	while (std::getline(input, line))
	{
		const std::vector<std::string> tokens = tokenize(line);

		if (!tokens.empty() && tokens.front() == "#include")
		{
			includes.push_back(include_path(token(tokens, 1)));
		}
	}

	return includes;
}

void walk_includes_impl(const std::string& uri,
	const std::function<std::string_view(const std::string&)>& readFn,
	std::unordered_set<std::string>& visited)
{
	// Deduplicate shared includes and stop include cycles
	// from recursing forever.
	if (!visited.insert(uri).second)
	{
		return;
	}

	for (const std::string& include : scan_includes(readFn(uri)))
	{
		walk_includes_impl(include, readFn, visited);
	}
}

// Inlines the shader's #includes recursively (each resolved via
// "shaderSources"). "activeUris" are in-progress shader uris (for cycle
// detection). "includedUris" are all included shader uris (for deduplication).
std::string preprocess_impl(const std::string& uri,
	const ShaderSources& shaderSources,
	const std::unordered_set<std::string>& defines,
	std::unordered_set<std::string>& activeUris,
	std::unordered_set<std::string>& includedUris)
{
	OP_CHECK(
		!activeUris.contains(uri) && "Circular preprocessor include detected");

	if (includedUris.contains(uri))
	{
		return {}; // skip, already included
	}

	// Every shader source must already be read.
	const ShaderSource* source = shaderSources.find(uri);
	OP_CHECK(source && "Shader #include source not loaded");

	activeUris.insert(uri);
	includedUris.insert(uri);

	std::stringstream input{source->code};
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

		const std::string& directiveToken = token(tokens, 0);

		// TODO: #define directive.

		if (directiveToken == "#if")
		{
			conditionalStack.enterIf(evaluate(tokens, defines));
		}
		else if (directiveToken == "#elif")
		{
			conditionalStack.enterElif(evaluate(tokens, defines));
		}
		else if (directiveToken == "#else")
		{
			conditionalStack.enterElse();
		}
		else if (directiveToken == "#endif")
		{
			conditionalStack.endIf();
		}
		else if (directiveToken == "#include")
		{
			if (!conditionalStack.skipping())
			{
				const std::string& includePath = include_path(token(tokens, 1));

				output << preprocess_impl(includePath, shaderSources, defines,
							  activeUris, includedUris)
				       << "\n";
			}
		}
		else if (directiveToken == "#error")
		{
			if (!conditionalStack.skipping())
			{
				// TODO: log the shader authored assert message
				// instead of this generic one.
				OP_CHECK(false && "Shader #error directive reached");
			}
		}
		else
		{
			OP_CHECK(false && "Unknown preprocessor directive");
		}
	}

	OP_CHECK(conditionalStack.isBalanced() && "Missing #endif");

	activeUris.erase(uri);

	return output.str();
}

} // anonymous namespace

void walk_includes(const std::string& uri,
	const std::function<std::string_view(const std::string&)>& readFn)
{
	std::unordered_set<std::string> visited;

	walk_includes_impl(uri, readFn, visited);
}

std::string preprocess(const std::string& uri,
	const ShaderSources& shaderSources,
	const std::unordered_set<std::string>& defines)
{
	std::unordered_set<std::string> activeUris;
	std::unordered_set<std::string> includedUris;

	return preprocess_impl(
		uri, shaderSources, defines, activeUris, includedUris);
}

} // namespace graphics::shader_source

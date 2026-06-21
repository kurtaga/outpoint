#pragma once

#include <concepts>
#include <memory>
#include <string_view>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "engine/Type.hpp"

namespace engine
{

class Engine; // forward declare

template<typename T>
concept PluginBuildable = requires(T plugin, Engine& engine)
{
	{ plugin.build(engine) } -> std::same_as<void>;
};

template<typename T>
concept PluginRequires = requires(T plugin, Engine& engine)
{
	{ plugin.require(engine) } -> std::same_as<void>;
};

template<typename T>
concept PluginFinishes = requires(T plugin, Engine& engine)
{
	{ plugin.finish(engine)	} -> std::same_as<void>;
};

template<typename T>
concept Plugin = PluginBuildable<T>;

// Concept-model idiom.
// https://gracicot.github.io/conceptmodel/2017/09/13/concept-model-part1.html
class AnyPlugin {
public:
    template<Plugin P>
    explicit AnyPlugin(P plugin)
        : id_{type::id<P>()}
        , label_{type::label<P>()}
        , hasFinish_{PluginFinishes<P>}
        , self_{std::make_unique<Model<P>>(std::move(plugin))}
    {
    }

	// Non-copyable.
    AnyPlugin(const AnyPlugin&) = delete;
    AnyPlugin& operator=(const AnyPlugin&) = delete;

	// Moveable.
	AnyPlugin(AnyPlugin&&) noexcept = default;
	AnyPlugin& operator=(AnyPlugin&&) noexcept = default;

    [[nodiscard]] entt::id_type id() const
    {
	    return id_;
    }

    [[nodiscard]] std::string_view label() const
    {
	    return label_;
    }

    [[nodiscard]] bool hasFinish() const
    {
	    return hasFinish_;
    }

    void require(Engine& engine)
	{
        self_->require(engine);
    }

    void build(Engine& engine)
	{
        self_->build(engine);
    }

    void finish(Engine& engine)
	{
        self_->finish(engine);
    }

private:
	// NOTE: this interface is called "concept" in original idiom.
	// However in C++20 the term "concept" has concrete language feature meaning.
	// Thus we name this base struct "interface".
    struct Interface
	{
        virtual ~Interface() = default;

        virtual void require(Engine&)
        {
        }

        virtual void build(Engine&) = 0;

        virtual void finish(Engine&)
        {
        }
    };

    template<Plugin P>
    struct Model final : Interface
	{
        P plugin;

        explicit Model(P plugin)
            : plugin{std::move(plugin)}
        {
        }

        void require(Engine& engine) override
    	{
            if constexpr (PluginRequires<P>)
            {
                plugin.require(engine);
            }
        }

        void build(Engine& engine) override
    	{
            plugin.build(engine);
        }

        void finish(Engine& engine) override
    	{
            if constexpr (PluginFinishes<P>)
            {
                plugin.finish(engine);
            }
        }
    };

    entt::id_type id_;
    std::string_view label_;
    bool hasFinish_;
    std::unique_ptr<Interface> self_;
};

} // namespace engine

// Use inside a plugin's require(Engine& engine).
// NOTE: This macro assumes the parameter is named "engine".
#define OP_REQUIRE_PLUGIN(Self, Required) \
	do \
	{ \
		OP_CHECK(engine.hasPlugin<Required>() && \
			#Self " requires " #Required); \
		OP_LOG_DEBUG("{} requires {}", ::engine::type::label<Self>(), \
			::engine::type::label<Required>()); \
	} while (0)
// OP_CHECK captures the expression at compile time
// and never evaluates runtime values.
// That is why type::label<Type>() cannot be used in there.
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

template<typename Type>
concept PluginBuildable = requires(Type plugin, Engine& engine)
{
	{ plugin.build(engine) } -> std::same_as<void>;
};

template<typename Type>
concept PluginRequires = requires(Type plugin, Engine& engine)
{
	{ plugin.require(engine) } -> std::same_as<void>;
};

template<typename Type>
concept PluginFinishes = requires(Type plugin, Engine& engine)
{
	{ plugin.finish(engine)	} -> std::same_as<void>;
};

template<typename Type>
concept Plugin = PluginBuildable<Type>;

// Concept-model idiom.
// https://gracicot.github.io/conceptmodel/2017/09/13/concept-model-part1.html
// TODO: research and possibly use entt::poly instead of Concept-model idiom.
class AnyPlugin {
public:
    template<Plugin PluginType>
    explicit AnyPlugin(PluginType plugin)
        : id_{type::id<PluginType>()}, label_{type::label<PluginType>()}
        , hasFinish_{PluginFinishes<PluginType>}
		, self_{std::make_unique<Model<PluginType>>(std::move(plugin))}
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
	// However, in C++20 the term "concept" has concrete
	// language feature meaning. Thus, we name this base struct "interface".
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

    template<Plugin PluginType>
    struct Model final : Interface
	{
        PluginType plugin;

        explicit Model(PluginType plugin)
            : plugin{std::move(plugin)}
        {
        }

        void require(Engine& engine) override
    	{
            if constexpr (PluginRequires<PluginType>)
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
            if constexpr (PluginFinishes<PluginType>)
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
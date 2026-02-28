#pragma once

#include "core/Assert.hpp"
#include "engine/Engine.hpp"

namespace engine
{

template<typename WorldTag>
struct PipelinedPlugin
{
    void require(Engine& engine)
    {
        OP_CHECK(engine.hasWorld<WorldTag>());
    }

    void build(Engine& engine)
    {
        engine.attachThread<WorldTag>();
    }
};

} // namespace engine

#pragma once

#include <string>
#include <vector>
#include <functional>
#include <iostream>
#include <memory>
#include <unordered_set>

#include "core/DAG.hpp"
#include "renderer/Pass.hpp"
#include "renderer/ResourceId.hpp"
#include "core/FrameInput.hpp"
#include "core/FrameBuffer.hpp"

namespace renderer
{
	class ComputePassBuilder;
	class RenderPassBuilder;

	class RenderGraph
	{
	public:
		using LogicalGraphNode = std::variant<Pass*, ResourceId>;
		using LogicalGraphEdge = ResourceAccess;

		using ExecutionGraphNode = Pass*;
		using ExecutionGraphEdge = std::monostate; // trivial empty struct

		RenderGraph() = default;

		~RenderGraph() = default;

		template<typename T>
		void input(const std::string& name)
		{
			inputs_.insert({ name, typeid(T) });
		}

		template<typename T>
		void output(const std::string& name)
		{
			outputs_.insert({ name, typeid(T) });
		}

		void addPass(std::string name, std::function<void(ComputePassBuilder&)> setup);

		void addPass(std::string name, std::function<void(RenderPassBuilder&)> setup);

		void compile(Device& device);

		void execute(Device& device, wgpu::CommandEncoder& encoder,
			rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer& frameBuffer);

		void printExecution();

		void printLogical();

		// Getters
		std::vector<std::unique_ptr<Pass>>& passes() { return passes_; }
		core::DG<LogicalGraphNode, LogicalGraphEdge>& logicalGraph() { return logicalGraph_; }
		core::DAG<ExecutionGraphNode, ExecutionGraphEdge>& executionGraph() { return executionGraph_; }

	private:
		std::vector<std::unique_ptr<Pass>> passes_; // passes need to be on the heap due to polymorphism

		std::unordered_set<ResourceId> inputs_;
		std::unordered_set<ResourceId> outputs_;

		core::DG<LogicalGraphNode, LogicalGraphEdge> logicalGraph_;
		core::DAG<ExecutionGraphNode, ExecutionGraphEdge> executionGraph_;

		std::vector<Pass*> executionOrder_;
	};
}
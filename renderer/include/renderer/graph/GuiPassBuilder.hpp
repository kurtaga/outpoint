#pragma once

#include <string>
#include <memory>

#include "renderer/gui/ImGuiContext.hpp"
#include "renderer/gui/GuiPanel.hpp"
#include "renderer/graph/GuiPass.hpp"

namespace renderer
{
	class GuiPassBuilder
	{
	public:
		GuiPassBuilder(std::string name, renderer::ImGuiContext& context)
			: name_(std::move(name)), context_(context)
		{
		}

		template <typename T, typename... Args>
			requires std::derived_from<T, GuiPanel>
		GuiPassBuilder& panel(Args&&... args)
		{
			panels_.push_back(std::make_unique<T>(std::forward<Args>(args)...));

			return *this;
		}

		template <typename T, typename... Args>
			requires std::derived_from<T, GuiPanel>
		GuiPassBuilder& panel(ImGuiWindowFlags flags, Args&&... args)
		{
			auto panel = std::make_unique<T>(std::forward<Args>(args)...);
			panel->flags = flags;

			panels_.push_back(std::move(panel));

			return *this;
		}

		GuiPass build()
		{
			GuiPass pass{ name_, context_ };

			for (auto& panel : panels_)
			{
				pass.addPanel(std::move(panel));
			}

			return pass;
		}

		// TODO: implement()

	private:
		std::string name_;

		renderer::ImGuiContext& context_;

		std::vector<std::unique_ptr<GuiPanel>> panels_;
	};
}
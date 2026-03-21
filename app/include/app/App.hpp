#pragma once

#include "Settings.hpp"
#include "engine/Engine.hpp"

namespace app
{
	class App
	{
	public:
		App(Settings settings);

		void run();

	private:
		void init();

		Settings settings_;
		engine::Engine engine_;
	};
}
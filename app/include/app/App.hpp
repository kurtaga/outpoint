#pragma once

#include "Settings.hpp"

class App
{
public:
	App(Settings settings);

	~App() = default;

	void run();

private:
	void init();

	void mainLoop();

	Settings settings_;
};
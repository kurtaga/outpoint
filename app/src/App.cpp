#include "app/App.hpp"
#include "app/Settings.hpp"

#include <iostream>

App::App(Settings settings)
	: settings_(settings)
{}

App::~App()
{}

void App::run()
{
	init();
	mainLoop();
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << settings_.appVersion << std::endl;
}

void App::mainLoop()
{
	// Main loop code here
	std::cout << "Entering main loop." << std::endl;
	for (int i = 0; i < 5; ++i) {
		std::cout << "Main loop iteration: " << i + 1 << std::endl;
	}
	std::cout << "Exiting main loop." << std::endl;
}
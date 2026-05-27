#include <iostream>

#include "app/App.hpp"
#include "app/Settings.hpp"

int main()
{
	app::Settings settings{};

	app::App app{ settings };
	app.run();

	return 0;
}
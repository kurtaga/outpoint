#include <iostream>

#include "app/App.hpp"
#include "app/Settings.hpp"

int main()
{
	Settings settings{};

	App app{ settings };
	app.run();

	return 0;
}
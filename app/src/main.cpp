#include <iostream>

#include "app/App.hpp"
#include "app/Settings.hpp"

int main()
{
	Settings settings{};

	// Heap-allocated because on Emscripten, emscripten_set_main_loop
	// throws to simulate an infinite loop. Stack objects would be
	// destroyed during unwinding, but heap objects survive.
	auto* app = new app::App{ settings };
	app->run();

	delete app;
	return 0;
}
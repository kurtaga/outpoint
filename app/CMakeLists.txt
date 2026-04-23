add_executable(app
	src/main.cpp
	src/App.cpp
)

target_include_directories(app PRIVATE include)
target_link_libraries(app PRIVATE engine tiles3d)

# Dawn's HLSL compiler path (EnsureFXC) loads d3dcompiler_47.dll via LoadLibraryEx
# with LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR. That flag requires a full path, so Dawn
# only finds the DLL if it sits next to app.exe (or Dawn's module). Copy from the
# Windows SDK Redist.
find_file(D3DCOMPILER_DLL
	NAMES d3dcompiler_47.dll
	PATHS "C:/Program Files (x86)/Windows Kits/10/Redist/D3D/x64"
	NO_DEFAULT_PATH
)
if(D3DCOMPILER_DLL)
	add_custom_command(TARGET app POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
			"${D3DCOMPILER_DLL}"
			"$<TARGET_FILE_DIR:app>"
	)
else()
	message(WARNING "d3dcompiler_47.dll not found in Windows SDK Redist - Dawn will fail at runtime when compiling HLSL shaders")
endif()

# Copy shaders next to executable.
add_custom_command(TARGET app POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory
		"${CMAKE_SOURCE_DIR}/assets/shaders"
		"$<TARGET_FILE_DIR:app>/assets/shaders"
)

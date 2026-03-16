add_executable(app
	src/main.cpp
	src/App.cpp
)

target_include_directories(app PRIVATE include)

if(EMSCRIPTEN)
	target_link_libraries(app PRIVATE engine)
	target_compile_definitions(app PRIVATE OUTPOINT_WEB)
	target_link_options(app PRIVATE
		"-sJSPI"
		"-sALLOW_MEMORY_GROWTH"
		"-sUSE_GLFW=3"
		"--preload-file" "${CMAKE_SOURCE_DIR}/assets/shaders@assets/shaders"
	)
	set_target_properties(app PROPERTIES SUFFIX ".html")
else()
	target_link_libraries(app PRIVATE engine)

	# Dawn needs these DLLs at runtime for shader compilation.
	set(DAWN_BUILD_DIR "D:/Libraries/dawn/v20260314.172652/out")
	foreach(DLL d3dcompiler_47.dll dxcompiler.dll dxil.dll)
		add_custom_command(TARGET app POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different
				"${DAWN_BUILD_DIR}/$<CONFIG>/${DLL}"
				$<TARGET_FILE_DIR:app>
		)
	endforeach()
endif()

# Copy shaders next to executable.
add_custom_command(TARGET app POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory
		"${CMAKE_SOURCE_DIR}/assets/shaders"
		"$<TARGET_FILE_DIR:app>/assets/shaders"
)

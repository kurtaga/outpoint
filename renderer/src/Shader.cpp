//#include "renderer/Device.hpp"
//#include "renderer/Shader.hpp"
//
//#include <string>
//#include <stdexcept>
//#include <fstream>
//
//namespace renderer
//{
//	Shader::Shader(Device& device, Stage stage, const std::filesystem::path path, const std::string& entry)
//		: device_(device), stage_(stage), path_(path), entry_(entry)
//	{
//		std::string source = readSource(path);
//		compile(source);
//	}
//
//	std::string Shader::readSource(const std::filesystem::path& path)
//	{
//
//		std::ifstream file(path);
//		if (!file.is_open())
//		{
//			std::cout << path.string() << std::endl;
//			throw std::runtime_error("Failed to open shader file: " + path.string());
//		}
//		return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
//	}
//
//	void Shader::compile(const std::string& source)
//	{
//		wgpu::ShaderModuleDescriptor desc = {};
//		wgpu::ShaderModuleWGSLDescriptor wgslDesc = {};
//		wgslDesc.sType = wgpu::SType::ShaderSourceWGSL;
//		wgslDesc.code = source.c_str();
//		desc.nextInChain = &wgslDesc;
//
//		module_ = device_.handle().CreateShaderModule(&desc);
//
//		if (!module_)
//		{
//			throw std::runtime_error("Failed to compile shader: " + path_.string());
//		}
//
//		std::cout << "Compiled shader: " << path_ << std::endl;
//	}
//}
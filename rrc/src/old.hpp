//#pragma once
//#pragma once
//
//#include <vector>
//#include <memory>
//#include <iostream>
//#include <functional>
//
//#include "rrc/Representation.hpp"
//#include "rrc/Resource.hpp"
//#include "rrc/DAG.hpp"
//
//namespace rrc
//{
//	using Converter = std::function<void(Representation&, Representation&)>;
//
//	template <IsRepresentation From, IsRepresentation To>
//	using TypedConverter = std::function<void(From&, To&)>;
//
//	class Registry
//	{
//	public:
//		Registry() = default;
//		~Registry() = default;
//
//		// Resources
//		Resource& create()
//		{
//			resources_.emplace_back(std::make_unique<Resource>());
//			return *resources_.back().get();
//		}
//
//		// Representations
//		template <IsRepresentation R, typename... Args>
//		R& add(Resource& resource, Args&&... args)
//		{
//			return resource.add<R>(std::forward<Args>(args)...);
//		}
//
//		template <IsRepresentation R>
//		R& get(Resource& resource)
//		{
//			return resource.get<R>();
//		}
//
//		template <IsRepresentation R>
//		R& read(Resource& resource)
//		{
//			// TODO: isLatest and convert both call latest()
//			if (!isLatest<R>(resource))
//			{
//				convert(resource, typeid(R));
//			}
//
//			return resource.get<R>();
//		}
//
//		void convert(Resource& resource, std::type_index to)
//		{
//			std::vector<std::type_index> fromTypes = latest(resource);
//
//			for (std::type_index from : fromTypes)
//			{
//				auto pathOpt = conversion_.findPath(from, to); // optional
//
//				if (!pathOpt.has_value())
//				{
//					continue; // no path
//				}
//
//				std::vector<std::type_index> path = pathOpt.value();
//
//				for (size_t i = 0; i < path.size() - 1; i++)
//				{
//					std::type_index fromType = path[i];
//					std::type_index toType = path[i + 1];
//
//					Representation& from = resource.get(fromType);
//					Representation& to = resource.get(toType);
//
//					const auto& edges = conversion_.adjacency().at(fromType);
//					auto it = std::find_if(edges.begin(), edges.end(),
//						[&](const auto& e)
//						{
//							return e.to == toType;
//						}
//					);
//
//					if (it == edges.end())
//					{
//						throw std::runtime_error("Invalid converter along path.");
//					}
//
//					it->value(from, to);
//
//					uint32_t fromVersion = resource.version(fromType);
//					resource.stamp(toType, fromVersion);
//				}
//			}
//		}
//
//		template <IsRepresentation R>
//		void touch(Resource& resource)
//		{
//			resource.touch<R>();
//
//		}
//
//		std::vector<std::type_index> latest(Resource& resource)
//		{
//			std::vector<std::type_index> result;
//			uint32_t latestVersion = 0;
//
//			for (const auto& [type, version] : resource.versions())
//			{
//				if (version > latestVersion)
//				{
//					latestVersion = version;
//					result.clear();
//					result.push_back(type);
//				}
//				else if (version == latestVersion)
//				{
//					result.push_back(type);
//				}
//			}
//
//			return result;
//		}
//
//		template <IsRepresentation R>
//		bool isLatest(Resource& resource)
//		{
//			std::vector<std::type_index> latestTypes = latest(resource);
//
//			return std::find(latestTypes.begin(), latestTypes.end(), typeid(R)) != latestTypes.end();
//		}
//
//		template <IsRepresentation R>
//		void remove(Resource& resource)
//		{
//			resource.remove<R>();
//		}
//
//		// Converters
//		template <IsRepresentation From, IsRepresentation To>
//		void registerConverter(TypedConverter<From, To> converter)
//		{
//			Converter erased =
//				[converter](Representation& from, Representation& to)
//				{
//					converter(static_cast<From&>(from), static_cast<To&>(to));
//				};
//
//			conversion_.addEdge(typeid(From), typeid(To), erased);
//		}
//
//	private:
//		std::vector<std::unique_ptr<Resource>> resources_;
//		rrc::DAG<std::type_index, Converter> conversion_;
//	};
//}//	const uint64_t bytes = from.size();
		//	const uint64_t count = bytes / sizeof(int);

		//	if (bytes == 0) {
		//		to.data.clear();
		//		return;
		//	}

		//	bool done = false;

		//	from.handle().MapAsync(
		//		wgpu::MapMode::Read,
		//		0,
		//		bytes,
		//		wgpu::CallbackMode::AllowProcessEvents,
		//		[&](wgpu::MapAsyncStatus status, const char* message) {
		//			if (status != wgpu::MapAsyncStatus::Success) {
		//				std::cerr << "Failed to map readback buffer: " << (message ? message : "") << "\n";
		//				done = true;
		//				return;
		//			}

		//			const void* mappedData = from.handle().GetConstMappedRange(0, bytes);
		//			if (!mappedData) {
		//				std::cerr << "Mapped data is null!\n";
		//				done = true;
		//				return;
		//			}

		//			to.data.resize(static_cast<size_t>(count));
		//			std::memcpy(to.data.data(), mappedData, bytes);

		//			from.handle().Unmap();
		//			done = true;
		//		}
		//	);

		//	// pump events until callback completes
		//	while (!done) {
		//		device.Tick();
		//		instance.ProcessEvents();
		//		//std::this_thread::sleep_for(std::chrono::milliseconds(1));
		//	}

		//}

//
//core::PointWriter writer{};
//
//core::PointWriter writer{};
//
//LASheader& h = writer.getHeader();
////h.version_major = 1;
////h.version_minor = 2;
////h.point_data_format = 2;             // Format 2 = XYZ + RGB
////h.point_data_record_length = 26;     // bytes for format 2 in LAS 1.2
////h.x_scale_factor = 0.01;             // 1 cm resolution
////h.y_scale_factor = 0.01;
////h.z_scale_factor = 0.01;
////h.x_offset = 0.0;
////h.y_offset = 0.0;
////h.z_offset = 0.0;
//
//writer.openFile("tiny_debug.las");
//
//// Two or three demo points (color floats 0..1 as your PointWriter expects)
//core::Point p1; p1.position = { 0.00f, 0.00f, 0.00f }; p1.color = { 1,0,0 };
//core::Point p2; p2.position = { 1.00f, 2.00, 3.00f }; p2.color = { 0,1,0 };
//core::Point p3; p3.position = { -6.00f, 9.00f, -6.00f };  p3.color = { 0,0,1 };
//
//writer.writePoint(p1);
//writer.writePoint(p2);
//writer.writePoint(p3);
//
//writer.closeFile();

 /*struct RequestData
		{
			wgpu::Adapter adapter;
			bool done = false;
		} requestData;

		auto callback = []
		(wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, const char* message, RequestData* requestData)
			{
				if (status == wgpu::RequestAdapterStatus::Success)
				{
					requestData->adapter = adapter;
				}
				else
				{
					throw std::runtime_error("Failed to request adapter: " + std::string(message));
				}
				requestData->done = true;
			};

		wgpu::Future future = wgpu_.instance().RequestAdapter(&options, wgpu::CallbackMode::AllowProcessEvents, callback, &requestData);

		while (!requestData.done)
		{
			wgpu_.instance().ProcessEvents();
		}

		assert(requestData.done);

		adapter_ = requestData.adapter;*/

//if (!size) return {};
/*std::promise<void> p;
auto fut = p.get_future();
mappedReadBuffer.MapAsync(wgpu::MapMode::Read, offset, size, wgpu::CallbackMode::AllowProcessEvents,
	[&p](wgpu::MapAsyncStatus status, const char*) mutable {
		if (status != wgpu::MapAsyncStatus::Success) {
			p.set_exception(std::make_exception_ptr(std::runtime_error("MapAsync(Read) failed")));
		}
		else {
			p.set_value();
		}
	});
fut.get();*/
//
//bool done = false;
//
//mappedReadBuffer.MapAsync(
//	wgpu::MapMode::Read,
//	0,
//	size,
//	wgpu::CallbackMode::AllowProcessEvents,
//	[&](wgpu::MapAsyncStatus status, const char* message)
//	{
//		if (status != wgpu::MapAsyncStatus::Success)
//		{
//			std::cerr << "Failed to map readback buffer: " << (message ? message : "") << "\n";
//			done = true;
//			return;
//		}
//
//		done = true;
//	}
//);

// pump events until callback completes
//while (!done)
//{
//	device_.Tick();
//	instance_.ProcessEvents();
//	//std::this_thread::sleep_for(std::chrono::milliseconds(1));
//}
//
//const uint8_t* data = static_cast<const uint8_t*>(mappedReadBuffer.GetConstMappedRange(offset, size));
//std::vector<uint8_t> out(size);
//std::memcpy(out.data(), data, size);
//mappedReadBuffer.Unmap();
//return out;
//		}
//
//		std::vector<uint8_t>  copyToHost(wgpu::Buffer fromHandle)
//		{
//			uint64_t size = fromHandle.GetSize();
//
//			// Create a staging readback buffer on RAM
//			wgpu::Buffer readbackHandle = createBuffer(size, wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead);
//
//			// Encode command to copy from VRAM to RAM
//			copyBufferToBuffer(fromHandle, readbackHandle);
//
//			return readback(readbackHandle, size, 0);

			//// Wait for copy to actually finish
			//std::promise<void> p;
			//auto fut = p.get_future();

			//readbackHandle.MapAsync(wgpu::MapMode::Read, 0, size, wgpu::CallbackMode::AllowProcessEvents,
			//	[&p](wgpu::MapAsyncStatus status, const char* message) mutable // mutable makes captured variables by value const, so you can't alter them, for references this is not true, however out of habit people but mutable here
			//	{
			//		if (status != wgpu::MapAsyncStatus::Success)
			//		{
			//			p.set_exception(std::make_exception_ptr(
			//				std::runtime_error("MapAsync failed with status " + std::to_string(static_cast<int>(status)))
			//			));
			//		}
			//		else
			//		{
			//			p.set_value();
			//		}
			//	});

			//fut.get(); // waits

			//const uint8_t* data = static_cast<const uint8_t*>(
			//	readbackHandle.GetConstMappedRange(0, size)
			//	);

			//// Free RAM memory
			//readbackHandle.Unmap();
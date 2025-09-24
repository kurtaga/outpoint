#pragma once

#include <memory>
#include <optional>
#include <unordered_map>
#include <cstdint>
#include <limits>  
#include <concepts>
#include <string>
#include <typeindex>
#include <any>

namespace rrc
{
	// Simple compile-time boolean for resource policies
	template<bool B>
	struct Answer
	{
		static constexpr bool value = B;
	};
	using Yes = Answer<true>;
	using No = Answer<false>;

	// Resource policy, customizable per resource type
	template<typename Res>
	struct ResourcePolicy
	{
		using cache = No; // default to no caching
	};

	// Polymorphic
	class IResource
	{
	public:
		virtual ~IResource() = default;

		virtual const char* name() const { return "Unknown"; }
	};

	template <typename... Reps>
	class Resource : public IResource
	{
	public:
		virtual ~Resource() = default;

		template<typename Rep, typename... Args>
		Rep& create(Args&&... args)
		{
			auto& slot = std::get<std::optional<Rep>>(reps_);
			if (slot)
			{
				throw std::runtime_error("Representation already created");
			}
			slot.emplace(std::forward<Args>(args)...);
			return *slot;
		}

		template<typename Rep>
		bool has() const
		{
			auto& slot = std::get<std::optional<Rep>>(reps_);
			return slot.has_value();
		}

		template<typename Rep>
		Rep& get()
		{
			auto& slot = std::get<std::optional<Rep>>(reps_);
			if (!slot)
			{
				throw std::runtime_error("Representation not created yet");
			}
			return *slot;
		}

	private:
		std::tuple<std::optional<Reps>...> reps_;
	};
}
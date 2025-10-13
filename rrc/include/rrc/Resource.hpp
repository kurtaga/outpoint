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

		virtual const char* name() const { return "Unnamed"; }
	};

	// NOTE: All user-defined resources must publicly inherit from Resource.
	// Public inheritance establishes an is-a relationship with Resource
	// and thus IResource, enabling polymorphism and uniform handling
	// across resource types.
	template <typename... Reps>
	class Resource : public IResource
	{
	public:
		Resource() = default;
		
		virtual ~Resource() = default;

		using Representations = std::tuple<Reps...>;

		// Construct directly from one of its representations
		//template<OneOf<Reps...> Rep, typename... Args>
		//explicit Resource(Rep&& rep, Args&&... args)
		//{
		//	add<std::decay_t<Rep>>(std::forward<Rep>(rep), std::forward<Args>(args)...);
		//}

		template<typename Rep, typename... Args>
		Rep& add(Args&&... args)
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
		void remove()
		{
			auto& slot = std::get<std::optional<Rep>>(reps_);
			if (!slot)
			{
				throw std::runtime_error("Representation not created yet");
			}
			slot.reset(); // frees the stored Rep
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
#pragma once

#include <memory>
#include <unordered_map>
#include <typeindex>
#include <cstdint>

#include "rrc/Representation.hpp"

namespace rrc
{
	class Registry;

	class Resource
	{
	public:
		friend class Registry;

		~Resource() = default;

	private:
		Resource() = default;

		template <IsRepresentation R, typename... Args>
		R& add(Args&&... args)
		{
			auto instance = std::make_unique<R>(std::forward<Args>(args)...);

			return static_cast<R&>(add(typeid(R), std::move(instance)));
		}

		// Registry convert() utilizes this after using factory to
		// add a representation, if it doesn't exist
		Representation& add(std::type_index type, std::unique_ptr<Representation> representation);

		template <IsRepresentation R>
		void remove()
		{
			representations_.erase(typeid(R));
			versions_.erase(typeid(R));
		}

		template <IsRepresentation R>
		bool has() const
		{
			return has(typeid(R));
		}

		bool has(std::type_index type) const;

		template <IsRepresentation R>
		R& get()
		{
			return static_cast<R&>(get(typeid(R)));
		}

		Representation& get(std::type_index type);

		// Stamp with a newer version
		template <IsRepresentation R>
		void stamp(uint32_t version)
		{
			stamp(typeid(R), version);
		}

		void stamp(std::type_index type, uint32_t version);

		template <IsRepresentation R>
		uint32_t version() const
		{
			return version(typeid(R));
		}

		// Getters
		uint32_t version(std::type_index type) const;
		std::unordered_map<std::type_index, uint32_t>& versions() { return versions_; }

		std::unordered_map<std::type_index, std::unique_ptr<Representation>> representations_;
		std::unordered_map<std::type_index, uint32_t> versions_; // uint32_t to match graphics API
	};
}
#pragma once

#include <memory>
#include <unordered_map>
#include <utility>
#include <typeindex>
#include <stdexcept>
#include <cstdint>

#include "rrc/Representation.hpp"

namespace rrc
{
	class Resource
	{
	public:
		Resource() = default;
		~Resource() = default;

		template <IsRepresentation R, typename... Args>
		R& add(Args&&... args)
		{
			std::unique_ptr<R> instance = std::make_unique<R>(std::forward<Args>(args)...);
			R& result = *instance;

			representations_[typeid(R)] = std::move(instance);
			versions_[typeid(R)] = 0;

			return result;
		}

		template <IsRepresentation R>
		bool has() const
		{
			return representations_.contains(typeid(R));
		}

		template <IsRepresentation R>
		R& get()
		{
			return static_cast<R&>(get(typeid(R)));
		}

		Representation& get(std::type_index type)
		{
			auto it = representations_.find(type);
			if (it == representations_.end())
			{
				throw std::runtime_error("Representation not found");
			}

			return *it->second.get();
		}

		template <IsRepresentation R>
		uint32_t version() const
		{
			return version(typeid(R));
		}

		uint32_t version(std::type_index type) const
		{
			auto it = versions_.find(type);
			if (it == versions_.end())
			{
				throw std::runtime_error("Version not found");
			}
			return it->second;
		}

		std::unordered_map<std::type_index, uint32_t>& versions()
		{
			return versions_;
		}

		//template <IsRepresentation R>
		//void touch()
		//{
		//	versions_[typeid(R)]++;
		//}

		template <IsRepresentation R>
		void stamp(uint32_t version)
		{
			stamp(typeid(R), version);
		}

		void stamp(std::type_index type, uint32_t version)
		{
			versions_[type] = version;
		}

		template <IsRepresentation R>
		void remove()
		{
			representations_.erase(typeid(R));
			versions_.erase(typeid(R));
		}

	private:
		std::unordered_map<std::type_index, std::unique_ptr<Representation>> representations_;
		std::unordered_map<std::type_index, uint32_t> versions_;
	};
}
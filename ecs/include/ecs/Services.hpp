#pragma once

#include <unordered_map>
#include <typeindex>

namespace ecs
{
    class Services
    {
    public:
        template<typename T>
        void bind(T& instance)
        {
            services_[typeid(T)] = &instance;
        }

        template<typename T>
        T& get() const
        {
            return *static_cast<T*>(services_.at(typeid(T)));
        }

    private:
        std::unordered_map<std::type_index, void*> services_;
    };
}
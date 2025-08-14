#pragma once

#include <cstdint>
#include <vector>
#include <limits>
#include <cassert>
#include <utility>
#include <bitset>
#include <cstddef>
#include <unordered_map>
#include <typeindex>
#include <array>
#include <memory>

using Id = uint32_t;
using Generation = uint32_t;

// Handle for an entity
struct Entity
{
    Id id = UINT32_MAX;
    Generation generation = 0;
};

class EntityManager
{
public:
    // Create a valid handle
    Entity create()
    {
        Entity handle;

        // Reuse an invalid handle if available
        if (!invalid_.empty())
        {
            handle.id = invalid_.back();
            invalid_.pop_back();
        }
        // Otherwise, create a new handle
        else
        {
            handle.id = static_cast<Id>(generations_.size());
            generations_.push_back(Generation{ 0 });
        }

        handle.generation = generations_[handle.id];

        return handle;
    }

    void destroy(Entity handle)
    {
        if (!isValid(handle))
        {
            return; // already invalid (destroyed)
        }
        generations_[handle.id]++; 
        invalid_.push_back(handle.id);
    }

    void clear()
    {
        generations_.clear();
        invalid_.clear();
    }

    void reserve(size_t n)
    {
        generations_.reserve(n);
        invalid_.reserve(n);
    }

    // Is handle valid
    bool isValid(Entity handle) const
    {
        return handle.id < generations_.size()
            && generations_[handle.id] == handle.generation;
    }

    size_t totalCapacity() const
    {
        return generations_.size();
    }

    size_t invalidCapacity() const
    {
        return invalid_.size();
    }

    size_t validCapacity() const
    {
        return generations_.size() - invalid_.size();
    }

private:
    std::vector<Generation> generations_;
    std::vector<Id> invalid_; // LIFO
};

class IStorage
{
public:
    virtual ~IStorage() = default;
    virtual void remove(Id e) = 0;
    virtual bool has(Id e) const = 0;
    virtual size_t size() const = 0;
};

template<class T>
class Storage final : public IStorage
{
public:  
    template<class... Args>
    T& emplace(Id id, Args&&... args)
    {
        ensureSparse(id);

        if (sparse[id] != npos)
        {
            return data[sparse[id]]; // already present
        }

        size_t i = dense.size();

        dense.push_back(id);
        data.emplace_back(std::forward<Args>(args)...);

        sparse[id] = i;

        return data.back();
    }

    void remove(Id id) override
    {
        if (id >= sparse.size())
        {
            return;
        }

        size_t i = sparse[id];

        if (i == npos) 
        {
            return; // not present
        }

        size_t last = dense.size() - 1;

        if (i != last)
        {
            // swap-remove to keep dense contiguous
            Id elast = dense[last];
            std::swap(dense[i], dense[last]);
            std::swap(data[i], data[last]);
            sparse[elast] = i;
        }

        dense.pop_back();
        data.pop_back();

        sparse[id] = npos;
    }

    bool has(Id id) const override
    {
        return id < sparse.size()
            && sparse[id] != npos;
    }

    size_t size() const override
    {
        return dense.size();
    }

    T& get(Id id)
    {
        assert(has(id));
        return data[sparse[id]];
    }
    const T& get(Id id) const
    {
        assert(has(id));
        return data[sparse[id]];
    }
    
    // Debug: verify invariants
    void assert_invariants() const
    {
        assert(dense.size() == data.size());

        for (size_t i = 0; i < dense.size(); ++i)
        {
            Id e = dense[i];
            assert(e < sparse.size());
            assert(sparse[e] == i);
        }
    }

private:
    static constexpr size_t npos = std::numeric_limits<size_t>::max(); // not present
    std::vector<Id>  dense;    // entity ids
    std::vector<T>   data;     // components in SoA
    std::vector<size_t> sparse; // index by entity id to get where in dense and data it is

    void ensureSparse(Id id)
    {
        if (id >= sparse.size())
        {
            sparse.resize(id + 1, npos);
        }
    }
};

static constexpr size_t MAX_COMPONENTS = 64; // bump if you need more
using Signature = std::bitset<MAX_COMPONENTS>;

inline size_t next_ctid() { static size_t v = 0; return v++; }
template<class T> size_t ctid() { static size_t id = next_ctid(); return id; }

class World
{
public:
    EntityManager em;
    std::vector<Signature> sigs; // per-entity signature

    std::unordered_map<std::type_index, std::unique_ptr<IStorage>> stores; // keyed by typeid
    std::array<IStorage*, MAX_COMPONENTS> byBit{}; // fast remove by bit
    
    World()
    { 
        byBit.fill(nullptr);
    }

    // Ensure sigs can index this id
    void ensureSigSize(uint32_t id)
    {
        if (id >= sigs.size())
        {
            sigs.resize(id + 1);
        }
    }

    template<class T>
    Storage<T>& storage()
    {
        auto key = std::type_index(typeid(T));
        auto it = stores.find(key);

		// if not found, create a new storage
        if (it == stores.end())
        {
            auto up = std::make_unique<Storage<T>>();
            auto raw = up.get();
            stores.emplace(key, std::move(up));
            // register for bit-based removal
            const size_t bit = ctid<T>();
            assert(bit < MAX_COMPONENTS);
            byBit[bit] = raw;
            return *static_cast<Storage<T>*>(raw);
        }

		// found existing storage
        return *static_cast<Storage<T>*>(it->second.get());
    }

    // ---- entity lifetime ----
    Entity createEntity()
    {
        Entity h = em.create();
        ensureSigSize(h.id);
        return h;
    }

    void destroyEntity(Entity h)
    {
        if (!em.isValid(h)) 
        {
			return; // already destroyed
        }

        if (h.id < sigs.size())
        {
            Signature s = sigs[h.id];
            // remove all components this entity has
            for (size_t bit = 0; bit < MAX_COMPONENTS; ++bit)
            {
                if (!s.test(bit))
                {
                    continue;
                }

                if (byBit[bit])
                {
                    byBit[bit]->remove(h.id);
                }
                            }
            sigs[h.id].reset();
        }
        em.destroy(h);
    }

    // ---- component ops ----
    template<class T, class... Args>
    T& add(Entity h, Args&&... args)
    {
        assert(em.isValid(h));
        ensureSigSize(h.id);
        sigs[h.id].set(ctid<T>(), true);
        return storage<T>().emplace(h.id, std::forward<Args>(args)...);
    }

    template<class T>
    bool has(Entity h) const
    {
        if (!em.isValid(h)) return false;
        auto it = stores.find(std::type_index(typeid(T)));
        if (it == stores.end()) return false;
        return static_cast<Storage<T>*>(it->second.get())->has(h.id);
    }

    template<class T>
    T& get(Entity h)
    {
        assert(em.isValid(h));
        return storage<T>().get(h.id);
    }

    template<class T>
    void remove(Entity h)
    {
        if (!em.isValid(h)) return;
        storage<T>().remove(h.id);
        if (h.id < sigs.size()) sigs[h.id].set(ctid<T>(), false);
    }

    // fast bitset test
    template<class... Ts>
    static Signature needMask()
    {
        Signature s; (s.set(ctid<Ts>()), ...);
        return s;
    }

    bool matchesAll(uint32_t id, const Signature& need) const
    {
        return id < sigs.size() && ((sigs[id] & need) == need);
    }
};
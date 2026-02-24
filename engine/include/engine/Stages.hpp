#pragma once

namespace engine
{

template<typename T>
struct StageTraits
{
	static constexpr bool once = false;
};

struct PreStartup
{
};

template<>
struct StageTraits<PreStartup>
{
	static constexpr bool once = true;
};

struct Startup
{
};

template<>
struct StageTraits<Startup>
{
	static constexpr bool once = true;
};

struct PostStartup
{
};

template<>
struct StageTraits<PostStartup>
{
	static constexpr bool once = true;
};

struct First
{
};

struct Input
{
};

struct PreUpdate
{
};

struct Update
{
};

struct PostUpdate
{
};

struct Last
{
};

struct Extract
{
};

struct Prepare
{
};

struct PreDraw
{
};

struct Draw
{
};

struct PostDraw
{
};

struct Present
{
};

} // namespace engine

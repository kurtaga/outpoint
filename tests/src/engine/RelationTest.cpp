#include <gtest/gtest.h>
#include "engine/Relation.hpp"

namespace engine
{

// --- Test tags ---

struct Owns {};

struct Links {};
template<>
struct RelationTraits<Links> : RelationTraitsBase<Links>
{
	static constexpr bool multi_source = true;
};

struct MultiTarget {};
template<>
struct RelationTraits<MultiTarget> : RelationTraitsBase<MultiTarget>
{
	static constexpr bool multi_target = true;
};

struct Tracked {};
template<>
struct RelationTraits<Tracked> : RelationTraitsBase<Tracked>
{
	static int attachCount;
	static int detachCount;
	static int targetDetachCount;

	static void on_attach(entt::registry&, entt::entity) { ++attachCount; }
	static void on_detach(entt::registry&, entt::entity) { ++detachCount; }
	static void on_target_detach(entt::registry&, entt::entity) { ++targetDetachCount; }
};
int RelationTraits<Tracked>::attachCount = 0;
int RelationTraits<Tracked>::detachCount = 0;
int RelationTraits<Tracked>::targetDetachCount = 0;

} // namespace engine

using namespace engine;

namespace
{

// ============================================================
// 1:1 relation (single source, single target)
// ============================================================

class Relation1to1Test : public ::testing::Test
{
protected:
	entt::registry registry_;
};

TEST_F(Relation1to1Test, ConstructCreatesBackLink)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = b });

	auto* target = registry_.try_get<RelationTarget<Owns>>(b);
	ASSERT_NE(target, nullptr);
	EXPECT_EQ(target->source, a);
}

TEST_F(Relation1to1Test, DestroySourceRemovesBackLink)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = b });

	registry_.destroy(a);

	auto* target = registry_.try_get<RelationTarget<Owns>>(b);
	ASSERT_NE(target, nullptr);
	EXPECT_TRUE(target->source == entt::null);
}

TEST_F(Relation1to1Test, RemoveRelationRemovesBackLink)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = b });

	registry_.remove<Relation<Owns>>(a);

	auto* target = registry_.try_get<RelationTarget<Owns>>(b);
	ASSERT_NE(target, nullptr);
	EXPECT_TRUE(target->source == entt::null);
}

TEST_F(Relation1to1Test, DestroyTargetRemovesSourceRelation)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = b });

	registry_.destroy(b);

	EXPECT_TRUE(registry_.valid(a));
	EXPECT_FALSE(registry_.all_of<Relation<Owns>>(a));
}

TEST_F(Relation1to1Test, SecondSourceOverwritesBackLink)
{
	auto a = registry_.create();
	auto b = registry_.create();
	auto c = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = c });
	registry_.emplace<Relation<Owns>>(b, Relation<Owns>{ .target = c });

	auto& target = registry_.get<RelationTarget<Owns>>(c);
	EXPECT_EQ(target.source, b);
}

// ============================================================
// n:1 relation (multi source, single target)
// ============================================================

class RelationMultiSourceTest : public ::testing::Test
{
protected:
	entt::registry registry_;
};

TEST_F(RelationMultiSourceTest, MultipleSourcesCreateBackLinks)
{
	auto target = registry_.create();
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Links>>(a, Relation<Links>{ .target = target });
	registry_.emplace<Relation<Links>>(b, Relation<Links>{ .target = target });

	auto& rt = registry_.get<RelationTarget<Links>>(target);
	EXPECT_EQ(rt.sources.size(), 2);
}

TEST_F(RelationMultiSourceTest, RemoveSourceUpdatesBackLink)
{
	auto target = registry_.create();
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Links>>(a, Relation<Links>{ .target = target });
	registry_.emplace<Relation<Links>>(b, Relation<Links>{ .target = target });

	registry_.remove<Relation<Links>>(a);

	auto& rt = registry_.get<RelationTarget<Links>>(target);
	ASSERT_EQ(rt.sources.size(), 1);
	EXPECT_EQ(rt.sources[0], b);
}

TEST_F(RelationMultiSourceTest, DestroyTargetRemovesAllSourceRelations)
{
	auto target = registry_.create();
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Links>>(a, Relation<Links>{ .target = target });
	registry_.emplace<Relation<Links>>(b, Relation<Links>{ .target = target });

	registry_.destroy(target);

	EXPECT_TRUE(registry_.valid(a));
	EXPECT_TRUE(registry_.valid(b));
	EXPECT_FALSE(registry_.all_of<Relation<Links>>(a));
	EXPECT_FALSE(registry_.all_of<Relation<Links>>(b));
}

TEST_F(RelationMultiSourceTest, DestroyOneSourceLeavesOther)
{
	auto target = registry_.create();
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Links>>(a, Relation<Links>{ .target = target });
	registry_.emplace<Relation<Links>>(b, Relation<Links>{ .target = target });

	registry_.destroy(a);

	auto& rt = registry_.get<RelationTarget<Links>>(target);
	ASSERT_EQ(rt.sources.size(), 1);
	EXPECT_EQ(rt.sources[0], b);
}

// ============================================================
// 1:n relation (single source, multi target)
// ============================================================

class RelationMultiTargetTest : public ::testing::Test
{
protected:
	entt::registry registry_;
};

TEST_F(RelationMultiTargetTest, ConstructCreatesBackLinksOnAllTargets)
{
	auto a = registry_.create();
	auto t1 = registry_.create();
	auto t2 = registry_.create();
	registry_.emplace<Relation<MultiTarget>>(a,
		Relation<MultiTarget>{ .targets = { t1, t2 } });

	auto* rt1 = registry_.try_get<RelationTarget<MultiTarget>>(t1);
	auto* rt2 = registry_.try_get<RelationTarget<MultiTarget>>(t2);
	ASSERT_NE(rt1, nullptr);
	ASSERT_NE(rt2, nullptr);
	EXPECT_EQ(rt1->source, a);
	EXPECT_EQ(rt2->source, a);
}

TEST_F(RelationMultiTargetTest, DestroySourceCleansUpAllTargets)
{
	auto a = registry_.create();
	auto t1 = registry_.create();
	auto t2 = registry_.create();
	registry_.emplace<Relation<MultiTarget>>(a,
		Relation<MultiTarget>{ .targets = { t1, t2 } });

	registry_.destroy(a);

	auto* rt1 = registry_.try_get<RelationTarget<MultiTarget>>(t1);
	auto* rt2 = registry_.try_get<RelationTarget<MultiTarget>>(t2);
	ASSERT_NE(rt1, nullptr);
	ASSERT_NE(rt2, nullptr);
	EXPECT_TRUE(rt1->source == entt::null);
	EXPECT_TRUE(rt2->source == entt::null);
}

TEST_F(RelationMultiTargetTest, DestroyOneTargetRemovesSourceRelation)
{
	auto a = registry_.create();
	auto t1 = registry_.create();
	auto t2 = registry_.create();
	registry_.emplace<Relation<MultiTarget>>(a,
		Relation<MultiTarget>{ .targets = { t1, t2 } });

	registry_.destroy(t1);

	// Source loses its entire Relation component when any target is destroyed.
	EXPECT_TRUE(registry_.valid(a));
	EXPECT_FALSE(registry_.all_of<Relation<MultiTarget>>(a));
}

// ============================================================
// Custom trait callbacks
// ============================================================

class RelationCallbackTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		RelationTraits<Tracked>::attachCount = 0;
		RelationTraits<Tracked>::detachCount = 0;
		RelationTraits<Tracked>::targetDetachCount = 0;
	}

	entt::registry registry_;
};

TEST_F(RelationCallbackTest, OnAttachFires)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Tracked>>(a, Relation<Tracked>{ .target = b });

	EXPECT_EQ(RelationTraits<Tracked>::attachCount, 1);
}

TEST_F(RelationCallbackTest, OnDetachFires)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Tracked>>(a, Relation<Tracked>{ .target = b });

	registry_.remove<Relation<Tracked>>(a);

	EXPECT_EQ(RelationTraits<Tracked>::detachCount, 1);
}

TEST_F(RelationCallbackTest, OnTargetDetachFires)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Tracked>>(a, Relation<Tracked>{ .target = b });

	registry_.destroy(b);

	EXPECT_EQ(RelationTraits<Tracked>::targetDetachCount, 1);
}

// ============================================================
// Edge cases
// ============================================================

class RelationEdgeCaseTest : public ::testing::Test
{
protected:
	entt::registry registry_;
};

TEST_F(RelationEdgeCaseTest, SelfRelation)
{
	auto a = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = a });

	auto* target = registry_.try_get<RelationTarget<Owns>>(a);
	ASSERT_NE(target, nullptr);
	EXPECT_EQ(target->source, a);
}

TEST_F(RelationEdgeCaseTest, TwoIndependentRelationTypes)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = b });
	registry_.emplace<Relation<Links>>(a, Relation<Links>{ .target = b });

	EXPECT_NE(registry_.try_get<RelationTarget<Owns>>(b), nullptr);
	EXPECT_NE(registry_.try_get<RelationTarget<Links>>(b), nullptr);
}

TEST_F(RelationEdgeCaseTest, EntitySurvivesRelationRemoval)
{
	auto a = registry_.create();
	auto b = registry_.create();
	registry_.emplace<Relation<Owns>>(a, Relation<Owns>{ .target = b });

	registry_.remove<Relation<Owns>>(a);

	EXPECT_TRUE(registry_.valid(a));
	EXPECT_TRUE(registry_.valid(b));
}

} // namespace

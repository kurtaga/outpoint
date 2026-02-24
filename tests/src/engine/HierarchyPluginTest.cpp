#include <gtest/gtest.h>
#include "engine/HierarchyPlugin.hpp"

using namespace engine;

namespace
{

class HierarchyTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		auto& orphaned = registry_.ctx().emplace<OrphanedChildren>();
		orphaned.storage.bind(registry_);
	}

	entt::entity createEntity()
	{
		return registry_.create();
	}

	entt::entity createChild(entt::entity parent)
	{
		auto child = registry_.create();
		registry_.emplace<Relation<ChildOf>>(child,
			Relation<ChildOf>{ .target = parent });
		return child;
	}

	void flush()
	{
		flush_pending_destroys(registry_,
			registry_.ctx().get<OrphanedChildren>());
	}

	entt::registry registry_;
};

// --- Relation wiring ---

TEST_F(HierarchyTest, ChildRelationCreatesBackLink)
{
	auto parent = createEntity();
	auto child = createChild(parent);

	auto* target = registry_.try_get<RelationTarget<ChildOf>>(parent);
	ASSERT_NE(target, nullptr);
	ASSERT_EQ(target->sources.size(), 1);
	EXPECT_EQ(target->sources[0], child);
}

TEST_F(HierarchyTest, MultipleChildrenCreateBackLinks)
{
	auto parent = createEntity();
	auto child1 = createChild(parent);
	auto child2 = createChild(parent);

	auto& target = registry_.get<RelationTarget<ChildOf>>(parent);
	EXPECT_EQ(target.sources.size(), 2);
}

TEST_F(HierarchyTest, DestroyChildRemovesFromParentSources)
{
	auto parent = createEntity();
	auto child1 = createChild(parent);
	auto child2 = createChild(parent);

	registry_.destroy(child1);

	auto& target = registry_.get<RelationTarget<ChildOf>>(parent);
	ASSERT_EQ(target.sources.size(), 1);
	EXPECT_EQ(target.sources[0], child2);
}

// --- Cascade deletion ---

TEST_F(HierarchyTest, DestroyParentDestroysChild)
{
	auto parent = createEntity();
	auto child = createChild(parent);

	registry_.destroy(parent);
	flush();

	EXPECT_FALSE(registry_.valid(child));
}

TEST_F(HierarchyTest, DestroyParentDestroysMultipleChildren)
{
	auto parent = createEntity();
	auto child1 = createChild(parent);
	auto child2 = createChild(parent);
	auto child3 = createChild(parent);

	registry_.destroy(parent);
	flush();

	EXPECT_FALSE(registry_.valid(child1));
	EXPECT_FALSE(registry_.valid(child2));
	EXPECT_FALSE(registry_.valid(child3));
}

TEST_F(HierarchyTest, DestroyParentCascadesToGrandchildren)
{
	auto grandparent = createEntity();
	auto parent = createChild(grandparent);
	auto child = createChild(parent);

	registry_.destroy(grandparent);
	flush();

	EXPECT_FALSE(registry_.valid(parent));
	EXPECT_FALSE(registry_.valid(child));
}

TEST_F(HierarchyTest, DeepHierarchyCascades)
{
	auto e0 = createEntity();
	auto e1 = createChild(e0);
	auto e2 = createChild(e1);
	auto e3 = createChild(e2);

	registry_.destroy(e0);
	flush();

	EXPECT_FALSE(registry_.valid(e1));
	EXPECT_FALSE(registry_.valid(e2));
	EXPECT_FALSE(registry_.valid(e3));
}

TEST_F(HierarchyTest, BranchingHierarchyPartialDestruction)
{
	//        root
	//       /    \
	//     a       b
	//    / \       \
	//  a1  a2      b1

	auto root = createEntity();
	auto a = createChild(root);
	auto b = createChild(root);
	auto a1 = createChild(a);
	auto a2 = createChild(a);
	auto b1 = createChild(b);

	// Destroy only branch a.
	registry_.destroy(a);
	flush();

	EXPECT_FALSE(registry_.valid(a));
	EXPECT_FALSE(registry_.valid(a1));
	EXPECT_FALSE(registry_.valid(a2));

	EXPECT_TRUE(registry_.valid(root));
	EXPECT_TRUE(registry_.valid(b));
	EXPECT_TRUE(registry_.valid(b1));
}

// --- Non-destruction cases ---

TEST_F(HierarchyTest, RemoveRelationDoesNotDestroyChild)
{
	auto parent = createEntity();
	auto child = createChild(parent);

	registry_.remove<Relation<ChildOf>>(child);

	EXPECT_TRUE(registry_.valid(parent));
	EXPECT_TRUE(registry_.valid(child));
}

TEST_F(HierarchyTest, RemoveRelationTargetDoesNotDestroyChildren)
{
	auto parent = createEntity();
	auto child = createChild(parent);

	// Parent entity stays alive, just loses the back-link component.
	registry_.remove<RelationTarget<ChildOf>>(parent);
	flush();

	EXPECT_TRUE(registry_.valid(parent));
	EXPECT_TRUE(registry_.valid(child));
}

TEST_F(HierarchyTest, DestroyChildDoesNotAffectParent)
{
	auto parent = createEntity();
	auto child = createChild(parent);

	registry_.destroy(child);

	EXPECT_TRUE(registry_.valid(parent));
}

TEST_F(HierarchyTest, DestroyChildDoesNotAffectSibling)
{
	auto parent = createEntity();
	auto child1 = createChild(parent);
	auto child2 = createChild(parent);

	registry_.destroy(child1);

	EXPECT_TRUE(registry_.valid(parent));
	EXPECT_TRUE(registry_.valid(child2));
}

// --- Flush edge cases ---

TEST_F(HierarchyTest, FlushWithNoOrphansIsNoop)
{
	auto parent = createEntity();
	auto child = createChild(parent);

	flush();

	EXPECT_TRUE(registry_.valid(parent));
	EXPECT_TRUE(registry_.valid(child));
}

TEST_F(HierarchyTest, DoubleFlushIsIdempotent)
{
	auto parent = createEntity();
	auto child = createChild(parent);

	registry_.destroy(parent);
	flush();
	flush();

	EXPECT_FALSE(registry_.valid(child));
}

TEST_F(HierarchyTest, ChildComponentsSurviveUntilFlush)
{
	struct Health { int value; };

	auto parent = createEntity();
	auto child = createChild(parent);
	registry_.emplace<Health>(child, Health{ 100 });

	registry_.destroy(parent);

	// Before flush, child still exists with its components.
	EXPECT_TRUE(registry_.valid(child));
	EXPECT_EQ(registry_.get<Health>(child).value, 100);

	flush();

	EXPECT_FALSE(registry_.valid(child));
}

} // namespace

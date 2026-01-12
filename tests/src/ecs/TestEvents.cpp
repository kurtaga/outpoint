#include <gtest/gtest.h>

#include "ecs/Events.hpp"

namespace tests
{

using namespace ecs;

// Events

struct PlayerJoined
{
    int playerId = 0;
};

struct PlayerLeft
{
    int playerId = 0;
};

struct DamageDealt
{
    int targetId = 0;
    int amount = 0;
};

// Event Receiver (for testing subscriptions)

class EventReceiver
{
public:
    void onPlayerJoined(const PlayerJoined& event)
    {
        lastPlayerId = event.playerId;
        joinedCount++;
    }

    void onPlayerLeft(const PlayerLeft& event)
    {
        leftCount++;
    }

    int lastPlayerId = -1;
    int joinedCount = 0;
    int leftCount = 0;
};

// Free function
static int sFreeFunctionCallCount = 0;
static int sLastDamageAmount = 0;

void onDamageDealt(const DamageDealt& event)
{
    sFreeFunctionCallCount++;
    sLastDamageAmount = event.amount;
}

// Immediate Events (send/trigger)

TEST(EventsTest, SendTriggersImmediateHandlers)
{
    Events events;
    EventReceiver receiver;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.send<PlayerJoined>(42);

    EXPECT_EQ(receiver.lastPlayerId, 42);
    EXPECT_EQ(receiver.joinedCount, 1);
}

TEST(EventsTest, SendWithNoSubscribersIsNoOp)
{
    Events events;

    // Should not crash
    events.send<PlayerJoined>(123);
}

TEST(EventsTest, MultipleSubscribersReceiveEvent)
{
    Events events;
    EventReceiver receiver1;
    EventReceiver receiver2;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver1);
    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver2);
    events.send<PlayerJoined>(99);

    EXPECT_EQ(receiver1.joinedCount, 1);
    EXPECT_EQ(receiver2.joinedCount, 1);
}

// Queued Events (enqueue/flush)

TEST(EventsTest, EnqueueDoesNotTriggerImmediately)
{
    Events events;
    EventReceiver receiver;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.enqueue<PlayerJoined>(100);

    EXPECT_EQ(receiver.joinedCount, 0);
}

TEST(EventsTest, FlushProcessesQueuedEvents)
{
    Events events;
    EventReceiver receiver;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.enqueue<PlayerJoined>(100);
    events.enqueue<PlayerJoined>(200);

    events.flush<PlayerJoined>();

    EXPECT_EQ(receiver.joinedCount, 2);
    EXPECT_EQ(receiver.lastPlayerId, 200);
}

TEST(EventsTest, FlushOnlyProcessesSpecificEventType)
{
    Events events;
    EventReceiver receiver;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.subscribe<PlayerLeft, &EventReceiver::onPlayerLeft>(&receiver);

    events.enqueue<PlayerJoined>(1);
    events.enqueue<PlayerLeft>(2);

    events.flush<PlayerJoined>();

    EXPECT_EQ(receiver.joinedCount, 1);
    EXPECT_EQ(receiver.leftCount, 0);
}

TEST(EventsTest, FlushAllProcessesAllEventTypes)
{
    Events events;
    EventReceiver receiver;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.subscribe<PlayerLeft, &EventReceiver::onPlayerLeft>(&receiver);

    events.enqueue<PlayerJoined>(1);
    events.enqueue<PlayerLeft>(2);

    events.flushAll();

    EXPECT_EQ(receiver.joinedCount, 1);
    EXPECT_EQ(receiver.leftCount, 1);
}

// Free Function Subscription

TEST(EventsTest, SubscribeFreeFunctionReceivesEvents)
{
    // Reset global state
    sFreeFunctionCallCount = 0;
    sLastDamageAmount = 0;

    Events events;

    events.subscribe<DamageDealt, &onDamageDealt>();
    events.send<DamageDealt>(1, 50);

    EXPECT_EQ(sFreeFunctionCallCount, 1);
    EXPECT_EQ(sLastDamageAmount, 50);
}

// Unsubscription

TEST(EventsTest, UnsubscribeStopsReceivingEvents)
{
    Events events;
    EventReceiver receiver;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.send<PlayerJoined>(1);

    EXPECT_EQ(receiver.joinedCount, 1);

    events.unsubscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.send<PlayerJoined>(2);

    EXPECT_EQ(receiver.joinedCount, 1); // Still 1, not incremented
}

TEST(EventsTest, UnsubscribeAllDisconnectsInstance)
{
    Events events;
    EventReceiver receiver;

    events.subscribe<PlayerJoined, &EventReceiver::onPlayerJoined>(&receiver);
    events.subscribe<PlayerLeft, &EventReceiver::onPlayerLeft>(&receiver);

    events.unsubscribeAll<PlayerJoined>(&receiver);

    events.send<PlayerJoined>(1);
    events.send<PlayerLeft>(2);

    EXPECT_EQ(receiver.joinedCount, 0);
    EXPECT_EQ(receiver.leftCount, 1);
}

// Dispatcher Access

TEST(EventsTest, DispatcherAccessReturnsReference)
{
    Events events;

    entt::dispatcher& d1 = events.dispatcher();
    entt::dispatcher& d2 = events.dispatcher();

    EXPECT_EQ(&d1, &d2);
}

} // namespace tests

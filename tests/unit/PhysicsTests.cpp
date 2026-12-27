/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

// The physics world's collision and status signals and its constraint handles, with a physics
// module but without a window.

#include <oneplay/Base.h>
#include <oneplay/framework/Game.h>
#include <oneplay/physics/NodePhysics.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsModule.h>
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/physics/PhysicsVehicle.h>
#include <oneplay/scenes/Node.h>

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "TestSupport.h"

using namespace OnePlay::Math;
using namespace OnePlay::Physics;
using namespace OnePlay::Scenes;
using OnePlay::Core::ScopedConnection;

namespace {

    /** A game with the physics module and its world, but without a window or a loop. */
    class PhysicsGame final : public OnePlay::Framework::Game {
    public:
        PhysicsGame() noexcept {
            registerModule(*this);
            module().initialize();
        }

        ~PhysicsGame() override {
            module().finalize();
        }

        //----------------------------------------------------------------------------
        /** Runs the physics world for one step of the given milliseconds. */
        void step(float milliseconds) noexcept {
            module().update(milliseconds);
        }

        //----------------------------------------------------------------------------
        [[nodiscard]] PhysicsController& controller() noexcept {
            return *getModule<PhysicsController>();
        }

        //----------------------------------------------------------------------------
        /** The controller as the game sees it: its lifecycle functions are the Module's. */
        [[nodiscard]] OnePlay::Framework::Module& module() noexcept {
            return controller();
        }
    };

    /** Records the collisions it hears. */
    struct CollisionLog {
        //----------------------------------------------------------------------------
        void collided(PhysicsCollisionObject::CollisionEvent event, const PhysicsCollisionObject::CollisionPair&,
                      const Vector3&, const Vector3&) noexcept {
            events.push_back(event == PhysicsCollisionObject::CollisionEvent::Colliding ? "colliding"
                                                                                        : "not colliding");
        }

        std::vector<std::string> events;
        ScopedConnection connection;
    };

    //----------------------------------------------------------------------------
    /** Returns a node with a static sphere of radius 1 at x. */
    NodePtr makeSphere(const char* id, float x) noexcept {
        NodePtr node = Node::create(id);
        node->setTranslation(x, 0.0f, 0.0f);
        PhysicsRigidBody::Parameters parameters(0.0f);
        std::ignore = setCollisionObject(*node, PhysicsCollisionObject::RIGID_BODY, PhysicsCollisionShape::sphere(1.0f),
                                         &parameters);
        return node;
    }

    //----------------------------------------------------------------------------
    /** Returns a node with a dynamic sphere of radius 1 at x, and its rigid body. */
    std::pair<NodePtr, PhysicsRigidBody*> makeBall(const char* id, float x) noexcept {
        NodePtr node = Node::create(id);
        node->setTranslation(x, 0.0f, 0.0f);
        PhysicsRigidBody::Parameters parameters(1.0f);
        std::ignore = setCollisionObject(*node, PhysicsCollisionObject::RIGID_BODY, PhysicsCollisionShape::sphere(1.0f),
                                         &parameters);
        return {node, getCollisionObject<PhysicsRigidBody>(*node)};
    }

}  // namespace

TEST(PhysicsCollision, ASignalSaysWhenTwoObjectsBeginAndStopTouching) {
    PhysicsGame game;
    NodePtr a = makeSphere("a", 0.0f);
    NodePtr b = makeSphere("b", 1.5f);  // overlapping a

    CollisionLog log;
    log.connection = getCollisionObject(*a)->onCollision().connect<&CollisionLog::collided>(log);

    game.step(16.0f);
    EXPECT_EQ(log.events, (std::vector<std::string>{"colliding"}));
    game.step(16.0f);  // still touching: no new event
    EXPECT_EQ(log.events.size(), 1U);

    getCollisionObject(*b)->setEnabled(false);
    game.step(16.0f);
    EXPECT_EQ(log.events, (std::vector<std::string>{"colliding", "not colliding"}));
}

TEST(PhysicsCollision, ASignalStopsWhenItsConnectionEndsAndAPairSignalHearsOnlyItsPair) {
    PhysicsGame game;
    NodePtr a = makeSphere("a", 0.0f);
    NodePtr b = makeSphere("b", 1.5f);
    NodePtr far = makeSphere("far", 100.0f);

    CollisionLog withFar;
    withFar.connection =
        getCollisionObject(*a)->onCollision(getCollisionObject(*far)).connect<&CollisionLog::collided>(withFar);
    CollisionLog any;
    any.connection = getCollisionObject(*a)->onCollision().connect<&CollisionLog::collided>(any);
    any.connection.disconnect();

    game.step(16.0f);
    EXPECT_TRUE(withFar.events.empty());  // a touches b, not far
    EXPECT_TRUE(any.events.empty());      // disconnected before the update
}

TEST(PhysicsCollision, APairIsTheSameWhicheverOfItsObjectsComesFirst) {
    PhysicsGame game;
    std::vector<NodePtr> nodes;
    std::vector<PhysicsCollisionObject*> objects;
    for (int i = 0; i < 6; ++i) {
        nodes.push_back(makeSphere("sphere", 10.0f * static_cast<float>(i)));
        objects.push_back(getCollisionObject(*nodes.back()));
    }
    std::ranges::sort(objects, std::less<>{});  // the order of a pair is that of its addresses

    using Pair = PhysicsCollisionObject::CollisionPair;
    std::set<Pair> pairs{{objects[0], objects[3]}, {objects[1], objects[4]}, {objects[2], objects[5]}};
    EXPECT_TRUE(pairs.contains({objects[3], objects[0]}));
    EXPECT_TRUE(pairs.contains({objects[4], objects[1]}));
    EXPECT_TRUE(pairs.contains({objects[5], objects[2]}));
    EXPECT_FALSE(pairs.contains({objects[0], objects[1]}));
}

TEST(PhysicsCollision, RemovingAnObjectEndsTheConnectionsToItsSignals) {
    PhysicsGame game;
    NodePtr a = makeSphere("a", 0.0f);

    CollisionLog log;
    log.connection = getCollisionObject(*a)->onCollision().connect<&CollisionLog::collided>(log);
    EXPECT_TRUE(log.connection.connected());

    a->removeComponent<PhysicsCollisionObject>();
    EXPECT_FALSE(log.connection.connected());
}

TEST(PhysicsConstraint, AHandleGoesStaleWhenEitherOfItsRigidBodiesGoes) {
    PhysicsGame game;
    PhysicsController& controller = game.controller();
    auto [a, bodyA] = makeBall("a", 0.0f);
    auto [b, bodyB] = makeBall("b", 3.0f);
    auto [c, bodyC] = makeBall("c", 6.0f);
    ASSERT_TRUE(bodyA && bodyB && bodyC);

    const PhysicsConstraintHandle<PhysicsSocketConstraint> ab = controller.createSocketConstraint(bodyA, bodyB);
    const PhysicsConstraintHandle<PhysicsHingeConstraint> bc =
        controller.createHingeConstraint(bodyB, Quaternion(), Vector3(), bodyC, Quaternion(), Vector3());
    EXPECT_TRUE(ab.valid());
    EXPECT_NE(controller.getConstraint(ab), nullptr);
    EXPECT_NE(controller.getConstraint(bc), nullptr);

    b->removeComponent<PhysicsCollisionObject>();  // b is the second body of ab and the first of bc
    EXPECT_EQ(controller.getConstraint(ab), nullptr);
    EXPECT_EQ(controller.getConstraint(bc), nullptr);
    game.step(16.0f);  // the world no longer holds either constraint
}

TEST(PhysicsConstraint, ADestroyedConstraintsHandleStaysStaleWhenItsSlotIsReused) {
    PhysicsGame game;
    PhysicsController& controller = game.controller();
    auto [a, bodyA] = makeBall("a", 0.0f);
    auto [b, bodyB] = makeBall("b", 3.0f);
    ASSERT_TRUE(bodyA && bodyB);

    const auto first = controller.createSocketConstraint(bodyA, bodyB);
    controller.destroyConstraint(first);
    EXPECT_EQ(controller.getConstraint(first), nullptr);

    const auto second = controller.createSocketConstraint(bodyA, bodyB);
    EXPECT_EQ(second.index, first.index);  // the same slot, with a new version
    EXPECT_EQ(controller.getConstraint(first), nullptr);
    EXPECT_NE(controller.getConstraint(second), nullptr);
    controller.destroyConstraint(first);  // stale: ignored
    EXPECT_NE(controller.getConstraint(second), nullptr);
}

TEST(PhysicsVehicle, LeavesTheWorldWithItsNodeComponent) {
    PhysicsGame game;
    NodePtr car = Node::create("car");
    PhysicsRigidBody::Parameters parameters(1.0f);
    PhysicsCollisionObject* vehicle = setCollisionObject(*car, PhysicsCollisionObject::VEHICLE,
                                                         PhysicsCollisionShape::box(Vector3::one()), &parameters);
    ASSERT_NE(vehicle, nullptr);
    const PhysicsVehicle* asVehicle = getCollisionObject<PhysicsVehicle>(*car);
    ASSERT_NE(asVehicle, nullptr);
    EXPECT_NE(asVehicle->getRigidBody(), nullptr);
    game.step(16.0f);

    car->removeComponent<PhysicsCollisionObject>();
    game.step(16.0f);  // the world must not update the vehicle any more
}

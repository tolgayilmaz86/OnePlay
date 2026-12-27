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

#include <oneplay/Base.h>
#include <oneplay/graphics/Light.h>
#include <oneplay/renderer/Camera.h>
#include <oneplay/scenes/Joint.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Scene.h>

#include <string>
#include <utility>
#include <vector>

#include "TestSupport.h"

using namespace OnePlay;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;
using namespace OnePlay::Literals;
using OnePlay::Renderer::Camera;

namespace {

    /** Records the ids of the nodes a scene visits, in order. */
    class VisitRecorder {
    public:
        //----------------------------------------------------------------------------
        bool visit(Node* node) noexcept {
            ids.push_back(node->getId());
            return true;
        }

        std::vector<std::string> ids;
    };

}  // namespace

TEST(Node, AddChildLinksParentAndChildRemoveChildUnlinksThem) {
    NodePtr parent = Node::create("parent");
    NodePtr first = Node::create("first");
    NodePtr second = Node::create("second");

    parent->addChild(first);
    parent->addChild(second);
    EXPECT_EQ(parent->getChildCount(), 2U);
    EXPECT_EQ(first->getParent(), parent.get());
    EXPECT_EQ(parent->getFirstChild(), first.get());
    EXPECT_EQ(first->getNextSibling(), second.get());

    parent->removeChild(first.get());
    EXPECT_EQ(parent->getChildCount(), 1U);
    EXPECT_EQ(first->getParent(), nullptr);
    EXPECT_EQ(parent->getFirstChild(), second.get());
}

TEST(Node, AddChildMovesANodeFromItsOldParent) {
    NodePtr oldParent = Node::create("old");
    NodePtr newParent = Node::create("new");
    NodePtr child = Node::create("child");

    oldParent->addChild(child);
    newParent->addChild(child);
    EXPECT_EQ(oldParent->getChildCount(), 0U);
    EXPECT_EQ(newParent->getChildCount(), 1U);
    EXPECT_EQ(child->getParent(), newParent.get());
}

TEST(Node, ARemovedChildStaysAliveWhileSomeoneHoldsIt) {
    NodePtr parent = Node::create("parent");
    NodeWeakPtr weakChild;
    {
        NodePtr child = Node::create("child");
        weakChild = child;
        parent->addChild(child);
    }
    EXPECT_FALSE(weakChild.expired());  // the parent owns it
    parent->removeAllChildren();
    EXPECT_TRUE(weakChild.expired());  // nobody does now
}

TEST(Node, AChildsWorldTranslationIncludesItsParents) {
    NodePtr parent = Node::create("parent");
    NodePtr child = Node::create("child");
    parent->addChild(child);

    parent->setTranslation(1.0f, 2.0f, 3.0f);
    child->setTranslation(1.0f, 0.0f, 0.0f);
    const Vector3 world = child->getTranslationWorld();
    EXPECT_FLOAT_EQ(world.x, 2.0f);
    EXPECT_FLOAT_EQ(world.y, 2.0f);
    EXPECT_FLOAT_EQ(world.z, 3.0f);
}

TEST(Node, BoundsHoldAPointLightsReachAndItsChildrensBoundsInWorldSpace) {
    NodePtr parent = Node::create("parent");
    NodePtr lamp = Node::create("lamp");
    parent->addChild(lamp);
    lamp->setLight(OnePlay::Graphics::Light::createPoint(1.0f, 1.0f, 1.0f, 2.0f));
    lamp->setTranslation(10.0f, 0.0f, 0.0f);

    const OnePlay::Graphics::BoundingSphere& lampBounds = lamp->getBoundingSphere();
    EXPECT_FLOAT_EQ(lampBounds.center.x, 10.0f);
    EXPECT_FLOAT_EQ(lampBounds.radius, 2.0f);

    // A node without bounds of its own takes its child's.
    const OnePlay::Graphics::BoundingSphere& parentBounds = parent->getBoundingSphere();
    EXPECT_FLOAT_EQ(parentBounds.center.x, 10.0f);
    EXPECT_FLOAT_EQ(parentBounds.radius, 2.0f);

    // An empty node is a point at its place.
    NodePtr empty = Node::create("empty");
    empty->setTranslation(0.0f, 5.0f, 0.0f);
    EXPECT_TRUE(empty->getBoundingSphere().isEmpty());
    EXPECT_FLOAT_EQ(empty->getBoundingSphere().center.y, 5.0f);
}

TEST(Scene, FindNodeFindsNestedNodesById) {
    ScenePtr scene = Scene::create("scene");
    NodePtr root = scene->addNode("root");
    NodePtr leaf = Node::create("leaf");
    root->addChild(leaf);

    EXPECT_EQ(scene->findNode("leaf"), leaf.get());
    EXPECT_EQ(scene->findNode("leaf", {.recursive = false}), nullptr);  // not a top-level node
    EXPECT_EQ(scene->findNode("missing"), nullptr);
}

TEST(Scene, VisitWalksTheSceneDepthFirstInOrder) {
    ScenePtr scene = Scene::create("scene");
    NodePtr a = scene->addNode("a");
    NodePtr b = scene->addNode("b");
    a->addChild(Node::create("a1"));
    a->addChild(Node::create("a2"));
    b->addChild(Node::create("b1"));

    VisitRecorder recorder;
    scene->visit(&recorder, &VisitRecorder::visit);
    EXPECT_EQ(recorder.ids, (std::vector<std::string>{"a", "a1", "a2", "b", "b1"}));
}

TEST(Scene, AVisitorFunctionMaySkipANodesChildrenOrStopTheWalk) {
    ScenePtr scene = Scene::create("scene");
    NodePtr a = scene->addNode("a");
    NodePtr b = scene->addNode("b");
    std::ignore = scene->addNode("c");
    a->addChild(Node::create("a1"));
    b->addChild(Node::create("b1"));

    std::vector<std::string> ids;
    scene->visit([&ids](Node& node) noexcept {
        ids.push_back(node.getId());
        if (node.getId() == "a")
            return Scene::VisitResult::SkipChildren;
        if (node.getId() == "b1")
            return Scene::VisitResult::Stop;
        return Scene::VisitResult::Continue;
    });
    EXPECT_EQ(ids, (std::vector<std::string>{"a", "b", "b1"}));
}

namespace {

    /** Removes each node it visits from the scene, and records the ids it saw. */
    class RemovingVisitor {
    public:
        explicit RemovingVisitor(Scene& scene) noexcept : _scene(scene) {}

        //----------------------------------------------------------------------------
        bool visit(Node* node) noexcept {
            ids.push_back(node->getId());
            if (node->getParent() == nullptr)
                _scene.removeNode(node);
            return true;
        }

        std::vector<std::string> ids;

    private:
        Scene& _scene;
    };

}  // namespace

TEST(Scene, AVisitorMayRemoveTheNodeItIsVisiting) {
    ScenePtr scene = Scene::create("scene");
    NodePtr a = scene->addNode("a");
    a->addChild(Node::create("a1"));
    std::ignore = scene->addNode("b");
    a.reset();  // The scene is the only owner, so removing a frees it unless the visit holds it.

    RemovingVisitor visitor(*scene);
    scene->visit(&visitor, &RemovingVisitor::visit);
    EXPECT_EQ(visitor.ids, (std::vector<std::string>{"a", "a1", "b"}));
    EXPECT_EQ(scene->getNodeCount(), 0U);
}

TEST(Scene, SharesItsActiveCameraWhichNeedNotBeOnANode) {
    auto scene = Scene::create();
    auto camera = Camera::createPerspective(60_deg, 1.5f, 0.1f, 100.0f);
    scene->setActiveCamera(camera);
    EXPECT_EQ(scene->getActiveCamera(), camera.get());

    // The scene keeps the camera alive; it used to drop a camera that had no node.
    Camera* const raw = camera.get();
    camera.reset();
    EXPECT_EQ(scene->getActiveCamera(), raw);

    // A camera node added later does not replace the active camera.
    auto node = Node::create("camera");
    node->setCamera(Camera::createPerspective(45_deg, 1.5f, 0.1f, 100.0f));
    scene->addNode(node);
    EXPECT_EQ(scene->getActiveCamera(), raw);

    scene->setActiveCamera(node->getCameraPtr());
    EXPECT_EQ(scene->getActiveCamera(), node->getCamera());
    scene->setActiveCamera(nullptr);
    EXPECT_EQ(scene->getActiveCamera(), nullptr);
}

TEST(Node, ACloneKeepsWhetherTheNodeIsEnabled) {
    NodePtr node = Node::create("node");
    node->setEnabled(false);
    NodePtr copy = node->clone();
    ASSERT_NE(copy, nullptr);
    EXPECT_FALSE(copy->isEnabled());
}

TEST(Node, OnChangedIsSentWhenItOrAParentMovesForAsLongAsTheConnectionLives) {
    NodePtr parent = Node::create("parent");
    NodePtr child = Node::create("child");
    parent->addChild(child);

    static int changes = 0;
    changes = 0;
    OnePlay::Core::ScopedConnection connection = child->onChanged.connect([](Transform*) noexcept {
        ++changes;
    });

    child->translateX(1.0f);
    EXPECT_EQ(changes, 1);
    parent->translateX(1.0f);  // the child's world transform changes too
    EXPECT_EQ(changes, 2);

    connection.disconnect();
    child->translateX(1.0f);
    EXPECT_EQ(changes, 2);
}

TEST(Transform, AListenerMayReleaseAnotherTransformThatWaitsToSayItChanged) {
    struct Releaser {
        void changed(Transform*) noexcept {
            released.reset();
        }

        NodePtr released = Node::create("released");
    } releaser;

    NodePtr first = Node::create("first");
    NodePtr last = Node::create("last");
    int lastChanges = 0;

    struct Counter {
        void changed(Transform*) noexcept {
            ++count;
        }

        int& count;
    } counter{lastChanges};

    const Core::ScopedConnection releases = first->onChanged.connect<&Releaser::changed>(releaser);
    const Core::ScopedConnection counts = last->onChanged.connect<&Counter::changed>(counter);

    Transform::suspendTransformChanged();
    first->setTranslation(1.0f, 0.0f, 0.0f);
    releaser.released->setTranslation(1.0f, 0.0f, 0.0f);
    last->setTranslation(1.0f, 0.0f, 0.0f);
    Transform::resumeTransformChanged();

    EXPECT_EQ(releaser.released, nullptr);
    EXPECT_EQ(lastChanges, 1);
}

namespace {

    /** Runs a function when a node changes, once. */
    template <typename Function>
    struct OnceChanged {
        //----------------------------------------------------------------------------
        void changed(Transform*) noexcept {
            if (!std::exchange(done, true))
                function();
        }

        Function function;
        bool done{false};
    };

}  // namespace

// The next two tests hold no weak pointer to what they release: one would keep its memory allocated,
// and hide a use of it from AddressSanitizer.

TEST(Node, AChildsListenerMayReleaseTheChildWhileItsParentMoves) {
    for (const bool suspended : {false, true}) {
        SCOPED_TRACE(suspended ? "changes wait" : "changes are sent at once");
        NodePtr parent = Node::create("parent");
        NodePtr last = Node::create("last");
        parent->addChild(Node::create("first"));
        parent->addChild(Node::create("second"));
        parent->addChild(last);
        EXPECT_EQ(last->getTranslationWorld(), Vector3::zero());  // it caches its world matrix

        // The child being told goes, and the one that is next.
        OnceChanged releaser{[&]() noexcept {
            parent->removeChild(parent->getFirstChild());
            parent->removeChild(parent->getFirstChild());
        }};
        const Core::ScopedConnection connection =
            parent->getFirstChild()->onChanged.connect<&decltype(releaser)::changed>(releaser);

        if (suspended)
            Transform::suspendTransformChanged();
        parent->setTranslation(1.0f, 0.0f, 0.0f);
        if (suspended)
            Transform::resumeTransformChanged();

        EXPECT_EQ(parent->getChildCount(), 1U);
        EXPECT_EQ(last->getTranslationWorld(), Vector3(1.0f, 0.0f, 0.0f));
    }
}

TEST(Node, AChildsListenerMayReleaseTheParentThatMoves) {
    for (const bool isJoint : {false, true}) {
        SCOPED_TRACE(isJoint ? "a joint" : "a node");
        NodePtr parent = isJoint ? NodePtr(Joint::create("joint")) : Node::create("node");
        parent->addChild(Node::create("first"));
        parent->addChild(Node::create("second"));

        Node* moved = parent.get();
        OnceChanged releaser{[&]() noexcept {
            parent.reset();
        }};
        const Core::ScopedConnection connection =
            parent->getFirstChild()->onChanged.connect<&decltype(releaser)::changed>(releaser);

        moved->setTranslation(1.0f, 0.0f, 0.0f);
        EXPECT_FALSE(connection.connected());  // the child went with its parent
    }
}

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

// The scene graph's heap: a scene gives back all the memory its nodes took, and finding, moving
// and visiting nodes allocate nothing, as a running frame needs (docs/modernization.md,
// "No Heap Allocation in a Running Frame").

#include <oneplay/Base.h>
#include <oneplay/graphics/Light.h>
#include <oneplay/renderer/Camera.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Scene.h>

#include <format>
#include <tuple>
#include <vector>

#include "HeapTestSupport.h"

using namespace OnePlay;
using namespace OnePlay::Scenes;
using namespace OnePlay::Literals;
using namespace HeapTest::Literals;

namespace {

    constexpr int kBranches = 10;
    constexpr int kLeavesPerBranch = 10;

    //----------------------------------------------------------------------------
    /**
     * A scene of a root node with kBranches branches of kLeavesPerBranch leaves each, named
     * "branch-<b>" and "leaf-<b>-<l>", and a camera and a light.
     */
    [[nodiscard]] ScenePtr makeScene() noexcept {
        ScenePtr scene = Scene::create("scene");
        NodePtr root = scene->addNode("root");
        for (int b = 0; b < kBranches; ++b) {
            NodePtr branch = Node::create(std::format("branch-{}", b));
            for (int l = 0; l < kLeavesPerBranch; ++l)
                branch->addChild(Node::create(std::format("leaf-{}-{}", b, l)));
            root->addChild(branch);
        }

        NodePtr camera = scene->addNode("camera");
        camera->setCamera(Renderer::Camera::createPerspective(60_deg, 1.5f, 0.1f, 100.0f));
        scene->setActiveCamera(camera->getCameraPtr());
        NodePtr lamp = scene->addNode("lamp");
        lamp->setLight(Graphics::Light::createPoint(1.0f, 1.0f, 1.0f, 10.0f));
        return scene;
    }

    /**
     * The scene tests. The engine keeps a list of every scene (Scene.cpp), which grows with the
     * first scene and keeps its capacity, as long as the program runs. The list of active camera
     * observers is made when a scene first gets a camera, and MSVC's debug library allocates a
     * small record even for an empty list. Neither is a leak, so the suite makes a scene with a
     * camera before the tests; a test that keeps more scenes alive at once than any before it may
     * grow the list of scenes again.
     */
    class SceneHeap : public testing::Test {
    protected:
        //----------------------------------------------------------------------------
        static void SetUpTestSuite() {
            const ScenePtr scene = Scene::create();
            scene->setActiveCamera(Renderer::Camera::createPerspective(60_deg, 1.5f, 0.1f, 100.0f));
        }
    };

}  // namespace

TEST_F(SceneHeap, AScenesMemoryIsFreedWithItsLastReference) {
    const HeapTest::Usage usage = HeapTest::measure([] {
        const ScenePtr scene = makeScene();
    });

    EXPECT_GT(usage.allocations, static_cast<std::uint64_t>(kBranches * kLeavesPerBranch));  // it built something
    EXPECT_TRUE(HeapTest::noLeaks(usage));
}

TEST_F(SceneHeap, RemovingNodesGivesBackWhatAddingThemTook) {
    const ScenePtr scene = Scene::create("scene");
    const HeapTest::Usage added = HeapTest::measure([&scene] {
        for (int i = 0; i < 100; ++i)
            std::ignore = scene->addNode("node");
    });
    const HeapTest::Usage removed = HeapTest::measure([&scene] {
        scene->removeAllNodes();
    });

    EXPECT_GT(added.leakedBytes, 0);
    EXPECT_EQ(removed.leakedBytes, -added.leakedBytes);
}

TEST_F(SceneHeap, ANodeTakesAtMostOneKiB) {
    std::vector<NodePtr> nodes;
    nodes.reserve(100);
    const HeapTest::Usage usage = HeapTest::measure([&nodes] {
        for (int i = 0; i < 100; ++i)
            nodes.push_back(Node::create("node"));
    });

    // 528 bytes with GCC 13: one allocation, as make_shared keeps the node and its counts
    // together. MSVC debug builds add a small record to each string and container.
    EXPECT_TRUE(HeapTest::peakAtMost(usage, 100 * 1_KiB));
}

TEST_F(SceneHeap, FindingANodeByIdAllocatesNothing) {
    const ScenePtr scene = makeScene();
    Node* found = nullptr;
    Node* missing = nullptr;
    const HeapTest::Usage usage = HeapTest::measure([&] {
        found = scene->findNode("leaf-9-9");
        missing = scene->findNode("missing");
    });

    EXPECT_NE(found, nullptr);
    EXPECT_EQ(missing, nullptr);
    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));
}

TEST_F(SceneHeap, MovingNodesAllocatesNothing) {
    const ScenePtr scene = makeScene();
    Node* const branch = scene->findNode("branch-9");
    Node* const leaf = scene->findNode("leaf-9-9");
    ASSERT_NE(branch, nullptr);
    ASSERT_NE(leaf, nullptr);

    float x = 0.0f;
    const HeapTest::Usage usage = HeapTest::measure([&] {
        for (int frame = 0; frame < 100; ++frame) {
            branch->rotateY(1_deg);
            leaf->setTranslation(static_cast<float>(frame), 0.0f, 0.0f);
            x += leaf->getTranslationWorld().x;
        }
    });

    EXPECT_NE(x, 0.0f);
    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));
}

TEST_F(SceneHeap, VisitingTheSceneAllocatesNothing) {
    const ScenePtr scene = makeScene();
    int visited = 0;
    const HeapTest::Usage usage = HeapTest::measure([&] {
        scene->visit([&visited](Node& /*node*/) noexcept {
            ++visited;
            return Scene::VisitResult::Continue;
        });
    });

    // The root, its branches and leaves, the camera and the lamp.
    EXPECT_EQ(visited, 1 + kBranches + kBranches * kLeavesPerBranch + 2);
    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));
}

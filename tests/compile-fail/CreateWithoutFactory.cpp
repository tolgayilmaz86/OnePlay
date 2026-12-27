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

// Engine objects are made by their factories only: the public constructors that std::make_shared
// needs take a FactoryKey, and only the class itself (or the class that makes its objects) can
// make one.
// expect-error: C2248|private

#include <oneplay/Base.h>
#include <oneplay/scenes/Node.h>

#include <memory>

using OnePlay::Core::FactoryKey;
using OnePlay::Scenes::Node;
using OnePlay::Scenes::NodePtr;

//----------------------------------------------------------------------------
[[nodiscard]] NodePtr
makeNode() noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    return std::make_shared<Node>(FactoryKey<Node>{}, "node");
#else
    return Node::create("node");
#endif
}

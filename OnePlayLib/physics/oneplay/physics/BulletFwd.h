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
#pragma once

// The Bullet classes the physics headers name, declared without Bullet's headers: a game that
// includes the engine's headers does not compile Bullet's. The engine's .cpp files include
// oneplay/physics/Bullet.h, which defines them.

class btCollisionObject;
class btCollisionShape;
class btCollisionWorld;
class btDynamicsWorld;
class btPairCachingGhostObject;
class btRaycastVehicle;
class btRigidBody;
class btStridingMeshInterface;
class btTransform;
class btTypedConstraint;
class btVector3;
struct btVehicleRaycaster;

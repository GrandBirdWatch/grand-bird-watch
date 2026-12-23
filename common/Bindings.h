#pragma once
#include "Native.h"

// GTA VI 1.0.2.1 signatures adapted from ScriptHook VI NativeDB via the 0.13 SDK.
// https://github.com/modpapi/scripthook-vi (CC BY 4.0, https://creativecommons.org/licenses/by/4.0/)
// This subset binds the corresponding hashes from the VISE native catalog.

namespace ENTITY {
inline constexpr game::Native<BOOL, Entity> DOES_ENTITY_EXIST{vise::natives::ENTITY::DOES_ENTITY_EXIST};
inline constexpr game::Native<int, Entity, int> GET_ENTITY_BONE_INDEX_BY_NAME{vise::natives::ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME};
inline constexpr game::Native<BOOL, Entity> GET_ENTITY_COLLISION_DISABLED{vise::natives::ENTITY::GET_ENTITY_COLLISION_DISABLED};
inline constexpr game::Native<Vector3, Entity> GET_ENTITY_FORWARD_VECTOR{vise::natives::ENTITY::GET_ENTITY_FORWARD_VECTOR};
inline constexpr game::Native<float, Entity> GET_ENTITY_SPEED{vise::natives::ENTITY::GET_ENTITY_SPEED};
inline constexpr game::Native<BOOL, Entity> IS_ENTITY_ATTACHED{vise::natives::ENTITY::IS_ENTITY_ATTACHED};
inline constexpr game::Native<BOOL, Entity> IS_ENTITY_DEAD{vise::natives::ENTITY::IS_ENTITY_DEAD};
inline constexpr game::Native<BOOL, Entity> IS_ENTITY_IN_WATER{vise::natives::ENTITY::IS_ENTITY_IN_WATER};
inline constexpr game::Native<BOOL, Entity, int, int, int> IS_ENTITY_PLAYING_ANIM{vise::natives::ENTITY::IS_ENTITY_PLAYING_ANIM};
inline constexpr game::Native<void, Entity, BOOL, BOOL, BOOL> SET_ENTITY_COLLISION{vise::natives::ENTITY::SET_ENTITY_COLLISION};
inline constexpr game::Native<void, Entity, Vector3, BOOL, BOOL, BOOL, float> SET_ENTITY_COORDS_NO_OFFSET{vise::natives::ENTITY::SET_ENTITY_COORDS_NO_OFFSET};
inline constexpr game::Native<void, Entity, Vector3, int, BOOL> SET_ENTITY_ROTATION{vise::natives::ENTITY::SET_ENTITY_ROTATION};
inline constexpr game::Native<void, Entity, BOOL> SET_ENTITY_VISIBLE{vise::natives::ENTITY::SET_ENTITY_VISIBLE};
}

namespace MISC {
inline constexpr game::Native<BOOL, Vector3, Any, Any> GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD{vise::natives::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD};
}

namespace OBJECT {
inline constexpr game::Native<void, Any> DELETE_OBJECT{vise::natives::OBJECT::DELETE_OBJECT};
}

namespace PED {
inline constexpr game::Native<BOOL, Entity> IS_PED_A_PLAYER{vise::natives::PED::IS_PED_A_PLAYER};
inline constexpr game::Native<BOOL, Entity> IS_PED_RAGDOLL{vise::natives::PED::IS_PED_RAGDOLL};
}

namespace PLAYER {
inline constexpr game::Native<Entity> PLAYER_PED_ID{vise::natives::PLAYER::PLAYER_PED_ID};
}

namespace SHAPETEST {
inline constexpr game::Native<Hash, int, Any, Any, Any, Any, BOOL> GET_SHAPE_TEST_RESULT{vise::natives::SHAPETEST::GET_SHAPE_TEST_RESULT};
}

namespace TASK {
inline constexpr game::Native<void, Entity, Any> PLAY_ENTITY_SCRIPTED_ANIM{vise::natives::TASK::PLAY_ENTITY_SCRIPTED_ANIM};
}

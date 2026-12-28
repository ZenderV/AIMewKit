#pragma once
#include "breeding.hpp"
#ifdef MK_PX_SHARED
#include "px_kinship.hpp"
#include "px_context.hpp"
#else
#include "kinship.hpp"
#endif
#include "formation.hpp"
#include "mutations.hpp"
#include <numeric>
namespace mewkit {
#include "world.inl"
#include "breeder_goals.inl"
#include "daily_plan.inl"
#include "room_allocation.inl"
#include "child_priority.inl"
#include "care.inl"
#include "arrival_choice.inl"
#include "departure.inl"
#include "graduate.inl"
#include "nurseries.inl"
#include "rapid.inl"
#ifdef MK_BETA_PURE
#include "pure_visitor.inl"
#endif
#include "plan_house.inl"
#ifdef MK_PX_SHARED
#include "px_plan.inl"
#endif
#include "outing.inl"
#include "defense.inl"
#ifdef MK_PLAYER
#include "player_plan.inl"
#ifdef MK_PX_PREVIEW
#include "player_px_preview.inl"
#endif
#endif
}

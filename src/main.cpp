// ============================================================================
//  GRIDLOCK '02  -  an open-world driving, stealing and skating game
//  This is the main entry point that includes all split modules
// ============================================================================

#ifndef __APPLE__
#error "This build targets macOS (Cocoa + OpenGL + Core Audio through the system frameworks)."
#endif

// Include all sections in order
#include "preamble.hpp"
#include "core_math.hpp"
#include "renderer.hpp"
#include "signage_text.hpp"
#include "the_map.hpp"
#include "the_world.hpp"
#include "characters.hpp"
#include "vehicles.hpp"
#include "audio.hpp"
#include "driving_crashing.hpp"
#include "computer_drivers.hpp"
#include "street_life.hpp"
#include "police.hpp"
#include "skating.hpp"
#include "player.hpp"
#include "replay_camera.hpp"
#include "traffic.hpp"
#include "things_to_find.hpp"
#include "missions.hpp"
#include "ink.hpp"
#include "hud.hpp"
#include "city_plan.hpp"
#include "saved_progress.hpp"
#include "front_end.hpp"
#include "game_loop_window.hpp"

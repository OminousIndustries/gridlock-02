# GRIDLOCK '02 - Split Source Code

This directory contains the split version of the GRIDLOCK '02 open-world game.

## File Structure

The original `gridlock.cpp` (74,537 lines) has been split into 25 files:

### Core Files
- **preamble.hpp** (3.1K) - Header comments, macOS framework includes, and STL headers
- **main.cpp** (35 lines) - Entry point that includes all modules

### Game Systems
- **core_math.hpp** (10K) - Vector/quaternion math utilities
- **renderer.hpp** (192K) - OpenGL 3D rendering, shaders, post-processing
- **signage_text.hpp** (14K) - Text rendering using CoreText

### World Content
- **the_map.hpp** (62K) - City layout and street grid data
- **the_world.hpp** (1.1M) - World streaming, buildings, environment generation

### Entities
- **characters.hpp** (117K) - NPC/pedestrian animation and behavior
- **vehicles.hpp** (301K) - Car models and soft-body physics (7×3×4 lattice)
- **computer_drivers.hpp** (31K) - AI traffic control
- **street_life.hpp** (172K) - Crowd simulation and ambient city life
- **police.hpp** (8.3K) - Law enforcement AI and wanted system

### Gameplay Systems
- **driving_crashing.hpp** (175K) - Vehicle physics and collision handling
- **skating.hpp** (55K) - Skateboard physics and trick system
- **player.hpp** (183K) - Player controller and interactions
- **missions.hpp** (111K) - Job/mission system
- **things_to_find.hpp** (41K) - Collectibles and locations

### UI & Audio
- **audio.hpp** (252K) - Procedural sound and music synthesis
- **hud.hpp** (63K) - User interface overlay
- **city_plan.hpp** (39K) - Map display
- **ink.hpp** (34K) - Visual effects
- **replay_camera.hpp** (102K) - Cinematic replay system

### Systems
- **traffic.hpp** (85K) - Traffic flow simulation
- **saved_progress.hpp** (14K) - Save/load system
- **front_end.hpp** (32K) - Menu screens and UI
- **game_loop_window.hpp** (39K) - Main game loop and macOS windowing

## Building

```bash
cd src
clang++ -std=c++17 -O2 main.cpp -o gridlock \
  -framework Cocoa -framework OpenGL -framework CoreText \
  -framework CoreGraphics -framework AudioToolbox
./gridlock
```

## Notes

- The original `../gridlock.cpp` file is preserved unchanged
- All split files preserve the exact content from the original
- Files are split at natural section boundaries (the numbered sections in the original)
- Include order in `main.cpp` matches the original file order
- Total size: ~3.3MB of source code across 25 files

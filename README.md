# The Lasting Memory

The Lasting Memory is a 3D exploration and collection game made in Unreal Engine 5.6. Players help a grandmother recover fragments of her life by exploring procedurally assembled spaces from childhood, young adulthood, and later life. The Memory Attic is the hub where players return with the objects they find.

## Gameplay systems

- **Room generation** assembles exploration spaces and routes for each life stage.
- **Memory item generation** places collectibles from the stage's item pool.
- **Shadow encounter generation** places the Forgetting Shadow and sets up patrol routes.
- **Dango** follows the player, guides them to reachable memories, and uses navigation to return when called.
- **The Forgetting Shadow** patrols, detects and chases the player, and searches or returns after losing sight.

## Repository layout

| Path | Contents |
| --- | --- |
| The Lasting Memory.uproject | Unreal Engine 5.6 project descriptor |
| Config/ | Project configuration |
| Plugins/MemoryAI/Source/ | C++ implementation for PCG, AI, gameplay, UI, and validation |
| Scripts/MemoryAI/ | Unreal Editor Python utilities for asset setup, migration, and verification |

## Opening the project

This is the public source edition. Running the original game also requires its Unreal maps, Blueprints, meshes, textures, and audio under the corresponding project asset paths. A fresh clone can be used to review the implementation.

To use the source with the original project content, install Unreal Engine 5.6 and the matching C++ build tools. Add these files to the project root containing the original assets and open the project descriptor in Unreal Editor. Some historical setup scripts assume their original local directory or a specific asset layout. Review their path and asset assumptions before running them against a project copy.

# Demos

  Seven demos, one raycasting technique each, following the tutorial series at [permadi.com](https://permadi.com/1996/05/ray-casting-tutorial-table-of-contents/) and its demos in [permadi-com/ray-cast](https://github.com/permadi-com/ray-cast).

  | Demo | Technique |
  | --- | --- |
  | `1-basic` | Wall finding, fisheye correction, flat wall shading, static floor and sky, movement |
  | `2-textures` | Wall texture mapping |
  | `3-texture-scaling-collision` | Texture scaling, cheap shading, collision detection |
  | `4-floor-casting` | Textured floor casting |
  | `5-panoramic-background` | Panoramic background, shading tricks |
  | `6-ceiling-casting` | Ceiling casting |
  | `7-vertical-motion` | Looking up and down, crouching and flying |

  ## Building

  Requires SDL2 and `sdl2-config`. On macOS with Homebrew, `brew install sdl2`.

  Build all demos from this folder, or one at a time:

  ```
  cd demos
  make
  make 1-basic
  ```

  Each demo builds to `demos/<name>/<name>`, for example `./1-basic/1-basic`.

# Demos

  Nine demos, one raycasting technique each, built around the progression at [permadi.com](https://permadi.com/1996/05/ray-casting-tutorial-table-of-contents/) ([permadi-com/ray-cast](https://github.com/permadi-com/ray-cast)) and extended with techniques from [Lode's tutorial](https://lodev.org/cgtutor/raycasting.html) and [wernsey/lodev-enhance](https://github.com/wernsey/lodev-enhance).

  | Demo | Technique |
  | --- | --- |
  | `1-basic` | Wall finding, fisheye correction, flat wall shading, static floor and sky, movement |
  | `2-textures` | Wall texture mapping, y-side darkening |
  | `3-texture-scaling-collision` | Texture scaling, cheap shading, fog, circle collision |
  | `4-floor-casting` | Textured floor casting by horizontal scanline |
  | `5-panoramic-background` | Skybox from screen-edge rays, angle-indexed comparison |
  | `6-ceiling-casting` | Textured ceiling casting |
  | `7-vertical-motion` | Pitch, jump, crouch, fly |
  | `8-walls` | Doors, push walls, diagonal walls, glass |
  | `9-sprites` | Sprites, 1D Z-buffer, inverse camera matrix projection |

  ## Building

  Requires SDL2 and `sdl2-config`. On macOS with Homebrew, `brew install sdl2`.

  Build all demos from this folder, or one at a time:

  ```
  cd demos
  make
  make 1-basic
  ```

  Each demo builds to `demos/<name>/<name>`, for example `./1-basic/1-basic`.

# Raycasting

  A raycasting engine in C and SDL2, in the style of Wolfenstein 3D.

  Built by following Pikuma's raycasting course. Each frame casts a ray for every screen column, finds where it hits a wall on the tile map, and draws a textured wall strip whose height depends on distance.

  ## Running

  Requires SDL2 and `sdl2-config`. On macOS with Homebrew:

  ```
  brew install sdl2
  make
  make run
  ```

  Run from the project root so the `./images` texture paths resolve.

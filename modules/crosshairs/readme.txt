MAKING YOUR OWN CROSSHAIR

1. Make a new folder in here. Its name is what the launcher shows.
2. Put a picture called neutral.pcx in it. That's all you need.
3. Open Ringmaster.exe and pick it: Game tab, Crosshair.

The picture
  PCX, 256 colours (8 bits, indexed). 16 x 16 is the game's own size; others work, but keep the width and height even.
  Pure magenta (red 255, green 0, blue 255) is see-through. There is no half-transparency, so turn smoothing off.
  It grows with the HUD size, like the rest of the HUD.

More pictures, if you want it to react (same size as neutral.pcx)
  target_near.pcx            an enemy is close to where you aim
  target_locked.pcx          an enemy is right where you aim
  clue_near.pcx, clue_locked.pcx                      the same for clues
  target_near_center.pcx, target_locked_center.pcx    a second piece, drawn on top; with auto-aim on it moves onto the enemy
Any that are missing are filled in: locked by near, near by neutral, and the second piece is left out.

The easiest start is to copy one of the folders here and paint over it.

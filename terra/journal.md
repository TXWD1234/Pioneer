## 2026-12-14 13:53:19:<br>Category: Development Document<br>Topic: Project Overview
Project Pioneer is a 3D single player FPS (First Person Shooter) / Survival game. It is targeted to provide a realtime interaction of the player and the 3D world, while the player explore the story, survive the enemy attacks and become stronger.

### Story Settings
*You wake up in a tiny, dim room, surrounded by corpses. A voice tells you that something is approaching. You quickly found a weapon on the floor to defend yourself. As you get prepared, something is strucking the door. You can feel your heart beat getting faster, and barely before you are overwhelmed by stress, the door exploded.*
*Purely by instinct, you shot your gun. After the deafening noise had faded, you look at the door, and saw the corpse of...*
***A monster.***

### Gameplay
The player is to explore the procedure generated dungeon world, gather supplies, weapons and materials to survive the infinite wave of enemies.
The player must eat food to sustain stamina, drink water to sustain health, and take treatment to regenerate health. The player must collect ammo to use weapons, and kill enemies to survive.
To progress, the player need to find and arrive at the entrance of the next level of the dungeon.

### Technicals
The core 3D rendering will be implemented in C++ with OpenGL, using TXGraphics from TXLib. The core engine functionalities, including entity management, world data management, and graphics management will also be implemented in C++.
The state management, main loop and features will be implemented in Python.

### Concept Picture
![concept-picture](../docs/readme-assets/concept-picture.png)

## 2026-12-21 23:40:44:<br>Category: Development Report<br>Topic: Week 1 Retrospective
Most of this week's time was spent trying to understand the logic of 3D rendering. Given that I've never attempted or learned this pipeline, I'll consider that a time well-spent.
At the end of the week a few utilities were made, including the TXGame: Framework Refactor and the CameraController.
It is not yet the "game" as it current has zero game play features, but it is a full 3D rendering pipeline from scratch, so I'd say it is complete, for now.



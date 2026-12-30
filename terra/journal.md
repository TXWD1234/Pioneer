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

## 2026-12-27 15:58:02:<br>Category: Development Report<br>Topic: Week 2 Retrospective
*This week is when it starts to look like what it's meant to be.*
If I were to say last week it was all infrastructure and low level logic, then this week is those infrastructures showing their affects.
With mesh rendering implemented and granted the capability of rendering 3D models, this project can finally display a scene and thus become graphically appealing.
Two major entities were implemented this week: `MeshAsset` the model loader, and `MeshRenderer` the renderer.
Building on `fastgltf` library, `MeshAsset` loads basic glTF files (.glb) and produce a collection of buffers to be uploaded to the GPU, as well as a collection of meta index arrays to dispatch the draw calls.
`MeshRenderer` was based on the previous `TriangleRenderer`'s 3D perspective math implementation, added Multi Draw Indirect draw command composition and Lighting, Spotlight effect features.
The shader implementation is also worth mentioning. The vertex shader uses the uploaded buffers and produce teh final `gl_Position` vector, as well as the context for the fragment shader. The fragment shader uses the context provided by the vertex shader and calculate the lighting attenuation of each pixel fragment.
Finally, in `Game` class, an interactive interface was implemented to test and experiment with the global lighting in real time.
*You know, there is just some unknown joy when you tweak parameters around and see them take effects on the screen.*


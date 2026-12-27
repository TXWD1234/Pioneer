# **Pioneer**
**A 3D Single Player FPS game from scratch.**

# Overview
Project Pioneer is a 3D single player FPS (First Person Shooter) / Survival game. It is targeted to provide a realtime interaction of the player and the 3D world, while the player explore the story, survive the enemy attacks and become stronger.

## Story Settings
*You wake up in a tiny, dim room, surrounded by corpses. A voice tells you that something is approaching. You quickly found a weapon on the floor to defend yourself. As you get prepared, something is strucking the door. You can feel your heart beat getting faster, and barely before you are overwhelmed by stress, the door exploded.*
*Purely by instinct, you shot your gun. After the deafening noise had faded, you look at the door, and saw the corpse of...*
***A monster.***

## Gameplay
The player is to explore the procedure generated dungeon world, gather supplies, weapons and materials to survive the infinite wave of enemies.
The player must eat food to sustain stamina, drink water to sustain health, and take treatment to regenerate health. The player must collect ammo to use weapons, and kill enemies to survive.
To progress, the player need to find and arrive at the entrance of the next level of the dungeon.

## Technicals
The core 3D rendering will be implemented in C++ with OpenGL, using TXGraphics from TXLib. The core engine functionalities, including entity management, world data management, and graphics management will also be implemented in C++.
The state management, main loop and features will be implemented in Python.

# Concept Picture
![concept-picture](docs/readme-assets/concept-picture.png)

# Screenshot
![Screenshot](docs/readme-assets/2-1.png)
![Screenshot](docs/readme-assets/2-2.png)
![Screenshot](docs/readme-assets/2-3.png)
![Screenshot](docs/readme-assets/3d-triangle-demo.png)

# Installation
## Build from source
*Make sure CMake, and a viable C++ compiler (recommand g++) is installed.*
**To build:**
1. Download and extract the source code / Clone the repo
2. `cd` into the project directory, and execute the following commands:
```bash
mkdir build && cd build
cmake .. -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build .
cd bin
```
**To execute:**
1. Execute the binary via `./TXProject`
2. *If the program logged the following, try `prime-run ./TXProject` or similar:*
```
Initializing Application...
glGetTextureHandleARB is null
glMakeTextureHandleNonResidentARB is null
[FatalError]: Failed to init GLAD
[FatalError]: Failed to init Application
```
*Note that the program requires a GPU with OpenGL version at least 4.6 and with bindless texture support. NVIDIA GPUs are more prefered since the program was tested on such machine.*

## Pre-compiled binary
*The pre-compiled binary attached is targeting Arch Linux x86_64 (7.3.8-arch1-1).*
**To execute:**
1. Download and extract the binary archive
3. Execute the binary via `./TXProject`
6. *If the program logged the following, try `prime-run ./TXProject` or similar:*
```
Initializing Application...
glGetTextureHandleARB is null
glMakeTextureHandleNonResidentARB is null
[FatalError]: Failed to init GLAD
[FatalError]: Failed to init Application
```
*Note that the program requires a GPU with OpenGL version at least 4.6 and with bindless texture support. NVIDIA GPUs are more prefered since the program was tested on such machine.*

## Compatibility Issues
**The pre-build binary does not work on Windows, and is compiled targeting Arch Linux. Windows users please download the source code and build from source.**
There are known issues for the graphics pipeline to render properly on the AMD GPUs. NVIDIA GPUs was tested to be compatible.

# Controls
| KeyBind   | Action                               |
| --------- | ------------------------------------ |
| Left      | Decrease intensity                   |
| Alt+Left  | Decrease constantFactor              |
| Right     | Increase intensity                   |
| Alt+Right | Increase constantFactor              |
| Up        | Increase linearFactor                |
| Alt+Up    | Increase quadraticFatcor             |
| Down      | Decrease linearFactor                |
| Alt+Down  | Decrease quadraticFatcor             |
| Space     | Flash intensity + constantFactor     |
| Alt+Space | Flash linearFactor + quadraticFactor |
| Enter     | Reset                                |
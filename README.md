# Ramshackle

A single-player build-and-battle royale. Forty drop in: you and 39 bots.

![Ramshackle](pictures/screenshot-1.png)

## Play

1. Download **Ramshackle-Windows.zip** from [Releases](../../releases).
2. Unzip the whole folder.
3. Open `Ramshackle.exe`. The game is not signed, so Windows may warn you: choose **More info**, then **Run anyway**.

Windows only. Needs a graphics card that supports DirectX 12. No account and no internet needed.

| Key | Does |
| --- | --- |
| W A S D, Shift, Ctrl, Space | Move, sprint, crouch, jump |
| Left / right click | Fire / aim |
| 1, then 2 to 6 | Salvage hook, then carry slots |
| Q, C, F, X | Wall, floor, ramp, roof |
| Left click (hold) while building | Place, and keep placing |
| Right click while building | Change material |
| G | Edit the piece you are looking at; click tiles, then G again. Right click resets |
| R | Reload, or rotate a piece |
| E | Open a drum or take an item |
| M, Tab | Map, pack (trade or drop what you carry) |

The sea is waist deep and slows you down.

## Open the project

You need Windows, [Unreal Engine 5.9](https://www.unrealengine.com/download) with **Templates and Feature Packs** ticked, and Visual Studio 2022 with the C++ game tools.

1. Download this repo: **Code > Download ZIP**, then unzip it to a short path such as `C:\Games\ramshackle`. Unreal has trouble with long paths.
2. Run `Get Unreal files.bat` once. It copies the mannequin (the characters' body and movement) from your own Unreal into the project.
3. Open `Ramshackle.uproject` and answer **Yes** when Unreal asks to build it.
4. Press Play.

| Folder | What is in it |
|---|---|
| `Source` | The game code (C++) |
| `Content/Ramshackle` | The island, models, sounds and materials |
| `Tools` | The scripts that made all of that. They are here to read. To run `Tools/next.sh`, name this folder `Ramshackle`, map its parent folder to drive R: (`subst R: "<parent folder>"`) and set `UE_ROOT` to your Unreal folder |
| `setup` | What `Get Unreal files.bat` runs |

## Credits

I made this game with AI, using Unreal Engine. The island, models, sounds and materials were made for this game. The characters' body and movement are Epic Games' Unreal mannequin, which is not in this repo; it comes from your own Unreal and is covered by the [Unreal Engine licence](https://www.unrealengine.com/eula/unreal).

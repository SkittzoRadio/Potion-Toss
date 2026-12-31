# Hand Toss (test build, Skyrim SE 1.6.1170)

## Build (no Visual Studio needed)
1. Make a new repository on github.com.
2. Upload everything in this folder. Check that `.github/workflows/build.yml` made it
   (if not: Add file > Create new file, type that path, paste the contents).
3. Open the Actions tab, wait for "Build", download the HandToss artifact (a zip).

## Install
Needs SKSE64 for 1.6.1170 and Address Library for SKSE Plugins.
Install the artifact zip with your mod manager.

## Use
In favorites or inventory, press left or right attack on a potion or poison.
Close the menu, raise your hands, press that hand's attack to throw.
Pick the same potion again to put it away.

## Test in this order (use a spare save)
1. Game loads without a DLL error.
2. Healing potion, right hand: bottle appears, is not drunk.
3. Throw it at a wall, then at an NPC.
4. Left hand.
5. A poison.
6. The favorites wheel, with bWheelMode=1.

Built with CommonLibSSE-NG (GPL-3.0); share the source if you share the DLL.

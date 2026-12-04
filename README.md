<p align="center">
  <img src="logo.png" alt="Map Item Finder logo" width="160" />
</p>

# Map Item Finder

> Find where items are made or stored on the in-game map, plus filter resource nodes and collectibles.

Available on the Satisfactory Mod Repository: **[ficsit.app/mod/MapItemFinder](https://ficsit.app/mod/MapItemFinder)** (installable via Satisfactory Mod Manager).

Ever forget where you set up that one factory 30 hours ago, or which random container you dumped your Mercer Spheres into?

**Map Item Finder** adds a collapsible **Finder** panel on the right side of the in-game map (`M`), styled to match the vanilla map menu.

## What it does

- **Find any item you're making:** Search or check off items from your current production lines to see where they are produced, extracted, stored in containers, or sitting in Dimensional Depots. Nearby machines are grouped together so the map stays readable.
- **Filter resource nodes:** Toggle specific resource types on the map to see purity and whether a node is free or already occupied.
- **Find collectibles:** Toggle filters for Mercer Spheres, Somersloops, Blue/Yellow/Purple Power Slugs, Crash Sites (with unlock requirements), and Bacon Agaric patches. Shows both uncollected world pickups and anything sitting in storage or a Dimensional Depot.
- **Works with the compass & multiplayer:** Your markers are local to you so you won't clutter your friends' maps, and you can click any marker to set a compass range just like vanilla markers. Works in singleplayer, multiplayer, and on Windows/Linux dedicated servers (and falls back to client-side scanning if the server doesn't have the mod).

## Screenshots

![Finder sidebar showing Iron Ingot smelter clusters](screenshots/produced.png)

![Resource Nodes filtered to Uranium](screenshots/resource_node.png)

![Collectibles filtered to Mercer Spheres](screenshots/mercer.png)

## Technical notes

- **Pure C++ + Slate:** No `.uasset` Blueprints required. All Slate UI code is guarded with `#if !UE_SERVER` so `WindowsServer` and `LinuxServer` build cleanly.
- **Authoritative server scanning:** Uses `UMapItemFinderRCO` for chunked server-to-client queries (`AFGBuildableSubsystem`, `AFGResourceNodeBase`, `AFGItemPickup`, `AFGDropPod`, `AFGScannableSubsystem`), with a local client fallback when `AcceptsAnyRemoteVersion` is active.

## Building on Windows (Win64 + WindowsServer + LinuxServer)

Prerequisites on your Windows build PC (Satisfactory does not need to be installed to compile):

1. [Satisfactory Modding Unreal Engine (CSS-UE5)](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/dependencies.html) + Visual Studio 2022 (C++ desktop workload).
2. UE5 Linux Cross-Compile Toolchain (for `LinuxServer` dedicated server builds).
3. Cloned [SatisfactoryModLoader](https://github.com/satisfactorymodding/SatisfactoryModLoader) starter project with Wwise integrated.

Build from PowerShell:

```powershell
.\scripts\build-windows.ps1 `
  -SmlProjectDir "C:\Dev\SatisfactoryModLoader" `
  -UnrealEngineDir "C:\Dev\UnrealEngine-CSS"
```

Or copy this folder into `<SatisfactoryModLoader>\Mods\MapItemFinder`, open `FactoryGame.uproject`, and package with **Alpakit** (selecting `Windows`, `WindowsServer`, and `LinuxServer`) to produce the `.smod` archive for Satisfactory Mod Manager (SMM).

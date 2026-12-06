# The module map

Which object file of the original build holds what, and how they fall into the engine and the game. All of it
comes from the exe's own debug information (`docs/exe.md`): its module list names the 612 object files the linker
put together, the line tables give each game object its source file, and `docs/symbols.csv` gives each function.
The tables are made by `python3 -I tools/analysis/modmap.py --mc2 <MechCommander 2's Source folder>`, which
rewrites them in place; the text around them is written by hand.

The release build compiled its asserts out: only two source paths survive as strings in the data
(`Object\Warrior.cpp`, `Object\Mech.cpp`, in error messages), so the debug information is the evidence here, not
the strings.

## How to read the tables

- **Object** is the object file as the linker saw it (`.\relnodbg\Mech.obj`); **Source** the `.cpp` it was compiled
  from, relative to the original source root (`L:\mcx\`), with `+Nh` when code from N headers was compiled into it
  too (inline functions and templates).
- **Functions** and **KB** count everything in the object's part of `.text`, header code included. That is why
  `artlry.obj` has 225 functions against the 36 that `artlry.cpp` defines: each object that uses `GameObject`'s
  inline methods carries its own copy, and the linker kept them.
- **Addresses**: the first and last function. The linker laid the objects out in the reverse of the module list,
  so the folders sit mostly in blocks: the GUI at the lowest addresses, the runtime libraries at the highest.
- **MC2**: a source file with the same name in MechCommander 2's shared source (2006). It is a name match only:
  `tree.cpp` is a game object here but a data structure there. The real comparison, file by file, is MC1-10.
- Each function's own file and line are in `docs/symbols.csv` and `analysis-output/func2file.json`.

## The two halves

MechCommander was built on an engine the same team kept for MechCommander 2, where it became `MCLib` (the engine)
beside `Code` (the game). The 1998 tree already falls that way, by folder:

- **The engine** (a third of the game's code, 443 of 1,348 KB): files and memory (`Lib`), the 2D drawing layer
  (`Engine`, `Vfx`, `Color`, and the VFX library), sprites and how objects look (`Appear`, `sprite`), the camera and the terrain
  (`Camera`, `Terrain`), the ABL script language (`abl`), sound (`Sound`, `Game OS/Sound Renderer`), the DirectPlay
  layer (`LinkUp`) and the window and button toolkit every screen is made of (`gui`).
- **The game** (two thirds): the world's objects (`Object`), orders and path finding (`ai`), missions (`mission`),
  the in-mission interface (`iface`), the screens between missions (`logistics`), multiplayer messages
  (`network`) and the program's start, crash report and logistics state (the root).

The line isn't clean, and the port should follow the files as they are, not the halves:

- `Terrain/terrmap.cpp` is the in-mission tactical map and its tool palette: game interface in an engine folder.
- `sprite/` holds both the sprite cache (engine) and one actor per kind of object (`MechActor`, `GVAppearance`,
  `ElementalActor`: game).
- `ai/Move.cpp` (path finding over the map) became part of MCLib in MechCommander 2.
- `gui/Asystem.cpp`, the toolkit's core, also holds `RealWinMain`, the DirectDraw start-up and the timers.

## The engine

### Lib: files, memory, packed data

`File` (every data file, `docs/analysis.md`), the FastFile archives (`.fst`), packet files (`.pak`, numbered
records), LZ compression, heaps, `.ini`-style files (`FitIniFile`), lists, dates, errors.

<!-- modmap: Lib -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| aError.obj | Lib/aError.cpp | 4 | 0.6 | `006440b0`–`00644250` |  |  |
| Cident.obj | Lib/Cident.cpp | 3 | 0.3 | `006448f0`–`00644940` | FullPathFileName | MCLib/Cident.cpp |
| cvmath.obj | Lib/cvmath.cpp | 13 | 0.3 | `00644a20`–`00644bb0` |  |  |
| fastfile.obj | Lib/fastfile.cpp | 3 | 0.3 | `00644bd0`–`00644cc0` |  | MCLib/fastfile.cpp |
| ffile.obj | Lib/ffile.cpp | 13 | 1.4 | `00644d10`–`006452c0` | FastFile | MCLib/ffile.cpp |
| File.obj | Lib/File.cpp +1h | 42 | 5.3 | `006452f0`–`00646940` | File | MCLib/File.cpp |
| Heap.obj | Lib/Heap.cpp +1h | 42 | 7.8 | `00646f20`–`00649070` | HeapManager, UserHeap, HeapList | MCLib/Heap.cpp |
| Inifile.obj | Lib/Inifile.cpp +1h | 74 | 13.1 | `00649090`–`0064c640` | FitIniFile | MCLib/Inifile.cpp |
| LList.obj | Lib/LList.cpp | 8 | 0.4 | `0064c730`–`0064c900` | LinkedList | MCLib/LList.cpp |
| lzcomp.obj | Lib/lzcomp.cpp | 1 | 0.8 | `0064c920`–`0064c920` |  | MCLib/lzcomp.cpp |
| lzdecomp.obj | Lib/lzdecomp.cpp | 1 | 0.5 | `0064cc80`–`0064cc80` |  | MCLib/lzdecomp.cpp |
| Packet.obj | Lib/Packet.cpp +1h | 26 | 2.7 | `0064ce50`–`0064d980` | PacketFile | MCLib/Packet.cpp |
| Routines.obj | Lib/Routines.cpp | 2 | 0.2 | `0064d9e0`–`0064da60` |  | MCLib/Routines.cpp |
| hbTime.obj | Lib/hbTime.cpp | 14 | 1.1 | `006b46e0`–`006b4b80` | HBDate |  |
| Pqueue.obj | Lib/Pqueue.cpp | 8 | 0.7 | `006c51b0`–`006c5480` | PriorityQueue | MCLib/Pqueue.cpp |
| **15 objects** | | **254** | **35** | | | |
<!-- /modmap -->

### Engine, Vfx, Color: the 2D drawing layer

Draw-list elements (`Element`, `ElementGroup`: polygons, lines, shapes, text) sorted and drawn each frame; fonts;
crater decals; GIF writing (screenshots); the game's C++ around the VFX library (shape drawing with color
translation, polygon mapping, tiles); palettes and color ranges.

<!-- modmap: Engine -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Bitflag.obj | Engine/Bitflag.cpp | 13 | 1.2 | `00644310`–`00644830` | ByteFlag, BitFlag | MCLib/Bitflag.cpp |
| cfont.obj | Engine/cfont.cpp | 2 | 0.1 | `00644870`–`006448b0` | FontElement |  |
| font.obj | Engine/font.cpp | 11 | 1.4 | `00646960`–`00646ef0` | Font |  |
| Ceglist.obj | Engine/Ceglist.cpp | 13 | 1.0 | `006b1470`–`006b1850` | ElementBuffer, ElementGroup |  |
| Celement.obj | Engine/Celement.cpp | 7 | 0.3 | `006b18d0`–`006b1a30` | ElementPool, Element | MCLib/Celement.cpp |
| celine.obj | Engine/celine.cpp | 2 | 0.2 | `006b1a60`–`006b1ab0` | LineElement | MCLib/celine.cpp |
| cellip.obj | Engine/cellip.cpp | 2 | 0.1 | `006b1b40`–`006b1b80` | EllipseElement | MCLib/cellip.cpp |
| cepane.obj | Engine/cepane.cpp | 4 | 0.4 | `006b1bc0`–`006b1c90` | PaneElement, DeltaElement | MCLib/cepane.cpp |
| cepoly.obj | Engine/cepoly.cpp | 2 | 0.4 | `006b1d40`–`006b1db0` | PolygonElement |  |
| cevfx.obj | Engine/cevfx.cpp | 3 | 0.6 | `006b1ee0`–`006b1fd0` | VFXElement | MCLib/cevfx.cpp |
| crater.obj | Engine/crater.cpp | 6 | 1.7 | `006b4000`–`006b4580` | CraterManager | MCLib/crater.cpp |
| scale.obj | Engine/scale.cpp | 1 | 0.4 | `006b4bc0`–`006b4bc0` |  | MCLib/scale.cpp |
| WRITEGIF.OBJ | Engine/Writegif.cpp | 2 | 0.4 | `006b4fe0`–`006b50d0` |  |  |
| **13 objects** | | **68** | **8** | | | |
<!-- /modmap -->

<!-- modmap: Vfx -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| AlphaPalette.obj | Vfx/AlphaPalette.cpp | 2 | 1.2 | `006b51b0`–`006b55d0` |  | MCLib/AlphaPalette.cpp |
| encode_vfx.obj | Vfx/encode_vfx.cpp | 4 | 1.8 | `006b5670`–`006b5db8` |  |  |
| fastshp.obj | Vfx/fastshp.cpp | 1 | 1.9 | `006b5dd0`–`006b5dd0` |  | Code/fastshp.cpp |
| vfx_ellipse.obj | Vfx/vfx_ellipse.cpp | 4 | 1.4 | `006b6580`–`006b6b5a` |  | MCLib/vfx_ellipse.cpp |
| vfx_map_polygon.obj | Vfx/vfx_map_polygon.cpp | 3 | 1.3 | `006b6d00`–`006b6f20` |  | MCLib/vfx_map_polygon.cpp |
| vfx_transform.obj | Vfx/vfx_transform.cpp | 5 | 3.2 | `006b7220`–`006b7be0` |  | MCLib/vfx_transform.cpp |
| vfx_translatedraw.obj | Vfx/vfx_translatedraw.cpp | 3 | 2.7 | `006b7f00`–`006b83d0` |  | MCLib/vfx_translatedraw.cpp |
| vfxtile.obj | Vfx/vfxtile.cpp | 1 | 0.8 | `006b89b0`–`006b89b0` |  | MCLib/vfxtile.cpp |
| **8 objects** | | **23** | **14** | | | |
<!-- /modmap -->

<!-- modmap: Color -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Color.obj | Color/Color.cpp | 50 | 7.3 | `006b2130`–`006b3ee0` | Palette, PaletteBlock, ColorRange | MCLib/color.cpp |
| **1 objects** | | **50** | **7** | | | |
<!-- /modmap -->

### Appear and sprite: how objects look

`AppearanceType` (one per kind of art, loaded once) and `Appearance` (one per object); the `SpriteManager`, which
caches shapes from the `.pak` files by number (`docs/analysis.md`); and an actor per kind of object: mechs
(`MechActor`, with their arms), vehicles, buildings, elementals, gates and pop-up turrets (`PUAppearance`).

<!-- modmap: Appear -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Appear.obj | Appear/Appear.cpp | 6 | 2.0 | `006ab820`–`006abd10` | Appearance | MCLib/Appear.cpp |
| Apprtype.obj | Appear/Apprtype.cpp +1h | 21 | 2.5 | `006ac080`–`006acae0` | AppearanceType, AppearanceTypeList, SpriteTree, VFXAppearanceType | MCLib/Apprtype.cpp |
| lineappr.obj | Appear/lineappr.cpp | 9 | 1.5 | `006acb50`–`006ad130` | LineAppearance, LineAppearanceType |  |
| **3 objects** | | **36** | **6** | | | |
<!-- /modmap -->

<!-- modmap: sprite -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Actor.obj | sprite/Actor.cpp | 13 | 4.7 | `00637fa0`–`00639040` | VFXAppearance, VFXAppearanceType | Code/Actor.cpp |
| armactor.obj | sprite/armactor.cpp | 11 | 2.5 | `006392e0`–`00639d30` | ArmAppearanceType, ArmAppearance |  |
| Bactor.obj | sprite/Bactor.cpp | 14 | 3.6 | `00639d50`–`0063a960` | VFXBuildingAppearance, VFXBuildingAppearanceType |  |
| elmtree.obj | sprite/elmtree.cpp | 7 | 1.4 | `0063ac00`–`0063b1a0` | ElementalTree |  |
| Gvactor.obj | sprite/Gvactor.cpp | 12 | 4.5 | `0063b200`–`0063c170` | GVAppearance, GVAppearanceType | MCLib/Gvactor.cpp |
| lactor.obj | sprite/lactor.cpp | 13 | 2.4 | `0063c480`–`0063ce50` | ElementalActor |  |
| Mactor.obj | sprite/Mactor.cpp +2h | 30 | 13.5 | `0063ce60`–`00640360` | MechActor, vector_3d, Camera |  |
| puactor.obj | sprite/puactor.cpp | 14 | 4.0 | `006405c0`–`00641320` | PUAppearance, PUAppearanceType |  |
| Sprite.obj | sprite/Sprite.cpp | 2 | 0.1 | `00641610`–`00641620` | SpriteGesture |  |
| Spritree.obj | sprite/Spritree.cpp | 7 | 4.3 | `00641660`–`00642740` | SpriteTree |  |
| sprtmgr.obj | sprite/sprtmgr.cpp | 16 | 6.0 | `006427e0`–`00643f80` | SpriteManager |  |
| vfxshape.obj | sprite/vfxshape.cpp | 2 | 0.2 | `006b4f00`–`006b4f50` | Shape | Code/vfxshape.cpp |
| **12 objects** | | **141** | **47** | | | |
<!-- /modmap -->

### Camera and Terrain

The cameras (`CameraList`: the main view and the video windows, found and switched by name), the terrain's tiles,
vertices and map blocks, and the tactical map (see above).

<!-- modmap: Camera -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Camera.obj | Camera/Camera.cpp +2h | 44 | 12.1 | `006ad150`–`006b02d0` | Camera, aMainWindow, viewWindow, TerrainCamera | MCLib/Camera.cpp |
| Camlist.obj | Camera/Camlist.cpp +1h | 25 | 4.2 | `006b02f0`–`006b13e0` | CameraList, Camera, CameraNode |  |
| **2 objects** | | **69** | **16** | | | |
<!-- /modmap -->

<!-- modmap: Terrain -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Terrain.obj | Terrain/Terrain.cpp | 56 | 14.3 | `0073b150`–`0073ec00` | Terrain, TerrainWindow | MCLib/Terrain.cpp |
| terrmap.obj | Terrain/terrmap.cpp +1h | 75 | 33.7 | `0073ec70`–`00747790` | TacticalMap, ArtilleryButton, VideoWindow, ToolPalButton |  |
| TerrTxm.obj | Terrain/TerrTxm.cpp | 5 | 1.2 | `00747820`–`00747bc0` | TerrainTiles | MCLib/TerrTxm.cpp |
| Vertex.obj | Terrain/Vertex.cpp | 27 | 8.7 | `00747cf0`–`0074a0a0` | MapBlockManager, TerrainBlock, VertexManager, TerrainTileManager |  |
| **4 objects** | | **163** | **58** | | | |
<!-- /modmap -->

### abl: the script language

ABL, the missions' and the AI's script language: scanner, parser, symbol tables, the interpreter, the standard
library (`Ablstd`, `Ablxstd`: the functions scripts call into the game) and a debugger. MechCommander 2 kept it
nearly file for file. Of ABLDBUG's 57, 54 are ported (MC1-55); `DebuggerWindow`'s three (its init, destroy and resize, `src/abl/abldbug.cpp`) are ported too,
on the bases `aTitleWindow` and `aTextObject` (MC1-65).

<!-- modmap: abl -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| ABLDBUG.OBJ | abl/Abldbug.cpp | 57 | 6.6 | `0061f430`–`00621160` | Debugger, WatchManager, BreakPointManager, ScrollingTextWindow | MCLib/Abldbug.cpp |
| Abldecl.obj | abl/Abldecl.cpp | 15 | 3.1 | `00621170`–`00621af0` |  | MCLib/Abldecl.cpp |
| Ablenv.obj | abl/Ablenv.cpp | 24 | 3.6 | `00621e70`–`00622cb0` | ABLModule | MCLib/Ablenv.cpp |
| Ablerr.obj | abl/Ablerr.cpp | 2 | 0.5 | `00622d50`–`00622de0` |  | MCLib/Ablerr.cpp |
| Ablexec.obj | abl/Ablexec.cpp | 27 | 1.9 | `00622f40`–`00623710` |  | MCLib/Ablexec.cpp |
| Ablexpr.obj | abl/Ablexpr.cpp | 9 | 1.7 | `006237b0`–`00623ef0` |  | MCLib/Ablexpr.cpp |
| Ablrtn.obj | abl/Ablrtn.cpp | 19 | 5.3 | `00623f40`–`006253e0` |  | MCLib/Ablrtn.cpp |
| Ablscan.obj | abl/Ablscan.cpp | 23 | 4.5 | `006254e0`–`00626860` |  | MCLib/Ablscan.cpp |
| Ablstd.obj | abl/Ablstd.cpp | 188 | 20.6 | `00626890`–`0062bd00` |  | MCLib/Ablstd.cpp |
| Ablstmt.obj | abl/Ablstmt.cpp | 9 | 2.1 | `0062c570`–`0062cce0` |  | MCLib/Ablstmt.cpp |
| Ablsymt.obj | abl/Ablsymt.cpp | 22 | 5.4 | `0062ce70`–`0062e4d0` |  | MCLib/Ablsymt.cpp |
| Ablxexpr.obj | abl/Ablxexpr.cpp | 8 | 2.3 | `0062e4e0`–`0062ec80` |  | MCLib/Ablxexpr.cpp |
| Ablxstd.obj | abl/Ablxstd.cpp | 164 | 31.0 | `0062ef30`–`00636900` |  | MCLib/Ablxstd.cpp |
| Ablxstmt.obj | abl/Ablxstmt.cpp | 11 | 2.5 | `006374c0`–`00637f00` |  | MCLib/Ablxstmt.cpp |
| **14 objects** | | **578** | **91** | | | |
<!-- /modmap -->

### Sound

`SoundSystem` (effects, music, Betty's voice, the pilots' radio messages and their queue) over the DirectSound
layer in `Game OS/Sound Renderer` (channels, streaming, loaded WAVs, a timer).

<!-- modmap: Sound -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| radio.obj | Sound/radio.cpp | 3 | 2.3 | `00692cc0`–`006933a0` | Radio | Code/radio.cpp |
| Soundsys.obj | Sound/Soundsys.cpp | 40 | 11.5 | `00738200`–`0073b060` | SoundSystem | MCLib/Soundsys.cpp |
| **2 objects** | | **43** | **14** | | | |
<!-- /modmap -->

<!-- modmap: Game OS/Sound Renderer -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Sound Channel.obj | Game OS/Sound Renderer/Sound Channel.cpp | 37 | 2.7 | `00757510`–`00758120` | SoundChannel |  |
| Sound Renderer.obj | Game OS/Sound Renderer/Sound Renderer.cpp | 7 | 0.6 | `00758130`–`007583b0` |  |  |
| Sound Resource.obj | Game OS/Sound Renderer/Sound Resource.cpp | 12 | 2.2 | `007583c0`–`00758ca0` | SoundResource, SRLink |  |
| Sound Timer.obj | Game OS/Sound Renderer/Sound Timer.cpp | 4 | 0.1 | `00758cc0`–`00758d30` | SoundTimer |  |
| **4 objects** | | **60** | **6** | | | |
<!-- /modmap -->

### LinkUp: the DirectPlay layer

Sessions, players, groups and messages over DirectPlay (`FIDP...`), the connection dialog, and file transfer
between players.

<!-- modmap: LinkUp -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| dpdialog.obj | LinkUp/dpdialog.cpp +2h | 9 | 0.9 | `0074a0b0`–`0074a470` | FLinkedList<FIDPNetworkProtocol>, FIDPNetworkProtocol |  |
| DPMessage.obj | LinkUp/DPMessage.cpp | 8 | 0.5 | `0074a4b0`–`0074a6a0` | FIDPMessage |  |
| DPPlayer.obj | LinkUp/DPPlayer.cpp | 20 | 5.3 | `0074a720`–`0074bcd0` | FIDPPlayer, FLink<FIDPMessage>, FLink<unsigned_long> |  |
| FIDPGroup.obj | LinkUp/FIDPGroup.cpp | 10 | 2.3 | `0074bd10`–`0074c4b0` | FIDPGroup |  |
| FileTransferInfo.obj | LinkUp/FileTransferInfo.cpp | 7 | 1.7 | `0074c6b0`–`0074cbf0` | FileTransferInfo |  |
| linkedlist.obj | LinkUp/linkedlist.cpp | 8 | 0.4 | `0074cdd0`–`0074cf50` | FIDPMsgList, FIDPMsgLink |  |
| Session.obj | LinkUp/Session.cpp | 9 | 1.2 | `0074cf70`–`0074d2c0` | FIDPSession |  |
| SessionManager.obj | LinkUp/SessionManager.cpp +1h | 141 | 38.7 | `0074d4a0`–`007574d0` | SessionManager, FIDPNetworkProtocol, FLinkedList<FIDPPlayer>, FLinkedList<FIDPGroup> |  |
| **8 objects** | | **212** | **51** | | | |
<!-- /modmap -->

### gui: the window toolkit

`aObject` and everything built on it (windows, buttons, list boxes, scroll bars, text boxes, menus, animations,
floating help), `aSystem` (DirectDraw, the event loop, timers, Smacker movies) and `updisp.cpp` (the screen and the
mouse cursor). Every screen of the game is built from these.

<!-- modmap: gui -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Aanim.obj | gui/Aanim.cpp | 16 | 0.7 | `00609450`–`006097b0` | aAnimation | GUI/AANIM.CPP |
| aButton.obj | gui/aButton.cpp +2h | 38 | 4.1 | `006097c0`–`0060a910` | aButton, aObject, aToolButton, aSpinnerButton | GUI/ABUTTON.CPP |
| Afont.obj | gui/Afont.cpp | 12 | 1.1 | `0060a970`–`0060ad20` | aFont | GUI/AFONT.CPP |
| ahelp.obj | gui/ahelp.cpp | 5 | 1.1 | `0060ae10`–`0060b130` | aFloatHelp |  |
| Alistbox.obj | gui/Alistbox.cpp | 24 | 3.9 | `0060b2b0`–`0060c3b0` | aListBox, aComboBox, aToolButton, aTextObject | GUI/ALISTBOX.CPP |
| Aport.obj | gui/Aport.cpp | 18 | 2.3 | `0060c400`–`0060cd30` | aPort, aScrollPort |  |
| aScroll.obj | gui/aScroll.cpp +1h | 20 | 3.0 | `0060cda0`–`0060da10` | aScrollBar, aScrollArea, aScrollButton | GUI/ASCROLL.CPP |
| Asystem.obj | gui/Asystem.cpp | 192 | 33.5 | `0060da40`–`00616820` | aObject, aSystem, aTimerManager, aHolderObject | GUI/ASYSTEM.CPP |
| Atextbox.obj | gui/Atextbox.cpp | 35 | 7.5 | `00616860`–`00618730` | aScrollTextObject, aChatInput, aTextObject, aTransparentTextObject |  |
| Awindow.obj | gui/Awindow.cpp +2h | 121 | 20.1 | `006188c0`–`0061ded0` | aMenu, aTitleBar, aToolBar, aWindowBar |  |
| updisp.obj | gui/updisp.cpp | 11 | 5.2 | `0061df00`–`0061f3f0` |  |  |
| scrlpane.obj | gui/scrlpane.cpp | 19 | 5.9 | `00727580`–`00728de0` | ScrollPane |  |
| **12 objects** | | **511** | **88** | | | |
<!-- /modmap -->

## The game

### Object: the world

Every object in a mission, each as a type (`BattleMechType`, loaded once from its data) and an instance:
`BattleMech`, `GroundVehicle`, `Elemental`, `Building`, `Turret`, `Gate`, bridges, trees, trains, lights,
artillery and the camera drone; weapons in flight (`Bullet`, `Laser`, `ProjectileLaser`); effects
(`Explosion`, `Fire`, `Smoke`, `Debris`, `Jet`, an effect that follows its owner); and what runs them: `Mover` (everything that moves), dynamics and control
(player, AI, network), pilots (`MechWarrior`), teams, commanders, groups, sensors and contacts, collisions,
components (`MasterComponent`, the weapons and equipment table), the object queue and type manager.

<!-- modmap: Object -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Aictrl.obj | Object/Aictrl.cpp | 6 | 0.6 | `0064dae0`–`0064dd10` | MechAIControl, GroundVehicleAIControl, ElementalAIControl |  |
| artlry.obj | Object/artlry.cpp +6h | 218 | 12.7 | `0064dda0`–`00651790` | GameObject, BigGameObject, BaseObject, Artillery | Code/artlry.cpp |
| Baseobj.obj | Object/Baseobj.cpp | 3 | 0.1 | `006519b0`–`00651a10` | BaseObject |  |
| bldng.obj | Object/bldng.cpp +4h | 35 | 7.1 | `00651a20`–`006535b0` | Building, BuildingType, VFXAppearance, VFXBuildingAppearance | Code/bldng.cpp |
| bridge.obj | Object/bridge.cpp +3h | 28 | 6.2 | `00653740`–`00655090` | MiscTerrainObject, MiscTerrainObjectType, PolyElementData, GlobalMap |  |
| bullet.obj | Object/bullet.cpp +2h | 19 | 2.8 | `006551a0`–`00655d40` | Bullet, BulletType, ArmAppearance |  |
| Cmponent.obj | Object/Cmponent.cpp | 9 | 3.2 | `00655d80`–`00656a80` | MasterComponent | MCLib/cmponent.cpp |
| Collsn.obj | Object/Collsn.cpp +1h | 29 | 5.9 | `00656ad0`–`00658290` | CollisionSystem, CollisionGrid, GlobalCollisionAlert | Code/Collsn.cpp |
| comndr.obj | Object/comndr.cpp +1h | 17 | 0.7 | `00658300`–`00658620` | Commander, MoverGroup | Code/comndr.cpp |
| Contact.obj | Object/Contact.cpp | 37 | 4.6 | `00658650`–`00659960` | SensorSystem, PotentialContactManager, SensorSystemManager, _PotentialContact | Code/Contact.cpp |
| Control.obj | Object/Control.cpp | 10 | 0.2 | `006599e0`–`00659ad0` | ControlData, Control |  |
| debris.obj | Object/debris.cpp +1h | 20 | 2.0 | `00659ae0`–`0065a370` | Debris, DebrisType |  |
| Dyn.obj | Object/Dyn.cpp +1h | 13 | 0.2 | `0065a390`–`0065a4d0` | Dynamics, DynamicsType |  |
| ELEMCTRL.OBJ | Object/Elemctrl.cpp | 3 | 0.0 | `0065a4e0`–`0065a500` | ElementalControlData |  |
| ELEMDYN.OBJ | Object/Elemdyn.cpp +1h | 8 | 0.8 | `0065a510`–`0065a610` | ElementalDynamics, ElementalDynamicsType |  |
| ELEMNTL.OBJ | Object/Elemntl.cpp +14h | 114 | 18.6 | `0065a8b0`–`0065f720` | Mover, Elemental, ElementalType, ElementalActor |  |
| explode.obj | Object/explode.CPP +2h | 19 | 3.1 | `0065f780`–`00660430` | Explosion, ExplosionType, IDString |  |
| fire.obj | Object/fire.cpp +1h | 20 | 5.6 | `006604b0`–`00661880` | Fire, FireType |  |
| Gameobj.obj | Object/Gameobj.cpp +1h | 59 | 14.6 | `00661be0`–`00665760` | BigGameObject, GameObject, WeaponFireChunk, WeaponHitChunk | Code/gameobj.cpp |
| gate.obj | Object/gate.cpp +2h | 29 | 7.3 | `006657f0`–`006672b0` | Gate, GateType, PUAppearance | Code/gate.cpp |
| group.obj | Object/group.cpp | 31 | 5.0 | `006676d0`–`00668c00` | MoverGroup | Code/group.cpp |
| Gvehctrl.obj | Object/Gvehctrl.cpp | 4 | 0.0 | `00668c20`–`00668c60` | GroundVehicleControlData |  |
| Gvehdyn.obj | Object/Gvehdyn.cpp +1h | 9 | 1.1 | `00668c70`–`00669100` | GroundVehicleDynamics, GroundVehicleDynamicsType |  |
| Gvehicl.obj | Object/Gvehicl.cpp +9h | 78 | 37.0 | `00669110`–`006727e0` | GroundVehicle, GroundVehicleType, GroundVehicleStatusWindow, GroundVehicleDynamicsType | Code/gvehicl.cpp |
| jet.obj | Object/jet.cpp +1h | 15 | 1.6 | `00672860`–`00672f60` | Jet, JetType |  |
| Laser.obj | Object/Laser.cpp +2h | 14 | 5.5 | `00672f70`–`006745c0` | Laser, LaserType, ObjectQueueNode |  |
| light.obj | Object/light.cpp +1h | 15 | 1.1 | `00674600`–`006749c0` | Light, LightType | Code/light.cpp |
| Mech.obj | Object/Mech.cpp +7h | 106 | 58.0 | `00674ac0`–`00683720` | BattleMech, BattleMechType, MechStatusWindow, MechActor | Code/mech.cpp |
| Mechctrl.obj | Object/Mechctrl.cpp | 4 | 0.1 | `006837a0`–`006837f0` | MechControlData |  |
| Mechdyn.obj | Object/Mechdyn.cpp +1h | 7 | 1.3 | `00683800`–`00683980` | MechDynamics, MechDynamicsType |  |
| MOVER.OBJ | Object/Mover.cpp +1h | 117 | 35.2 | `00683d70`–`0068ceb0` | Mover, StatusChunk, _MapTile, ScenarioMap | Code/mover.cpp |
| netctrl.obj | Object/netctrl.cpp | 4 | 0.5 | `0068cef0`–`0068d060` | MechNetControl, GroundVehicleNetControl |  |
| ObjBlck.obj | Object/ObjBlck.cpp | 6 | 3.3 | `0068d120`–`0068dd90` | ObjectBlockManager |  |
| Object.obj | Object/Object.cpp +1h | 10 | 1.3 | `0068dea0`–`0068e320` | ObjectQueueNode, ObjectQueue, ObjectTypeManager, LinkedList |  |
| Objevnt.obj | Object/Objevnt.cpp | 4 | 0.2 | `0068e3e0`–`0068e480` | ObjectEvent |  |
| ObjQue.obj | Object/ObjQue.cpp | 20 | 3.8 | `0068e4c0`–`0068f380` | ObjectQueue, ObjectQueueNode |  |
| Objtype.obj | Object/Objtype.cpp +11h | 55 | 5.2 | `0068f470`–`00690b90` | ObjectType, ObjectTypeManager, LaserType, BuildingType | Code/objtype.cpp |
| ObjWtch.obj | Object/ObjWtch.cpp | 8 | 0.4 | `00690bd0`–`00690d70` | ObjectWatcherList, BaseObjectWatcher |  |
| Plyrctrl.obj | Object/Plyrctrl.cpp | 3 | 1.7 | `00690da0`–`00690dd0` | PlayerControl |  |
| prjlase.obj | Object/prjlase.cpp +1h | 19 | 5.9 | `00691490`–`00692c80` | ProjectileLaser, ProjectileLaserType |  |
| smoke.obj | Object/smoke.cpp +1h | 22 | 4.9 | `00693630`–`00694a40` | Smoke, SmokeType |  |
| smokmgr.obj | Object/smokmgr.cpp | 4 | 0.6 | `00694a80`–`00694cd0` | SmokeManager |  |
| tbldng.obj | Object/tbldng.cpp +1h | 32 | 8.0 | `00694f50`–`00696e00` | TreeBuilding, TreeBuildingType |  |
| Team.obj | Object/Team.cpp | 37 | 4.6 | `00697050`–`006983f0` | Team | Code/team.cpp |
| terrobj.obj | Object/terrobj.cpp +1h | 21 | 3.2 | `00698400`–`00699110` | TerrainObject, TerrainObjectType | Code/terrobj.cpp |
| train.obj | Object/train.cpp +1h | 49 | 12.4 | `006991b0`–`0069c4e0` | TrainCar, Train, TrainManager, TrainCarType |  |
| tree.obj | Object/tree.cpp +1h | 23 | 4.9 | `0069c500`–`0069d880` | Tree, TreeType | MCLib/Stuff/Tree.cpp |
| turret.obj | Object/turret.cpp +1h | 39 | 15.3 | `0069d960`–`006a15c0` | Turret, TurretType | Code/turret.cpp |
| Warrior.obj | Object/Warrior.cpp +2h | 145 | 38.7 | `006a17b0`–`006ab7d0` | MechWarrior, WarriorStatusWindow, MechWarriorManager, _MoveOrders | Code/warrior.cpp |
| Sortlist.obj | Object/Sortlist.cpp | 6 | 0.3 | `006b4d90`–`006b4ee0` | SortList | MCLib/sortlist.cpp |
| **50 objects** | | **1603** | **357** | | | |
<!-- /modmap -->

### ai and mission

Orders (`TacticalOrder`, `GeneralOrder`) and path finding (`GlobalMap`, `MoveMap`, `MovePath`); the scenario
(`Scenario`: loading a mission, its objects, objectives and difficulty) and the mission (`Mission`: the running mission, its
results screen). Every function in Move.obj's range (`docs/symbols.csv` lists 147) is ported: the base's 84 (MC1-70: `ScenarioMap`, `ObjectMap`,
`MoveChunk`, `MovePath`, `MovePathManager`), `MoveMap`'s 20 (MC1-71) and `GlobalMap`'s 43 (MC1-72, with
`GlobalMap::calcArea` from bridge.obj), `docs/pathfinding.md`.

<!-- modmap: ai -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Genordr.obj | ai/Genordr.cpp | 6 | 0.3 | `006b8d20`–`006b8e80` | GeneralOrder |  |
| Move.obj | ai/Move.cpp +2h | 148 | 47.5 | `006b8eb0`–`006c5190` | GlobalMap, ScenarioMap, MoveMap, MovePath | MCLib/Move.cpp |
| Tacordr.obj | ai/Tacordr.cpp | 25 | 9.9 | `006c54a0`–`006c7a40` | TacticalOrder | Code/tacordr.cpp |
| **3 objects** | | **179** | **58** | | | |
<!-- /modmap -->

<!-- modmap: mission -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| mission.obj | mission/mission.cpp | 32 | 23.4 | `00729ae0`–`0072f800` | MissionResultsScreen, Mission, aOpeningSmackerWindow | Code/mission.cpp |
| Scenario.obj | mission/Scenario.cpp +4h | 36 | 33.7 | `0072fa10`–`00738150` | Scenario, Commander, IDString, Team |  |
| **2 objects** | | **68** | **57** | | | |
<!-- /modmap -->

### iface: the in-mission interface

The bottom bar with the mech icons and their status, the info window, and the callbacks from the interface to the
game; `parser.cpp` turns the player's commands into orders for the selected units (`Parser::SendTacOrder`).

<!-- modmap: iface -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| STATWIN.OBJ | iface/Statwin.cpp | 3 | 0.6 | `00694d00`–`00694de0` | InfoWindow |  |
| iCallbk.obj | iface/iCallbk.cpp +1h | 8 | 3.0 | `006c7f90`–`006c8ac0` | InterfaceObject |  |
| Iface.obj | iface/Iface.cpp +2h | 93 | 39.5 | `006c8c60`–`006d34d0` | InterfaceObject, aMechBar, aMechIcon, FriendlyMechIcon |  |
| parser.obj | iface/parser.cpp +1h | 18 | 2.9 | `006d3530`–`006d4120` | Parser, MoverGroup |  |
| **4 objects** | | **122** | **46** | | | |
<!-- /modmap -->

### logistics: between missions

The main menu and its campaign, load and save, preferences and multiplayer screens (`logmain.cpp`); the briefing,
the mech lab (inventory, purchase, repair) and the pilot screens; the multiplayer session screen and chat; the
dialogs.

<!-- modmap: logistics -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| invblock.obj | logistics/invblock.cpp | 35 | 24.5 | `006d4150`–`006da2c0` | InventoryBlock, MechInventoryBlock, CompInventoryBlock, PilotInventoryBlock |  |
| logbri.obj | logistics/logbri.cpp | 22 | 19.1 | `006da4b0`–`006deb90` | BriefingScreen, MechBriefBlock, ScrollPane |  |
| logdlg.obj | logistics/logdlg.cpp +1h | 39 | 8.1 | `006df240`–`006e13d0` | LogDialogBox, ReusableDialog, PurchaseDlg, lButton |  |
| loggen.obj | logistics/loggen.cpp | 76 | 24.0 | `006e1400`–`006e7800` | lScrollTextObject, FileScrollPane, lTextObject, lButton |  |
| logmain.obj | logistics/logmain.cpp | 87 | 22.7 | `007007c0`–`00706410` |  | Code/logmain.cpp |
| logpur.obj | logistics/logpur.cpp | 5 | 3.8 | `007064c0`–`007073d0` | PurchaseScreen |  |
| logrep.obj | logistics/logrep.cpp | 12 | 6.4 | `00707410`–`00708ca0` | RepairScreen |  |
| logscrn.obj | logistics/logscrn.cpp | 27 | 10.0 | `00708e40`–`0070b640` | LogInvScreen, LogChatWindow, lChatInput |  |
| logsession.obj | logistics/logsession.cpp | 57 | 19.2 | `0070b6e0`–`007102c0` | SessionScreen, PlayerNameObject, lChatInput, lToolButton |  |
| lport.obj | logistics/lport.cpp | 16 | 2.9 | `00710570`–`007110a0` | lObject, lPort |  |
| misslog.obj | logistics/misslog.cpp | 16 | 18.9 | `00711140`–`00715d70` | MissionLogisticsBridge |  |
| mrblock.obj | logistics/mrblock.cpp | 51 | 36.9 | `00715d80`–`0071f3e0` | MechRepairBlock, VehicleRepairBlock, BriefingBox, Logistics |  |
| purchase.obj | logistics/purchase.cpp | 57 | 31.8 | `0071f3f0`–`00727410` | PurMechList, PurVehicleList, MechPurchaseBlock, VehiclePurchaseBlock |  |
| smuti.obj | logistics/smuti.cpp | 3 | 1.6 | `00728e10`–`00729430` | SMUTI |  |
| ticker.obj | logistics/ticker.cpp | 10 | 1.4 | `00729520`–`00729a40` | Ticker |  |
| **15 objects** | | **513** | **231** | | | |
<!-- /modmap -->

### network: multiplayer messages

`MultiPlayer`: the game's messages between players (world state, weapon fire and hits, orders, starting a
scenario), over LinkUp.

<!-- modmap: network -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| multplyr.obj | network/multplyr.cpp +2h | 118 | 31.9 | `00601000`–`00609400` | MultiPlayer, WorldStateChunk, vector_3d, TacticalOrder | Code/multplyr.cpp |
| **1 objects** | | **118** | **32** | | | |
<!-- /modmap -->

### The root: start, inventory, crash report

`rmain.cpp` (`WinMain`), `HonorB.cpp` (start-up and shut-down, the CD check, the ABL debugger hooks), `main.cpp`
(the crash report: stack walk, machine details, the bug-report mail) and `logistics.cpp` (the inventory and the
logistics state behind the screens).

<!-- modmap: (root) -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| logistics.obj | logistics.cpp +3h | 192 | 98.1 | `006e7910`–`00700790` | Logistics, LogWarriorList, InventoryList, LogMechList | Code/logistics.cpp |
| HonorB.obj | HonorB.cpp | 8 | 6.8 | `00758d50`–`0075a880` | DebuggerWindow |  |
| main.obj | main.cpp | 47 | 18.7 | `0075a9a0`–`0075f680` | FixedLengthString, MultiPlayer, PacketFile |  |
| rmain.obj | rmain.cpp | 2 | 0.2 | `0075f760`–`0075f83c` |  |  |
| **4 objects** | | **249** | **124** | | | |
<!-- /modmap -->

### Data only

Objects with globals and no code: the search paths (`Paths.obj`: `objectPath`, `missionPath`, the `CD...` paths),
the frame timing, the weapon-effects table, and the program's resources.

<!-- modmap: (data only) -->
| Object | Source | Functions | KB | Addresses | Main classes | MC2 |
|---|---|--:|--:|---|---|---|
| Script2.res |  | 0 | 0.0 |  |  |  |
| vport.obj |  | 0 | 0.0 |  |  | MCLib/vport.cpp |
| Timing.obj |  | 0 | 0.0 |  |  | MCLib/Timing.cpp |
| Paths.obj |  | 0 | 0.0 |  |  | MCLib/Paths.cpp |
| weaponfx.obj |  | 0 | 0.0 |  |  | MCLib/weaponfx.cpp |
| **5 objects** | | **0** | **0** | | | |
<!-- /modmap -->

## The libraries

The linker also pulled in Visual C++ 6's static C runtime (`libc.lib`; `libcimt.lib` for the C++ exception
support), the VFX library (`vfx.lib`: two objects assembled from
`vfxa.asm` and `vfx3d.asm`, holding the drawing primitives: shapes, lines, polygons, fonts, PCX and GIF), the Smacker library's
import stubs, and the import stubs of the Windows and DirectX DLLs.

<!-- modmap: libraries -->
| Library | Objects | Code KB | Addresses |
|---|--:|--:|---|
| libc.lib | 175 | 57.2 | `0075f870`–`0077918c` |
| vfx.lib | 2 | 34.9 | `0076cc04`–`007757ca` |
| libcimt.lib | 15 | 9.8 | `00775c3e`–`007794a8` |
| kernel32.lib | 99 | 0.6 | `0077581e`–`007791a0` |
| user32.lib | 57 | 0.3 | `00775a52`–`00775b9c` |
| gdi32.lib | 16 | 0.1 | `00775b9c`–`00775bf0` |
| smackw32.lib | 12 | 0.1 | `007757dc`–`00775818` |
| winmm.lib | 11 | 0.1 | `0076cbc6`–`0076cbfc` |
| advapi32.lib | 11 | 0.1 | `00775bf6`–`00775c2c` |
| version.lib | 5 | 0.0 | `007757ca`–`007757dc` |
| ole32.lib | 5 | 0.0 | `00775c2c`–`00775c3e` |
| ddraw.lib | 3 | 0.0 | `0076cbfc`–`0076cc04` |
| dsound.lib | 4 | 0.0 | `0076cbc0`–`0076cbc6` |
| dplayx.lib | 3 | 0.0 | `00775818`–`0077581e` |
| comdlg32.lib | 3 | 0.0 | `00775bf0`–`00775bf6` |
<!-- /modmap -->

# The tactical map (MC1-182, part 1)

`TacticalMap` (`src/Terrain/terrmap.h`, `0x784280` vtable) derives from `aObject` and keeps the original's layout
(0x918 bytes in the original; the port's is larger, pointers being 64-bit, so tests reach fields through probes, never
raw offsets). Every field has its original offset in a comment.

Ported in part 1: the constructor `0x7404d0`, the deleting destructor `0x7405c0`, `resize` `0x740590`, `destroy`
`0x742120`, `HideMe` `0x745d50`, `worldToTacMap` `0x7436d0`, `tacMapToWorld` `0x7437d0`, `positionOnMap` `0x747600`,
`scrollMap` `0x745500`, `setScrollMapPosition` `0x745600`, `centerOnObject` `0x7454c0`, `toggleZoom` `0x7475e0`,
`GetVideoRect` `0x745770`, `handleChatMessage` `0x7476e0`, `activateArtillery` `0x747790`, and the scroll and zoom
callbacks `TMCUp` `0x73edf0`, `TMCLeft` `0x73eed0`, `TMCDown` `0x73efb0`, `TMCRight` `0x73f090`, `TMCZoomIn`
`0x73f170`, `TMCZoomOut` `0x73f340`. The retired hooks: `removeTacticalMapChild`, `refreshTacticalMap` (`commanderHooks`)
and `scrollTacticalMap`; callers use the map's own calls.

Still stood in for: `VideoWindow` and `ArtilleryButton` (MC1-205, MC1-206: their fields the map reads), `draw`
(`tacticalMapHooks.draw`, MC1-210), `init` (`terrainHooks.tacticalMapInit`, MC1-207) and the interface object, whose
step (+0xac) and edge wait (+0xae) words are read by offset.

Tests: `tests/differential/test_tacmap.py` (the original against the port over two maps: results, fields, button words,
the virtual calls each child sees, timers and samples), `tests/test_tacmap_bounds.cpp` (the guards in `docs/fixes.md`).
x87 arithmetic is ported in double with float stores where the original stores (`fstp`).

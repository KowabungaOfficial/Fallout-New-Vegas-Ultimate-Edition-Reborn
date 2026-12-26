# Fallout New Vegas Ultimate Edition Reborn

Fallout: New Vegas (GOG, Ultimate Edition, 1.4.0.525) on modern PCs: Vulkan through DXVK, 4K, 8K and ultrawide, 30 to 240 fps and more at the right game speed, a FOV slider up to 120, render scale, a new TAA, Temporal SMAA, SMAA and the game's MSAA, ambient occlusion, contact shadows, sharper and further shadows, longer draw distances, one switch for every effect, sprinting, a loot list, a photo mode, eight new pages inside the game's own Settings menu, support for almost every controller with button prompts to match and gyro aiming, backups of the last five saves, an update check that asks first, and fixes for its crashes, its stutter and 3,526 records of its world, perks and texts.

> [!WARNING]
> Claude was used to do a lot of this work.
>
> I just provide files and give it the vision.

The mod is `d3d9.dll`, which sits next to the game, plus the `FalloutNVReborn` folder (DXVK for Vulkan, the controller layouts, the button pictures, the fixes for the game's data and the readme). None of the game's files is changed.


Installation
-------

1. Download the zip from the latest release on the [Releases](../../releases).
2. Copy `d3d9.dll` and the `FalloutNVReborn` folder to the game directory next to `FalloutNV.exe`.
3. Start the game as ever. Its launcher is skipped (hold Shift to open it, for its Data Files).

To uninstall, delete `d3d9.dll` and the `FalloutNVReborn` folder.


Features
-------

- **Vulkan (DXVK):** on by default, with a switch back to DirectX 9, which is also used on its own when there is no Vulkan 1.3 driver.
- **Resolution and view:** any resolution, ultrawide and super ultrawide without stretching, the HUD at the screen's edges or in the middle, title, loading and pause pictures in their own shape. Aspect ratios from 4:3 to 32:9 on any screen. Fullscreen, borderless window or windowed at any refresh rate, render scale from 50 to 200%.
- **Frame rate:** the engine is given the real frame time and makes one physics step per frame, all of one length. Walking is as fast at 30 fps as at 120, and a jump is as high at 30 fps as at more than 400 (61.5 units; without the correction 59 to 63). On a Radeon RX 9070 XT at 3840x2160 with every setting as it comes, eight places ran at 223 to 390 fps, and at 8K inside Goodsprings ran at 90.
- **Anti-aliasing:** TAA (the default), Temporal SMAA, SMAA (Low to Ultra), FXAA, all drawn before the HUD, or the MSAA the launcher had (2x, 4x, 8x, with its options for transparency and water). TAA follows the camera, people with their heads and hair, moving objects, the weapon, grass and leaves, hands over to SMAA where it has no history, and has a sharpness setting. Measured against pictures with 64 samples in every pixel while running past people, grass and trees: 33 to 35 dB, no trails.
- **Shadows:** up to 4096, smoother edges, further and for more people, self-shadows and tree tops. On Radeon cards they get the 32-bit shadow map the engine gave to GeForce cards only.
- **Ambient occlusion** and **contact shadows**, both new to this game: stones, poles and walls throw small shadows on what is right next to them. Since 1.01 people and animals get no contact shadows (they keep their ambient occlusion): on the back of the player's neck they were dark patches that jumped with every step. Since 1.04 plants take no part either: reckoned from single blades, they were black patches in and beside the grass that moved with the player.
- **Draw distances** beyond Ultra for objects, people, items, land, trees, grass and lights. Denser grass, more bullet holes and blood, better water reflections.
- **Textures** are the game's own at their full size, all with the 16x filter. The depth is exact at any distance (Vulkan). Holes in metal, fences and litter have clean edges without black rims. That is done in memory while the game runs.
- **Grass** is smooth. In the game's pictures a blade is one to three dots wide, a string of lumps with a light rim. The mod draws the blades anew on a grid four times as fine (leaves and twigs: twice), from the game's own pictures alone, no AI and no other textures, and evens out their edges in every single picture, so they stay clean while you move. It is done once and kept in `FalloutNVReborn\cache` (about 60 MB, may be deleted). `fixGrass=0` in `FalloutNVReborn.ini` turns it off.
- **One switch each:** motion blur, depth of field, radial blur, gaussian blur, bloom, eye adaptation, color grading, color tint, fog outdoors and indoors, light shafts, the glow around lamps, heat haze, sun glare, sun rays, blood on the screen, camera shake, ambient occlusion, vignette, film grain, chromatic aberration, halo glow, lens flare, lens dirt, lens distortion, dithering, the head bob, the weapon's sway and the idle camera, plus sharpening, contrast, saturation, vibrance, gamma and warmth.
- **Bright ground and shiny textures:** Soft Highlights brings back the detail where sunlit ground turns white, and Surface Shine turns down or off the bright glow on objects. Both are at 20% as it comes; 0% and 100% are the game's own look.
- **Overall look:** one switch between the game's original look and the mod's improved one.
- **Menus and HUD:** their letters and signs are the game's own, drawn the way the game draws them. The mod does not upscale them. The Pip-Boy's and the terminals' pages have as many pixels as the screen is wide instead of 1280, so the thin frames around their buttons are whole, and the local map is four times as fine.
- **Controllers:** Xbox, DualShock 4, DualSense, Switch Pro and most others, with their own button pictures in the game's style. The prompts follow what was used last. Every action can have another button. Look speeds, stick response, dead zones, vibration strength, inverted look, A and B swapped.
- **Gyro aiming** with DualShock 4, DualSense and Switch controllers: only while aiming or always, in player space, world space, local yaw or local roll. At 1.00 you turn exactly as far as the controller. It calibrates itself, or with Calibrate Now.
- **Sprint** (Left Alt or LB), **loot list** next to the crosshair, **photo mode** (F10), back to the last weapon (X), autosaves by the clock, a third-person camera in the middle or over either shoulder, a hit marker.
- **Backups of the last five saves,** made after every save, in the game's own Load list as Backup 1 (the newest) to Backup 5.
- **Updates:** a few seconds after the start the mod looks at this page's releases. When there is a newer one, the main menu asks: Yes loads and installs it and starts the game again, No asks again next time, Never Show Again turns the check off (Extras, Update Check). Nothing is ever loaded without a Yes.
- **Crash guard:** most crashes of this game are one mistake, it goes on working with something that is gone by then. The guard steps in for that moment and the game goes on. It can not help when memory is damaged or used up, or when the graphics driver fails.
- **Shadows of who leaps:** a radroach that leapt at you lost its shadow, or a corner of it was left. The engine gave none to anybody whose outline was three times his usual size, made the shadow's picture around the place he stands on, not where he is in the air, and let the shadows of small animals reach 80 units, less than they leap. All three are put right for everyone who leaps, flies or is thrown.
- **The calendar:** at 240 fps the days passed a third too fast from day 8 on and stood still from day 32 (at 60 fps from day 128). It is exact now at every frame rate, and so are the clocks of the world's animations and of fights.
- **Animations:** where a walk or a run starts over, the game's own animations slow down for a moment. Each round goes evenly into the next one now.
- **Light:** the sun shone from the north although it stands in the south; ground, walls and people's shadows now agree with it. The weapon in the hands shines the way it should, the Pip-Boy's light reaches the ground next to other lights, and explosions, muzzle flashes and shots light their surroundings as the game's data says.
- **The game's data:** 3,526 records are put right in memory while the game reads them: 1,326 things that hung in the air, 884 rocks whose open underside could be seen, 351 things that stood one inside the other, cracks in the land, 581 links of people's walking paths, perks that never worked, spelling in 102 texts. The list is in [FIXES.txt](FalloutNVReborn/FIXES.txt).
- **Perks and fights:** In Shining Armor never did anything, and Fight the Power! and Marked never protected you. They work now, and 18 weapons count for the perks that their text means. Hits in the head and criticals in VATS count for the Gauss Rifle, the Tesla Cannon, the Plasma Caster and the Arc Welder. Reloading and drawing follow Agility and perks at once. After reloading a gun round by round while walking, it no longer hangs in the air. Last words are spoken to their end.
- **Places full of gas** like Vault 22 ran at 150 fps, because the game went through whole lists of weapons for each cloud in every picture. They run at 239 (Radeon RX 9070 XT, 3840x2160). The Strip drew a sheet of water far under the ground that nobody can see. Without it the Strip runs up to 17% faster. Grass behind you is kept, so turning round does not grow it anew.
- **Main menu:** it says DLC instead of Downloadable Content.
- **Fixes:** stutter from the engine's clock, crashes in the physics and in the list of textures while a place was loading, loading screens that never ended when the game's own memory was full, timers that held it back, a freeze and a crash in the loading screen, crashes on processors with many cores, creatures' resistances that counted twice, people's wait between two stimpaks that was the one for other chems, the broken weapon's sign that flickered with the frame rate, armor that protected better only later when it had been repaired, piles of ash that stayed for good, more than 32,767 rounds of ammunition dropped at once that came back as fewer, saves that grew with every shot, blood that fell all at once at 240 fps, Alt that opened the window's menu, clicks on another screen, mouse acceleration, the hang when quitting. Since 1.01 also: crashes when the loading of distant buildings, a model or a head was called off in the moment a texture of it was done (two threads let go of the same thing), freezes outdoors when the next squares of land were due just as an earlier one was done, archives that stayed locked after a missing file, a crash after crossing the map fast for a while (what you leave behind waits in a list that could count to 65,535 and then wrote over other data), bodies, faces and clothes that were taken away while they waited for the graphics card, crashes with somebody who had just left memory (the one you last aimed at, a partner in a conversation, somebody taken away while he talks), the last stimpak used on a limb, leaving the roulette table, a poison whose giver was gone, repairing with nothing chosen, noon's colors that came at sunrise and were gone at noon, a muzzle flash's light that stayed, the weapon that trembled in the sights, the health bar drawn anew with every picture, the music of the regions of Honest Hearts and Old World Blues, of vaults and caves in a fight and of markers that are switched off, companions who fell silent after a trade, parts on other people's weapons, ambient occlusion with MSAA in third person, bodies that lay somewhere else when you came back, roulette bets with a 0 and red, black, even, odd and columns that won on 0 or 00, reloading and drawing speed after loading, perks through companions, chem perks that lengthened meals, Medicine and Survival that raised harm, too little skill that counted 2.5 times, challenges that counted what others did, casings in the first person. Since 1.02 also: names, values, arrows and buttons in the menus' Settings that stood beside their boxes or not quite in line, on every screen shape. Since 1.04 also: a flash of one picture without ambient occlusion, contact shadows and sunbeams whenever the game saved. The voices are decoded by the current Vorbis library, music and radio by Windows' own MP3 decoder.


Where the options are
-------

In the game: Settings, in the main menu or the pause menu.

| Page | Options |
| --- | --- |
| Graphics | Resolution, display mode, aspect ratio, render scale, renderer, V-Sync, frame rate limit, anti-aliasing, MSAA transparency and water, TAA sharpness, TAA with SMAA, texture filter, frame rate counter, overall look |
| Detail | Distances for objects, characters, items, land, trees, grass and lights, grass density, bullet holes and blood, water |
| Shadows | Shadows, detail, edges, distance, count, self-shadows, tree shadows, ambient occlusion and its strength, contact shadows |
| Effects | Motion blur, depth of field, radial blur, gaussian blur, bloom, soft highlights, surface shine, eye adaptation, color tint, color grading, fog outdoors, fog indoors, light shafts, lamp glow, heat haze, sun glare, sun rays, blood on screen, camera shake, lighting fixes |
| Picture | Sharpening, vignette, film grain, chromatic aberration, halo glow, lens flare, lens dirt, lens distortion, contrast, saturation, vibrance, gamma, warmth, dithering |
| Camera | Field of view, weapon FOV, Pip-Boy FOV, head bob, weapon sway, idle camera, wide screen HUD, skip title cards, skip launcher, save backups, crash guard, mouse acceleration |
| Controller | Button pictures, follow last used, look speeds, stick response, dead zones, inverted look, gyro aiming, its space, speed and calibration, vibration, swap A and B |
| Extras | Sprint, its key and speed, controller sprint, loot list, photo mode key, last weapon key, timed autosave, third person view, hit marker, update check |


Good to know
-------

- The engine has shadows of people, creatures and some lamps, not of houses and hills by the sun. Contact shadows and ambient occlusion fill part of that gap.
- New Vegas has no screen-space reflections: its water has real mirrored pictures. Its camera does not turn back by itself, and it has no filmed cutscenes.
- Most mistakes in quests are not covered; YUP, a plugin, has those. The mod was not tested together with NVSE, ENB or other mods.


Building
-------

See [source/BUILDING.txt](source/BUILDING.txt). In short, with MinGW-w64 (`i686-w64-mingw32-g++`):

```
cd source
./get-deps.sh
./build.sh
```


Credits
-------

- [DXVK](https://github.com/doitsujin/dxvk) (zlib licence), [Dear ImGui](https://github.com/ocornut/imgui) (MIT), [SDL 3](https://www.libsdl.org/) (zlib licence), [MinHook](https://github.com/TsudaKageyu/minhook) (BSD 2-clause), [libogg](https://github.com/xiph/ogg) and [libvorbis](https://github.com/xiph/vorbis) (BSD 3-clause), [zlib-ng](https://github.com/zlib-ng/zlib-ng) (zlib licence), [SMAA](https://github.com/iryoku/smaa) (MIT), [GamepadMotionHelpers](https://github.com/JibbSmart/GamepadMotionHelpers) (MIT), the sharpening of [FidelityFX CAS](https://github.com/GPUOpen-Effects/FidelityFX-CAS) (MIT), and the controller layouts of [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) (zlib licence). Their licences are in `FalloutNVReborn/licenses`.
- [fnv_decomp](https://github.com/momusdigital/fnv_decomp) and f3_decomp by momusdigital were read to understand the engine.
- Hints to some of the bugs came from the descriptions of YUP (Yukichigai and others), JohnnyGuitar NVSE (carxt), JIP LN NVSE (jazzisparis), kNVSE (korri123), lStewieAl's Tweaks, psycho (acidpointer), FNV Grass Stutter Fix (mrfury97), Save Thumbnail Crash Fix (WhiteHawk648), Mod Limit Fix (iranrmrf, WallSoGB), Gauss Impact Fix (migck), Reload Animation Fix (aitch-zed) and other mods on Nexus, and from the Fallout wikis. Each was checked in the game's own code or data and written anew; none of their files or code is in here.

Fallout New Vegas Ultimate Edition Reborn is released under the MIT licence. Fallout: New Vegas is © Bethesda Softworks and Obsidian Entertainment.

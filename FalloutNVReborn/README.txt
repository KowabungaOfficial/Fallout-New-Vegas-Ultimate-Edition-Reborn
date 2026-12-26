Fallout New Vegas Ultimate Edition Reborn 1.04
==============================================

Modern PC fixes and options for Fallout: New Vegas (GOG, Ultimate Edition,
version 1.4.0.525).

All settings are in the game, in its own Settings menu: Graphics, Detail,
Shadows, Effects, Picture, Camera, Controller and Extras are new pages next to
Gameplay, Display, Audio and Controls. They work with a controller, the
keyboard and the mouse.


INSTALL
-------
1. Copy d3d9.dll and the FalloutNVReborn folder next to FalloutNV.exe.
2. Start the game as ever. Its launcher is skipped, the game starts straight
   away. To open the launcher (its Data Files switch add-ons on and off), hold
   Shift while you start it, or turn off Skip Launcher on the Camera page.
   Starting it again while the game runs brings the game back to the front.

None of the game's files is changed. The mod gives the engine its settings in
memory; Fallout.ini and FalloutPrefs.ini keep your own values. The mod's
settings are in FalloutNVReborn\FalloutNVReborn.ini.

UNINSTALL
  Delete d3d9.dll and the FalloutNVReborn folder.


UPDATES
-------
A few seconds after the start the mod asks GitHub's list of releases whether
there is a newer version
(github.com/KowabungaOfficial/Fallout-New-Vegas-Ultimate-Edition-Reborn).
Nothing else is sent. When there is one, the main menu asks once:

  Update Available (1.04 -> 1.05)
  Would you like to download and install the latest update?
  [Yes]  [No]  [Never Show Again]

  Yes               the ZIP of the release is loaded, looked over and put in
                    place, and the game starts again. Settings and saved games
                    are not touched
  No                it asks again after the next start
  Never Show Again  it does not look any more. Update Check on the Extras page
                    turns it on again
Nothing is ever downloaded or installed without your Yes.


WHAT IT DOES
------------
Renderer
  - Vulkan through DXVK by default, with a switch back to DirectX 9
  - DirectX 9 on its own when there is no Vulkan 1.3 driver, or when a start
    with Vulkan never got to a picture

Display
  - Any resolution up to 8K, ultrawide and super ultrawide: the world shows
    more at the sides, nothing is stretched, the HUD sits at the screen's
    edges (or in the middle 16:9: Camera page, Wide Screen HUD). The title,
    loading and pause pictures keep their shape
  - Aspect Ratio: the screen's own, or 4:3, 16:10, 16:9, 21:9, 32:9 with black
    bars
  - Fullscreen, borderless window or windowed at any refresh rate; render
    scale 50 to 200% (200% on a 4K screen is 8K inside)
  - Changes that need a new start make one: in the main menu the game closes
    and opens again when you leave the Settings; in a running game it asks when
    you close the pause menu, saves (always the same file, RebornRestart), and
    brings you back to the same place

Frame rate
  - The engine is given the real frame time, a fraction of a millisecond
    exact. It counted whole milliseconds from a clock with 15.6 ms steps (the
    game's well-known stutter), and its timers slept until 10 ms had gone by
  - Physics makes one step per frame, and the steps are of one length: the
    mean of the last 16 frames. Frames can begin 1 and 7 ms apart in turns
    (V-Sync, a window), and with uneven steps the bodies of the dead fly about
    the room and never come to rest
    Measured: walking is as fast at 30 FPS as at 120 (within 3%), and a
    jump is as high at 30 as at more than 400 FPS (61.5 units; without the
    correction it went from 59 to 63)
  - Water you can not see costs nothing any more: the engine drew the world a
    second time for its reflections and copied the picture for it, every frame
  - Limit: the screen's rate, 30 to 360, or none. With None and V-Sync off,
    on a Radeon RX 9070 XT at 3840x2160 with every setting as it comes, the
    average of one full turn on the spot:
      Goodsprings             301     Camp McCarran           390
      Prospector Saloon       381     HELIOS One (inside)     321
      Hoover Dam              285     Freeside                349
      Novac                   223     Red Rock Canyon         237
    DirectX 9 made 173 to 344 there, the game's original look 343 to 607.
    At 8K inside (Render Scale 200%) Goodsprings ran at 90

Picture
  - Anti-aliasing before the HUD: TAA (the default; it follows the camera,
    people with their heads and hair, moving objects, the weapon, grass and
    leaves), Temporal SMAA (SMAA T2x), SMAA Low to Ultra, FXAA. Where TAA has
    no history for a point, SMAA takes over (TAA with SMAA). TAA has a
    sharpness setting. Menus, HUD and subtitles are never touched
  - The MSAA the launcher had: 2x, 4x and 8x, with its options for
    transparency (leaves, hair, fences) and water. Ambient occlusion works
    with it on AMD's cards and with Vulkan
  - The game's own textures at their full size, nothing left out, all with the
    16x filter: distant land, distant trees and grass had to do without it.
    None is scaled up but the pictures that grass, leaves and twigs are cut out
    of (see Grass)
  - Grass: its blades are one to three dots wide in the game's pictures and
    looked like strings of lumps close up. The mod draws them anew on a grid
    four times as fine (leaves and twigs: twice), from the game's own pictures
    alone, no AI and no other textures. Their edges are even in every single
    picture, with every kind of anti-aliasing. It is done once, when a picture
    is first needed, and kept in FalloutNVReborn\cache (about 60 MB,
    may be deleted). fixGrass=0 in FalloutNVReborn.ini turns it off
  - Further objects, people, items, land, trees, grass and lights than the
    game's Ultra. At Maximum everything the engine has loaded is drawn, at any
    distance. Land and grass show a change after a few steps
  - Denser grass; more bullet holes and blood; water reflections of 2048 with
    everything in them
  - With Vulkan the depth is exact at any distance, so far away surfaces that
    lie close together are told apart
  - Shadows of up to 4096 with smoother edges, further, and for more people,
    with self-shadows and shadows of tree tops. On Radeon cards they get the
    32-bit shadow map the engine gave to GeForce cards only
  - Ambient occlusion (new to this game)
  - Contact shadows (Shadows page, new to this game): by day, stones,
    poles and walls throw small shadows on what is right next to them
  - Plants take no part in these two: grass, bushes, yuccas and leaves neither
    throw such shadows nor get any
  - Overall Look: one switch between the game's original look and the mod's

Menus
  - The letters and signs of the menus and the HUD are the game's own, drawn
    the way the game draws them. The mod does not upscale them
  - The pages of the Pip-Boy and the terminals have as many pixels as the
    screen is wide instead of 1280, and the local map is drawn four times as
    fine
  - Pip-Boy FOV (Camera page): 41 to 80, how large the Pip-Boy is on the
    screen

Extras (a page of its own; every one can be turned off or changed there)
  - Sprint: hold Left Alt while you run, or LB on a controller. 40% faster, for
    action points, or free, or off. A short press on LB still changes the point
    of view
  - Loot List: what is in a container or on a body stands next to the
    crosshair. Activate takes the marked thing, held it takes everything, the
    mouse wheel or the d-pad goes through the list, and Reload (R, X on a
    controller) opens the game's own window. Locked things, other people's
    property, places with a script behind them and pickpocketing open as ever
  - Photo Mode (F10): time stands still, the HUD is gone, the camera flies
    (mouse, W A S D, Space and Ctrl), tilts (Q, E) and zooms (wheel). Enter
    saves a PNG in Pictures\Fallout New Vegas, T lets time go on, Esc ends it
  - Last Weapon (X): back to the weapon you held before
  - Timed Autosave: every 5 to 30 minutes (off as it comes)
  - Third Person View: the camera in the middle or closer behind the right or
    the left shoulder (Original as it comes)
  - Hit Marker (off as it comes)

One switch each
  - Motion Blur, Depth of Field, Bloom, Radial Blur (when you are hit or
    something explodes near you), Gaussian Blur (alcohol, drugs, addiction,
    radiation, with its double picture), Eye Adaptation, Color Grading, Color
    Tint (what the game lays over each place), Fog Outdoors, Fog Indoors (both
    with their clouds of dust and mist), Light Shafts (from windows and lamps),
    Lamp Glow (painted around lamps), Heat Haze, Sun Glare, Sun Rays, Blood
    on Screen, Camera Shake, Ambient Occlusion
  - Picture page: Vignette, Film Grain, Chromatic Aberration, Halo Glow, Lens
    Flare, Lens Dirt, Lens Distortion, all the mod's own and off as they come;
    Sharpening, Contrast, Saturation, Vibrance, Gamma, Warmth, Dithering
  - Camera page: Head Bob, Weapon Sway, Idle Camera (the camera that turns
    round you and zooms out when nothing is pressed)
  - Soft Highlights and Surface Shine (Effects page): sunlit ground that turns
    white and the bright glow on objects, held back to 20%. 0% and 100% are the
    game's own picture. (Overall Look: Original sets everything back)
  - Field of view 65 to 120, one for the hands and weapon (Weapon FOV), and
    one for the Pip-Boy

Controllers
  - Xbox, DualShock 4, DualSense, Switch Pro and most others (SDL 3)
  - Button pictures to match in the game's own style, everywhere it shows any.
    The prompts and menus follow what was used last, controller or keyboard
  - Every action can have another button: Controls, Action Mapping. The
    pictures follow
  - Look speed for each axis, stick response, dead zones, inverted look,
    vibration strength, A and B swapped
  - Gyro aiming with DualShock 4, DualSense and Switch controllers: only while
    aiming or always; speed 1.00 turns you exactly as far as you turn the
    controller; Player Space, World Space, Local Yaw or Local Roll; it
    calibrates itself while the controller lies still, or with Calibrate Now

Fixes
  - The sun shone from the north although it stands in the south. Ground, walls
    and people's shadows agree with it now
  - The shine on the weapon in your hands was worked out for an eye far away,
    the Pip-Boy's light left the ground dark near other lights, and the light
    of explosions, muzzle flashes and shots gets the strength the game's data
    gives it (Effects page, Lighting Fixes, turns these four off)
  - Blades of grass, twigs, bushes and distant trees fell apart into loose dots
    at their tips; holes in metal, fences and litter had black rims. Both are
    put right in memory while the game reads the pictures (fixGrass=0,
    fixEdges=0 in FalloutNVReborn.ini turn them off)
  - Light rims around blades of grass: the game's pictures are a third brighter
    there. Each blade has its own color to its edge now
  - The calendar lost time at high frame rates: at 240 FPS the days pass a
    third too fast from day 8 and stand still from day 32, at 60 FPS from day
    128. It is exact now at every rate, and so are the clocks of the world's
    animations, of fights and of picture effects
  - Where a walk or a run starts over, the game's own animations slow down for
    a moment. Each round goes evenly into the next now
  - Blood fell all at once at 240 FPS, people turned aside for each other four
    times as fast, and the sign of a broken weapon in the HUD flickered with
    every picture. All go by time now
  - What raises or lowers a creature's resistance and threshold counted twice:
    20 more were 40
  - People in a fight waited the time of other chems between two stimpaks, not
    the one the game has for stimpaks
  - Armor that is repaired by a trader protects better at once
  - More than 32,767 rounds of ammunition dropped at once came back as fewer
  - Piles of ash and goo stayed for good when their owners had long come back
  - Each shot of yours took a list of everyone who had seen you into the saved
    game. The lists stay empty, and old saves lose theirs when they are loaded
  - Places near you are loaded before the ones further away
  - Shadows: a radroach that leapt at you lost its shadow, or a corner of it
    was left. The engine gave none to anybody whose outline was three times
    his usual size, made its picture around the place he stands on, not where
    he is in the air, and let the shadows of small animals reach 80 units, less
    than they leap. All three are put right, for everyone who leaps, flies or
    is thrown
  - People and animals throw contact shadows but get none: on the back of the
    neck, on arms and shoulders they made dark patches with corners that
    jumped with every step. They keep their ambient occlusion
  - Ambient occlusion and contact shadows were missing with MSAA in third
    person
  - Whenever the game saved, one picture flashed without ambient occlusion,
    contact shadows and sunbeams: the game draws the world twice for it, and
    they went onto the first
  - The colors of noon came at one stroke at sunrise, were gone at noon and
    back at sunset: the two halves of the day had changed places. The sun's
    glare had the picture of the sun itself
  - A muzzle flash that was over kept its light in the scene until the weapon
    was put away, and took the place of a real light
  - The weapon trembled in the hands and the sights, more so the further from
    the middle of the map
  - The health bar of whom you aim at was drawn anew with every picture
  - The regions of Honest Hearts and Old World Blues play their own music now
    and then (they asked another add-on for it), music markers that a quest
    has switched off are silent, and the music of vaults and caves gets to its
    loud part in a fight: above some 60 FPS it was started anew with every
    picture
  - Companions go on talking after a trade. The parts on other people's
    weapons can be seen. Who died lies where he fell when you come back
  - Roulette: bets on several numbers win when the ball falls on their 0. Red,
    black, even, odd and the columns lose on 0 and 00: 0 counted as red, even
    and third column, 00 as black, odd and first column
  - Perks and skills: a perk that works through companions counted once for
    each of them. Perks for longer lasting chems worked for food and drink
    too. Medicine and Survival made harmful effects stronger as well. Too
    little skill for a weapon counted 2.5 times as much as the game's data
    says. How fast you reload and draw was wrong after loading until something
    about it changed, and did not follow Agility and perks. It does at once now
  - In Shining Armor (Dead Money) never did anything, and Fight the Power!
    (Honest Hearts) and Marked (Lonesome Road) never protected you: the perks
    asked the wrong one about his armor, face or weapon. 18 weapons count for
    the perks that their text means now (Laser Commander, The Professional,
    Cowboy, Old Vaquero, Loose Cannon, Grunt)
  - The Damage Threshold in the Pip-Boy was 25 too high with a grenade in the
    hand after Hit the Deck, 5 with a knife after Stonewall
  - VATS: hits in the head and criticals of the Gauss Rifle, the Tesla Cannon,
    the Plasma Caster and the Arc Welder counted as plain hits
  - Weapons that are loaded round by round: whoever walked on after the last
    one, or shot in between, walked as if his hands were empty, and the weapon
    hung in the air
  - Last words are spoken to their end: whoever was dying fell silent after the
    same short time, whatever he had to say
  - Explosions did nothing to creatures that had come back to life
  - Challenges: what others ate, drank and used counted for yours, and so did
    people who can only be knocked out, each time. Piles of ash counted as new
    ones when they were loaded again
  - Casings lie as long as the game's data says in the first person too
  - Places full of gas (Vault 22): for each cloud the game went through whole
    lists of weapons in every picture. There it runs at 239 pictures a second
    instead of 150 (Radeon RX 9070 XT, 3840x2160)
  - The Strip drew a sheet of water far under the ground with every picture.
    Without it the Strip runs up to 17% faster
  - Grass: what lies behind you stays while you are near, so turning round does
    not grow it anew, and grass further away comes in small portions while you
    walk (grassSteady=0 in FalloutNVReborn.ini turns it off)
  - The main menu says DLC instead of Downloadable Content
  - 2,048 files can be open at once, not 512
  - Quests' data and the world: 3,526 records of the game and its add-ons
    are put right while the game reads them: things that stood one inside the
    other, things in the air, rocks whose open underside could be seen, missing
    links of people's walking paths, cracks in the land. The list is in
    FIXES.txt. fixData=0 in FalloutNVReborn.ini turns it off
  - Crashes: a loading thread and the main thread let go of the same thing at
    once when the loading of distant buildings, a model or a head was called
    off in the moment a texture of it was done; who lands outdoors where no
    ground is there yet; a texture file loaded in two sizes left a line behind
    in the list of textures that pointed at memory given back; the loading
    threads read that list while the game changed it; the physics were asked
    about things that were in no world while a place was loading (the camera,
    shots, people's feet) or had just been taken out of it; the engine's
    settings for processors with many cores; the loading picture and the game
    drew into the same place in memory; room for grass and shadows that was
    made once and then too small; scripts of things that were gone; a body
    without movements; player.setpos; the one you last aimed at, whom others
    asked about right after a door or a journey, when he was in memory no
    more; somebody who is taken away while he talks, to another or to you, or
    his partner; the last stimpak, used on a limb in the Pip-Boy; leaving the
    roulette table; a poison whose giver was gone; repairing or fitting parts
    with nothing chosen; the player's own data, which nobody can give back any
    more while the game runs; something stolen that belongs to nobody; things
    without a description in the Pip-Boy; people without movements, or on a
    seat that is gone; a guard's round without the one he guards; a picture for
    a saved game that could not be made; ammunition effects on things that are
    no ammunition; skin and bullet holes without a material; a thrown weapon
    that is gone; the credits outside the main menu; a thread that builds
    things in the background, when it asked for the region the player is in
    while he was between two squares of land; a body, a face or clothes that
    were taken away while they still waited for the graphics card. The files of
    the menus and the letters were read one step beyond their end at every start
  - Crossing the map fast for a long time ended in a crash, each time in another
    place: what you leave behind waits in a list until it is deleted, 20 things
    in a picture at most, and the list counts to 65,535. One more, and a quarter
    of a megabyte was written over whatever lay behind it. Now more is deleted
    at a time the longer the list gets, and nothing goes into a list that is
    full
  - The game vanished without a word when the Pip-Boy was put on in the moment
    in which something else was still being put on: putting it on started the
    same again, without an end
  - Freezes: when the game's own 200 MB of memory were full, the main thread
    and the loading picture could wait for each other for good; and from then
    on each bigger piece of memory cost a walk through all textures. The game
    has 255 MB of its own now, takes the rest from Windows, and clears up
    once in 3 seconds at most. The loading picture's thread could also sleep
    for 49 days, and the game waited for it. Outdoors, the picture stood still
    for good when the next squares of land were due in the moment that an
    earlier one was done. And a file that is in none of the archives left them
    locked for every other thread
  - Crash Guard (Camera page, on as it comes): most crashes of this game are
    one mistake, it goes on working with something that is gone. The guard
    steps in for that moment and the game goes on. A line on the screen tells
    you once: save under a new name then and restart the game soon. It can not
    help when memory is damaged or used up, or when the graphics driver fails
  - Backups of the last five saves: after every save, by hand, quick or auto,
    a copy is kept as Backup 1 (the newest) to Backup 5 in the game's own Load
    list (Camera page, Save Backups, turns this off)
  - The voices are decoded by the current Vorbis library, music and radio by
    Windows' own MP3 decoder whatever codec packs are installed, archives are
    unpacked by zlib-ng
  - Alt is a key like any other, the cursor stays on the game's screen, no
    mouse acceleration, quitting ends the game at once
  - The title cards at the start can be skipped (Camera page, Skip Title
    Cards, off as it comes)


NOT IN THIS GAME
----------------
  - New Vegas has no screen-space reflections: its water has real mirrored
    pictures, which are larger now
  - Its camera does not turn back behind the player by itself, so there is no
    auto-centering to change, and it has no filmed cutscenes that need a field
    of view of their own: conversations use their own zoom, which the field of
    view setting leaves alone


KNOWN LIMITS
------------
  - The engine has shadows of people and creatures and of some lamps, not of
    houses and hills by the sun. Contact shadows and ambient occlusion fill
    part of that gap; the sun's light still goes through walls far away
  - Graphics cards count MSAA by the pixel: 8x at 4K costs a lot
  - Picture page: any of its effects costs about 1.2 ms of the graphics card's
    time at 3840x2160 (none when all are off)
  - "->" stands for an arrow in the update question: the game's letters have
    none
  - Other d3d9.dll mods (ENB, a separate DXVK) can not be used together with
    this one. Not tested with NVSE and its plugins, nor with other mods
  - Controllers, their button pictures and gyro were tested with simulated
    input, not with the real devices. Vibration could not be tested that way


TROUBLESHOOTING
---------------
  - FalloutNVReborn\FalloutNVReborn.log says what the mod did
  - To start over, delete FalloutNVReborn\FalloutNVReborn.ini
  - The frame rate stays at the screen's rate with V-Sync off: look for a
    forced V-Sync in the graphics driver's own program


LICENCES
--------
The mod is released under the MIT licence. It contains DXVK (zlib licence), SDL
3 (zlib), MinHook (BSD 2-clause), Dear ImGui (MIT), SMAA (MIT), libogg and
libvorbis (BSD 3-clause), zlib-ng (zlib), the sharpening of FidelityFX CAS
(MIT), GamepadMotionHelpers (MIT) and the controller layouts of
SDL_GameControllerDB (zlib). Their licences are in the licenses folder.

Fallout: New Vegas is (c) Bethesda Softworks and Obsidian Entertainment.

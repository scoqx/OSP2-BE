# OSP2-BE features

**OSP2-BE** is the modern way to play Quake III Arena: a client mod where everything is set up from the menu, no console, no config files. 470+ settings with search, plain-language descriptions and Basic/Advanced modes, a modern server browser and a demo browser with a built-in player. Plays on vanilla (baseq3), OSP, A51 and freeze servers with no server-side install. Actively developed: more than 60 updates in 2026 alone.

This page lists what you can do in OSP2-BE, following the sections of the in-game menu. Every item below is a setting or a screen of the menu: you never need to type a command, although the console and every cvar are still there for those who prefer them.

## The menu

The new menu is on by default. From the main screen:

- **PLAY**: server browser.
- **DEMOS**: demo browser and player.
- **SOLO**: play against bots, or start your own server.
- **PLAYER**: name and player model.
- **SETTINGS**: every option of the game and the mod.

### Settings screen

- A category tree on the left, one scrolling page of settings on the right.
- **Search** across all settings by name. In Advanced mode the search also finds settings by cvar name.
- **Basic / Advanced.** Basic mode shows what most players need. Advanced unfolds about 250 more settings.
- **Descriptions** for each setting, in plain words.
- **Changed values are marked** with a dot. Hover the dot to see the default value; right-click to reset it.
- Live previews for the crosshair and for weapon effects.

### Server browser

- Internet, LAN, Favourites and History.
- Search by name, filters by game type, empty and full servers, max ping, and by mod (baseq3, OSP, CPMA, other).
- Copies of the same server are grouped: open the list of their pings and pick the closest one.
- Favourite servers can be shown as cards on the main screen.
- Connect by address, server info and player list before joining.

### Demo browser and player

- Sort by date or name; filter by date: today, yesterday, last 7 days, last 30 days.
- A card for each demo with its details.
- Playback control panel: a timeline with frag and death marks, pause, playback speed, seeking, cameras. It can hide itself or stay on screen.
- Automatic demo recording, and a screenshot at match end.

### In-game menu

- Call votes from the menu.
- Team menu and team task wheel.
- Choose a SuperHUD config while playing.

## Settings by section

### Controls

- **Mouse:** sensitivity, zoom sensitivity, acceleration, invert, smoothing, free look.
- **Movement & Weapons:** always run, switch to picked up weapon, skip empty weapons.
- **Keys:** every action can be bound from the menu, including **autojump**, enter chat, team task wheel and the chat to target or attacker. One button resets all bindings.
- **Joystick.**

### Game

- **View:** field of view, damage and fall kick, view bobbing, third person.
- **Zoom:** zoom field of view and time.
- **Kill cam:** from behind the killer or through their eyes, with its own font.
- **Spectating:** always follow someone alive, follow the killer, follow powerups, enemy markers, team perspective.
- **Demos & Screenshots:** auto record, match end actions, JPEG screenshots.
- **Demo playback:** control panel, timeline marks, seek step and speed, demo cards.
- **Hits & Prediction:** instant hits for the lightning gun and railgun, projectile lag compensation, instant item pickups, smooth steps and ducking, knockback prediction.
- **Player smoothing:** smooth players, enhanced interpolation.
- **Connection:** downloads, rate, packets, time nudge.
- **Automation:** run your own commands on each weapon, each game type (FFA, Tournament, TDM, CTF, Clan Arena, Freeze Tag), on joining, on match start and end.

### Players & Team

- **Appearance:** separate settings for you, your team and enemies.
- **Names:** player IDs, names under the crosshair, replacing duplicate or empty names.
- **Bodies & Models:** dead body tint, hiding dead bodies.
- **Teammate markers:** above teammates and at the screen edge, see teammates and frozen teammates through walls.
- **Team indicator** and **team tasks** with a task wheel, markers and sounds.

### Crosshair

- **Live preview.**
- Shape, size, color, transparency, color by health, pulse on pickup.
- **Hit reaction:** effects and colors on hit.
- **Decoration** (a second layer) with its own hit reaction.
- **A crosshair for each weapon.**
- Position offsets and aspect ratio fix.

### HUD

- **SuperHUD:** pick a HUD config from the list, style and layout.
- **On screen:** timer, speed, low ammo warning, visual sounds, rewards, 3D icons.
- **Health & Armor** colors and bar style.
- **Damage numbers** and **damage taken** effects: screen frame, direction indicator, vignette.
- **Team overlay.**
- **Chat:** console chat, HUD chat, colors, locations, beeps.
- **Chat window** with timestamps, background, fonts and **emoji** (favourite emoji keys, emoji list).
- **Messages:** center messages, kill feed, frag message.
- **Scoreboard:** alternative scoreboard with team colors, player IDs, powerups and weapon accuracy.
- **Match stats** and **round stats** at the end of a match or a round.
- **Text:** fonts, shadows, TTF options.
- **Classic HUD** for those who switch SuperHUD off: FPS, ping, lagometer.

### Visuals

- **Weapon in hand:** show or hide, side, ghost weapon, offsets, frag effect.
- **Bright weapons** with a color for each weapon.
- **Railgun:** several trail styles, core, rings, chamber color.
- **Lightning gun:** beam style, hit effect, burn trail.
- **Plasma & Grenades:** classic, alternative and Quake Live style plasma; grenade styles.
- **Rockets & Smoke:** new rocket, trails, smoke density and size.
- **Lights:** muzzle flash, dynamic lights and flash color for each weapon.
- **Explosions & Marks, Blood, Gibs.**
- **Items:** simple 2D items, animation, bright items with a color for each item, ghosts of taken items.
- **CTF flags, map:** spawn points, teleporter exits, snow.
- **Display and Quality:** resolution, fullscreen, vsync, max FPS, brightness, texture and geometry quality.

### Sound

- **Volume:** effects, music, ambient sounds, quality.
- **Hits & Frags:** hit sounds (including a Quake Champions set), damage taken sound, frag sounds, lightning gun hit sound.
- **Announcer:** subtitles, lead announcements, round countdown.
- **World:** footsteps, mute map sounds, mute powerup countdown.

### Menu

- **Colors:** theme, text and selection colors.
- **Look:** fonts, banner, background, in-game blur, favourite servers on the main screen.
- **Loading** screen details.
- **Mods:** switch to any installed mod from the menu.

## Smooth on more servers

OSP2-BE predicts movement and shots the way the server computes them, so the game feels right on servers with different physics:

- **Movement prediction** for vanilla Quake 3, Promode / CPM, Quake Live movement, OSDF-based mods (metarena) and q3msk.
- **Instant hits** (hitscan prediction) on servers with unlagged: your hits and damage numbers show at once, without waiting a ping.
- **Projectile lag compensation:** rockets and plasma are drawn where the server sees them.
- **Knockback prediction** on ruthless servers: lightning gun pushes and your own rocket jumps without a delay.
- **Game modes:** FFA, Tournament, Team Deathmatch, CTF, Clan Arena, Freeze Tag, Kill Confirm, with their own HUD elements, sounds and round stats.
- **q3a.space servers:** call vote menu, map locations, kill confirm, automatic login.

## Team play

- **Team tasks:** a wheel to send Attack, Defence, Watch, Location, Caution, Pickup and Thanks marks; smart default task; death marks; markers on screen and at its edge; separate sounds.
- **Teammates through walls**, frozen teammates through walls, markers above teammates and at the screen edge.
- **Team indicator** above players: name, health and armor bars, fades when you aim.
- **Player silhouettes through walls** for spectators and demos.
- **Map data for about 800 maps:** spawn points, teleporter exits, item positions.
- **Items:** shadows of taken items, picked-up items for spectators, CTF flag indicators in the world and at the screen edge.

## Readability and accessibility

- **Visual sounds:** icons around the crosshair show where each sound comes from.
- **Announcer subtitles.**
- **Bright weapons and items** with a color for each one, **bright and colorable player skins** (`/fb`, `/pm`), forced enemy and team models, and a filter that keeps teammates' own models.
- **Separate colors and sounds for you, your team and enemies:** lightning, plasma, grenades, quad damage, battle suit, footsteps.
- Crosshair colored by your health, health and armor colors by level, low ammo warning.

## SuperHUD

- **SuperHUD editor:** move and resize HUD elements with the mouse right in the game (`/shudedit`).
- Choose a HUD config from the menu, also while playing.
- Ready-made configs by community authors (M1rage, Roamer, The Warden and others).
- Conditional elements (`visflags`): show an element only in a game type, while chatting, as a spectator and so on.
- New elements: chat, last standing, round warmup, picked-up items, item spawns, target status, team lists in Quake Live style.

## Fixes and smaller improvements

- Lightning gun hit sound at the right rate on servers with any `sv_fps`.
- No double sounds or blinking items with item pickup prediction.
- Pain sound, respawn camera, empty and duplicate player names.
- Red team quad damage: weapon color, shader and dynamic light.
- Weapon model not stretched on widescreen.
- Clan Arena shown correctly on the loading screen.
- Quit without the credits screen.
- Join Match / Spectate from the in-game menu in FFA and Tournament.
- Regular performance work in hot code paths.

## Classic when you want it

OSP2-BE keeps the vanilla Quake 3 physics and gameplay; everything it adds is optional.

- **One switch for all extras:** Settings → Game → General → BE features turns off every OSP2-BE extension.
- **Classic pieces one by one:** classic HUD (SuperHUD off), classic medals, classic CTF flags, old blood, old smoke, 3D items, default railgun, lightning, plasma and grenade effects.
- **Classic menu** is still there: Settings → Menu → New menu off, or Restart → Classic setup menu.

## Also in OSP2-BE

- **Player setup** with a live preview of model, skin and colors.
- **Fonts:** many built-in fonts, custom fonts through `fonts.cfg`.
- **Emoji** in chat, with `/emojilist` and quick keys for favourite emoji.
- **Automation:** your own commands on events (weapon switch, game type, match start and end, death).
- **OSP server code** in the same package, for those who host their own server.
- **Changelog in the menu.**
- `/belist` lists every command added by OSP2-BE; `/behelp <cvar>` explains any setting in the console.

## Links

- Download: [zz-osp-pak8be.pk3](https://github.com/diwoq/osp2-be/releases/latest/download/zz-osp-pak8be.pk3)
- Updater for Windows (checks your version, downloads the latest release): [Updater OSP2-BE (win).zip](https://osp2.q3a.space/assets/Updater%20OSP2-BE%20%28win%29.zip)
- Website: [osp2.q3a.space](https://osp2.q3a.space/)
- ModDB: [moddb.com/mods/osp2-be](https://www.moddb.com/mods/osp2-be)
- Discord: [discord.gg/wJg9gCc8n9](https://discord.gg/wJg9gCc8n9) · Telegram: [t.me/q3_osp2](https://t.me/q3_osp2)

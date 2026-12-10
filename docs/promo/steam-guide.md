# Steam Community Guide (Quake III Arena)

Где: страница Quake III Arena в Steam → Community Hub → Guides → Create guide. Категория: Settings / Modding. Язык: English (отдельно можно сделать русскую копию).

**Title:** How to play Quake 3 in 2026 without touching the console

**Description:** Set up Quake III Arena in 5 minutes: a modern client, a settings menu with search, a server browser and a demo player.

---

## Why this guide

Out of the box Quake III Arena runs as it did in 1999: few resolutions, no widescreen in the menu, and most settings (field of view included) available only through console commands. This guide fixes that in two steps and never asks you to open the console.

## Step 1: Quake3e (modern client)

1. Download Quake3e from its GitHub releases page (github.com/ec-/Quake3e).
2. Unpack it into your Quake 3 folder: Steam → right-click Quake III Arena → Manage → Browse local files.
3. Start the game with `quake3e.exe` (or `quake3e.x64.exe`) instead of the original exe.

You now get widescreen resolutions, high refresh rates and a modern renderer.

## Step 2: OSP2-BE (settings, servers, demos)

1. Download `zz-osp-pak8be.pk3` from github.com/diwoq/osp2-be (Releases).
2. OSP2-BE needs the original OSP 1.03 resources. If you do not have OSP, download `zz-osp-oldres.pk3` from osp2.q3a.space/assets/zz-osp-oldres.pk3 (or the full OSP 1.03 from ModDB).
3. In the Quake 3 folder, create a folder called `osp` (if there is none) and put both files in it.
4. In Steam → Quake III Arena → Properties → Launch options, add: `+set fs_game osp`

To stay up to date on Windows, use the OSP2-BE Updater: osp2.q3a.space/assets/Updater%20OSP2-BE%20(win).zip. It checks your version and downloads the latest release.

## Step 3: set up everything from the menu

Open **SETTINGS**:

- **Search** at the top left: type "fov", "crosshair", "sensitivity", whatever you need.
- **Basic / Advanced**: start with Basic.
- **Display**: resolution, fullscreen, max FPS.
- **Controls**: mouse sensitivity and every key binding.
- **Crosshair**: pick one with a live preview.
- A dot next to a value means you changed it. Right-click it to go back to the default.

## Step 4: play

- **PLAY** opens the server browser: Internet, LAN, Favourites, History. Filter by game type and ping.
- **SOLO** plays against bots.
- **DEMOS** lists your recorded demos. The player has a timeline with your frags marked.

## FAQ

**Do servers need to run anything special?** No. OSP2-BE works on vanilla (baseq3), OSP and A51 servers.

**I want my old config back.** The console and every cvar still work; your `.cfg` files work too.

**Where do I ask questions?** Discord: discord.gg/wJg9gCc8n9

---

Скриншоты в гайде обязательны, гайды без картинок в Steam почти не читают. Брать из `docs/readme/`:
- `screen-settings` — в Step 3, под списком про поиск;
- `screen-servers` и `screen-demoplayer` — в Step 4;
- `screen-player` — по желанию, в Step 3.

Steam не принимает webp. Перед загрузкой пересохраните их в PNG или JPG.

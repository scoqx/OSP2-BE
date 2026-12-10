<div align="center">

<a href="https://osp2.q3a.space/"><img src="docs/readme/header.svg" width="880" alt="OSP2-BE: Quake III Arena mod"></a>

<a href="https://github.com/diwoq/osp2-be/releases/latest/download/zz-osp-pak8be.pk3"><img src="docs/readme/btn-download.svg" height="38" alt="Download .pk3"></a>
<a href="https://www.moddb.com/mods/osp2-be"><img src="docs/readme/btn-moddb.svg" height="38" alt="ModDB"></a>
<a href="https://osp2.q3a.space/"><img src="docs/readme/btn-website.svg" height="38" alt="Website"></a>
<a href="https://t.me/q3_osp2"><img src="docs/readme/btn-telegram.svg" height="38" alt="Telegram"></a>
<a href="https://discord.gg/wJg9gCc8n9"><img src="docs/readme/btn-discord.svg" height="38" alt="Discord"></a>

### The modern way to play Quake III Arena.

Everything set up from the menu, on the servers where Quake 3 players actually are.

</div>

**OSP2-BE** is the modern way to play Quake III Arena: a client mod where everything is set up from the menu, no console, no config files. 470+ settings with search, plain-language descriptions and Basic/Advanced modes, a modern server browser and a demo browser with a built-in player. Plays on vanilla (baseq3), OSP, A51 and freeze servers with no server-side install. Actively developed: more than 60 updates in 2026 alone.

---

## Why OSP2-BE?

- **No console needed.** Quake 3 has always been configured by typing commands and editing `.cfg` files. In OSP2-BE every option has a place in the menu, a readable name and a short description. Veterans still have the console and every cvar.
- **Made for today.** Search, filters, previews, favourites, a demo timeline: the things you expect from a game in 2026.
- **Classic when you want it.** Vanilla Quake 3 physics and gameplay. Every visual extra is optional: turn off all BE features with one switch, or go back to the classic HUD, medals, flags, blood and smoke one by one.
- **Alive.** New releases every few weeks, a community in [Discord](https://discord.gg/wJg9gCc8n9) and [Telegram](https://t.me/q3_osp2), and fixes driven by players.

## Everything from the menu

### Settings

<img src="docs/readme/screen-settings.webp" width="880" alt="OSP2-BE settings menu: search for 'crosshair' finds matching settings in every section; a tooltip shows the default value of a changed setting">

- **470+ settings** in 8 sections: Controls, Game, Players & Team, Crosshair, HUD, Visuals, Sound, Menu.
- **Search** across every setting. In Advanced mode it also finds settings by cvar name.
- **A description for every setting**, in plain words.
- **Basic / Advanced modes.** Basic shows what most players need; Advanced unfolds about 250 more.
- **Changed values are marked** with a dot; hover it to see the default, right-click to reset.
- Key bindings, mouse, field of view, network, sound, switching mods: all in the same place.

### Demos

<img src="docs/readme/screen-demos.webp" width="436" alt="OSP2-BE demo browser: demos grouped by day, date filters, and a card with map, score and players of the selected demo"> <img src="docs/readme/screen-demoplayer.webp" width="436" alt="OSP2-BE demo player: control panel with a timeline of frags, rewind, speed and camera buttons">

- **Demo browser** with search, sorting, date filter (today, yesterday, last 7 or 30 days, or a range) and a card for each demo: map, score, players.
- **Built-in demo player:** a timeline with frag marks, pause, playback speed, rewind and seeking, cameras.
- **Auto-record** your matches and save a screenshot at match end.

### Servers

<img src="docs/readme/screen-servers.webp" width="880" alt="OSP2-BE server browser: search, mode and mod filters, max ping, server info with teams and players, and the list of pings for copies of one server">

- **Server browser** with search, game type and mod filters, empty/full filters and a max ping limit.
- **Internet, LAN, Favourites and History** lists.
- **Favourite servers as cards** on the main screen: one click to join.
- **Copies of the same server** grouped together, so you pick the one with the best ping.
- **Server info before you join:** map, mode, teams, players and their scores.

### Players

<img src="docs/readme/screen-player.webp" width="880" alt="OSP2-BE player settings: separate model colors, outline and effects for all players, you, your team and enemies, with a live model preview">

- **Separate looks for you, your team and enemies:** model, skin, colors, outline, quad and battle suit colors, weapon colors.
- **Live model preview** while you change them.

## And also

- **Crosshair editor with live preview.** Size, color, hit reaction, decoration, a separate crosshair for each weapon.
- **Kill cam** from behind the killer or through their eyes.
- **Smooth on more servers:** movement prediction for vanilla, Promode / CPM, Quake Live movement, OSDF-based mods and q3msk; instant hits on unlagged servers; projectile lag compensation; player smoothing.
- **Team play:** team task wheel and marks, teammates through walls, spawn points and teleporter exits for about 800 maps.
- **Readability:** visual sounds (icons that show where a sound comes from), announcer subtitles, bright and colorable skins, separate colors for you, your team and enemies.
- **Weapon and effect styles:** railgun trails, lightning beams, plasma and grenades, bright weapons and items, with a live effects preview.
- **Chat window with emoji**, a choice of fonts, an alternative scoreboard, match and round stats.
- **SuperHUD** with ready-made HUD configs picked from the menu, and an editor that moves elements with the mouse.
- **Fixes:** lightning gun hit sound rate, item pickup prediction sounds, red team quad visuals, widescreen weapon stretching and more.
- Votes from the menu, bots and your own server, player setup with live preview, map search.

Full list: [docs/FEATURES_EN.md](docs/FEATURES_EN.md).

## Quick start

1. Own Quake III Arena (Steam or GOG) and install the [Quake3e](https://github.com/ec-/Quake3e) client into the game folder (recommended).
2. Download [`zz-osp-pak8be.pk3`](https://github.com/diwoq/osp2-be/releases/latest/download/zz-osp-pak8be.pk3).
3. OSP2-BE needs the original OSP 1.03 resources. If you do not have OSP installed, download either the original [OSP 1.03](https://www.moddb.com/mods/osp/downloads/osp-mod-103a-full) or just the [OSP 1.03 resources](https://osp2.q3a.space/assets/zz-osp-oldres.pk3) (`zz-osp-oldres.pk3`).
4. Put all the files into the `osp` folder inside your Quake 3 folder (create the folder if it is not there).
5. Start the game with `+set fs_game osp`, or choose OSP in the Mods menu. Open **Settings**: everything else is there.

For servers running other mods, put the same files into that mod's folder instead: `efreeze` for Q3Retro, `unfreeze` for Unfreeze servers.

Step by step, with screenshots: [How to play Quake III Arena in 2026](https://osp2.q3a.space/en/guide.html).

On Windows, the [OSP2-BE Updater](https://osp2.q3a.space/assets/Updater%20OSP2-BE%20%28win%29.zip) checks your version and downloads the latest release for you.

## FAQ

**How do I play Quake 3 in 2026?**
Get Quake III Arena on Steam or GOG, install the Quake3e client and add OSP2-BE together with the OSP 1.03 resources (see [Quick start](#quick-start)). You get a modern menu, a server browser and demo tools, and you can play on vanilla, OSP and A51 servers.

**Can I change Quake 3 settings without the console?**
Yes. That is the main idea of OSP2-BE: more than 470 settings are in the menu, with search and a short description for each.

**How do I change my crosshair in Quake 3?**
In OSP2-BE: Settings → Crosshair. You see a live preview while you change the shape, size, color and hit reaction, and you can set a crosshair for each weapon.

**How do I watch Quake 3 demos?**
Open **DEMOS** in the main menu, find the demo by date or name and play it. During playback the control panel has a timeline with frag marks, pause, speed and seeking.

**How do I find Quake 3 servers?**
Open **PLAY**: the server browser lists Internet and LAN servers with search, filters and ping. Add the servers you like to Favourites; they appear as cards on the main screen.

**Where do people play Quake 3 in 2026?**
Mostly on vanilla (baseq3), OSP and freeze servers: about 63% of Quake III Arena play time in the week to 4 December 2026, according to [QuakeHub](https://quakehub.net/state-of-quake/quake-3). OSP2-BE works on all of them.

**I want classic Quake 3. Should I play vanilla or the original OSP instead?**
No. OSP2-BE keeps the vanilla Quake 3 physics and gameplay, and everything it adds on top is optional. Settings → Game → **BE features** turns all OSP2-BE extras off at once. Or keep the ones you like and switch the rest back to classic: classic HUD, classic medals, classic flags, old blood, old smoke, 3D items, default weapon effects.

**Does the server need OSP2-BE?**
No. OSP2-BE is a client mod: it works on vanilla Quake 3 servers (baseq3 and baseq3a), OSP servers, A51 servers and freeze servers (Unfreeze, Q3Retro) without anything installed on the server. Server admins can also host with the OSP server code included in the package.

**How is OSP2-BE different from OSP and OSP2?**
See the table below.

## OSP2-BE and other mods

| | OSP (1.03a) | OSP2 (snems) | OSP2-BE |
| --- | --- | --- | --- |
| What it is | The classic competitive mod | Open-source remake of the OSP client | OSP2 continued, with a new menu and tools |
| Physics | Vanilla Q3 | Vanilla Q3 | Vanilla Q3 |
| Plays on | OSP servers | OSP servers | baseq3, baseq3a, OSP, A51 and freeze servers |

What OSP2-BE adds on top of OSP2: the settings menu with search and descriptions, the demo browser and player, the new server browser, the crosshair editor with preview, the kill cam and the chat window.

OSP2-BE stands on the work of OSP, OSP2 and many other projects: see [Credits](#credits).

## For developers

OSP2-BE is open source. Build instructions: [docs/BUILD.md](docs/BUILD.md).

## Credits

OSP2-BE incorporates code from and work by several projects and contributors. Many thanks to:

- **OSP2 by snems** — [GitHub](https://github.com/snems/OSP2)
- **baseq3a by Cyrax** — [GitHub](https://github.com/ec-/baseq3a)
- **XQ3E Engine** — [GitHub](https://github.com/xq3e/engine)
- **Unlagged Mod by Nail Toronto**
- **Ratmod** — [GitHub](https://github.com/rdntcntrl/ratoa_gamecode)
- **Devotion** — [GitHub](https://github.com/alcachofass/devotion)
- **Quake 3 1.16n extensions (X-Mod)** — [GitHub](https://github.com/navgg/Quake-3-1.16n-extensions)
- **Nemesis Client 1.16n** — [GitHub](https://github.com/dledmonds/quake3-nemesis-1.16n)

Some assets are from [CPMA](https://playmorepromode.com/). Icon and sound sources: [docs/credits.md](docs/credits.md).

---

<div align="center">

**Built for the arena. Shaped by the community.**

[osp2.q3a.space](https://osp2.q3a.space/) · [ModDB](https://www.moddb.com/mods/osp2-be)

</div>
